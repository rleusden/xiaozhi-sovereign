/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * LED face serial protocol, no SDK dependencies so it can be tested on a PC.
 *
 *   55 | LEN | CMD | payload (LEN - 1 bytes) | SUM | A5
 *
 * SUM is the low byte of the sum of every byte from 55 to the last payload
 * byte. Derived from observing the interface; written from scratch.
 */
#ifndef TAIKONGREN_FACE_PROTO_H
#define TAIKONGREN_FACE_PROTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FACE_FRAME_HEAD       0x55
#define FACE_FRAME_TAIL       0xA5
#define FACE_MAX_PAYLOAD      31
#define FACE_FRAME_OVERHEAD   5
#define FACE_MAX_FRAME        (FACE_MAX_PAYLOAD + FACE_FRAME_OVERHEAD)

#define FACE_CMD_EXPRESSION   0x00 /* payload: 0..5 */
#define FACE_CMD_DEFAULT      0x01 /* payload: 0 */
#define FACE_CMD_BITMAP       0x02 /* payload: 5 bytes */
#define FACE_CMD_CONTROL      0x03 /* payload: see FACE_CTRL_* */

#define FACE_CTRL_HELLO       0xFF
#define FACE_CTRL_START_1     0x03 /* also sent when the stock firmware resumes */
#define FACE_CTRL_START_2     0x01
#define FACE_CTRL_START_3     0x00
#define FACE_CTRL_SLEEP       0x02

#define FACE_EXPRESSION_MAX   5
#define FACE_BITMAP_LEN       5

typedef struct {
    uint8_t cmd;
    uint8_t len; /* payload length */
    uint8_t payload[FACE_MAX_PAYLOAD];
} face_frame_t;

typedef struct {
    uint8_t  buf[FACE_MAX_FRAME];
    uint8_t  pos;
    uint32_t errors;
} face_parser_t;

/* Build one frame. Returns the frame length, or 0 if an argument is invalid. */
size_t face_frame_build(uint8_t cmd, const uint8_t *payload, size_t payload_len, uint8_t *out, size_t out_size);

void face_parser_reset(face_parser_t *parser);

/* Feed one received byte. Returns true when *frame holds a complete, valid frame. */
bool face_parser_feed(face_parser_t *parser, uint8_t byte, face_frame_t *frame);

#endif /* TAIKONGREN_FACE_PROTO_H */
