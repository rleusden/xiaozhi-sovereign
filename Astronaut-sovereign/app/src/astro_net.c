/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Finds the first step of the connection that fails, and restarts a device
 * whose pairing attempt got stuck. It never removes a pairing by itself.
 *
 * Runs in its own task: name lookups can block for seconds, and the button
 * must keep working.
 */
#include "astro_app.h"

#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)

#include "tal_api.h"
#include "tal_network.h"
#include "tal_wifi.h"
#include "tuya_ai_agent.h"

#define POLL_MS       1000
#define DNS_PERIOD_MS 30000
#define DNS_NAME      "h3.iot-dns.com" /* the SDK's own first lookup */

static THREAD_HANDLE        sg_task;
static volatile bool        sg_activated, sg_pairing, sg_unpair;
static volatile uint32_t    sg_pairing_ms;
static volatile NET_STAGE_E sg_stage = NET_UNPAIRED;

static LINK_E __link(void)
{
    WF_STATION_STAT_E status = WSS_IDLE;

    tal_wifi_station_get_status(&status);
    switch (status) {
    case WSS_GOT_IP:
        return LINK_UP;
    case WSS_CONN_SUCCESS:
    case WSS_DHCP_FAIL:
        return LINK_NO_IP;
    case WSS_NO_AP_FOUND:
        return LINK_NO_AP;
    case WSS_PASSWD_WRONG:
        return LINK_PASSWORD;
    case WSS_CONN_FAIL:
        return LINK_FAILED;
    case WSS_CONNECTING:
        return LINK_CONNECTING;
    default:
        return LINK_IDLE;
    }
}

static bool __dns_works(uint32_t now)
{
    static bool     works = true;
    static uint32_t last  = 0;

    if (0 == last || now - last >= DNS_PERIOD_MS) {
        TUYA_IP_ADDR_T address;
        works = OPRT_OK == tal_net_gethostbyname(DNS_NAME, &address);
        last  = now ? now : 1;
    }
    return works;
}

static void __net_task(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t    now   = (uint32_t)tal_system_get_millisecond();
        NET_INPUT_T input = {.paired = sg_activated || sg_pairing, .link = __link(), .dns_ok = true};

        if (sg_unpair) {
            sg_unpair = false;
            astro_cloud_unpair();
        }

        input.cloud = astro_chat_online();
        input.agent = input.cloud && tuya_ai_agent_is_ready();
        if (input.paired && !input.cloud && LINK_UP == input.link) {
            input.dns_ok = __dns_works(now);
        }

        astro_dp_poll(input.cloud);

        NET_STAGE_E stage = net_stage(&input);
        if (stage != sg_stage) {
            int8_t rssi = 0;
            if (LINK_UP == input.link) {
                tal_wifi_station_get_conn_ap_rssi(&rssi);
            }
            ASTRO_LOG("net=%s rssi=%d", net_stage_name(stage), rssi);
            sg_stage = stage;
        }

        if (pairing_expired(sg_pairing, sg_activated, sg_pairing_ms, now)) {
            ASTRO_ERR("pairing failed at step %s, restarting to pair again", net_stage_name(stage));
            tal_system_sleep(100);
            tal_system_reset(); /* nothing is stored that needs removing */
        }
        tal_system_sleep(POLL_MS);
    }
}

void astro_net_activated(BOOL_T activated)
{
    sg_activated = activated;
}

void astro_net_pairing_started(void)
{
    sg_pairing_ms = (uint32_t)tal_system_get_millisecond();
    sg_pairing    = true;
    astro_power_activity();
}

NET_STAGE_E astro_net_stage(void)
{
    return sg_stage;
}

void astro_net_unpair(void)
{
    sg_unpair = true;
}

#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
#define KEY_PAIR_BLE_ONLY "astro_ble_only"

static void __cmd_pair(int argc, char *argv[])
{
    bool only = 2 == argc && 0 == strcmp(argv[1], "ble");

    if (!only && !(2 == argc && 0 == strcmp(argv[1], "both"))) {
        astro_console_printf("pair mode: %s. Use: pair ble|both", astro_net_ble_only() ? "ble" : "both");
        return;
    }
    const uint8_t value = only;
    OPERATE_RET   rt    = tal_kv_set(KEY_PAIR_BLE_ONLY, &value, 1);
    astro_console_printf(OPRT_OK == rt ? "pair mode stored. Restart the device" : "pair mode not stored (%d)", rt);
}

/* Test only: without the device's own Wi-Fi network the radio serves
 * Bluetooth alone while pairing. */
BOOL_T astro_net_ble_only(void)
{
    uint8_t *value = NULL;
    size_t   size  = 0;
    BOOL_T   only  = FALSE;

    if (OPRT_OK == tal_kv_get(KEY_PAIR_BLE_ONLY, &value, &size) && value) {
        only = size >= 1 && 1 == value[0];
        tal_kv_free(value);
    }
    return only;
}

void astro_net_commands(void)
{
    static const ASTRO_COMMAND_T commands[] = {{"pair", "pair ble|both  pairing over Bluetooth only, or also by Wi-Fi", __cmd_pair}};

    astro_console_register(commands, 1);
}
#endif

OPERATE_RET astro_net_init(void)
{
    THREAD_CFG_T thread = {.thrdname = "astro_net", .stackDepth = 6144, .priority = THREAD_PRIO_5};

    return tal_thread_create_and_start(&sg_task, NULL, NULL, __net_task, NULL, &thread);
}

#endif /* !ASTRO_BRINGUP */
