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

#if defined(TAIKONGREN_HW_DIAG) && (TAIKONGREN_HW_DIAG == 1)
#include "tkl_gpio.h"
#endif

#if defined(TAIKONGREN_ENABLE_FACE) && (TAIKONGREN_ENABLE_FACE == 1)

#define FACE_QUEUE_LEN 8
#define FACE_POLL_MS   100
#define FACE_SLEEP_MS  100 /* 7 bytes at 9600 baud take about 8 ms */

typedef enum { FACE_ACT_SEND = 0, FACE_ACT_START, FACE_ACT_TEST, FACE_ACT_WIRE } FACE_ACT_E;

typedef struct {
    uint8_t action; /* FACE_ACT_E */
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

static OPERATE_RET __uart_open(void)
{
    TAL_UART_CFG_T cfg = {0};

    cfg.base_cfg.baudrate = TAIKONGREN_FACE_BAUD;
    cfg.base_cfg.databits = TUYA_UART_DATA_LEN_8BIT;
    cfg.base_cfg.stopbits = TUYA_UART_STOP_LEN_1BIT;
    cfg.base_cfg.parity   = TUYA_UART_PARITY_TYPE_NONE;
    cfg.rx_buffer_size    = 256;
    return tal_uart_init(TAIKONGREN_FACE_UART, &cfg);
}

/* Same order and timing as the stock firmware. */
static void __start_sequence(void)
{
    __send_control(FACE_CTRL_HELLO);
    tal_system_sleep(250);
    __send_control(FACE_CTRL_START_1);
    tal_system_sleep(1500);
    __send_control(FACE_CTRL_START_2);
    tal_system_sleep(20);
    __send_control(FACE_CTRL_START_3);
    PR_NOTICE("face: start-up sequence sent");
}

#if defined(TAIKONGREN_HW_DIAG) && (TAIKONGREN_HW_DIAG == 1)
static volatile uint32_t sg_rx_count;
static uint8_t           sg_rx_last[8];

/* Pictures are sent after control 01 here; normal start-up ends with control 00. */
static void __test_sequence(void)
{
    uint8_t map[FACE_BITMAP_LEN];
    uint8_t zero = 0;

    __send_control(FACE_CTRL_HELLO);
    tal_system_sleep(250);
    __send_control(FACE_CTRL_START_1);
    tal_system_sleep(1500);
    __send(FACE_CMD_DEFAULT, &zero, 1);
    tal_system_sleep(1000);
    __send_control(FACE_CTRL_START_2);
    tal_system_sleep(200);
    for (int i = 0; i < FACE_BITMAP_LEN + 8; i++) {
        memset(map, i < FACE_BITMAP_LEN ? 0 : 1 << (i - FACE_BITMAP_LEN), sizeof(map));
        if (i < FACE_BITMAP_LEN) {
            map[i] = 0xFF;
        }
        __send(FACE_CMD_BITMAP, map, sizeof(map));
        tal_system_sleep(400);
    }
    memset(map, 0xFF, sizeof(map));
    __send(FACE_CMD_BITMAP, map, sizeof(map));
}

static void __wire_test(void)
{
    TUYA_GPIO_BASE_CFG_T cfg = {
        .mode = TUYA_GPIO_PUSH_PULL, .direct = TUYA_GPIO_OUTPUT, .level = TUYA_GPIO_LEVEL_LOW};
    OPERATE_RET rt;

    tal_uart_deinit(TAIKONGREN_FACE_UART);
    tkl_gpio_init(TAIKONGREN_PIN_FACE_TX, &cfg);
    for (int i = 0; i < BOARD_FACE_WIRE_STEPS; i++) {
        tkl_gpio_write(TAIKONGREN_PIN_FACE_TX, (i & 1) ? TUYA_GPIO_LEVEL_HIGH : TUYA_GPIO_LEVEL_LOW);
        tal_system_sleep(BOARD_FACE_WIRE_STEP_MS);
    }
    rt = __uart_open();
    if (OPRT_OK != rt) {
        PR_ERR("face: UART did not restart (%d)", rt);
    }
}
#endif

static void __run(const FACE_REQ_T *req)
{
    switch (req->action) {
#if defined(TAIKONGREN_HW_DIAG) && (TAIKONGREN_HW_DIAG == 1)
    case FACE_ACT_START:
        __start_sequence();
        break;
    case FACE_ACT_TEST:
        __test_sequence();
        break;
    case FACE_ACT_WIRE:
        __wire_test();
        break;
#endif
    default:
        __send(req->cmd, req->payload, req->len);
        break;
    }
}

static void __poll_rx(face_parser_t *parser)
{
    uint8_t      byte;
    face_frame_t frame;

    /* What the LED board reports is unknown, so frames are only logged. */
    while (tal_uart_get_rx_data_size(TAIKONGREN_FACE_UART) > 0 && tal_uart_read(TAIKONGREN_FACE_UART, &byte, 1) == 1) {
#if defined(TAIKONGREN_HW_DIAG) && (TAIKONGREN_HW_DIAG == 1)
        sg_rx_last[sg_rx_count % sizeof(sg_rx_last)] = byte;
        sg_rx_count++;
#endif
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

    __start_sequence();

    for (;;) {
        if (OPRT_OK == tal_queue_fetch(sg_queue, &req, FACE_POLL_MS)) {
            /* Only the newest request matters. */
            while (OPRT_OK == tal_queue_fetch(sg_queue, &req, 0)) {
            }
            __run(&req);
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

#if defined(TAIKONGREN_HW_DIAG) && (TAIKONGREN_HW_DIAG == 1)
static OPERATE_RET __action(FACE_ACT_E action)
{
    FACE_REQ_T req = {.action = (uint8_t)action};

    return sg_queue ? tal_queue_post(sg_queue, &req, 0) : OPRT_RESOURCE_NOT_READY;
}

OPERATE_RET board_face_control(uint8_t value)
{
    return __request(FACE_CMD_CONTROL, &value, 1);
}

OPERATE_RET board_face_start(void)
{
    return __action(FACE_ACT_START);
}

OPERATE_RET board_face_test(void)
{
    return __action(FACE_ACT_TEST);
}

OPERATE_RET board_face_wire(void)
{
    return __action(FACE_ACT_WIRE);
}

uint32_t board_face_received(uint8_t *last, uint8_t size)
{
    uint32_t count = sg_rx_count;

    for (uint32_t i = 0; i < size; i++) {
        last[i] = (i < sizeof(sg_rx_last) && i < count) ? sg_rx_last[(count - 1 - i) % sizeof(sg_rx_last)] : 0;
    }
    return count;
}
#endif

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
    OPERATE_RET rt = OPRT_OK;

    TUYA_CALL_ERR_RETURN(__uart_open());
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
