/* SPDX-License-Identifier: Apache-2.0 - runs on a PC, see scripts/test.sh */
#include <stdio.h>
#include <string.h>

#include "taikongren_battery_math.h"
#include "taikongren_face_proto.h"
#include "astro_logic.h"

static int checks, failures;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        checks++;                                                                                                      \
        if (!(x)) {                                                                                                    \
            failures++;                                                                                                \
            printf("FAIL line %d: %s\n", __LINE__, #x);                                                                \
        }                                                                                                              \
    } while (0)

static int feed(face_parser_t *p, const uint8_t *d, size_t n, face_frame_t *f)
{
    int found = 0;
    for (size_t i = 0; i < n; i++) {
        found += face_parser_feed(p, d[i], f);
    }
    return found;
}

static void test_face(void)
{
    uint8_t       out[FACE_MAX_FRAME], big[FACE_MAX_PAYLOAD + 1] = {0}, three = 3;
    uint8_t       bits[5] = {1, 2, 4, 8, 16};
    face_parser_t p;
    face_frame_t  f;

    /* 55 + 02 + 00 + 03 = 5A, worked out by hand */
    const uint8_t speak[] = {0x55, 0x02, 0x00, 0x03, 0x5A, 0xA5};
    CHECK(face_frame_build(FACE_CMD_EXPRESSION, &three, 1, out, sizeof(out)) == 6 && !memcmp(out, speak, 6));
    /* 55 + 06 + 02 + 1F = 7C */
    const uint8_t map[] = {0x55, 0x06, 0x02, 1, 2, 4, 8, 16, 0x7C, 0xA5};
    CHECK(face_frame_build(FACE_CMD_BITMAP, bits, 5, out, sizeof(out)) == 10 && !memcmp(out, map, 10));
    CHECK(face_frame_build(0, big, sizeof(big), out, sizeof(out)) == 0);
    CHECK(face_frame_build(0, bits, 5, out, 9) == 0);
    CHECK(face_frame_build(0, NULL, 1, out, sizeof(out)) == 0);

    face_parser_reset(&p);
    CHECK(feed(&p, map, sizeof(map), &f) == 1 && f.cmd == 2 && f.len == 5 && !memcmp(f.payload, bits, 5));

    /* noise with a false head, then a real frame */
    const uint8_t noisy[] = {0x00, 0x55, 0x55, 0x02, 0x00, 0x03, 0x5A, 0xA5};
    face_parser_reset(&p);
    CHECK(feed(&p, noisy, sizeof(noisy), &f) == 1 && f.payload[0] == 3);

    uint8_t bad[6];
    memcpy(bad, speak, 6);
    bad[4] ^= 1;
    face_parser_reset(&p);
    CHECK(feed(&p, bad, 6, &f) == 0 && p.errors > 0);
    CHECK(feed(&p, speak, 6, &f) == 1);

    /* pseudo-random bytes must never overrun the buffer */
    uint32_t r = 1;
    for (int i = 0; i < 200000; i++) {
        r = r * 1103515245u + 12345u;
        uint8_t b = (uint8_t)(r >> 16);
        face_parser_feed(&p, (i % 7) ? b : 0x55, &f);
        if (p.pos >= FACE_MAX_FRAME) {
            CHECK(!"parser position out of range");
            break;
        }
    }
}

static bool convert(int32_t pin, bool usb, uint32_t trim, uint32_t *mv)
{
    int32_t s[TAIKONGREN_BATT_SAMPLES];
    for (int i = 0; i < TAIKONGREN_BATT_SAMPLES; i++) {
        s[i] = pin;
    }
    return taikongren_battery_convert(s, TAIKONGREN_BATT_SAMPLES, usb, trim, mv, NULL);
}

