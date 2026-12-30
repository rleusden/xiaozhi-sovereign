/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Serial console on UART0, 115200 baud. Replaces the SDK console, which cuts
 * off long input without a message and splits text at quotes.
 *
 * One line is one command. It is repeated before the answer, except PETRA
 * requests, which are answered in their own protocol.
 */
#include "tal_api.h"
#include "tal_uart.h"

#include "astro_app.h"

#if defined(ASTRO_PETRA) && (ASTRO_PETRA == 1)
#include "astro_petra_core.h"
#define LINE_MAX_BYTES (PETRA_MAX_LINE + sizeof(PETRA_PREFIX))
#else
#define LINE_MAX_BYTES 256
#endif

#define CONSOLE_UART TUYA_UART_NUM_0
#define RX_BUFFER    4096
#define POLL_MS      10
#define MAX_ARGS     4
#define MAX_TABLES   4

static const ASTRO_COMMAND_T *sg_tables[MAX_TABLES];
static size_t                  sg_counts[MAX_TABLES];
static size_t                  sg_table_num;
static MUTEX_HANDLE            sg_tx_lock;
static THREAD_HANDLE           sg_task;
static char                   *sg_line;

void astro_console_write(const char *line)
{
    if (NULL == sg_tx_lock) {
        return;
    }
    tal_mutex_lock(sg_tx_lock);
    tal_uart_write(CONSOLE_UART, (const uint8_t *)line, strlen(line));
    tal_uart_write(CONSOLE_UART, (const uint8_t *)"\r\n", 2);
    tal_mutex_unlock(sg_tx_lock);
}

void astro_console_printf(const char *format, ...)
{
    char    line[288]; /* fits an echoed line */
    va_list args;

    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    astro_console_write(line);
}

void astro_console_register(const ASTRO_COMMAND_T *commands, size_t count)
{
    if (sg_table_num < MAX_TABLES) {
        sg_tables[sg_table_num] = commands;
        sg_counts[sg_table_num] = count;
        sg_table_num++;
    }
}

static void __run(char *line)
{
    char *argv[MAX_ARGS];
    int   argc = 0;

    for (char *p = line; *p;) {
        while (' ' == *p) {
            *p++ = '\0';
        }
        if ('\0' == *p) {
            break;
        }
        if (argc >= MAX_ARGS) {
            astro_console_write("Too many words.");
            return;
        }
        argv[argc++] = p;
        while (*p && ' ' != *p) {
            p++;
        }
    }
    if (0 == argc) {
        return;
    }
    for (size_t t = 0; t < sg_table_num; t++) {
        for (size_t i = 0; i < sg_counts[t]; i++) {
            if (0 == strcmp(argv[0], sg_tables[t][i].name)) {
                sg_tables[t][i].run(argc, argv);
                return;
            }
        }
    }
    astro_console_write("Commands:");
    for (size_t t = 0; t < sg_table_num; t++) {
        for (size_t i = 0; i < sg_counts[t]; i++) {
            astro_console_printf("  %s", sg_tables[t][i].help);
        }
    }
}

static void __line_received(char *line, size_t length, bool too_long)
{
#if defined(ASTRO_PETRA) && (ASTRO_PETRA == 1)
    const size_t prefix = strlen(PETRA_PREFIX);

    if (length >= prefix && 0 == memcmp(line, PETRA_PREFIX, prefix)) {
        astro_petra_request(line + prefix, length - prefix, too_long);
        return;
    }
#endif
    if (too_long || strlen(line) != length) {
        astro_console_write("Line refused: too long or not text.");
        return;
    }
    /* Show what was received, but never a licence. */
    if (console_hides(line)) {
        astro_console_write("> **** (may contain a key, not shown)");
    } else {
        astro_console_printf("> %s", line);
    }
    __run(line);
    memset(line, 0, length); /* may have held an AuthKey */
}

static void __console_task(void *arg)
{
    uint8_t data[128];
    size_t  used     = 0;
    bool    too_long = false;

    (void)arg;
    for (;;) {
        int got = tal_uart_get_rx_data_size(CONSOLE_UART) > 0 ? tal_uart_read(CONSOLE_UART, data, sizeof(data)) : 0;
        if (got <= 0) {
            tal_system_sleep(POLL_MS);
            continue;
        }
        for (int i = 0; i < got; i++) {
            if ('\n' != data[i] && '\r' != data[i]) {
                if (used < LINE_MAX_BYTES) {
                    sg_line[used++] = (char)data[i];
                } else {
                    too_long = true; /* keep reading to the end of the line */
                }
                continue;
            }
            if (used > 0) { /* CR LF gives one line, not two */
                sg_line[used] = '\0';
                __line_received(sg_line, used, too_long);
            }
            used     = 0;
            too_long = false;
        }
    }
}

OPERATE_RET astro_console_init(void)
{
    OPERATE_RET    rt     = OPRT_OK;
    TAL_UART_CFG_T cfg    = {0};
    THREAD_CFG_T   thread = {.thrdname = "astro_cli", .stackDepth = 4096, .priority = THREAD_PRIO_2};

    cfg.base_cfg.baudrate = 115200;
    cfg.base_cfg.databits = TUYA_UART_DATA_LEN_8BIT;
    cfg.base_cfg.stopbits = TUYA_UART_STOP_LEN_1BIT;
    cfg.base_cfg.parity   = TUYA_UART_PARITY_TYPE_NONE;
    cfg.rx_buffer_size    = RX_BUFFER;

    sg_line = tal_malloc(LINE_MAX_BYTES + 1);
    TUYA_CHECK_NULL_RETURN(sg_line, OPRT_MALLOC_FAILED);
    TUYA_CALL_ERR_RETURN(tal_uart_init(CONSOLE_UART, &cfg));
    TUYA_CALL_ERR_RETURN(tal_mutex_create_init(&sg_tx_lock));
    return tal_thread_create_and_start(&sg_task, NULL, NULL, __console_task, NULL, &thread);
}
