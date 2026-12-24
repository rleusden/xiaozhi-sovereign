#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

// =============================================================================
//  Board config for: davinci-ai04-c3   (JD / JoyInside "AI04-C3-1.4-Wi-Fi")
//  Target: ESP32-C3 (RISC-V, Wi-Fi 2.4 GHz), 8 MB flash
//  Pins reverse-engineered from stock firmware v1.0.6 (ota_1) by disassembling
//  the Es8311AudioCodec / AdcBatteryMonitor / Button / CircularStrip call sites.
//
//  Confidence:
//    [OK]     read directly from the constructor call-site immediates
//    [CHECK]  inferred / shares a strapping pin — verify on the PCB before relying
// =============================================================================

#include <driver/gpio.h>

// ---- Audio sample rates (ES8311 ctor: input=output=24000) -------------------
#define AUDIO_INPUT_SAMPLE_RATE     24000
#define AUDIO_OUTPUT_SAMPLE_RATE    24000

// ---- I2S (ES8311 audio data) ------------------------------------------------
// [OK] from Es8311AudioCodec(..., mclk, bclk, ws, dout, din, pa, ...) call site
#define AUDIO_I2S_GPIO_MCLK         GPIO_NUM_8   // [OK] master clock
#define AUDIO_I2S_GPIO_BCLK         GPIO_NUM_7   // [OK] bit clock  (SCLK)
#define AUDIO_I2S_GPIO_WS           GPIO_NUM_5   // [OK] word select (LRCK)
#define AUDIO_I2S_GPIO_DOUT         GPIO_NUM_4   // [OK] ESP -> codec  (playback / speaker)
#define AUDIO_I2S_GPIO_DIN          GPIO_NUM_6   // [OK] codec -> ESP  (record / mic)

// ---- ES8311 control (I2C) ---------------------------------------------------
// [OK] i2c_master_bus_config: glitch_ignore_cnt=7, internal pull-up enabled
#define AUDIO_CODEC_I2C_PORT        I2C_NUM_0
#define AUDIO_CODEC_I2C_SDA_PIN     GPIO_NUM_0   // [CHECK] GPIO0/ADC
#define AUDIO_CODEC_I2C_SCL_PIN     GPIO_NUM_1   // [OK]
#define AUDIO_CODEC_ES8311_ADDR     0x18         // [OK] (0x30 as 8-bit write addr)
#define AUDIO_CODEC_USE_MCLK        1            // [OK] use_mclk = true
#define AUDIO_CODEC_PA_INVERTED     0            // [OK] pa_inverted = false

// ---- Audio power amplifier enable -------------------------------------------
// [OK] confirmed by gpio_reset_pin/gpio_set_direction(OUT)/gpio_set_level(0) on 10
#define AUDIO_CODEC_PA_PIN          GPIO_NUM_10

// ---- Addressable RGB LED strip (WS2812-style, RMT @ 10 MHz) ------------------
// AI04-RGB-5050-V1.2: four physical LEDs, data GPIO to verify
#define BUILTIN_LED_GPIO            GPIO_NUM_2   // [CHECK] GPIO2 is also a strap pin
#define BUILTIN_LED_NUM             4

// ---- Power (stock firmware analysis, verify on device)
#define POWER_LATCH_GPIO GPIO_NUM_21
#define POWER_KEY_GPIO   GPIO_NUM_20
#define POWER_LATCH_ON   1

// ---- Buttons ----------------------------------------------------------------
#define MAIN_BUTTON_GPIO           GPIO_NUM_13   // [UNVERIFIED, unused] Button(gpio=13, long_press=5000ms)
#define MAIN_BUTTON_LONG_PRESS_MS  5000
#define BOOT_BUTTON_GPIO           GPIO_NUM_9    // [CHECK] standard C3 default; not an immediate in fw

// ---- Battery monitor --------------------------------------------------------
// [OK] AdcBatteryMonitor(unit=ADC_UNIT_1, channel=3, ...); no charge-detect pin
#define BATTERY_ADC_UNIT           ADC_UNIT_1
#define BATTERY_ADC_CHANNEL        ADC_CHANNEL_3 // = GPIO3 on ESP32-C3
#define CHARGING_DETECT_GPIO       GPIO_NUM_NC   // [OK] passed as -1 (none)

// ---- Hardware-version strap -------------------------------------------------
// [OK] boot log: "Hardware strap GPIO12=0 (PCB V1.4)"
#define HW_VERSION_GPIO            GPIO_NUM_12

// ---- Display ----------------------------------------------------------------
// No SPI LCD driver (ST77xx / GC9xxx) found in the firmware. The self.screen.*
// MCP tools appear nominal; treat this board as display-less unless probing says
// otherwise. Use a NoDisplay in the board class.
// #define DISPLAY_...   (none)

// =============================================================================
//  Reserved / fixed ESP32-C3 pins (for reference, do not reuse)
//    GPIO18 / GPIO19 : USB D- / D+  (USB-serial-JTAG, flashing & console log)
//    GPIO20 / GPIO21 : power key / power latch. Keep UART0 off these pins.
// GPIO12-17 reserved pending PCB verification.
#endif
