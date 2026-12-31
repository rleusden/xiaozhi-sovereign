/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * LCD tests. The slow test works without the SPI hardware, DMA or the SDK
 * display driver: every bit is set by hand. The stages then add the SPI
 * hardware one part at a time. Bring-up only.
 */
#include "tal_api.h"
#include "tkl_gpio.h"
#include "tkl_spi.h"

#include "taikongren_internal.h"
#include "taikongren_pins.h"
#include "board_com_api.h"

#if defined(TAIKONGREN_HW_DIAG) && (TAIKONGREN_HW_DIAG == 1) && defined(TAIKONGREN_ENABLE_LCD) && (TAIKONGREN_ENABLE_LCD == 1)

#include "taikongren_lcd_init.h"

#define LCD_COLUMNS 240
#define LCD_ROWS    320 /* whole controller memory, so the row offset does not matter */

static void __out(TUYA_GPIO_NUM_E pin, TUYA_GPIO_LEVEL_E level)
{
    TUYA_GPIO_BASE_CFG_T cfg = {.mode = TUYA_GPIO_PUSH_PULL, .direct = TUYA_GPIO_OUTPUT, .level = level};

    tkl_gpio_init(pin, &cfg);
    tkl_gpio_write(pin, level);
}

/* SPI mode 0, most significant bit first. */
static void __byte(uint8_t value)
{
    for (int bit = 7; bit >= 0; bit--) {
        tkl_gpio_write(TAIKONGREN_PIN_LCD_SCK, TUYA_GPIO_LEVEL_LOW);
        tkl_gpio_write(TAIKONGREN_PIN_LCD_MOSI, (value >> bit) & 1 ? TUYA_GPIO_LEVEL_HIGH : TUYA_GPIO_LEVEL_LOW);
        tkl_gpio_write(TAIKONGREN_PIN_LCD_SCK, TUYA_GPIO_LEVEL_HIGH);
    }
    tkl_gpio_write(TAIKONGREN_PIN_LCD_SCK, TUYA_GPIO_LEVEL_LOW);
}

static void __command(uint8_t cmd, const uint8_t *data, size_t len)
{
    tkl_gpio_write(TAIKONGREN_PIN_LCD_DC, TUYA_GPIO_LEVEL_LOW);
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_LOW);
    __byte(cmd);
    tkl_gpio_write(TAIKONGREN_PIN_LCD_DC, TUYA_GPIO_LEVEL_HIGH);
    for (size_t i = 0; i < len; i++) {
        __byte(data[i]);
    }
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_HIGH);
}

static void __start(void)
{
    __out(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_HIGH);
    __out(TAIKONGREN_PIN_LCD_SCK, TUYA_GPIO_LEVEL_LOW);
    __out(TAIKONGREN_PIN_LCD_MOSI, TUYA_GPIO_LEVEL_LOW);
    __out(TAIKONGREN_PIN_LCD_DC, TUYA_GPIO_LEVEL_HIGH);
    __out(TAIKONGREN_PIN_LCD_RST, TUYA_GPIO_LEVEL_HIGH);
    tal_system_sleep(100);
    tkl_gpio_write(TAIKONGREN_PIN_LCD_RST, TUYA_GPIO_LEVEL_LOW);
    tal_system_sleep(100);
    tkl_gpio_write(TAIKONGREN_PIN_LCD_RST, TUYA_GPIO_LEVEL_HIGH);
    tal_system_sleep(200);
    for (const uint8_t *line = cTAIKONGREN_LCD_INIT_SEQ; line[0]; line += line[0] + 2) {
        __command(line[2], &line[3], line[0] - 1);
        tal_system_sleep(line[1] ? line[1] : 1);
    }
    __out(TAIKONGREN_PIN_LCD_BL, TUYA_GPIO_LEVEL_HIGH);
}

