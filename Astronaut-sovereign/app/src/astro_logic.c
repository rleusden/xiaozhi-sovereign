/* SPDX-License-Identifier: Apache-2.0 */
#include "astro_logic.h"

#include <string.h>

bool state_track_set(STATE_TRACK_T *track, ASTRO_STATE_E state)
{
    if (NULL == track || (unsigned)state >= ASTRO_STATE_NUM || ASTRO_STATE_POWER_OFF == track->shown) {
        return false;
    }
    switch (state) {
    case ASTRO_STATE_BOOT:
    case ASTRO_STATE_NO_LICENCE:
    case ASTRO_STATE_PAIRING:
    case ASTRO_STATE_OFFLINE:
    case ASTRO_STATE_IDLE:
        track->rest = state;
        break;
    default:
        break;
    }
    track->shown = state;
    return true;
}

NET_STAGE_E net_stage(const NET_INPUT_T *input)
{
    if (!input->paired) {
        return NET_UNPAIRED;
    }
    if (input->cloud) {
        return input->agent ? NET_READY : NET_AGENT;
    }
    switch (input->link) {
    case LINK_UP:
        return input->dns_ok ? NET_CLOUD : NET_DNS;
    case LINK_NO_IP:
        return NET_DHCP;
    case LINK_NO_AP:
        return NET_WIFI_NO_AP;
    case LINK_PASSWORD:
        return NET_WIFI_PASSWORD;
    case LINK_FAILED:
        return NET_WIFI_FAILED;
    default:
        return NET_WIFI_CONNECTING;
    }
}

const char *net_stage_name(NET_STAGE_E stage)
{
    static const char *const names[NET_STAGE_NUM] = {
        "unpaired", "wifi_connecting", "wifi_no_ap", "wifi_password", "wifi_failed",
        "dhcp",     "dns",             "cloud",      "agent",         "ready",
    };
    return (unsigned)stage < NET_STAGE_NUM ? names[stage] : "unknown";
}

bool pairing_expired(bool started, bool activated, uint32_t started_ms, uint32_t now_ms)
{
    return started && !activated && now_ms - started_ms >= PAIRING_TIMEOUT_MS;
}

BATTERY_ACTION_E battery_policy_update(BATTERY_POLICY_T *policy, bool valid, uint32_t mv, bool usb_present)
{
    if (NULL == policy || !valid) {
        return BATTERY_ACTION_NONE;
    }
    if (usb_present) {
        policy->low_count = 0;
        policy->warned    = false;
        return BATTERY_ACTION_NONE;
    }

    if (mv <= policy->cutoff_mv) {
        if (policy->low_count < BATTERY_CUTOFF_READINGS) {
            policy->low_count++;
        }
        if (policy->cutoff_enabled && policy->low_count >= BATTERY_CUTOFF_READINGS) {
            return BATTERY_ACTION_POWER_OFF;
        }
    } else {
        policy->low_count = 0;
    }

    if (mv <= policy->warn_mv) {
        if (!policy->warned) {
            policy->warned = true;
            return BATTERY_ACTION_WARN;
        }
    } else if (mv >= policy->warn_mv + BATTERY_WARN_HYSTERESIS) {
        policy->warned = false;
    }
    return BATTERY_ACTION_NONE;
}

IDLE_ACTION_E idle_policy_update(IDLE_POLICY_T *policy, uint32_t now, bool on_battery, bool online, bool active)
{
    if (online) {
        policy->offline = false;
    } else if (!policy->offline) {
        policy->offline          = true;
        policy->offline_since_ms = now;
    }
    if (active || !on_battery) {
        policy->activity_ms = now;
    }

    uint32_t idle = now - policy->activity_ms;
    bool     due  = policy->online_ms > 0 && idle >= policy->online_ms;

    if (policy->offline && policy->offline_ms > 0 && idle >= policy->offline_ms &&
        now - policy->offline_since_ms >= policy->offline_ms) {
        due = true;
    }
    if (!due) {
        bool cancel     = policy->warning;
        policy->warning = false;
        return cancel ? IDLE_ACTION_CANCEL : IDLE_ACTION_NONE;
    }
    if (!policy->warning) {
        policy->warning   = true;
        policy->warned_ms = now;
        return IDLE_ACTION_WARN;
    }
    return now - policy->warned_ms >= policy->warning_ms ? IDLE_ACTION_POWER_OFF : IDLE_ACTION_NONE;
}

