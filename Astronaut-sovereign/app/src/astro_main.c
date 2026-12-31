/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Start-up and Tuya cloud connection. Structure follows TuyaOpen's
 * your_chat_bot example (Copyright Tuya Inc., Apache-2.0), with these changes:
 *  - the supply is latched before anything else;
 *  - the licence comes from key-value storage only (see astro_auth.c);
 *  - without a licence or product ID the device stays offline but testable;
 *  - pairing is removed by five short taps, not by counting restarts, so a
 *    crash loop cannot unbind the device.
 */
#include <assert.h>

#include "cJSON.h"
#include "netconn_wifi.h"
#include "netmgr.h"
#include "tal_api.h"
#include "tkl_wifi.h"
#include "tuya_iot.h"
#include "tuya_iot_dp.h"

#include "board_com_api.h"
#include "astro_app.h"
#include "astro_character.h"
#include "astro_logic.h"

#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
#include "ai_audio_player.h"
#include "ai_chat_main.h"
#endif

/* Optional: private/astro_private.h may define your own storage keys. */
#if __has_include("../private/astro_private.h")
#include "../private/astro_private.h"
#endif
#ifndef ASTRO_KV_SEED
#define ASTRO_KV_SEED "vmlkasdh93dlvlcy" /* public TuyaOpen example values */
#define ASTRO_KV_KEY  "dflfuap134ddlduq"
#endif

#define DPID_VOLUME      3
#define HEAP_REPORT_MS   60000

static TIMER_ID sg_heap_timer;

/* The platform's tkl_log_output() uses the text itself as a format string, so
 * an answer that contains "%s" could crash the device. */
extern void bk_printf(const char *format, ...);

static void __log_output(const char *text)
{
    bk_printf("%s", text);
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1) && (!defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0))
    char line[200];
    if (pairing_log_text(text, line, sizeof(line))) {
        astro_console_write(line);
    }
#endif
}

/* Without the transcript switch the SDK's own logging must stay quiet from the
 * first line: it writes speech, answers and pairing tokens at lower levels. */
#if (defined(ASTRO_BRINGUP) && (ASTRO_BRINGUP == 1)) || (defined(ASTRO_TRANSCRIPT_LOG) && (ASTRO_TRANSCRIPT_LOG == 1))
#define START_LOG_LEVEL TAL_LOG_LEVEL_DEBUG
#else
#define START_LOG_LEVEL TAL_LOG_LEVEL_WARN
#endif

static void __heap_timer_cb(TIMER_ID timer_id, void *arg)
{
    (void)timer_id;
    (void)arg;
    ASTRO_LOG("heap=%d psram=%d", tal_system_get_free_heap_size(), tal_psram_get_free_heap_size());
}

static void __log_versions(void)
{
    ASTRO_LOG("%s %s, built %s", PROJECT_NAME, PROJECT_VERSION, __DATE__);
    ASTRO_LOG("TuyaOpen %s (%s)", OPEN_VERSION, OPEN_COMMIT);
    ASTRO_LOG("platform %s (%s), board %s", PLATFORM_CHIP, PLATFORM_COMMIT, PLATFORM_BOARD);
    ASTRO_LOG("character %s, reset reason %d", g_character.id, tal_system_get_reset_reason(NULL));
}

#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)

static tuya_iot_client_t  sg_client;
static tuya_iot_license_t sg_licence;
static volatile bool      sg_cloud_running;

void astro_cloud_unpair(void)
{
    if (sg_cloud_running) {
        tuya_iot_reset(&sg_client); /* the device restarts and waits for pairing */
    }
}

static void __report_volume(void)
{
#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
    dp_obj_t dp = {.id = DPID_VOLUME, .type = PROP_VALUE};

    dp.value.dp_value = ai_chat_get_volume();
    tuya_iot_dp_obj_report(&sg_client, sg_client.activate.devid, &dp, 1, 0);
#endif
}

