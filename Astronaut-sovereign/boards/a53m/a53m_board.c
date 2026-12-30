/*
 * SPDX-License-Identifier: Apache-2.0
 * A53M AI Astronaut: power control and driver registration.
 */
#include "tal_api.h"
#include "tkl_gpio.h"
#include "tkl_system.h"

#include "a53m_internal.h"
#include "a53m_pins.h"
#include "board_com_api.h"

#include "tdd_button_gpio.h"
#if defined(A53M_ENABLE_AUDIO) && (A53M_ENABLE_AUDIO == 1)
#include "tdd_audio.h"
#endif
#if defined(A53M_ENABLE_LCD) && (A53M_ENABLE_LCD == 1)
#include "a53m_lcd_init.h"
#endif
#if defined(A53M_ENABLE_AMBIENT) && (A53M_ENABLE_AMBIENT == 1)
#include "tdd_led_pwm.h"
#include "tdl_led_manage.h"
#endif

static void __output(TUYA_GPIO_NUM_E pin, TUYA_GPIO_LEVEL_E level)
{
    TUYA_GPIO_BASE_CFG_T cfg = {.mode = TUYA_GPIO_PUSH_PULL, .direct = TUYA_GPIO_OUTPUT, .level = level};

    tkl_gpio_init(pin, &cfg);
    tkl_gpio_write(pin, level);
}

int board_input_level(BOARD_INPUT_E input)
{
    static const TUYA_GPIO_NUM_E pins[] = {A53M_PIN_BUTTON, A53M_PIN_SECOND_INPUT, A53M_PIN_USB_DETECT,
                                           A53M_PIN_CHARGING};
    TUYA_GPIO_LEVEL_E            level  = TUYA_GPIO_LEVEL_LOW;

    if ((unsigned)input >= sizeof(pins) / sizeof(pins[0]) || OPRT_OK != tkl_gpio_read(pins[input], &level)) {
        return -1;
    }
    return TUYA_GPIO_LEVEL_HIGH == level ? 1 : 0;
}

void board_power_latch(void)
{
    __output(A53M_PIN_POWER_LATCH, TUYA_GPIO_LEVEL_HIGH);
}

BOOL_T board_button_pressed(void)
{
#if defined(A53M_BUTTON_ACTIVE_HIGH) && (A53M_BUTTON_ACTIVE_HIGH == 1)
    return 1 == board_input_level(BOARD_INPUT_BUTTON);
#elif defined(A53M_BUTTON_ACTIVE_LOW) && (A53M_BUTTON_ACTIVE_LOW == 1)
    return 0 == board_input_level(BOARD_INPUT_BUTTON);
#else
    return FALSE;
#endif
}

static void __aux_rails(TUYA_GPIO_LEVEL_E level)
{
#if defined(A53M_ENABLE_AUX_RAILS) && (A53M_ENABLE_AUX_RAILS == 1)
    /* P12 stays high at shutdown, as in the stock firmware. */
    if (TUYA_GPIO_LEVEL_HIGH == level) {
        __output(A53M_PIN_AUX_A, TUYA_GPIO_LEVEL_HIGH);
    }
    __output(A53M_PIN_AUX_B, level);
#else
    (void)level;
#endif
}

void board_power_off(void)
{
    PR_NOTICE("board: power off");
    a53m_face_sleep();

#if defined(A53M_ENABLE_AMBIENT) && (A53M_ENABLE_AMBIENT == 1)
    TDL_LED_HANDLE_T led = tdl_led_find_dev(LED_NAME);
    if (led) {
        tdl_led_set_status(led, TDL_LED_OFF);
    }
#endif
#if defined(A53M_ENABLE_LCD) && (A53M_ENABLE_LCD == 1)
    tkl_gpio_write(A53M_PIN_LCD_BL, TUYA_GPIO_LEVEL_LOW);
#endif
#if defined(A53M_ENABLE_AUDIO) && (A53M_ENABLE_AUDIO == 1)
    tkl_gpio_write(A53M_PIN_AMP_ENABLE, TUYA_GPIO_LEVEL_LOW);
#endif
    __aux_rails(TUYA_GPIO_LEVEL_LOW);
    tal_system_sleep(100);

    tkl_gpio_write(A53M_PIN_POWER_LATCH, TUYA_GPIO_LEVEL_LOW);
    tal_system_sleep(1500);
    PR_NOTICE("board: still running, so USB is supplying power");
}

void board_audio_opened(void)
{
#if defined(A53M_AMP_PULSE_COUNT) && (A53M_AMP_PULSE_COUNT > 0)
    /* Probable single-wire mode select. The audio driver only writes this pin
     * when the volume changes to or from zero, so the setting is kept. */
    __output(A53M_PIN_AMP_ENABLE, TUYA_GPIO_LEVEL_LOW);
    tal_system_sleep(120);

    TAL_ENTER_CRITICAL();
    for (int i = 0; i < A53M_AMP_PULSE_COUNT; i++) {
        tkl_gpio_write(A53M_PIN_AMP_ENABLE, TUYA_GPIO_LEVEL_HIGH);
        tkl_system_sleep_us(10);
        tkl_gpio_write(A53M_PIN_AMP_ENABLE, TUYA_GPIO_LEVEL_LOW);
        tkl_system_sleep_us(10);
    }
    tkl_gpio_write(A53M_PIN_AMP_ENABLE, TUYA_GPIO_LEVEL_HIGH);
    TAL_EXIT_CRITICAL();
#endif
}

