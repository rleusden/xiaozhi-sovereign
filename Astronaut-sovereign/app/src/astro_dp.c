/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Battery level and charge status for the app. The product definition that the
 * device received from the cloud decides the type and the names; nothing is
 * sent when it does not fit. Reports run in the network task, because sending
 * can take time and the power task must keep reacting to the button.
 */
#include "astro_app.h"

#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)

#include "dp_schema.h"
#include "tal_api.h"
#include "tuya_iot.h"
#include "tuya_iot_dp.h"

#include "astro_logic.h"

#define DPID_BATTERY       2
#define DPID_CHARGE_STATUS 4

static volatile bool sg_measured;
static volatile int  sg_percent = -1; /* -1: voltage unknown */
static volatile int  sg_charge;

void astro_dp_battery(int percent, int charge)
{
    sg_percent  = percent;
    sg_charge   = charge;
    sg_measured = true;
}

static void __show(const char *format, int id, const char *text)
{
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
    astro_console_printf(format, id, text);
#else
    (void)format;
    (void)id;
    (void)text;
#endif
}

static bool __percent_dp(dp_schema_t *schema, int percent, dp_obj_t *dp)
{
    dp_node_t *node = dp_node_find(schema, DPID_BATTERY);

    if (NULL == node || PROP_VALUE != node->desc.prop_tp) {
        __show("dp %d: not a number in this product, %s", DPID_BATTERY, "not sent");
        return false;
    }
    dp->id             = DPID_BATTERY;
    dp->type           = PROP_VALUE;
    dp->value.dp_value = percent;
    return true;
}

static bool __charge_dp(dp_schema_t *schema, int charge, dp_obj_t *dp)
{
    dp_node_t *node = dp_node_find(schema, DPID_CHARGE_STATUS);

    dp->id = DPID_CHARGE_STATUS;
    if (node && PROP_BOOL == node->desc.prop_tp) {
        dp->type          = PROP_BOOL;
        dp->value.dp_bool = CHARGE_STATE_CHARGING == charge;
        return true;
    }
    if (node && PROP_ENUM == node->desc.prop_tp) {
        int index = charge_name_find((const char *const *)node->prop.prop_enum.pp_enum, node->prop.prop_enum.cnt, charge);
        if (index >= 0) {
            dp->type          = PROP_ENUM;
            dp->value.dp_enum = (uint32_t)index;
            return true;
        }
        for (int i = 0; i < node->prop.prop_enum.cnt; i++) {
            __show("dp %d: unknown name %s", DPID_CHARGE_STATUS, node->prop.prop_enum.pp_enum[i]);
        }
    }
    __show("dp %d: no fitting value in this product, %s", DPID_CHARGE_STATUS, "not sent");
    return false;
}

void astro_dp_poll(BOOL_T online)
{
    static int  sent_percent = -1, sent_charge = -1;
    static bool was_online = false;
    static bool sent_before = false;
    static uint32_t sent_at = 0;

    if (!online || !was_online) {
        was_online   = online;
        sent_percent = sent_charge = -1; /* report again after every connection */
        return;                          /* and give the connection one more second */
    }
    if (!sg_measured) {
        return;
    }
    const int percent = sg_percent, charge = sg_charge;
    const uint32_t now = (uint32_t)tal_system_get_millisecond();
    const bool charge_due  = charge != sent_charge; /* at once */
    const bool percent_due = percent_report_due(sent_percent, percent, sent_before ? now - sent_at : UINT32_MAX);

    if (!charge_due && !percent_due) {
        return;
    }
    tuya_iot_client_t *client = tuya_iot_client_get();
    dp_schema_t       *schema = client ? dp_schema_find(client->activate.devid) : NULL;
    dp_obj_t           dps[2] = {0};
    uint16_t           count  = 0;

    if (NULL == schema) {
        return;
    }
    if (percent_due && __percent_dp(schema, percent, &dps[count])) {
        count++;
    }
    if (charge_due && __charge_dp(schema, charge, &dps[count])) {
        count++;
    }
    if (percent_due) {
        sent_percent = percent;
        sent_at      = now;
        sent_before  = true;
    }
    sent_charge = charge;
    if (count > 0) {
        int rt = tuya_iot_dp_obj_report(client, client->activate.devid, dps, count, 0);
        ASTRO_LOG("battery report percent=%d charge=%d result=%d", percent, charge, rt);
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
        astro_console_printf("dp: battery %d %%, charge state %d, %u values, result %d", percent, charge, count, rt);
#endif
    }
}

#endif /* !ASTRO_BRINGUP */
