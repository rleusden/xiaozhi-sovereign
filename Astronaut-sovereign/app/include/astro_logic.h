/*
 * SPDX-License-Identifier: Apache-2.0
 * Decision logic without SDK dependencies, tested on a PC.
 */
#ifndef ASTRO_LOGIC_H
#define ASTRO_LOGIC_H

#include "astro_types.h"

/* ---- device state ---- */

/* 'rest' is the state to return to after a conversation. It follows the
 * connection, so the end of a conversation cannot hide "offline" or "pairing". */
typedef struct {
    ASTRO_STATE_E shown;
    ASTRO_STATE_E rest;
} STATE_TRACK_T;

/* Returns false when the change must be ignored (switching off is final). */
bool state_track_set(STATE_TRACK_T *track, ASTRO_STATE_E state);

/* ---- network diagnosis ---- */

/* The first step that does not work yet. */
typedef enum {
    NET_UNPAIRED = 0,
    NET_WIFI_CONNECTING,
    NET_WIFI_NO_AP,     /* network not found */
    NET_WIFI_PASSWORD,  /* the access point refused the password */
    NET_WIFI_FAILED,    /* found, but no connection; often weak signal */
    NET_DHCP,           /* no IP address */
    NET_DNS,            /* names cannot be resolved */
    NET_CLOUD,          /* Tuya cloud not connected */
    NET_AGENT,          /* AI agent not available */
    NET_READY,
    NET_STAGE_NUM,
} NET_STAGE_E;

typedef enum { LINK_IDLE = 0, LINK_CONNECTING, LINK_NO_AP, LINK_PASSWORD, LINK_FAILED, LINK_NO_IP, LINK_UP } LINK_E;

typedef struct {
    bool   paired; /* or being paired */
    LINK_E link;
    bool   dns_ok; /* only used while the cloud is not connected */
    bool   cloud;
    bool   agent;
} NET_INPUT_T;

NET_STAGE_E net_stage(const NET_INPUT_T *input);
const char *net_stage_name(NET_STAGE_E stage);

/* After the app has sent credentials the SDK leaves pairing mode and tries for
 * ever. True when that has taken too long and the device should restart, which
 * brings pairing back. Never true for a paired device. */
#define PAIRING_TIMEOUT_MS 120000
bool pairing_expired(bool started, bool activated, uint32_t started_ms, uint32_t now_ms);

/* ---- battery policy ---- */

typedef enum {
    BATTERY_ACTION_NONE = 0,
    BATTERY_ACTION_WARN,
    BATTERY_ACTION_POWER_OFF,
} BATTERY_ACTION_E;

typedef struct {
    uint32_t warn_mv;
    uint32_t cutoff_mv;
    bool     cutoff_enabled;
    uint8_t  low_count; /* start at 0 */
    bool     warned;    /* clear to have the warning repeated */
} BATTERY_POLICY_T;

#define BATTERY_CUTOFF_READINGS 3
#define BATTERY_WARN_HYSTERESIS 100 /* mV above warn_mv before warning again */

/* Call for each reading. An invalid reading never causes an action. */
BATTERY_ACTION_E battery_policy_update(BATTERY_POLICY_T *policy, bool valid, uint32_t mv, bool usb_present);

/* ---- battery in the app ---- */

typedef enum { CHARGE_STATE_NONE = 0, CHARGE_STATE_CHARGING, CHARGE_STATE_DONE } CHARGE_STATE_E;

CHARGE_STATE_E charge_state(bool usb_present, bool charging);

/* Position of the state in the names of the product definition, or -1. */
int charge_name_find(const char *const *names, int count, int state);

/* Moving average over the last minute, one measurement every 2 s. */
#define MV_AVERAGE_SIZE 30
#define MV_AVERAGE_MIN  5
typedef struct {
    uint32_t mv[MV_AVERAGE_SIZE];
    uint8_t  count, next;
} MV_AVERAGE_T; /* start at 0, or clear to begin again */

void     mv_average_add(MV_AVERAGE_T *average, uint32_t mv);
uint32_t mv_average_get(const MV_AVERAGE_T *average); /* 0: not enough measurements yet */

/* Report the level only after a real change, and not too often.
 * sent is -1 when the cloud has no value from this connection yet. */
#define PERCENT_REPORT_STEP   3
#define PERCENT_REPORT_GAP_MS 120000u
bool percent_report_due(int sent, int now, uint32_t since_last_ms);

/* ---- inactivity ---- */

typedef enum { IDLE_ACTION_NONE = 0, IDLE_ACTION_WARN, IDLE_ACTION_CANCEL, IDLE_ACTION_POWER_OFF } IDLE_ACTION_E;

typedef struct {
    uint32_t offline_ms; /* 0 = never */
    uint32_t online_ms;  /* 0 = never; also applies when the connection comes and goes */
    uint32_t warning_ms;
    /* internal, start at 0 */
    uint32_t activity_ms, offline_since_ms, warned_ms;
    bool     offline, warning;
} IDLE_POLICY_T;

/* on_battery must be false when external power is present or not known.
 * The low-battery policy does not use this and is not affected by it. */
IDLE_ACTION_E idle_policy_update(IDLE_POLICY_T *policy, uint32_t now, bool on_battery, bool online, bool active);

/* ---- updates ---- */

/* An update may be installed only if its MD5 equals the approved one. */
bool update_approved(const char *offered_md5, const char *approved_md5);

/* ---- console ---- */

/* True for a line that must not be echoed: the auth command, or any word as
 * long as an AuthKey, so a typing error does not reveal one. */
bool console_hides(const char *line);

/* Turn an SDK log line about pairing into one readable line. Only listed
 * messages pass, so tokens, keys and Wi-Fi data never reach the console.
 * Returns false for every other line. */
bool pairing_log_text(const char *line, char *out, size_t out_size);

/* ---- button ---- */

/* The button driver calls every press below the switch-off time a click. Only
 * a really short one starts or stops listening. */
#define SHORT_PRESS_MAX_MS 1500
bool press_is_short(uint32_t down_ms, uint32_t up_ms);

/* The button is still held from switching on; ignore it until released once. */
typedef struct {
    bool armed;
} POWER_KEY_GUARD_T;

void power_key_guard_update(POWER_KEY_GUARD_T *guard, bool pressed);
bool power_key_guard_allows_off(const POWER_KEY_GUARD_T *guard);

/* ---- text ---- */

/* Copy UTF-8 text, replacing Latin letters the display font lacks (such as
 * e with diaeresis) by their base letter. Never splits a character. */
void text_for_display(const char *in, char *out, size_t out_size);

#endif /* ASTRO_LOGIC_H */
