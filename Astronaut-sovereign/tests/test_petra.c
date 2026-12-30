/* SPDX-License-Identifier: Apache-2.0 - runs on a PC, see scripts/test.sh
 *
 *   test_petra          run the checks
 *   test_petra --demo   print one simulated exchange (validated by test_petra.py) */
#include <stdio.h>
#include <string.h>

#include "astro_petra_core.h"

static int  checks, failures, sent, finished, cancelled, show, resets;
static PETRA_RESET_E reset_result;
static char out[200][2048], last_question[PETRA_MAX_TEXT + 1];
static int  lines;
static bool send_ok = true;

#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        checks++;                                                                                                      \
        if (!(x)) {                                                                                                    \
            failures++;                                                                                                \
            printf("FAIL line %d: %s   last: %s\n", __LINE__, #x, lines ? out[lines - 1] : "-");                       \
        }                                                                                                              \
    } while (0)

static void emit(const char *line)
{
    if (show) {
        puts(line);
    }
    if (lines < 200) {
        snprintf(out[lines++], sizeof(out[0]), "%s", line);
    }
}
static bool send_question(const char *q)
{
    sent++;
    strcpy(last_question, q);
    return send_ok;
}
static void finish(bool cancel)
{
    finished++;
    cancelled += cancel;
}

static PETRA_RESET_E reset(uint32_t *session)
{
    resets++;
    *session = 2;
    return reset_result;
}

static const PETRA_OPS_T    ops    = {emit, send_question, finish, reset};
static const PETRA_OPS_T    no_reset = {emit, send_question, finish, NULL};
static const PETRA_DEVICE_T ready  = {true, true, false, 1, true, "ready"};
static const PETRA_DEVICE_T think  = {true, false, false, 1, true, "ready"};
static const PETRA_DEVICE_T speak  = {true, false, true, 1, true, "ready"};
static const PETRA_DEVICE_T gone   = {false, false, false, 1, false, "wifi_no_ap"};
static const PETRA_DEVICE_T closed = {true, true, false, 1, false, "ready"};
static const PETRA_DEVICE_T second = {true, true, false, 2, true, "ready"};
static PETRA_CORE_T         c;

static void line(uint32_t now, const char *text)
{
    petra_line(&c, now, text, strlen(text), false);
}
static void part(uint32_t now, const char *text)
{
    petra_text(&c, now, PETRA_TEXT_PART, text, strlen(text));
}
static bool last_has(const char *what)
{
    return lines && strstr(out[lines - 1], what);
}
static int count(const char *what)
{
    int n = 0;
    for (int i = 0; i < lines; i++) {
        n += NULL != strstr(out[i], what);
    }
    return n;
}
static void restart(void)
{
    lines = sent = finished = cancelled = resets = 0;
    reset_result                          = PETRA_RESET_OK;
    send_ok                             = true;
    petra_init(&c, 0, &ops, "0.3.0", "placeholder", "00ff00ff00ff00ff");
    petra_poll(&c, 0, &ready);
}

static void exchange(void)
{
    restart();
    line(10, "{\"op\":\"ask\",\"id\":\"t-1\",\"text\":\"Hoe heet jij? \\u00eb \xC3\xAF \\\"x\\\"\"}");
    petra_poll(&c, 20, &think);
    part(900, "Ik ben \xC3\xA9\xC3\xA9n ");
    part(1000, "astronaut\nuit \"Belgi\xC3\xAB\".");
    petra_text(&c, 1100, PETRA_TEXT_END, "", 0);
    petra_poll(&c, 1200, &speak);
    petra_poll(&c, 4000, &speak);
    petra_poll(&c, 4400, &think);
    petra_poll(&c, 4600, &think);
    petra_poll(&c, 4700, &ready);
}

static void test_exchange(void)
{
    exchange();
    CHECK(strstr(out[0], "@PETRA {\"seq\":0,\"uptime_ms\":0,\"event\":\"boot\",\"protocol\":2,\"boot_id\":\"00ff00ff00ff00ff\"") == out[0]);
    CHECK(strstr(out[1], "\"event\":\"ready\"") && strstr(out[2], "\"event\":\"ack\",\"id\":\"t-1\",\"bytes\":23"));
    CHECK(!strcmp(last_question, "Hoe heet jij? \xC3\xAB \xC3\xAF \"x\""));
    CHECK(strlen(last_question) == 23);
    CHECK(strstr(out[3], "\"index\":0,\"text\":\"Ik ben \xC3\xA9\xC3\xA9n \""));
    CHECK(strstr(out[4], "\"index\":1,\"text\":\"astronaut\\nuit \\\"Belgi\xC3\xAB\\\".\""));
    CHECK(strstr(out[5], "\"event\":\"done\",\"id\":\"t-1\",\"chunks\":2") && strstr(out[5], "\"spoken\":true"));
    CHECK(strstr(out[6], "\"event\":\"ready\"") && lines == 7 && sent == 1 && finished == 1 && cancelled == 0);
}

