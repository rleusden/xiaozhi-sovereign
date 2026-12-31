/*
 * SPDX-License-Identifier: Apache-2.0
 * The button, low-battery policy and orderly switch-off.
 */
#include "tal_api.h"
#include "tdl_button_manage.h"

#include "board_com_api.h"
#include "astro_app.h"
#include "astro_logic.h"

#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
#include "ai_audio_player.h"
#endif

#define POWER_HOLD_MS     7000 /* chosen by the owner */
#define UNPAIR_TAPS       5
#define TAP_WINDOW_MS     400 /* longest pause between two taps */
#define BATTERY_PERIOD_MS 20000
#define SAMPLE_PERIOD_MS  2000
#define SPEAK_SKIP_MAX    60 /* samples, 2 minutes: then measure during speech as well */
#define SHUTDOWN_SOUND_MS 4000
#define TICK_MS           1000
#define IDLE_WARNING_MS   30000

static THREAD_HANDLE     sg_task;
static SEM_HANDLE        sg_off_sem;
static const char       *sg_off_reason;
static volatile bool     sg_unpair;
static volatile bool     sg_activity;
static bool              sg_on_battery; /* false while external power is present or unknown */

static IDLE_POLICY_T sg_idle = {
    .offline_ms = ASTRO_IDLE_OFF_OFFLINE_MIN * 60000u,
    .online_ms  = ASTRO_IDLE_OFF_ONLINE_MIN * 60000u,
    .warning_ms = IDLE_WARNING_MS,
};

static BATTERY_POLICY_T sg_policy = {
    .warn_mv   = ASTRO_BATTERY_WARN_MV,
    .cutoff_mv = ASTRO_BATTERY_CUTOFF_MV,
#if defined(ASTRO_BATTERY_CUTOFF) && (ASTRO_BATTERY_CUTOFF == 1)
    .cutoff_enabled = true,
#endif
};

static void __do_power_off(void)
{
    ASTRO_LOG("power off: %s", sg_off_reason);
#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
    ai_audio_player_stop(AI_AUDIO_PLAYER_ALL);
#endif
    astro_state_set(ASTRO_STATE_POWER_OFF);
    astro_sound_play(ASTRO_SOUND_SHUTDOWN);
    astro_sound_wait(SHUTDOWN_SOUND_MS);

    tdl_button_deep_sleep_ctrl(FALSE); /* stop button events */
    board_power_off();

    /* Only reached with USB connected. Wait for a new press, then restart. */
    while (board_button_pressed()) {
        tal_system_sleep(50);
    }
    while (!board_button_pressed()) {
        tal_system_sleep(50);
    }
    tal_system_reset();
}

static MV_AVERAGE_T sg_average;
static int          sg_percent = -1;

/* Every 2 s. Measurements during speech are skipped: the speaker pulls the
 * voltage down. A new charge status counts when seen twice in a row. */
static void __sample_battery(void)
{
    static int      charge = -1, last_seen = -1, skipped = 0;
    BOARD_BATTERY_T battery;

    if (OPRT_OK != board_battery_read(&battery)) {
        sg_on_battery = false;
        return;
    }
    sg_on_battery = !battery.usb_present;

    int seen = (int)charge_state(battery.usb_present, battery.charging);
    if (seen != charge && (charge < 0 || seen == last_seen)) {
        charge = seen;
        memset(&sg_average, 0, sizeof(sg_average)); /* the charger shifts the voltage */
    }
    last_seen = seen;

    if (ASTRO_STATE_SPEAK == astro_state_get() && skipped < SPEAK_SKIP_MAX) {
        skipped++;
    } else {
        skipped = 0;
        if (battery.valid && seen == charge) {
            mv_average_add(&sg_average, battery.mv);
        }
    }

    uint32_t mv = mv_average_get(&sg_average);
    if (mv > 0) {
        sg_percent = board_battery_percent(mv); /* otherwise keep the last level */
    }
#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)
    astro_dp_battery(sg_percent, charge);
#endif
}

static void __check_battery(void)
{
    BOARD_BATTERY_T battery;

    if (OPRT_OK != board_battery_read(&battery)) {
        sg_on_battery = false;
        return;
    }
    sg_on_battery = !battery.usb_present;

    /* From here on the average counts, not this one measurement. */
    battery.mv    = mv_average_get(&sg_average);
    battery.valid = battery.mv > 0;
    ASTRO_LOG("battery valid=%d mv=%u pct=%d usb=%d charging=%d pin=%d..%d", battery.valid, battery.mv, sg_percent,
               battery.usb_present, battery.charging, battery.pin_min_mv, battery.pin_max_mv);

    if (battery.usb_present && ASTRO_STATE_LOW_BATTERY == astro_state_get()) {
        astro_state_rest();
    }

    switch (battery_policy_update(&sg_policy, battery.valid, battery.mv, battery.usb_present)) {
    case BATTERY_ACTION_WARN:
        if (ASTRO_STATE_IDLE == astro_state_get()) {
            astro_state_set(ASTRO_STATE_LOW_BATTERY);
            astro_sound_play(ASTRO_SOUND_LOW_BATTERY);
        } else {
            sg_policy.warned = false; /* do not cut into a conversation, try again later */
        }
        break;
    case BATTERY_ACTION_POWER_OFF:
        astro_power_off("battery empty");
        break;
    default:
        break;
    }
}

void astro_power_activity(void)
{
    sg_activity = true;
}

