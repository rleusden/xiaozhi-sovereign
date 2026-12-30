/* SPDX-License-Identifier: Apache-2.0 */
#include "astro_petra_core.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---- UTF-8 ---- */

size_t petra_utf8_length(const char *text, size_t available)
{
    const unsigned char *p = (const unsigned char *)text;
    size_t               length;
    uint32_t             code;

    if (0 == available) {
        return 0;
    }
    if (p[0] < 0x80) {
        return 1;
    }
    if (p[0] >= 0xC2 && p[0] <= 0xDF) {
        length = 2;
        code   = p[0] & 0x1Fu;
    } else if ((p[0] & 0xF0) == 0xE0) {
        length = 3;
        code   = p[0] & 0x0Fu;
    } else if (p[0] >= 0xF0 && p[0] <= 0xF4) {
        length = 4;
        code   = p[0] & 0x07u;
    } else {
        return 0;
    }
    if (length > available) {
        return 0;
    }
    for (size_t i = 1; i < length; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            return 0;
        }
        code = code << 6 | (p[i] & 0x3Fu);
    }
    if ((3 == length && code < 0x800) || (4 == length && (code < 0x10000 || code > 0x10FFFF)) ||
        (code >= 0xD800 && code <= 0xDFFF)) {
        return 0;
    }
    return length;
}

/* ---- JSON output ---- */

typedef struct {
    char   data[PETRA_MAX_CHUNK * 6 + 256]; /* worst case: every byte becomes \u00XX */
    size_t used;
} LINE_T;

static void __add(LINE_T *line, const char *format, ...)
{
    va_list args;
    int     length;

    va_start(args, format);
    length = vsnprintf(line->data + line->used, sizeof(line->data) - line->used, format, args);
    va_end(args);
    if (length > 0 && line->used + (size_t)length < sizeof(line->data)) {
        line->used += (size_t)length;
    }
}

static void __add_string(LINE_T *line, const char *key, const char *text, size_t length)
{
    __add(line, ",\"%s\":\"", key);
    for (size_t i = 0; i < length; i++) {
        unsigned char c = (unsigned char)text[i];
        if ('"' == c || '\\' == c) {
            __add(line, "\\%c", c);
        } else if ('\n' == c) {
            __add(line, "\\n");
        } else if (c < 0x20) {
            __add(line, "\\u%04x", c);
        } else {
            __add(line, "%c", c);
        }
    }
    __add(line, "\"");
}

static void __begin(PETRA_CORE_T *core, LINE_T *line, const char *event)
{
    line->used = 0;
    __add(line, PETRA_PREFIX "{\"seq\":%lu,\"uptime_ms\":%lu,\"event\":\"%s\"", (unsigned long)core->seq++,
          (unsigned long)core->now, event);
}

static void __end(PETRA_CORE_T *core, LINE_T *line)
{
    __add(line, "}");
    core->ops.emit(line->data);
}

static void __emit_error(PETRA_CORE_T *core, const char *id, const char *code, bool accepted)
{
    LINE_T line;

    __begin(core, &line, "error");
    if (id) {
        __add_string(&line, "id", id, strlen(id));
    } else {
        __add(&line, ",\"id\":null");
    }
    __add(&line, ",\"code\":\"%s\",\"accepted\":%s}", code, accepted ? "true" : "false");
    core->ops.emit(line.data);
}

static void __emit_info(PETRA_CORE_T *core, const char *event, const char *id)
{
    LINE_T line;

    __begin(core, &line, event);
    if (id) {
        __add_string(&line, "id", id, strlen(id));
    }
    __add(&line, ",\"protocol\":%d", PETRA_VERSION);
    __add_string(&line, "boot_id", core->boot_id, strlen(core->boot_id));
    __add_string(&line, "firmware", core->firmware, strlen(core->firmware));
    __add_string(&line, "character", core->character, strlen(core->character));
    __add(&line, ",\"max_text\":%d,\"max_line\":%d,\"ready\":%s,\"online\":%s,\"session\":%lu", PETRA_MAX_TEXT,
          PETRA_MAX_LINE, core->announced_ready ? "true" : "false", core->device.online ? "true" : "false",
          (unsigned long)core->device.session);
    if (core->device.network) {
        __add_string(&line, "network", core->device.network, strlen(core->device.network));
    }
    __end(core, &line);
}

/* ---- JSON input: one flat object with string values ---- */

typedef struct {
    const char *p, *end;
} READER_T;

static void __skip_space(READER_T *r)
{
    while (r->p < r->end && (' ' == *r->p || '\t' == *r->p || '\r' == *r->p)) {
        r->p++;
    }
}