static int __hex_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

bool update_approved(const char *offered_md5, const char *approved_md5)
{
    if (NULL == offered_md5 || NULL == approved_md5) {
        return false;
    }
    for (int i = 0; i < 32; i++) {
        int value = __hex_value(offered_md5[i]); /* also stops at the end of a short text */
        if (value < 0 || value != __hex_value(approved_md5[i])) {
            return false;
        }
    }
    return '\0' == offered_md5[32] && '\0' == approved_md5[32];
}

bool console_hides(const char *line)
{
    size_t word = 0;

    while (' ' == *line) {
        line++;
    }
    if (0 == strncmp(line, "auth ", 5)) {
        return true;
    }
    if (0 == strncmp(line, "ota-approve ", 12)) {
        return false; /* a public file hash */
    }
    for (; *line; line++) {
        word = ' ' == *line ? 0 : word + 1;
        if (word >= 32) {
            return true;
        }
    }
    return false;
}

void power_key_guard_update(POWER_KEY_GUARD_T *guard, bool pressed)
{
    if (guard && !pressed) {
        guard->armed = true;
    }
}

bool power_key_guard_allows_off(const POWER_KEY_GUARD_T *guard)
{
    return guard && guard->armed;
}

/* Base letters for U+00C0..U+00FF; 0 = the display font has the character. */
static const char sg_latin1_base[64] = {
    'A', 'A', 'A', 'A', 'A', 'A', 'A', 'C', 'E', 'E', 'E', 'E', 'I', 'I', 'I', 'I', /* C0 */
    'D', 'N', 'O', 'O', 'O', 'O', 'O', 0,   'O', 'U', 'U', 'U', 'U', 'Y', 'P', 0,   /* D0 */
    0,   0,   'a', 'a', 'a', 'a', 'a', 'c', 0,   0,   0,   'e', 0,   0,   'i', 'i', /* E0 */
    'd', 'n', 0,   0,   'o', 'o', 'o', 0,   'o', 0,   0,   'u', 0,   'y', 'p', 'y', /* F0 */
};

static size_t __sequence_length(unsigned char lead)
{
    if (lead < 0x80) {
        return 1;
    }
    if ((lead & 0xE0) == 0xC0) {
        return 2;
    }
    if ((lead & 0xF0) == 0xE0) {
        return 3;
    }
    if ((lead & 0xF8) == 0xF0) {
        return 4;
    }
    return 0; /* continuation byte or invalid */
}

void text_for_display(const char *in, char *out, size_t out_size)
{
    size_t used = 0;

    if (NULL == out || 0 == out_size) {
        return;
    }
    while (in && *in) {
        const unsigned char *p   = (const unsigned char *)in;
        size_t               len = __sequence_length(p[0]);

        if (0 == len) {
            in++;
            continue;
        }
        for (size_t i = 1; i < len; i++) {
            if ((p[i] & 0xC0) != 0x80) { /* also catches the end of the string */
                len = 0;
                break;
            }
        }
        if (0 == len) {
            in++;
            continue;
        }

        char base = (2 == len && 0xC3 == p[0]) ? sg_latin1_base[p[1] & 0x3F] : 0;
        if (base) {
            if (used + 1 >= out_size) {
                break;
            }
            out[used++] = base;
        } else {
            if (used + len >= out_size) {
                break;
            }
            for (size_t i = 0; i < len; i++) {
                out[used++] = in[i];
            }
        }
        in += len;
    }
    out[used] = '\0';
}