static void __check_idle(void)
{
    ASTRO_STATE_E state  = astro_state_get();
    bool           active = sg_activity || (state >= ASTRO_STATE_LISTEN && state <= ASTRO_STATE_SPEAK);

    sg_activity = false;
    switch (idle_policy_update(&sg_idle, (uint32_t)tal_system_get_millisecond(), sg_on_battery, astro_chat_online(),
                               active)) {
    case IDLE_ACTION_WARN:
        ASTRO_LOG("inactive, switching off in %d s", IDLE_WARNING_MS / 1000);
        astro_state_set(ASTRO_STATE_AUTO_OFF);
        astro_sound_play(ASTRO_SOUND_AUTO_OFF);
        break;
    case IDLE_ACTION_CANCEL:
        ASTRO_LOG("automatic switch-off cancelled");
        if (ASTRO_STATE_AUTO_OFF == astro_state_get()) {
            astro_state_rest();
        }
        break;
    case IDLE_ACTION_POWER_OFF:
        __check_battery(); /* external power may have been connected since the last look */
        if (sg_on_battery) {
            astro_power_off("inactive");
        }
        break;
    default:
        break;
    }
}

static void __power_task(void *arg)
{
    uint32_t last_battery = 0, last_sample = 0;
    bool     first        = true;

    (void)arg;
    for (;;) {
        /* A button request ends the wait early. */
        tal_semaphore_wait(sg_off_sem, TICK_MS);
        if (sg_off_reason) {
            __do_power_off();
        }
        if (sg_unpair) {
            sg_unpair = false;
            astro_net_unpair(); /* waits for the cloud, so not in this task */
        }
        uint32_t now = (uint32_t)tal_system_get_millisecond();
        if (first || now - last_sample >= SAMPLE_PERIOD_MS) {
            last_sample = now;
            __sample_battery();
        }
        if (first || now - last_battery >= BATTERY_PERIOD_MS) {
            first        = false;
            last_battery = now;
            __check_battery();
        }
        __check_idle();
        if (sg_off_reason) {
            __do_power_off();
        }
    }
}

void astro_power_off(const char *reason)
{
    if (sg_off_reason) {
        return;
    }
    sg_off_reason = reason;
    tal_semaphore_post(sg_off_sem);
}

#if !defined(TAIKONGREN_BUTTON_UNCONFIRMED) || (TAIKONGREN_BUTTON_UNCONFIRMED == 0)
static TDL_BUTTON_HANDLE sg_button;
static POWER_KEY_GUARD_T sg_guard;
static uint32_t          sg_down_ms, sg_up_ms;

static void __button_cb(char *name, TDL_BUTTON_TOUCH_EVENT_E event, void *arg)
{
    (void)name;
    (void)arg;

    switch (event) {
    case TDL_BUTTON_PRESS_DOWN:
        sg_down_ms = (uint32_t)tal_system_get_millisecond();
        break;
    case TDL_BUTTON_PRESS_UP:
    case TDL_BUTTON_RECOVER_PRESS_UP:
        sg_up_ms = (uint32_t)tal_system_get_millisecond();
        power_key_guard_update(&sg_guard, false);
        break;
    case TDL_BUTTON_PRESS_SINGLE_CLICK:
        astro_power_activity();
        if (!press_is_short(sg_down_ms, sg_up_ms)) {
            ASTRO_LOG("button: released before switching off, ignored");
            break;
        }
        ASTRO_LOG("button: start or stop listening");
        astro_chat_press();
        break;
    case TDL_BUTTON_PRESS_REPEAT: /* exactly UNPAIR_TAPS taps */
        ASTRO_LOG("button: remove pairing");
        sg_unpair = true;
        tal_semaphore_post(sg_off_sem);
        break;
    case TDL_BUTTON_LONG_PRESS_START:
        if (power_key_guard_allows_off(&sg_guard)) {
            astro_power_off("button");
        } else {
            ASTRO_LOG("button still held from switching on, ignored");
        }
        break;
    default:
        break;
    }
}

static OPERATE_RET __open_button(void)
{
    static const TDL_BUTTON_TOUCH_EVENT_E events[] = {
        TDL_BUTTON_PRESS_DOWN,         TDL_BUTTON_PRESS_UP,     TDL_BUTTON_RECOVER_PRESS_UP,
        TDL_BUTTON_PRESS_SINGLE_CLICK, TDL_BUTTON_PRESS_DOUBLE_CLICK, TDL_BUTTON_PRESS_REPEAT,
        TDL_BUTTON_LONG_PRESS_START,
    };
    OPERATE_RET      rt     = OPRT_OK;
    TDL_BUTTON_CFG_T button = {
        .long_start_valid_time     = POWER_HOLD_MS,
        .long_keep_timer           = 0,
        .button_debounce_time      = 50,
        .button_repeat_valid_count = UNPAIR_TAPS,
        .button_repeat_valid_time  = TAP_WINDOW_MS,
    };

    /* The chat component has opened the same button with its own timing and
     * actions (two taps switch the chat mode). Replace all of them. */
    TUYA_CALL_ERR_RETURN(tdl_button_create(BUTTON_NAME, &button, &sg_button));
    power_key_guard_update(&sg_guard, board_button_pressed());
    for (size_t i = 0; i < sizeof(events) / sizeof(events[0]); i++) {
        tdl_button_event_register(sg_button, events[i], __button_cb);
    }
    return rt;
}
#else
static OPERATE_RET __open_button(void)
{
    ASTRO_ERR("the button is ignored: its level has not been confirmed");
    return OPRT_OK;
}
#endif

OPERATE_RET astro_power_init(void)
{
    OPERATE_RET  rt     = OPRT_OK;
    THREAD_CFG_T thread = {.thrdname = "astro_power", .stackDepth = 4096, .priority = THREAD_PRIO_3};

    TUYA_CALL_ERR_RETURN(tal_semaphore_create_init(&sg_off_sem, 0, 1));
    TUYA_CALL_ERR_LOG(__open_button());
    return tal_thread_create_and_start(&sg_task, NULL, NULL, __power_task, NULL, &thread);
}