uint32_t board_lcd_read_raw(uint8_t cmd, BOOL_T pull_up)
{
    TUYA_GPIO_BASE_CFG_T cfg = {.mode   = pull_up ? TUYA_GPIO_PULLUP : TUYA_GPIO_PULLDOWN,
                                .direct = TUYA_GPIO_INPUT,
                                .level  = TUYA_GPIO_LEVEL_LOW};
    uint32_t             bits = 0;

    tkl_gpio_write(TAIKONGREN_PIN_LCD_DC, TUYA_GPIO_LEVEL_LOW);
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_LOW);
    __byte(cmd);
    tkl_gpio_init(TAIKONGREN_PIN_LCD_MOSI, &cfg); /* the controller may now drive this line */
    tkl_gpio_write(TAIKONGREN_PIN_LCD_DC, TUYA_GPIO_LEVEL_HIGH);
    for (int i = 0; i < 32; i++) {
        TUYA_GPIO_LEVEL_E level = TUYA_GPIO_LEVEL_LOW;

        tkl_gpio_write(TAIKONGREN_PIN_LCD_SCK, TUYA_GPIO_LEVEL_HIGH);
        tkl_gpio_read(TAIKONGREN_PIN_LCD_MOSI, &level);
        bits = (bits << 1) | (TUYA_GPIO_LEVEL_HIGH == level);
        tkl_gpio_write(TAIKONGREN_PIN_LCD_SCK, TUYA_GPIO_LEVEL_LOW);
    }
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_HIGH);
    __out(TAIKONGREN_PIN_LCD_MOSI, TUYA_GPIO_LEVEL_LOW);
    return bits;
}

OPERATE_RET board_lcd_slow_start(void)
{
    __start();
    return OPRT_OK;
}

static const uint8_t columns[] = {0, 0, 0, LCD_COLUMNS - 1};
static const uint8_t rows[]    = {0, 0, (LCD_ROWS - 1) >> 8, (LCD_ROWS - 1) & 0xFF};

OPERATE_RET board_lcd_slow_fill(uint16_t rgb565)
{
    __command(ST7789_CASET, columns, sizeof(columns));
    __command(ST7789_RASET, rows, sizeof(rows));
    __command(ST7789_RAMWR, NULL, 0);
    /* DC stays high; continuing after CS went high is allowed for memory data. */
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_LOW);
    for (int y = 0; y < LCD_ROWS; y++) {
        for (int x = 0; x < LCD_COLUMNS; x++) {
            __byte((uint8_t)(rgb565 >> 8));
            __byte((uint8_t)rgb565);
        }
        tal_system_sleep(1); /* let other tasks run */
    }
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_HIGH);
    return OPRT_OK;
}

/* ---- stages: SPI hardware with DMA, added step by step ---- */

static SEM_HANDLE sg_sent;

static void __sent_cb(TUYA_SPI_NUM_E port, TUYA_SPI_IRQ_EVT_E event)
{
    (void)port;
    if (TUYA_SPI_EVENT_TX_COMPLETE == event) {
        tal_semaphore_post(sg_sent);
    }
}

static OPERATE_RET __hw_open(uint32_t mhz)
{
    OPERATE_RET         rt  = OPRT_OK;
    TUYA_SPI_BASE_CFG_T cfg = {.role          = TUYA_SPI_ROLE_MASTER,
                               .mode          = TUYA_SPI_MODE0,
                               .type          = TUYA_SPI_AUTO_TYPE,
                               .databits      = TUYA_SPI_DATA_BIT8,
                               .bitorder      = TUYA_SPI_ORDER_MSB2LSB,
                               .freq_hz       = mhz * 1000000,
                               .spi_dma_flags = 1};

    if (NULL == sg_sent) {
        TUYA_CALL_ERR_RETURN(tal_semaphore_create_init(&sg_sent, 0, 1));
    }
    TUYA_CALL_ERR_RETURN(tkl_spi_init(TAIKONGREN_LCD_SPI_PORT, &cfg));
    TUYA_CALL_ERR_RETURN(tkl_spi_irq_init(TAIKONGREN_LCD_SPI_PORT, __sent_cb));
    TUYA_CALL_ERR_RETURN(tkl_spi_irq_enable(TAIKONGREN_LCD_SPI_PORT));
    /* The SPI set-up also claims select and P17; take them back, as the SDK does. */
    __out(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_HIGH);
    __out(TAIKONGREN_PIN_LCD_DC, TUYA_GPIO_LEVEL_HIGH);
    return rt;
}