static void reject(const char *request, const char *code, const char *id)
{
    char want[128];
    restart();
    line(5, request);
    snprintf(want, sizeof(want), "\"event\":\"error\",\"id\":%s,\"code\":\"%s\",\"accepted\":false", id, code);
    CHECK(lines == 3 && last_has(want) && sent == 0);
    /* a refused request must not block the next one */
    line(6, "{\"op\":\"ask\",\"id\":\"ok\",\"text\":\"x\"}");
    CHECK(last_has("\"ack\"") && sent == 1);
}

static void test_rejects(void)
{
    static char big[PETRA_MAX_LINE + 10];

    reject("", "invalid_json", "null");
    reject("{}", "invalid_id", "null");
    reject("[]", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"text\":\"x\"} x", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"text\":\"x\",}", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"text\":\"x", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"text\":[[[[1]]]]}", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"text\":\"a\\u0000b\"}", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"text\":\"\\ud800\"}", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"text\":\"\xC3\"}", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"id\":\"b\",\"text\":\"x\"}", "invalid_json", "null");
    reject("{\"op\":\"ask\",\"id\":\"a b\",\"text\":\"x\"}", "invalid_id", "null");
    reject("{\"op\":\"ask\",\"text\":\"x\"}", "invalid_id", "null");
    reject("{\"op\":\"fly\",\"id\":\"a\"}", "unknown_op", "\"a\"");
    reject("{\"id\":\"a\"}", "unknown_op", "\"a\"");
    reject("{\"op\":\"ask\",\"id\":\"a\"}", "empty_text", "\"a\"");
    reject("{\"op\":\"ask\",\"id\":\"a\",\"text\":\" \\n\"}", "empty_text", "\"a\"");

    /* exactly at and one byte over the text limit; the last character has two bytes */
    int head = sprintf(big, "{\"op\":\"ask\",\"id\":\"a\",\"text\":\"");
    memset(big + head, 'a', PETRA_MAX_TEXT);
    strcpy(big + head + PETRA_MAX_TEXT, "\"}");
    restart();
    line(1, big);
    CHECK(last_has("\"bytes\":1024") && strlen(last_question) == PETRA_MAX_TEXT);
    strcpy(big + head + PETRA_MAX_TEXT - 1, "\xC3\xAB\"}");
    reject(big, "text_too_long", "\"a\"");

    memset(big, ' ', sizeof(big));
    restart();
    petra_line(&c, 1, big, PETRA_MAX_LINE + 1, false);
    CHECK(last_has("\"line_too_long\""));
    petra_line(&c, 1, "{", 1, true);
    CHECK(last_has("\"line_too_long\"") && sent == 0);

    char id[PETRA_MAX_ID + 2] = {0}, request[200];
    memset(id, 'i', PETRA_MAX_ID + 1);
    snprintf(request, sizeof(request), "{\"op\":\"status\",\"id\":\"%s\"}", id);
    restart();
    line(1, request);
    CHECK(last_has("invalid_id"));
    id[PETRA_MAX_ID] = 0;
    snprintf(request, sizeof(request), "{\"op\":\"status\",\"id\":\"%s\",\"note\":\"extra\"}", id);
    line(1, request);
    CHECK(last_has("\"status\"") && last_has("\"ready\":true"));
}

#define ASK(now, id) line(now, "{\"op\":\"ask\",\"id\":\"" id "\",\"text\":\"x\"}")

