/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Connects the PETRA protocol to the serial console and the agent. One task
 * owns the protocol state; everything else reaches it through a queue.
 */
#include "astro_app.h"

#if defined(ASTRO_PETRA) && (ASTRO_PETRA == 1)

#include "tal_api.h"

#include "ai_agent.h"
#include "ai_audio_player.h"
#include "tuya_ai_agent.h"

#include "astro_character.h"
#include "astro_petra_core.h"

#define QUEUE_LENGTH 64
#define POLL_MS      50
#define SESSION_WAIT_MS 15000 /* before opening a missing session ourselves */

typedef enum { MSG_REQUEST, MSG_REQUEST_TOO_LONG, MSG_TEXT, MSG_TEXT_END, MSG_BUTTON } MSG_KIND_E;

typedef struct {
    MSG_KIND_E kind;
    char      *data; /* owned by the message */
    size_t     length;
} MSG_T;

static QUEUE_HANDLE  sg_queue;
static THREAD_HANDLE sg_task;
static PETRA_CORE_T  sg_core;
static volatile bool sg_speech_open;
static volatile bool sg_lost;
static bool          sg_user_took_over;

static void __post(MSG_KIND_E kind, const char *data, size_t length)
{
    MSG_T msg = {.kind = kind, .length = length};

    if (NULL == sg_queue) {
        return;
    }
    if (length > 0) {
        msg.data = tal_psram_malloc(length);
        if (NULL == msg.data) {
            sg_lost = true;
            return;
        }
        memcpy(msg.data, data, length);
    }
    if (OPRT_OK != tal_queue_post(sg_queue, &msg, 0)) {
        tal_psram_free(msg.data);
        sg_lost = true;
    }
}

void astro_petra_request(const char *json, size_t length, bool too_long)
{
    astro_power_activity();
    __post(too_long ? MSG_REQUEST_TOO_LONG : MSG_REQUEST, json, too_long ? 0 : length);
}

void astro_petra_answer(const char *text, size_t length, bool end)
{
    __post(end ? MSG_TEXT_END : MSG_TEXT, text, length);
}

void astro_petra_speech(bool open)
{
    sg_speech_open = open;
}

void astro_petra_button(void)
{
    __post(MSG_BUTTON, NULL, 0);
}

/* ---- called by the protocol ---- */

static bool __send(const char *question)
{
    astro_state_set(ASTRO_STATE_THINK);
    return OPRT_OK == ai_agent_send_text((char *)question);
}

/* Counts the agent sessions: a new one starts without earlier context. */
static uint32_t __session(bool *open);

static void __finish(bool cancel)
{
    if (sg_user_took_over) {
        return; /* the button already stopped the answer and started a conversation */
    }
    if (cancel) {
        ai_audio_player_stop(AI_AUDIO_PLAYER_ALL);
        tuya_ai_agent_event(AI_EVENT_CHAT_BREAK, 0);
        sg_speech_open = false;
    }
    astro_chat_end();
}


static uint32_t __session(bool *open)
{
    static char         last[AI_UUID_V4_LEN + 1];
    static uint32_t     number  = 0;
    AI_AGENT_SESSION_T *session = tuya_ai_agent_get_session(tuya_ai_agent_get_scode(NULL));

    *open = session && session->sid[0];
    if (*open && 0 != strncmp(last, session->sid, AI_UUID_V4_LEN)) {
        strncpy(last, session->sid, AI_UUID_V4_LEN);
        number++;
    }
    return number;
}

/* Close the agent session and open another. Only this conversation ends:
 * pairing, Wi-Fi, licence and the agent's stored memory are not touched. */
static PETRA_RESET_E __reset(uint32_t *session)
{
    bool     open;
    uint32_t before = __session(&open);

    if (open) {
        tuya_ai_agent_del_session(tuya_ai_agent_get_scode(NULL));
    }
    /* Waits up to 6 s for the cloud to issue an agent token. */
    OPERATE_RET rt = tuya_ai_agent_crt_session(tuya_ai_agent_get_scode(NULL), 0, 0, NULL, 0);

    *session = __session(&open);
    if (OPRT_OK != rt || !open) {
        ASTRO_ERR("new session failed: %d", rt);
        return PETRA_RESET_FAILED;
    }
    return *session != before ? PETRA_RESET_OK : PETRA_RESET_UNSUPPORTED;
}