static void test_battery(void)
{
    uint32_t mv = 0;

    CHECK(convert(800, false, 1000, &mv) && mv == 3704);  /* 800 * 4.631 */
    CHECK(convert(2500, false, 1000, &mv) && mv == 3782); /* 2500 * 1.513 */
    CHECK(convert(800, true, 1000, &mv) && mv == 3654);
    CHECK(convert(800, false, 1010, &mv) && mv == 3741);
    CHECK(!convert(0, false, 1000, &mv));
    CHECK(!convert(300, false, 1000, &mv));  /* 1.4 V: not a battery */
    CHECK(!convert(1500, false, 1000, &mv)); /* 6.9 V: not a battery */
    /* values from the stock log of 28 December 2026 */
    CHECK(convert(928, false, 1000, &mv) && mv == 4297);
    CHECK(convert(877, false, 1000, &mv) && mv == 4061);
    CHECK(!convert(955, false, 1000, &mv)); /* 4422 mV: the scale must be wrong */
    /* first test on the device: refused, but visible for calibration */
    int32_t         first[32];
    TAIKONGREN_BATT_RAW_T raw = {0};
    for (int i = 0; i < 32; i++) {
        first[i] = i % 2 ? 948 : 1074;
    }
    CHECK(!taikongren_battery_convert(first, 32, true, 1000, &mv, &raw) && raw.mean_mv == 1011 && raw.battery_mv == 4681);
    CHECK(taikongren_battery_convert(first, 32, false, 881, &mv, &raw) && mv == 4123); /* factor 4.08 */

    int32_t noisy[32], few[32] = {0};
    for (int i = 0; i < 32; i++) {
        noisy[i] = i % 4 ? 800 : 2000; /* eight outliers */
    }
    CHECK(taikongren_battery_convert(noisy, 32, false, 1000, &mv, NULL) && mv == 3704);
    for (int i = 0; i < 15; i++) {
        few[i] = 800;
    }
    CHECK(!taikongren_battery_convert(few, 32, false, 1000, &mv, NULL));

    CHECK(taikongren_battery_percent(3000) == 0 && taikongren_battery_percent(3300) == 0);
    CHECK(taikongren_battery_percent(3700) == 38 && taikongren_battery_percent(4300) == 100);
    for (uint32_t v = 3200; v < 4300; v++) {
        if (taikongren_battery_percent(v) > taikongren_battery_percent(v + 1)) {
            CHECK(!"percentage must not fall when the voltage rises");
            break;
        }
    }
}

static void test_policy(void)
{
    BATTERY_POLICY_T p = {.warn_mv = 3500, .cutoff_mv = 3300, .cutoff_enabled = true};

    CHECK(battery_policy_update(&p, true, 3700, false) == BATTERY_ACTION_NONE);
    CHECK(battery_policy_update(&p, true, 3490, false) == BATTERY_ACTION_WARN);
    CHECK(battery_policy_update(&p, true, 3480, false) == BATTERY_ACTION_NONE);
    CHECK(battery_policy_update(&p, true, 3550, false) == BATTERY_ACTION_NONE);
    CHECK(battery_policy_update(&p, true, 3490, false) == BATTERY_ACTION_NONE); /* hysteresis */

    CHECK(battery_policy_update(&p, true, 3290, false) == BATTERY_ACTION_NONE);
    CHECK(battery_policy_update(&p, false, 0, false) == BATTERY_ACTION_NONE); /* no reading, no action */
    CHECK(battery_policy_update(&p, true, 3290, false) == BATTERY_ACTION_NONE);
    CHECK(battery_policy_update(&p, true, 3290, false) == BATTERY_ACTION_POWER_OFF);

    CHECK(battery_policy_update(&p, true, 3200, true) == BATTERY_ACTION_NONE && p.low_count == 0);

    BATTERY_POLICY_T off = {.warn_mv = 3500, .cutoff_mv = 3300};
    for (int i = 0; i < 10; i++) {
        CHECK(battery_policy_update(&off, true, 3000, false) != BATTERY_ACTION_POWER_OFF);
    }
}

