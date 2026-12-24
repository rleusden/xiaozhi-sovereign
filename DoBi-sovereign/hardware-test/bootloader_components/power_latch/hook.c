#include <stdbool.h>
#include "sdkconfig.h"
#include "soc/soc.h"
#include "soc/gpio_reg.h"
#include "soc/gpio_sig_map.h"
#include "esp_rom_gpio.h"

#if !CONFIG_IDF_TARGET_ESP32C3
#error "Only for DoBi AI04 ESP32-C3"
#endif

// IDF 6.1 bootloader/main links with -u bootloader_hooks_include.
void bootloader_hooks_include(void) {}

static inline void latch_high(void)
{
    // Preload HIGH before enabling output or switching the pad from UART TX.
    REG_WRITE(GPIO_OUT_W1TS_REG, 1U << 21);
    esp_rom_gpio_connect_out_signal(21, SIG_GPIO_OUT_IDX, false, false);
    REG_WRITE(GPIO_ENABLE_W1TS_REG, 1U << 21);
    esp_rom_gpio_pad_select_gpio(21);
}

// No logging, BSS or driver dependencies before bootloader_init().
void bootloader_before_init(void) { latch_high(); }
void bootloader_after_init(void) { latch_high(); }
