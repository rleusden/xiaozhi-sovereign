#include <stdbool.h>
#include "sdkconfig.h"
#include "soc/soc.h"
#include "soc/gpio_reg.h"
#include "soc/io_mux_reg.h"
#include "soc/gpio_sig_map.h"
#include "esp_rom_gpio.h"
#include "esp_rom_sys.h"
#if !CONFIG_IDF_TARGET_ESP32C3
#error "Only for DoBi AI04 ESP32-C3"
#endif

void bootloader_hooks_include(void) {}

static inline void latch(bool high)
{
    if (high) {
        REG_WRITE(GPIO_OUT_W1TS_REG, 1U << 21);
    } else {
        REG_WRITE(GPIO_OUT_W1TC_REG, 1U << 21);
    }
    esp_rom_gpio_connect_out_signal(21, SIG_GPIO_OUT_IDX, false, false);
    REG_WRITE(GPIO_ENABLE_W1TS_REG, 1U << 21);
    esp_rom_gpio_pad_select_gpio(21);
}

void bootloader_before_init(void)
{
    soc_reset_reason_t reason = esp_rom_get_reset_reason(0);
    // C3 power-on and some brownouts share code 1. Software resets
    // can also carry a brownout hint. Never wait indefinitely on USB.
    if (reason == RESET_REASON_CHIP_POWER_ON ||
        reason == RESET_REASON_SYS_BROWN_OUT ||
        reason == RESET_REASON_CORE_PWR_GLITCH ||
        reason == RESET_REASON_CPU0_SW || reason == RESET_REASON_CORE_SW) {
        esp_rom_gpio_pad_select_gpio(20);
        REG_SET_BIT(IO_MUX_GPIO20_REG, FUN_IE);
        if (REG_READ(GPIO_IN_REG) & (1U << 20)) {
            latch(false);
            for (unsigned i = 0; i < 500; ++i) {
                if (!(REG_READ(GPIO_IN_REG) & (1U << 20))) break;
                esp_rom_delay_us(1000);
            }
        }
    }
    latch(true);
}

void bootloader_after_init(void) { latch(true); }