static void test_network(void)
{
    NET_INPUT_T n = {.paired = false, .link = LINK_UP, .dns_ok = true};
    CHECK(net_stage(&n) == NET_UNPAIRED);
    n.paired = true;
    CHECK(net_stage(&n) == NET_CLOUD);
    n.dns_ok = false;
    CHECK(net_stage(&n) == NET_DNS);
    n.link = LINK_NO_IP;
    CHECK(net_stage(&n) == NET_DHCP);
    n.link = LINK_NO_AP;
    CHECK(net_stage(&n) == NET_WIFI_NO_AP);
    n.link = LINK_PASSWORD;
    CHECK(net_stage(&n) == NET_WIFI_PASSWORD);
    n.link = LINK_FAILED;
    CHECK(net_stage(&n) == NET_WIFI_FAILED);
    n.link = LINK_IDLE;
    CHECK(net_stage(&n) == NET_WIFI_CONNECTING);
    n.cloud = true;
    CHECK(net_stage(&n) == NET_AGENT);
    n.agent = true;
    CHECK(net_stage(&n) == NET_READY);
    for (int i = 0; i < NET_STAGE_NUM; i++) {
        CHECK(net_stage_name((NET_STAGE_E)i) != NULL);
    }

    CHECK(!pairing_expired(false, false, 0, 0xFFFFFFFFu));
    CHECK(!pairing_expired(true, false, 1000, 1000 + PAIRING_TIMEOUT_MS - 1));
    CHECK(pairing_expired(true, false, 1000, 1000 + PAIRING_TIMEOUT_MS));
    CHECK(!pairing_expired(true, true, 1000, 1000 + 10 * PAIRING_TIMEOUT_MS)); /* paired: never */
}

static void test_idle(void)
{
#define MIN 60000u
#define STEP(at, battery, online, active) idle_policy_update(&p, (at), battery, online, active)
    IDLE_POLICY_T p = {.offline_ms = 10 * MIN, .online_ms = 60 * MIN, .warning_ms = 30000};

    /* offline on battery: warning at 10 minutes, off 30 s later */
    CHECK(STEP(0, true, false, false) == IDLE_ACTION_NONE);
    CHECK(STEP(10 * MIN - 1, true, false, false) == IDLE_ACTION_NONE);
    CHECK(STEP(10 * MIN, true, false, false) == IDLE_ACTION_WARN);
    CHECK(STEP(10 * MIN + 29999, true, false, false) == IDLE_ACTION_NONE);
    CHECK(STEP(10 * MIN + 30000, true, false, false) == IDLE_ACTION_POWER_OFF);

    /* a button press, external power or a new connection cancels */
    for (int how = 0; how < 3; how++) {
        p = (IDLE_POLICY_T){.offline_ms = 10 * MIN, .online_ms = 60 * MIN, .warning_ms = 30000};
        STEP(0, true, false, false);
        CHECK(STEP(10 * MIN, true, false, false) == IDLE_ACTION_WARN);
        CHECK(STEP(10 * MIN + 5000, how != 1, how == 2, how == 0) == IDLE_ACTION_CANCEL);
        CHECK(STEP(10 * MIN + 40000, true, how == 2, false) == IDLE_ACTION_NONE);
    }

    /* online: 60 minutes; a conversation restarts the time */
    p = (IDLE_POLICY_T){.offline_ms = 10 * MIN, .online_ms = 60 * MIN, .warning_ms = 30000};
    CHECK(STEP(0, true, true, false) == IDLE_ACTION_NONE);
    CHECK(STEP(50 * MIN, true, true, true) == IDLE_ACTION_NONE);
    CHECK(STEP(109 * MIN, true, true, false) == IDLE_ACTION_NONE);
    CHECK(STEP(110 * MIN, true, true, false) == IDLE_ACTION_WARN);

    /* losing the connection after a long quiet time still gives 10 minutes */
    p = (IDLE_POLICY_T){.offline_ms = 10 * MIN, .online_ms = 60 * MIN, .warning_ms = 30000};
    STEP(0, true, true, false);
    CHECK(STEP(40 * MIN, true, false, false) == IDLE_ACTION_NONE);
    CHECK(STEP(50 * MIN, true, false, false) == IDLE_ACTION_WARN);

    /* a connection that comes and goes cannot keep the device on for ever */
    p = (IDLE_POLICY_T){.offline_ms = 10 * MIN, .online_ms = 60 * MIN, .warning_ms = 30000};
    uint32_t warned = 0;
    for (uint32_t m = 0; m <= 61 && !warned; m++) {
        warned = STEP(m * MIN, true, (m / 5) % 2, false) == IDLE_ACTION_WARN ? m : 0;
    }
    CHECK(warned == 60);

    /* external power, or both limits 0: never */
    p = (IDLE_POLICY_T){.offline_ms = 10 * MIN, .online_ms = 60 * MIN, .warning_ms = 30000};
    IDLE_POLICY_T q = {.warning_ms = 30000};
    for (uint32_t m = 0; m < 3000; m++) {
        if (STEP(m * MIN, false, m % 2, false) || idle_policy_update(&q, m * MIN, true, m % 2, false)) {
            CHECK(!"must stay on");
            break;
        }
    }
    CHECK(STEP(3000 * MIN, true, false, false) == IDLE_ACTION_NONE); /* counts from unplugging */
}