static OPERATE_RET __register_audio(void)
{
    OPERATE_RET rt = OPRT_OK;

#if defined(A53M_ENABLE_AUDIO) && (A53M_ENABLE_AUDIO == 1)
    TDD_AUDIO_T5AI_T cfg = {0};

#if defined(A53M_ENABLE_AEC) && (A53M_ENABLE_AEC == 1)
    cfg.aec_enable = 1;
#endif
    cfg.ai_chn          = TKL_AI_0;
    cfg.sample_rate     = TKL_AUDIO_SAMPLE_16K;
    cfg.data_bits       = TKL_AUDIO_DATABITS_16;
    cfg.channel         = TKL_AUDIO_CHANNEL_MONO;
    cfg.spk_sample_rate = TKL_AUDIO_SAMPLE_16K;
    cfg.spk_pin         = A53M_PIN_AMP_ENABLE;
    /* This field is the level that mutes the amplifier. */
    cfg.spk_pin_polarity = TUYA_GPIO_LEVEL_LOW;

    TUYA_CALL_ERR_RETURN(tdd_audio_register(AUDIO_CODEC_NAME, cfg));
#endif
    return rt;
}

static OPERATE_RET __register_button(void)
{
    OPERATE_RET          rt     = OPRT_OK;
    TUYA_GPIO_BASE_CFG_T button = {.mode = TUYA_GPIO_FLOATING, .direct = TUYA_GPIO_INPUT}; /* external circuit */
    TUYA_GPIO_BASE_CFG_T second = {.mode = TUYA_GPIO_PULLUP, .direct = TUYA_GPIO_INPUT};

    /* The button driver sets up a pin only when the button is opened, but the
     * pins are also read directly. */
    TUYA_CALL_ERR_RETURN(tkl_gpio_init(A53M_PIN_BUTTON, &button));
    TUYA_CALL_ERR_RETURN(tkl_gpio_init(A53M_PIN_SECOND_INPUT, &second));
#if !defined(A53M_BUTTON_UNCONFIRMED) || (A53M_BUTTON_UNCONFIRMED == 0)
    BUTTON_GPIO_CFG_T cfg = {
        .pin = A53M_PIN_BUTTON,
#if defined(A53M_BUTTON_ACTIVE_HIGH) && (A53M_BUTTON_ACTIVE_HIGH == 1)
        .level = TUYA_GPIO_LEVEL_HIGH,
#else
        .level = TUYA_GPIO_LEVEL_LOW,
#endif
        .mode               = BUTTON_TIMER_SCAN_MODE,
        .pin_type.gpio_pull = TUYA_GPIO_FLOATING,
    };
    TUYA_CALL_ERR_RETURN(tdd_gpio_button_register(BUTTON_NAME, &cfg));
#endif
    return rt;
}

static OPERATE_RET __register_ambient(void)
{
#if defined(A53M_ENABLE_AMBIENT) && (A53M_ENABLE_AMBIENT == 1)
    TDD_LED_PWM_CFG_T cfg = {
        .pwm_ch       = A53M_AMBIENT_PWM,
        .frequency    = 1000,
        .active_level = TUYA_GPIO_LEVEL_HIGH,
        .on_duty_pct  = A53M_AMBIENT_PERCENT,
        .duty_min_pct = 0,
        .duty_max_pct = A53M_AMBIENT_PERCENT,
    };
    return tdd_led_pwm_register(LED_NAME, &cfg);
#else
    return OPRT_OK;
#endif
}

static OPERATE_RET __register_lcd(void)
{
    OPERATE_RET rt = OPRT_OK;

#if defined(A53M_ENABLE_LCD) && (A53M_ENABLE_LCD == 1)
    DISP_SPI_DEVICE_CFG_T cfg;

    memset(&cfg, 0, sizeof(cfg));
    cfg.bl.type              = TUYA_DISP_BL_TP_GPIO;
    cfg.bl.gpio.pin          = A53M_PIN_LCD_BL;
    cfg.bl.gpio.active_level = TUYA_GPIO_LEVEL_HIGH;
    cfg.width                = 240;
    cfg.height               = 240;
    cfg.x_offset             = A53M_LCD_X_OFFSET;
    cfg.y_offset             = A53M_LCD_Y_OFFSET;
    cfg.pixel_fmt            = TUYA_PIXEL_FMT_RGB565;
    cfg.rotation             = TUYA_DISPLAY_ROTATION_0;
    cfg.port                 = A53M_LCD_SPI_PORT;
    cfg.spi_clk              = A53M_LCD_SPI_MHZ * 1000000;
    cfg.cs_pin               = A53M_PIN_LCD_CS;
    cfg.dc_pin               = A53M_PIN_LCD_DC;
    cfg.rst_pin              = A53M_PIN_LCD_RST;
    cfg.power.pin            = TUYA_GPIO_NUM_MAX;

    TUYA_CALL_ERR_RETURN(tdd_disp_spi_st7789_set_init_seq(cA53M_LCD_INIT_SEQ));
    TUYA_CALL_ERR_RETURN(tdd_disp_spi_st7789_register(DISPLAY_NAME, &cfg));
#endif
    return rt;
}

OPERATE_RET board_register_hardware(void)
{
    OPERATE_RET rt = OPRT_OK;

    board_power_latch();
    __aux_rails(TUYA_GPIO_LEVEL_HIGH);

    /* One failing part must not stop the others, so errors are only logged. */
    TUYA_CALL_ERR_LOG(__register_button());
    TUYA_CALL_ERR_LOG(__register_audio());
    TUYA_CALL_ERR_LOG(__register_ambient());
    TUYA_CALL_ERR_LOG(__register_lcd());
    TUYA_CALL_ERR_LOG(a53m_battery_init());
    TUYA_CALL_ERR_LOG(a53m_face_init());

    return OPRT_OK;
}
