/*
 * SPDX-License-Identifier: Apache-2.0
 * Connects the TuyaOpen chat components to the character state.
 */
#include "tal_api.h"

#include "astro_app.h"

#if defined(ENABLE_AI_COMPONENTS) && (ENABLE_AI_COMPONENTS == 1)

#include "ai_audio_input.h"
#include "ai_chat_main.h"
#include "ai_manage_mode.h"
#include "ai_user_event.h"
#include "tuya_ai_agent.h"

#include "board_com_api.h"
#include "astro_character.h"

static void __show_mode_state(AI_MODE_STATE_E state)
{
    switch (state) {
    case AI_MODE_STATE_LISTEN:
        astro_state_set(ASTRO_STATE_LISTEN);
        break;
    case AI_MODE_STATE_UPLOAD:
        astro_state_set(ASTRO_STATE_UPLOAD);
        break;
    case AI_MODE_STATE_THINK:
        astro_state_set(ASTRO_STATE_THINK);
        break;
    case AI_MODE_STATE_SPEAK:
        astro_state_set(ASTRO_STATE_SPEAK);
        break;
    default:
        astro_state_rest(); /* may be offline or pairing instead of idle */
        break;
    }
}

static void __text(const char *who, AI_NOTIFY_EVENT_T *event, bool answer, bool end)
{
    AI_NOTIFY_TEXT_T *text   = (AI_NOTIFY_TEXT_T *)event->data;
    size_t            length = text && text->data ? text->datalen : 0;

#if defined(ASTRO_TRANSCRIPT_LOG) && (ASTRO_TRANSCRIPT_LOG == 1)
    if (length > 0) {
        ASTRO_LOG("%s=%.*s", who, (int)length, text->data);
    }
#endif
#if defined(ASTRO_PETRA) && (ASTRO_PETRA == 1)
    if (answer) {
        astro_petra_answer(length ? text->data : NULL, length, end);
    }
#endif
    (void)who;
    (void)length;
    (void)answer;
    (void)end;
}

static void __event_cb(AI_NOTIFY_EVENT_T *event)
{
    switch (event->type) {
    case AI_USER_EVT_MODE_STATE_UPDATE:
        __show_mode_state((AI_MODE_STATE_E)(uintptr_t)event->data);
        break;
    case AI_USER_EVT_ASR_OK:
        __text("user", event, false, false);
        break;
    case AI_USER_EVT_TEXT_STREAM_START:
    case AI_USER_EVT_TEXT_STREAM_DATA:
        __text("reply", event, true, false);
        break;
    case AI_USER_EVT_TEXT_STREAM_STOP:
        __text("reply", event, true, true);
        break;
#if defined(ASTRO_PETRA) && (ASTRO_PETRA == 1)
    case AI_USER_EVT_TTS_START:
        astro_petra_speech(true);
        break;
    case AI_USER_EVT_TTS_STOP:
    case AI_USER_EVT_TTS_ABORT:
    case AI_USER_EVT_TTS_ERROR:
        astro_petra_speech(false);
        break;
#endif
    default:
        break;
    }
}

static volatile BOOL_T sg_online = FALSE;

BOOL_T astro_chat_online(void)
{
    return sg_online;
}

void astro_chat_set_online(BOOL_T online)
{
    sg_online = online;
}

void astro_chat_press(void)
{
#if defined(ASTRO_PETRA) && (ASTRO_PETRA == 1)
    astro_petra_button();
#endif
    if (!sg_online) { /* the screen already shows why talking is impossible */
        return;
    }
    if (ASTRO_STATE_LISTEN == astro_state_get()) {
        /* Second press: stop listening and drop what was said so far. */
        astro_chat_end();
        ai_audio_input_reset();
        tuya_ai_agent_event(AI_EVENT_CHAT_BREAK, 0);
    } else {
        ai_mode_handle_key(TDL_BUTTON_PRESS_SINGLE_CLICK, NULL);
    }
}

void astro_chat_end(void)
{
    ai_user_event_notify(AI_USER_EVT_EXIT, NULL);
    astro_state_rest();
}

OPERATE_RET astro_chat_init(void)
{
    OPERATE_RET        rt  = OPRT_OK;
    AI_CHAT_MODE_CFG_T cfg = {
        .default_mode = AI_CHAT_MODE_ONE_SHOT,
        .default_vol  = g_character.default_volume,
        .evt_cb       = __event_cb,
    };

    TUYA_CALL_ERR_LOG(astro_ui_register());
    TUYA_CALL_ERR_RETURN(ai_chat_init(&cfg));
    board_audio_opened();
    TUYA_CALL_ERR_LOG(astro_sound_init());

#if defined(ENABLE_COMP_AI_MCP) && (ENABLE_COMP_AI_MCP == 1)
    TUYA_CALL_ERR_LOG(ai_mcp_init());
#endif
    return OPRT_OK;
}

#else

BOOL_T astro_chat_online(void)
{
    return FALSE;
}

void astro_chat_press(void)
{
}

OPERATE_RET astro_chat_init(void)
{
    return OPRT_OK;
}

#endif