static void test_update(void)
{
    const char *md5 = "0123456789abcdef0123456789abcdef";
    CHECK(update_approved(md5, "0123456789ABCDEF" "0123456789abcdef"));
    CHECK(!update_approved(md5, "0123456789abcdef0123456789abcdee"));
    CHECK(!update_approved(md5, "") && !update_approved("", "") && !update_approved(NULL, md5));
    CHECK(!update_approved("0123456789abcdef0123456789abcdef0", md5));
    CHECK(!update_approved("0123456789abcdef0123456789abcdeg", "0123456789abcdef0123456789abcdeg"));
}

static void test_state(void)
{
    STATE_TRACK_T t = {ASTRO_STATE_BOOT, ASTRO_STATE_BOOT};

    CHECK(state_track_set(&t, ASTRO_STATE_PAIRING));
    CHECK(state_track_set(&t, ASTRO_STATE_LISTEN) && t.rest == ASTRO_STATE_PAIRING);
    CHECK(state_track_set(&t, ASTRO_STATE_IDLE));
    CHECK(state_track_set(&t, ASTRO_STATE_SPEAK) && state_track_set(&t, ASTRO_STATE_OFFLINE));
    CHECK(state_track_set(&t, ASTRO_STATE_LOW_BATTERY) && t.rest == ASTRO_STATE_OFFLINE);
    CHECK(state_track_set(&t, ASTRO_STATE_AUTO_OFF) && t.rest == ASTRO_STATE_OFFLINE);
    CHECK(!state_track_set(&t, ASTRO_STATE_NUM));
    CHECK(state_track_set(&t, ASTRO_STATE_POWER_OFF));
    CHECK(!state_track_set(&t, ASTRO_STATE_IDLE) && t.shown == ASTRO_STATE_POWER_OFF);
}

static void check_text(const char *in, size_t size, const char *want, int line)
{
    char out[64];
    memset(out, '#', sizeof(out));
    text_for_display(in, out, size);
    checks++;
    if (strcmp(out, want) || (size < sizeof(out) && out[size] != '#')) {
        failures++;
        printf("FAIL line %d: \"%s\" instead of \"%s\"\n", line, out, want);
    }
}
#define TEXT(in, size, want) check_text(in, size, want, __LINE__)

