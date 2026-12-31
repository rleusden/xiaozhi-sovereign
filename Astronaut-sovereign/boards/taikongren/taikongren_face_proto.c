/* SPDX-License-Identifier: Apache-2.0 */
#include "taikongren_face_proto.h"

#include <string.h>

static uint8_t __sum(const uint8_t *data, size_t len)
{
    uint8_t sum = 0;

    for (size_t i = 0; i < len; i++) {
        sum = (uint8_t)(sum + data[i]);
    }
    return sum;
}

size_t face_frame_build(uint8_t cmd, const uint8_t *payload, size_t payload_len, uint8_t *out, size_t out_size)
{
    if (NULL == out || payload_len > FACE_MAX_PAYLOAD || out_size < payload_len + FACE_FRAME_OVERHEAD) {
        return 0;
    }
    if (payload_len > 0 && NULL == payload) {
        return 0;
    }

    out[0] = FACE_FRAME_HEAD;
    out[1] = (uint8_t)(payload_len + 1);
    out[2] = cmd;
    if (payload_len > 0) {
        memcpy(&out[3], payload, payload_len);
    }
    out[3 + payload_len] = __sum(out, 3 + payload_len);
    out[4 + payload_len] = FACE_FRAME_TAIL;

    return payload_len + FACE_FRAME_OVERHEAD;
}

void face_parser_reset(face_parser_t *parser)
{
    if (parser) {
        memset(parser, 0, sizeof(*parser));
    }
}

/* Drop the first byte and re-scan the rest, so noise cannot hide a real frame. */
static void __resync(face_parser_t *parser)
{
    uint8_t start = 1;

    parser->errors++;
    while (start < parser->pos && parser->buf[start] != FACE_FRAME_HEAD) {
        start++;
    }
    parser->pos = (uint8_t)(parser->pos - start);
    memmove(parser->buf, &parser->buf[start], parser->pos);
}

bool face_parser_feed(face_parser_t *parser, uint8_t byte, face_frame_t *frame)
{
    if (NULL == parser || NULL == frame) {
        return false;
    }
    if (0 == parser->pos && byte != FACE_FRAME_HEAD) {
        return false; /* idle line noise */
    }

    parser->buf[parser->pos++] = byte;

    while (parser->pos >= 2) {
        uint8_t len = parser->buf[1];
        size_t  total;

        if (0 == len || len > FACE_MAX_PAYLOAD + 1) {
            __resync(parser);
            continue;
        }
        total = (size_t)len + 4;
        if (parser->pos < total) {
            return false; /* need more bytes */
        }
        if (parser->buf[total - 1] != FACE_FRAME_TAIL || parser->buf[total - 2] != __sum(parser->buf, total - 2)) {
            __resync(parser);
            continue;
        }

        frame->cmd = parser->buf[2];
        frame->len = (uint8_t)(len - 1);
        memcpy(frame->payload, &parser->buf[3], frame->len);
        parser->pos = 0;
        return true;
    }
    return false;
}