static OPERATE_RET __hw_send(const uint8_t *data, uint32_t len)
{
    OPERATE_RET rt = OPRT_OK;

    TUYA_CALL_ERR_RETURN(tkl_spi_send(TAIKONGREN_LCD_SPI_PORT, (void *)data, len));
    return tal_semaphore_wait(sg_sent, 500);
}

static OPERATE_RET __hw_command(uint8_t cmd, const uint8_t *data, uint32_t len)
{
    OPERATE_RET rt;

    tkl_gpio_write(TAIKONGREN_PIN_LCD_DC, TUYA_GPIO_LEVEL_LOW);
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_LOW);
    rt = __hw_send(&cmd, 1);
    tkl_gpio_write(TAIKONGREN_PIN_LCD_DC, TUYA_GPIO_LEVEL_HIGH);
    if (OPRT_OK == rt && len > 0) {
        rt = __hw_send(data, len);
    }
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_HIGH);
    return rt;
}

static OPERATE_RET __hw_start(void)
{
    OPERATE_RET rt = OPRT_OK;

    __out(TAIKONGREN_PIN_LCD_RST, TUYA_GPIO_LEVEL_LOW);
    tal_system_sleep(100);
    tkl_gpio_write(TAIKONGREN_PIN_LCD_RST, TUYA_GPIO_LEVEL_HIGH);
    tal_system_sleep(200);
    for (const uint8_t *line = cTAIKONGREN_LCD_INIT_SEQ; line[0]; line += line[0] + 2) {
        TUYA_CALL_ERR_RETURN(__hw_command(line[2], &line[3], line[0] - 1));
        tal_system_sleep(line[1] ? line[1] : 1);
    }
    return rt;
}

OPERATE_RET board_lcd_stage(uint32_t mhz, BOOL_T hw_commands, BOOL_T one_block, uint16_t rgb565)
{
    const uint32_t lines = one_block ? LCD_COLUMNS : 1; /* 240 x 240, the size the driver sends */
    const uint32_t bytes = lines * LCD_COLUMNS * 2;
    OPERATE_RET    rt    = OPRT_OK;
    uint8_t       *buffer = one_block ? tal_psram_malloc(bytes) : tal_malloc(bytes);

    if (NULL == buffer) {
        return OPRT_MALLOC_FAILED;
    }
    for (uint32_t i = 0; i < bytes; i += 2) {
        buffer[i]     = (uint8_t)(rgb565 >> 8);
        buffer[i + 1] = (uint8_t)rgb565;
    }

    if (!hw_commands) {
        __start();
        __command(ST7789_CASET, columns, sizeof(columns));
        __command(ST7789_RASET, rows, sizeof(rows));
        __command(ST7789_RAMWR, NULL, 0);
    }
    TUYA_CALL_ERR_GOTO(__hw_open(mhz), finish);
    if (hw_commands) {
        TUYA_CALL_ERR_GOTO(__hw_start(), finish);
        TUYA_CALL_ERR_GOTO(__hw_command(ST7789_CASET, columns, sizeof(columns)), finish);
        TUYA_CALL_ERR_GOTO(__hw_command(ST7789_RASET, rows, sizeof(rows)), finish);
        TUYA_CALL_ERR_GOTO(__hw_command(ST7789_RAMWR, NULL, 0), finish);
    }
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_LOW);
    for (uint32_t y = 0; y + lines <= LCD_ROWS && OPRT_OK == rt; y += lines) {
        rt = __hw_send(buffer, bytes);
    }
finish:
    tkl_gpio_write(TAIKONGREN_PIN_LCD_CS, TUYA_GPIO_LEVEL_HIGH);
    tal_system_sleep(20);
    tkl_spi_deinit(TAIKONGREN_LCD_SPI_PORT);
    if (one_block) {
        tal_psram_free(buffer);
    } else {
        tal_free(buffer);
    }
    return rt;
}

#endif