static bool __take(READER_T *r, char c)
{
    __skip_space(r);
    if (r->p < r->end && *r->p == c) {
        r->p++;
        return true;
    }
    return false;
}

static bool __hex4(READER_T *r, uint32_t *value)
{
    *value = 0;
    if (r->end - r->p < 4) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        char c = *r->p++;
        *value <<= 4;
        if (c >= '0' && c <= '9') {
            *value |= (uint32_t)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            *value |= (uint32_t)(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            *value |= (uint32_t)(c - 'A' + 10);
        } else {
            return false;
        }
    }
    return true;
}

static size_t __encode(uint32_t code, char out[4])
{
    if (code < 0x80) {
        out[0] = (char)code;
        return 1;
    }
    if (code < 0x800) {
        out[0] = (char)(0xC0 | code >> 6);
        out[1] = (char)(0x80 | (code & 0x3F));
        return 2;
    }
    if (code < 0x10000) {
        out[0] = (char)(0xE0 | code >> 12);
        out[1] = (char)(0x80 | (code >> 6 & 0x3F));
        out[2] = (char)(0x80 | (code & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | code >> 18);
    out[1] = (char)(0x80 | (code >> 12 & 0x3F));
    out[2] = (char)(0x80 | (code >> 6 & 0x3F));
    out[3] = (char)(0x80 | (code & 0x3F));
    return 4;
}

/* Reads a string. *length is the full decoded size, also when it exceeds
 * size - 1; the caller compares, so nothing is cut off unnoticed. */
static bool __string(READER_T *r, char *out, size_t size, size_t *length)
{
    size_t total = 0;

    if (!__take(r, '"')) {
        return false;
    }
    while (r->p < r->end) {
        char   bytes[4];
        size_t count;

        if ('"' == *r->p) {
            r->p++;
            out[total < size ? total : size - 1] = '\0';
            *length = total;
            return true;
        }
        if ('\\' == *r->p) {
            uint32_t code, low;

            if (++r->p >= r->end) {
                return false;
            }
            count = 1;
            switch (*r->p++) {
            case '"': bytes[0] = '"'; break;
            case '\\': bytes[0] = '\\'; break;
            case '/': bytes[0] = '/'; break;
            case 'b': bytes[0] = '\b'; break;
            case 'f': bytes[0] = '\f'; break;
            case 'n': bytes[0] = '\n'; break;
            case 'r': bytes[0] = '\r'; break;
            case 't': bytes[0] = '\t'; break;
            case 'u':
                if (!__hex4(r, &code) || 0 == code || (code >= 0xDC00 && code <= 0xDFFF)) {
                    return false; /* NUL would hide the rest of the text */
                }
                if (code >= 0xD800 && code <= 0xDBFF) {
                    if (r->end - r->p < 2 || r->p[0] != '\\' || r->p[1] != 'u') {
                        return false;
                    }
                    r->p += 2;
                    if (!__hex4(r, &low) || low < 0xDC00 || low > 0xDFFF) {
                        return false;
                    }
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                }
                count = __encode(code, bytes);
                break;
            default:
                return false;
            }
        } else {
            if ((unsigned char)*r->p < 0x20) {
                return false;
            }
            count = petra_utf8_length(r->p, (size_t)(r->end - r->p));
            if (0 == count) {
                return false;
            }
            memcpy(bytes, r->p, count);
            r->p += count;
        }
        if (total + count < size) {
            memcpy(out + total, bytes, count);
        }
        total += count;
    }
    return false;
}

typedef struct {
    char   op[16], id[PETRA_MAX_ID + 1], text[PETRA_MAX_TEXT + 1];
    size_t op_length, id_length, text_length;
    bool   has_op, has_id, has_text;
} REQUEST_T;

static bool __parse(const char *line, size_t length, REQUEST_T *request)
{
    READER_T r = {line, line + length};

    if (!__take(&r, '{')) {
        return false;
    }
    if (!__take(&r, '}')) {
        do {
            char   key[16], ignored[1];
            size_t key_length, value_length;
            bool   ok;

            if (!__string(&r, key, sizeof(key), &key_length) || !__take(&r, ':')) {
                return false;
            }
            if (key_length >= sizeof(key)) {
                key[0] = '\0'; /* an unknown key */
            }
            if (0 == strcmp(key, "op")) {
                ok              = !request->has_op && __string(&r, request->op, sizeof(request->op), &request->op_length);
                request->has_op = ok;
            } else if (0 == strcmp(key, "id")) {
                ok              = !request->has_id && __string(&r, request->id, sizeof(request->id), &request->id_length);
                request->has_id = ok;
            } else if (0 == strcmp(key, "text")) {
                ok = !request->has_text && __string(&r, request->text, sizeof(request->text), &request->text_length);
                request->has_text = ok;
            } else {
                ok = __string(&r, ignored, sizeof(ignored), &value_length);
            }
            if (!ok) {
                return false;
            }
        } while (__take(&r, ','));
        if (!__take(&r, '}')) {
            return false;
        }
    }
    __skip_space(&r);
    return r.p == r.end;
}

static bool __valid_id(const REQUEST_T *request)
{
    if (!request->has_id || 0 == request->id_length || request->id_length > PETRA_MAX_ID) {
        return false;
    }
    for (size_t i = 0; i < request->id_length; i++) {
        char c = request->id[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || '-' == c || '_' == c ||
              '.' == c || ':' == c)) {
            return false;
        }
    }
    return true;
}

static bool __blank(const char *text)
{
    return '\0' == text[strspn(text, " \t\r\n")];
}

/* ---- request life cycle ---- */

void petra_init(PETRA_CORE_T *core, uint32_t now, const PETRA_OPS_T *ops, const char *firmware, const char *character,
                const char *boot_id)
{
    memset(core, 0, sizeof(*core));
    core->ops       = *ops;
    core->firmware  = firmware;
    core->character = character;
    core->boot_id   = boot_id;
    core->now       = now;
    __emit_info(core, "boot", NULL);
}

static void __fail(PETRA_CORE_T *core, uint32_t now, const char *code)
{
    /* The agent's text carries no request ID. Late text must not be counted as
     * the answer to the next question, so wait for silence first. */
    core->phase       = PETRA_DRAIN;
    core->drain_ms    = PETRA_DRAIN_MS;
    core->activity_ms = now;
    __emit_error(core, core->id, code, true);
    core->ops.finish(true);
}

static void __ask(PETRA_CORE_T *core, uint32_t now, const REQUEST_T *request)
{
    LINE_T      line;
    const char *refusal = NULL;

    if (!request->has_text || 0 == request->text_length || __blank(request->text)) {
        refusal = "empty_text";
    }
    if (request->has_text && request->text_length > PETRA_MAX_TEXT) {
        refusal = "text_too_long";
    } else if (NULL == refusal && PETRA_IDLE != core->phase) {
        refusal = "busy";
    } else if (NULL == refusal && !core->announced_ready) {
        refusal = "not_ready";
    }
    if (refusal) {
        __emit_error(core, request->id, refusal, false);
        return;
    }

    strcpy(core->id, request->id); /* length checked in __valid_id() */
    core->phase           = PETRA_ACTIVE;
    core->announced_ready = false;
    core->chunks          = 0;
    core->bytes           = 0;
    core->text_done       = false;
    core->spoke           = false;
    core->started_ms      = now;
    core->activity_ms     = now;

    __begin(core, &line, "ack");
    __add_string(&line, "id", core->id, strlen(core->id));
    __add(&line, ",\"bytes\":%lu", (unsigned long)request->text_length);
    __end(core, &line);

    if (!core->ops.send(request->text)) {
        __fail(core, now, "send_failed");
    }
}

static void __reset_session(PETRA_CORE_T *core, const char *id)
{
    LINE_T        line;
    uint32_t      previous = core->device.session, session = previous;
    PETRA_RESET_E result;

    if (NULL == core->ops.reset) {
        __emit_error(core, id, "reset_unsupported", false);
        return;
    }
    if (PETRA_IDLE != core->phase || !core->announced_ready) {
        __emit_error(core, id, PETRA_IDLE != core->phase ? "busy" : "not_ready", false);
        return;
    }
    core->announced_ready = false;
    __begin(core, &line, "ack");
    __add_string(&line, "id", id, strlen(id));
    __end(core, &line);

    result = core->ops.reset(&session);

    /* Text of the closed session may still wait in the queue. Drop it: the
     * silence is measured from the next poll, because reset() can block. */
    core->phase         = PETRA_DRAIN;
    core->drain_ms      = PETRA_RESET_QUIET_MS;
    core->restart_quiet = true;

    if (PETRA_RESET_OK != result) {
        __emit_error(core, id, PETRA_RESET_FAILED == result ? "session_failed" : "reset_unsupported", true);
        return;
    }
    __begin(core, &line, "session_reset");
    __add_string(&line, "id", id, strlen(id));
    __add(&line, ",\"previous\":%lu,\"session\":%lu", (unsigned long)previous, (unsigned long)session);
    __end(core, &line);
}

void petra_line(PETRA_CORE_T *core, uint32_t now, const char *text, size_t length, bool too_long)
{
    static REQUEST_T request; /* too large for a small stack; one caller only */
    const char      *id;

    core->now = now;
    if (too_long || length > PETRA_MAX_LINE) {
        __emit_error(core, NULL, "line_too_long", false);
        return;
    }
    memset(&request, 0, sizeof(request));
    if (!__parse(text, length, &request)) {
        __emit_error(core, NULL, "invalid_json", false);
        return;
    }
    id = __valid_id(&request) ? request.id : NULL;
    if (NULL == id) {
        __emit_error(core, NULL, "invalid_id", false);
    } else if (0 == strcmp(request.op, "ask") && 3 == request.op_length) {
        __ask(core, now, &request);
    } else if (0 == strcmp(request.op, "status") && 6 == request.op_length) {
        __emit_info(core, "status", id);
    } else if (0 == strcmp(request.op, "reset_session") && 13 == request.op_length) {
        __reset_session(core, id);
    } else {
        __emit_error(core, id, "unknown_op", false);
    }
}

void petra_text(PETRA_CORE_T *core, uint32_t now, PETRA_TEXT_E kind, const char *text, size_t length)
{
    static const char replacement[] = "\xEF\xBF\xBD"; /* U+FFFD */
    char              part[PETRA_MAX_CHUNK];
    size_t            used = 0, at = 0;

    core->now         = now;
    core->activity_ms = now; /* also restarts the wait for silence */
    if (PETRA_ACTIVE != core->phase) {
        return;
    }
    while (at < length) {
        size_t      count = petra_utf8_length(text + at, length - at);
        const char *from  = count ? text + at : replacement;
        size_t      size  = count ? count : 3;

        at += count ? count : 1;
        if (used + size <= sizeof(part)) {
            memcpy(part + used, from, size);
            used += size;
        } else {
            at -= count ? count : 1; /* belongs to the next event */
            size = 0;
        }
        if (used > 0 && (0 == size || at == length)) {
            LINE_T line;

            __begin(core, &line, "chunk");
            __add_string(&line, "id", core->id, strlen(core->id));
            __add(&line, ",\"index\":%lu", (unsigned long)core->chunks++);
            __add_string(&line, "text", part, used);
            __end(core, &line);
            core->bytes += (uint32_t)used;
            used = 0;
        }
    }
    /* The agent may answer in several rounds, for example around a tool call. */
    core->text_done = PETRA_TEXT_END == kind;
}

void petra_abort(PETRA_CORE_T *core, uint32_t now, const char *code)
{
    core->now = now;
    if (PETRA_ACTIVE == core->phase) {
        __fail(core, now, code);
    }
}

void petra_poll(PETRA_CORE_T *core, uint32_t now, const PETRA_DEVICE_T *device)
{
    LINE_T line;
    bool   ready;

    core->now    = now;
    core->device = *device;

    if (PETRA_ACTIVE == core->phase) {
        if (device->speaking) {
            core->spoke       = true;
            core->activity_ms = now;
        }
        uint32_t quiet = now - core->activity_ms;

        if (!device->online) {
            __fail(core, now, "offline");
        } else if (now - core->started_ms >= PETRA_TOTAL_MS) {
            __fail(core, now, "timeout");
        } else if (core->text_done) {
            if (quiet >= (core->spoke ? PETRA_AFTER_SPEECH_MS : PETRA_NO_SPEECH_MS)) {
                core->phase = PETRA_IDLE;
                __begin(core, &line, "done");
                __add_string(&line, "id", core->id, strlen(core->id));
                __add(&line, ",\"chunks\":%lu,\"bytes\":%lu,\"spoken\":%s,\"session\":%lu",
                      (unsigned long)core->chunks, (unsigned long)core->bytes, core->spoke ? "true" : "false",
                      (unsigned long)device->session);
                __end(core, &line);
                core->ops.finish(false);
                return; /* the device condition is from before finish() */
            }
        } else if (quiet >= PETRA_START_MS) {
            __fail(core, now, "timeout");
        }
    } else if (PETRA_DRAIN == core->phase) {
        if (device->speaking || core->restart_quiet) {
            core->activity_ms   = now;
            core->restart_quiet = false;
        }
        if (now - core->activity_ms >= core->drain_ms) {
            core->phase = PETRA_IDLE;
        }
    }

    ready = PETRA_IDLE == core->phase && device->online && device->ready && device->session_open &&
            !device->speaking;
    if (ready && !core->announced_ready) {
        core->announced_ready = true;
        __begin(core, &line, "ready");
        __add_string(&line, "boot_id", core->boot_id, strlen(core->boot_id));
        __add(&line, ",\"session\":%lu", (unsigned long)device->session);
        __end(core, &line);
    } else if (!ready && core->announced_ready) {
        core->announced_ready = false;
        __begin(core, &line, "not_ready");
        __add(&line, ",\"reason\":\"%s\"", device->online ? "in_use" : "offline");
        __end(core, &line);
    }
}
