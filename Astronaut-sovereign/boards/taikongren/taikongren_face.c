/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * LED face driver. One task owns UART2: it runs the start-up handshake, then
 * sends the most recent request. Callers never block on the 9600 baud line.
 */
#include "tal_api.h"

#include "taikongren_face_proto.h"
#include "taikongren_internal.h"
#include "taikongren_pins.h"
#include "board_com_api.h"

#if defined(TAIKONGREN_ENABLE_FACE) && (TAIKONGREN_ENABLE_FACE == 1)

#define FACE_QUEUE_LEN 8
#define FACE_POLL_MS   100
#define FACE_SLEEP_MS  100 /* 7 bytes at 9600 baud take about 8 ms */

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[FACE_BITMAP_LEN];
} FACE_REQ_T;

static QUEUE_HANDLE  sg_queue;
static THREAD_HANDLE sg_task;

static void __send(uint8_t cmd, const uint8_t *payload, uint8_t len)
{
    uint8_t frame[FACE_MAX_FRAME];
    size_t  size = face_frame_build(cmd, payload, len, frame, sizeof(frame));

    if (size > 0) {
        tal_uart_write(TAIKONGREN_FACE_UART, frame, (uint32_t)size);
        PR_DEBUG("face tx cmd:%02x data:%02x", cmd, len ? payload[0] : 0);
    }
}

static void __send_control(uint8_t value)
{
    __send(FACE_CMD_CONTROL, &value, 1);
}

static void __poll_rx(face_parser_t *parser)
{
    uint8_t      byte;
    face_frame_t frame;

    /* What the LED board reports is unknown, so frames are only logged. */
    while (tal_uart_get_rx_data_size(TAIKONGREN_FACE_UART) > 0 && tal_uart_read(TAIKONGREN_FACE_UART, &byte, 1) == 1) {
        if (face_parser_feed(parser, byte, &frame)) {
            PR_NOTICE("face rx cmd:%02x len:%d data:%02x", frame.cmd, frame.len, frame.len ? frame.payload[0] : 0);
        }
    }
}

static void __face_task(void *arg)
{
    face_parser_t parser;
    FACE_REQ_T    req;

    (void)arg;
    face_parser_reset(&parser);

    /* Same order and timing as the stock firmware. */
    __send_control(FACE_CTRL_HELLO);
    tal_system_sleep(250);
    __send_control(FACE_CTRL_START_1);
    tal_system_sleep(1500);
    __send_control(FACE_CTRL_START_2);
    tal_system_sleep(20);
    __send_control(FACE_CTRL_START_3);
    PR_NOTICE("face: start-up sequence sent");

    for (;;) {
        if (OPRT_OK == tal_queue_fetch(sg_queue, &req, FACE_POLL_MS)) {
            /* Only the newest request matters. */
            while (OPRT_OK == tal_queue_fetch(sg_queue, &req, 0)) {
            }
            __send(req.cmd, req.payload, req.len);
        }
        __poll_rx(&parser);
    }
}

static OPERATE_RET __request(uint8_t cmd, const uint8_t *payload, uint8_t len)
{
    FACE_REQ_T req = {.cmd = cmd, .len = len};

    if (NULL == sg_queue) {
        return OPRT_RESOURCE_NOT_READY;
    }
    memcpy(req.payload, payload, len);
    return tal_queue_post(sg_queue, &req, 0);
}

OPERATE_RET board_face_default(void)
{
    uint8_t zero = 0;
    return __request(FACE_CMD_DEFAULT, &zero, 1);
}

OPERATE_RET board_face_expression(uint8_t index)
{
    if (index > FACE_EXPRESSION_MAX) {
        return OPRT_INVALID_PARM;
    }
    return __request(FACE_CMD_EXPRESSION, &index, 1);
}

OPERATE_RET board_face_bitmap(const uint8_t bitmap[BOARD_FACE_BITMAP_LEN])
{
    if (NULL == bitmap) {
        return OPRT_INVALID_PARM;
    }
    return __request(FACE_CMD_BITMAP, bitmap, FACE_BITMAP_LEN);
}

void taikongren_face_sleep(void)
{
    uint8_t value = FACE_CTRL_SLEEP;

    if (OPRT_OK == __request(FACE_CMD_CONTROL, &value, 1)) {
        tal_system_sleep(FACE_SLEEP_MS);
    }
}

OPERATE_RET taikongren_face_init(void)
{
    OPERATE_RET    rt  = OPRT_OK;
    TAL_UART_CFG_T cfg = {0};

    cfg.base_cfg.baudrate = TAIKONGREN_FACE_BAUD;
    cfg.base_cfg.databits = TUYA_UART_DATA_LEN_8BIT;
    cfg.base_cfg.stopbits = TUYA_UART_STOP_LEN_1BIT;
    cfg.base_cfg.parity   = TUYA_UART_PARITY_TYPE_NONE;
    cfg.rx_buffer_size    = 256;

    TUYA_CALL_ERR_RETURN(tal_uart_init(TAIKONGREN_FACE_UART, &cfg));
    TUYA_CALL_ERR_RETURN(tal_queue_create_init(&sg_queue, sizeof(FACE_REQ_T), FACE_QUEUE_LEN));

    THREAD_CFG_T thread = {.thrdname = "taikongren_face", .stackDepth = 2048, .priority = THREAD_PRIO_3};
    return tal_thread_create_and_start(&sg_task, NULL, NULL, __face_task, NULL, &thread);
}

#else /* feature off */

OPERATE_RET board_face_default(void)
{
    return OPRT_NOT_SUPPORTED;
}

OPERATE_RET board_face_expression(uint8_t index)
{
    (void)index;
    return OPRT_NOT_SUPPORTED;
}

OPERATE_RET board_face_bitmap(const uint8_t bitmap[BOARD_FACE_BITMAP_LEN])
{
    (void)bitmap;
    return OPRT_NOT_SUPPORTED;
}

void taikongren_face_sleep(void)
{
}

OPERATE_RET taikongren_face_init(void)
{
    return OPRT_OK;
}

#endif