static void test_failures(void)
{
    /* no answer; late text must not reach the next question */
    restart();
    ASK(0, "a");
    petra_poll(&c, PETRA_START_MS - 1, &think);
    CHECK(count("error") == 0);
    petra_poll(&c, PETRA_START_MS, &think);
    CHECK(last_has("\"id\":\"a\",\"code\":\"timeout\",\"accepted\":true") && cancelled == 1);
    ASK(PETRA_START_MS + 10, "b");
    CHECK(last_has("\"id\":\"b\",\"code\":\"busy\""));
    part(PETRA_START_MS + 1500, "te laat");
    petra_poll(&c, PETRA_START_MS + 2500, &ready);
    CHECK(count("chunk") == 0 && count("\"event\":\"ready\"") == 1);
    petra_poll(&c, PETRA_START_MS + 3500, &ready);
    CHECK(last_has("\"event\":\"ready\""));
    ASK(PETRA_START_MS + 3600, "b");
    CHECK(last_has("ack"));

    /* interrupted while answering, exactly one end event */
    restart();
    ASK(0, "a");
    part(100, "half");
    petra_abort(&c, 200, "interrupted");
    petra_abort(&c, 201, "interrupted");
    petra_text(&c, 300, PETRA_TEXT_END, "rest", 4);
    CHECK(count("interrupted") == 1 && count("done") == 0 && count("chunk") == 1);

    /* connection lost, then back */
    restart();
    ASK(0, "a");
    petra_poll(&c, 10, &gone);
    CHECK(last_has("\"code\":\"offline\""));
    ASK(20, "b");
    petra_poll(&c, 5000, &gone);
    ASK(5001, "c");
    CHECK(last_has("\"code\":\"not_ready\""));
    petra_poll(&c, 6000, &ready);
    CHECK(last_has("\"event\":\"ready\""));
    petra_poll(&c, 6100, &gone);
    CHECK(last_has("\"not_ready\",\"reason\":\"offline\""));

    restart();
    petra_poll(&c, 1, &think);
    CHECK(last_has("\"reason\":\"in_use\""));

    restart();
    send_ok = false;
    ASK(0, "a");
    CHECK(count("ack") == 1 && last_has("send_failed"));

    /* endless audio */
    restart();
    ASK(0, "a");
    part(10, "x");
    for (uint32_t t = 0; t < PETRA_TOTAL_MS; t += 1000) {
        petra_poll(&c, t, &speak);
    }
    CHECK(count("error") == 0);
    petra_poll(&c, PETRA_TOTAL_MS, &speak);
    CHECK(last_has("timeout"));
}

#define RESET(now, id) line(now, "{\"op\":\"reset_session\",\"id\":\"" id "\"}")

static void test_reset(void)
{
    /* success: ack, session_reset, then ready with the new number */
    restart();
    RESET(100, "r-1");
    CHECK(strstr(out[2], "\"event\":\"ack\",\"id\":\"r-1\"") && !strstr(out[2], "bytes"));
    CHECK(last_has("\"session_reset\",\"id\":\"r-1\",\"previous\":1,\"session\":2") && resets == 1);
    ASK(101, "a");
    CHECK(last_has("\"id\":\"a\",\"code\":\"busy\""));
    /* old text that was still queued is dropped and extends the wait */
    petra_poll(&c, 6000, &second);
    part(6100, "oud");
    petra_poll(&c, 6350, &second);
    CHECK(count("chunk") == 0 && count("\"event\":\"ready\"") == 1);
    petra_poll(&c, 6400, &second);
    CHECK(last_has("\"event\":\"ready\"") && last_has("\"session\":2") && last_has("\"boot_id\""));
    ASK(6500, "a");
    part(6600, "nieuw");
    CHECK(last_has("\"id\":\"a\"") && last_has("nieuw"));

    /* only when idle */
    RESET(6700, "r-2");
    CHECK(last_has("\"id\":\"r-2\",\"code\":\"busy\",\"accepted\":false") && resets == 1);
    petra_poll(&c, 6700 + PETRA_START_MS, &think);
    RESET(6701 + PETRA_START_MS, "r-3"); /* waiting for silence after a failure */
    CHECK(last_has("\"code\":\"busy\"") && resets == 1);
    restart();
    petra_poll(&c, 1, &think);
    RESET(2, "r-4");
    CHECK(last_has("\"code\":\"not_ready\"") && resets == 0);

    /* failure: explicit, and no ready until a session is open again */
    restart();
    reset_result = PETRA_RESET_FAILED;
    RESET(10, "r-5");
    CHECK(last_has("\"code\":\"session_failed\",\"accepted\":true"));
    petra_poll(&c, 100, &closed);
    petra_poll(&c, 60000, &closed);
    CHECK(count("\"event\":\"ready\"") == 1);
    petra_poll(&c, 60001, &second);
    CHECK(last_has("\"event\":\"ready\""));

    restart();
    reset_result = PETRA_RESET_UNSUPPORTED;
    RESET(10, "r-6");
    CHECK(last_has("\"code\":\"reset_unsupported\",\"accepted\":true"));

    lines = 0;
    petra_init(&c, 0, &no_reset, "x", "x", "x");
    petra_poll(&c, 0, &ready);
    RESET(1, "r-7");
    CHECK(last_has("\"code\":\"reset_unsupported\",\"accepted\":false"));
    ASK(2, "a");
    CHECK(last_has("ack"));

    /* time and network state are reported */
    restart();
    line(1234, "{\"op\":\"status\",\"id\":\"s\"}");
    CHECK(last_has("\"uptime_ms\":1234") && last_has("\"network\":\"ready\""));
}