static void __handle_dps(dp_obj_recv_t *recv)
{
    for (uint32_t i = 0; i < recv->dpscnt; i++) {
#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
        if (DPID_VOLUME == recv->dps[i].id && PROP_VALUE == recv->dps[i].type) {
            ai_chat_set_volume(recv->dps[i].value.dp_value);
        }
#endif
    }
    tuya_iot_dp_obj_report(&sg_client, recv->devid, recv->dps, recv->dpscnt, 0);
}

static void __play_alert(int alert)
{
#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
    ai_audio_player_alert((AI_AUDIO_ALERT_TYPE_E)alert);
#else
    (void)alert;
#endif
}

static void __event_handler(tuya_iot_client_t *client, tuya_event_msg_t *event)
{
    static BOOL_T was_online = FALSE;

    PR_DEBUG("Tuya event %d (%s)", event->id, EVENT_ID2STR(event->id));

    switch (event->id) {
    case TUYA_EVENT_BIND_START:
        astro_state_set(ASTRO_STATE_PAIRING);
        __play_alert(AI_AUDIO_ALERT_NETWORK_CFG);
        break;

    case TUYA_EVENT_BIND_TOKEN_ON:
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
        astro_console_write("pair: 6 Wi-Fi details received, connecting. Type net to follow");
#endif
        astro_net_pairing_started();
        break;

    case TUYA_EVENT_ACTIVATE_SUCCESSED:
        astro_net_activated(TRUE);
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
        astro_console_write("pair: 8 activated");
#endif
        break;

    case TUYA_EVENT_MQTT_CONNECTED:
        ASTRO_LOG("online");
        astro_chat_set_online(TRUE);
        astro_ui_set_online(TRUE);
        astro_state_set(ASTRO_STATE_IDLE);
        if (!was_online) {
            was_online = TRUE;
            __play_alert(AI_AUDIO_ALERT_NETWORK_CONNECTED);
            __report_volume();
        }
        break;

    case TUYA_EVENT_MQTT_DISCONNECT:
        ASTRO_LOG("offline");
        astro_chat_set_online(FALSE);
        astro_ui_set_online(FALSE);
        astro_state_set(ASTRO_STATE_OFFLINE);
        break;

    case TUYA_EVENT_TIMESTAMP_SYNC:
        tal_event_publish("app.time.sync", NULL);
        break;

    case TUYA_EVENT_RESET_COMPLETE:
        tal_system_reset();
        break;

    case TUYA_EVENT_DP_RECEIVE_OBJ:
        __handle_dps(event->value.dpobj);
        break;

    default:
        break;
    }
    (void)client;
}

static bool __network_check(void)
{
    netmgr_status_e status = NETMGR_LINK_DOWN;

    netmgr_conn_get(NETCONN_AUTO, NETCONN_CMD_STATUS, &status);
    return NETMGR_LINK_DOWN != status;
}

static void __run_cloud(void)
{
    tuya_iot_config_t cfg = {
        .software_ver  = PROJECT_VERSION,
        .productkey    = TUYA_PRODUCT_ID,
        .uuid          = sg_licence.uuid,
        .authkey       = sg_licence.authkey,
        .firmware_key  = strlen(ASTRO_FIRMWARE_KEY) ? ASTRO_FIRMWARE_KEY : NULL,
        .event_handler = __event_handler,
        .network_check = __network_check,
        .upgrade_approve = astro_update_approve,
    };

    int rt = tuya_iot_init(&sg_client, &cfg);
    assert(OPRT_OK == rt);

    netmgr_init(NETCONN_WIFI);

    netcfg_args_t pairing = {.type = NETCFG_TUYA_BLE | NETCFG_TUYA_WIFI_AP};
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
    if (astro_net_ble_only()) {
        pairing.type = NETCFG_TUYA_BLE;
        astro_console_write("pair: Bluetooth only");
    }
#endif
    netmgr_conn_set(NETCONN_WIFI, NETCONN_CMD_NETCFG, &pairing);

    /* Seconds between attempts. The last value repeats for ever, so a device
     * without Wi-Fi rests most of the time but always recovers by itself. */
    uint32_t              waits[] = {2, 5, 10, 20, 30, 60};
    netmgr_reconn_table_t table   = {.table = waits, .size = sizeof(waits) / sizeof(waits[0])};
    netmgr_conn_set(NETCONN_WIFI, NETCONN_CMD_RECONN_TABLE, &table);

    tuya_iot_start(&sg_client);
    tkl_wifi_set_lp_mode(0, 0);

    sg_cloud_running = true;

    /* The cloud client reports nothing until it is connected, so a start
     * without Wi-Fi would keep showing "starting". */
    astro_net_activated(sg_client.is_activated);
    if (sg_client.is_activated) {
        astro_state_set(ASTRO_STATE_OFFLINE);
    }
    astro_net_init();
    for (;;) {
        tuya_iot_yield(&sg_client);
    }
}