/* The SDK opens a session when the cloud connects and at the next question.
 * PETRA waits for "ready", so a missing session must be opened here. */
static void __restore_session(const PETRA_DEVICE_T *device)
{
    static uint32_t since;
    uint32_t        now = (uint32_t)tal_system_get_millisecond();

    if (device->session_open || !device->online || !device->ready || PETRA_ACTIVE == sg_core.phase) {
        since = now;
    } else if (now - since >= SESSION_WAIT_MS) {
        tuya_ai_agent_crt_session(tuya_ai_agent_get_scode(NULL), 0, 0, NULL, 0);
        since = (uint32_t)tal_system_get_millisecond();
    }
}

static void __poll(void)
{
    ASTRO_STATE_E state  = astro_state_get();
    PETRA_DEVICE_T device = {0};

    device.online   = astro_chat_online() && tuya_ai_agent_is_ready();
    device.ready    = ASTRO_STATE_IDLE == state || ASTRO_STATE_LOW_BATTERY == state;
    device.speaking = sg_speech_open || ai_audio_player_is_playing();
    device.session  = __session(&device.session_open);
    device.network  = net_stage_name(astro_net_stage());
    petra_poll(&sg_core, (uint32_t)tal_system_get_millisecond(), &device);
    __restore_session(&device);
}

static void __petra_task(void *arg)
{
    static const PETRA_OPS_T ops = {.emit = astro_console_write, .send = __send, 
                                    .finish = __finish, .reset = __reset};
    static char              boot_id[17];
    MSG_T                    msg;

    (void)arg;
    /* 64 random bits from the chip's generator, new at every start. */
    for (int i = 0; i < 16; i++) {
        boot_id[i] = "0123456789abcdef"[tal_system_get_random(16) & 15];
    }
    petra_init(&sg_core, (uint32_t)tal_system_get_millisecond(), &ops, PROJECT_VERSION, g_character.id, boot_id);
    for (;;) {
        if (OPRT_OK == tal_queue_fetch(sg_queue, &msg, POLL_MS)) {
            uint32_t now = (uint32_t)tal_system_get_millisecond();

            switch (msg.kind) {
            case MSG_REQUEST:
            case MSG_REQUEST_TOO_LONG:
                petra_line(&sg_core, now, msg.data ? msg.data : "", msg.length, MSG_REQUEST_TOO_LONG == msg.kind);
                break;
            case MSG_TEXT:
                petra_text(&sg_core, now, PETRA_TEXT_PART, msg.data, msg.length);
                break;
            case MSG_TEXT_END:
                petra_text(&sg_core, now, PETRA_TEXT_END, msg.data, msg.length);
                break;
            case MSG_BUTTON:
                sg_user_took_over = true;
                petra_abort(&sg_core, now, "interrupted");
                sg_user_took_over = false;
                break;
            }
            tal_psram_free(msg.data);
        }
        if (sg_lost) {
            sg_lost = false;
            petra_abort(&sg_core, (uint32_t)tal_system_get_millisecond(), "overflow");
        }
        __poll();
    }
}

OPERATE_RET astro_petra_init(void)
{
    OPERATE_RET  rt     = OPRT_OK;
    THREAD_CFG_T thread = {.thrdname = "astro_petra", .stackDepth = 8192, .priority = THREAD_PRIO_3};

    TUYA_CALL_ERR_RETURN(tal_queue_create_init(&sg_queue, sizeof(MSG_T), QUEUE_LENGTH));
    return tal_thread_create_and_start(&sg_task, NULL, NULL, __petra_task, NULL, &thread);
}

#endif /* ASTRO_PETRA */