static void test_completion(void)
{
    /* a second round after a tool call stays in the same answer */
    restart();
    ASK(0, "a");
    petra_text(&c, 100, PETRA_TEXT_END, "Even kijken.", 12);
    petra_poll(&c, 200, &think);
    petra_text(&c, 3000, PETRA_TEXT_PART, "Klaar", 5);
    petra_poll(&c, 9000, &think);
    CHECK(count("done") == 0);
    petra_text(&c, 9100, PETRA_TEXT_END, "", 0);
    petra_poll(&c, 9100 + PETRA_NO_SPEECH_MS - 1, &think);
    CHECK(count("done") == 0);
    petra_poll(&c, 9100 + PETRA_NO_SPEECH_MS, &think);
    CHECK(last_has("\"chunks\":2,\"bytes\":17,\"spoken\":false"));

    /* long text is split between characters and stays complete */
    restart();
    ASK(0, "a");
    char text[1501];
    for (int i = 0; i < 500; i++) {
        memcpy(text + i * 3, "\xE2\x82\xAC", 3);
    }
    petra_text(&c, 1, PETRA_TEXT_END, text, 1500);
    petra_poll(&c, 6000, &think);
    CHECK(count("\"chunk\"") == 6 && last_has("\"chunks\":6,\"bytes\":1500"));

    /* worst case for escaping, and invalid text from the cloud */
    restart();
    ASK(0, "a");
    memset(text, 1, 256);
    petra_text(&c, 1, PETRA_TEXT_PART, text, 256);
    CHECK(count("\"chunk\"") == 1 && !strcmp(out[lines - 1] + strlen(out[lines - 1]) - 8, "\\u0001\"}"));
    part(2, "a\xFF" "b");
    CHECK(last_has("\"text\":\"a\xEF\xBF\xBD" "b\""));

    /* the millisecond counter may wrap */
    restart();
    petra_poll(&c, 0xFFFFFF00u, &ready);
    ASK(0xFFFFFF00u, "a");
    petra_poll(&c, 0x00000100u, &think);
    CHECK(count("error") == 0);
}

static void test_fuzz(void)
{
    static const char seed[] = "{\"op\":\"ask\",\"id\":\"f\",\"text\":\"\\u00e9 \xC3\xAB\"}";
    uint32_t          r      = 7;

    restart();
    for (int i = 0; i < 100000; i++) {
        char   buffer[sizeof(seed)];
        size_t length = sizeof(seed) - 1;
        memcpy(buffer, seed, sizeof(seed));
        for (int k = 0; k < 3; k++) {
            r = r * 1103515245u + 12345u;
            buffer[(r >> 8) % length] = (char)(r >> 24);
        }
        lines = 0;
        petra_line(&c, 0, buffer, length - (r >> 16) % 5, false);
        if (1 != lines) {
            CHECK(!"every request line needs exactly one direct reply");
            break;
        }
        c.phase           = PETRA_IDLE;
        c.announced_ready = true;
    }
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--demo")) {
        show = 1;
        exchange();
        ASK(5000, "t-2");
        petra_abort(&c, 5100, "interrupted");
        line(5200, "{\"op\":\"status\",\"id\":\"s-1\"}");
        line(5300, "oops");
        petra_poll(&c, 9000, &ready);
        RESET(9100, "r-1");
        petra_poll(&c, 9200, &second);
        petra_poll(&c, 9600, &second);
        return 0;
    }
    test_exchange();
    test_rejects();
    test_failures();
    test_completion();
    test_reset();
    test_fuzz();
    printf("PETRA: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