#else

void astro_net_unpair(void)
{
}

#endif /* !ASTRO_BRINGUP */

static void __app_main(void)
{
    cJSON_InitHooks(&(cJSON_Hooks){.malloc_fn = tal_psram_malloc, .free_fn = tal_psram_free});
    tal_log_init(START_LOG_LEVEL, 1024, (TAL_LOG_OUTPUT_CB)__log_output);
    __log_versions();

    tal_kv_init(&(tal_kv_cfg_t){.seed = ASTRO_KV_SEED, .key = ASTRO_KV_KEY});
    tal_sw_timer_init();
    tal_workq_init();
    tal_time_service_init();
    astro_console_init();
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
    astro_console_printf("start: %s, reset reason %d", PROJECT_VERSION, tal_system_get_reset_reason(NULL));
#endif
    astro_auth_init();
    astro_state_init();
#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)
    astro_update_init();
#endif

    /* Network buffers and the cloud client come later: hardware must be
     * testable even when they fail. */
    board_register_hardware();

    if (OPRT_OK != astro_chat_init()) {
        ASTRO_ERR("chat components failed to start");
    }
    if (OPRT_OK != astro_power_init()) {
        ASTRO_ERR("power key failed to start");
    }
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
    astro_diag_init();
#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)
    astro_net_commands();
#endif
#endif
#if defined(ASTRO_PETRA) && (ASTRO_PETRA == 1)
    if (OPRT_OK != astro_petra_init()) {
        ASTRO_ERR("PETRA interface failed to start");
    }
#endif

    astro_state_set(ASTRO_STATE_BOOT);
    astro_sound_play(ASTRO_SOUND_STARTUP);

    tal_sw_timer_create(__heap_timer_cb, NULL, &sg_heap_timer);
    tal_sw_timer_start(sg_heap_timer, HEAP_REPORT_MS, TAL_TIMER_CYCLE);

#if defined(ASTRO_BRINGUP) && (ASTRO_BRINGUP == 1)
    ASTRO_LOG("bring-up image ready, type 'hw' on UART0");
#else
    if (0 == strlen(TUYA_PRODUCT_ID)) {
        ASTRO_ERR("no product ID in this build, staying offline");
    } else if (OPRT_OK != astro_auth_read(&sg_licence)) {
        ASTRO_ERR("no licence stored, staying offline. Use: auth <uuid> <authkey>");
    } else {
        __run_cloud();
    }
    astro_state_set(ASTRO_STATE_NO_LICENCE);
#endif
    for (;;) {
        tal_system_sleep(1000);
    }
}

static THREAD_HANDLE sg_app_thread;

static void __app_thread(void *arg)
{
    (void)arg;
    __app_main();
}

void tuya_app_main(void)
{
    THREAD_CFG_T cfg = {.thrdname = "astro_main", .stackDepth = 4096, .priority = THREAD_PRIO_1, .psram_mode = 0};

    board_power_latch(); /* first: the user is still holding the button */
    tal_thread_create_and_start(&sg_app_thread, NULL, NULL, __app_thread, NULL, &cfg);
}