static void test_misc(void)
{
#define KEY32 "ABCDEFGHIJKLMNOP" "QRSTUVWXYZ123456"
    CHECK(console_hides("auth a b") && console_hides("  auth a b"));
    CHECK(console_hides("Auth x " KEY32) && console_hides(KEY32));
    CHECK(!console_hides("hw keys") && !console_hides("auth-read") && !console_hides(""));
    CHECK(!console_hides("ota-approve " KEY32));

    char out[80];
    CHECK(pairing_log_text("[ty E][ble_mgr.c:313] ble packet decrypt err:3\r\n", out, sizeof(out)));
    CHECK(strstr(out, "AuthKey probably wrong") && !strchr(out, '\r') && !strchr(out, '\n'));
    CHECK(pairing_log_text("errorMsg:" KEY32 KEY32 KEY32 KEY32 "\n", out, sizeof(out)) && strlen(out) < sizeof(out));
    CHECK(!pairing_log_text("token: " KEY32, out, sizeof(out)) && !pairing_log_text("ssid home", out, sizeof(out)));
    CHECK(pairing_log_text("ble event: closed, reason 0x13\n", out, sizeof(out)) && strstr(out, "reason 0x13]"));
    CHECK(pairing_log_text("ble channel type:1\n", out, sizeof(out)) && strstr(out, "complete"));
    CHECK(pairing_log_text("ble channel total len err:0\n", out, sizeof(out)) && strstr(out, "REFUSED"));
    CHECK(!pairing_log_text("ble raw packet 01 02", out, sizeof(out)) && !pairing_log_text("", out, sizeof(out)));

    const char *const names[] = {"none", "charging", "charge_done"};
    const char *const other[] = {"full", "x", NULL};
    CHECK(charge_state(false, false) == CHARGE_STATE_NONE && charge_state(true, true) == CHARGE_STATE_CHARGING);
    CHECK(charge_state(true, false) == CHARGE_STATE_DONE && charge_state(false, true) == CHARGE_STATE_CHARGING);
    CHECK(charge_name_find(names, 3, 0) == 0 && charge_name_find(names, 3, 1) == 1 && charge_name_find(names, 3, 2) == 2);
    CHECK(charge_name_find(other, 3, 2) == 0 && charge_name_find(other, 3, 1) == -1 && charge_name_find(NULL, 3, 1) == -1);
    CHECK(charge_name_find(names, 3, 3) == -1 && charge_name_find(names, 0, 1) == -1);
    MV_AVERAGE_T a = {0};
    for (int i = 0; i < 4; i++) {
        mv_average_add(&a, 4100);
    }
    CHECK(mv_average_get(&a) == 0);
    mv_average_add(&a, 4000);
    CHECK(mv_average_get(&a) == 4080);
    for (int i = 0; i < 30; i++) {
        mv_average_add(&a, i % 2 ? 4000 : 3900);
    }
    CHECK(mv_average_get(&a) == 3950 && a.count == 30);
    for (int i = 0; i < 30; i++) {
        mv_average_add(&a, 3280);
    }
    CHECK(mv_average_get(&a) == 3280);
    CHECK(percent_report_due(-1, 80, UINT32_MAX) && !percent_report_due(-1, 80, 119999));
    CHECK(percent_report_due(80, 83, 120000) && percent_report_due(80, 77, 120000));
    CHECK(!percent_report_due(80, 82, 900000) && !percent_report_due(80, 78, 900000));
    CHECK(!percent_report_due(80, 40, 119999) && !percent_report_due(80, -1, 900000));
    CHECK(press_is_short(1000, 1200) && press_is_short(1000, 2500) && !press_is_short(1000, 2501));
    CHECK(!press_is_short(0, 6900) && press_is_short(0xFFFFFFF0u, 100));

    POWER_KEY_GUARD_T g = {0};
    CHECK(!power_key_guard_allows_off(&g));
    power_key_guard_update(&g, true);
    CHECK(!power_key_guard_allows_off(&g));
    power_key_guard_update(&g, false);
    CHECK(power_key_guard_allows_off(&g));

    TEXT("Belgi\xC3\xAB", 64, "Belgie");
    TEXT("ge\xC3\xAFnd", 64, "geind");
    TEXT("caf\xC3\xA9", 64, "caf\xC3\xA9"); /* in the font, kept */
    TEXT("caf\xC3\xA9", 5, "caf");          /* never half a character */
    TEXT("abcdef", 4, "abc");
    TEXT("\xAB" "a\xC3", 64, "a");          /* invalid UTF-8 */
    TEXT(NULL, 64, "");
    TEXT("abc", 1, "");
}

int main(void)
{
    test_face();
    test_battery();
    test_policy();
    test_state();
    test_network();
    test_idle();
    test_update();
    test_misc();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
