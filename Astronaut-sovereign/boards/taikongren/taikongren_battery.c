/* SPDX-License-Identifier: Apache-2.0 */
#include "tal_api.h"
#include "tkl_adc.h"
#include "tkl_gpio.h"

#include "taikongren_battery_math.h"
#include "taikongren_internal.h"
#include "taikongren_pins.h"
#include "board_com_api.h"

uint8_t board_battery_percent(uint32_t mv)
{
    return taikongren_battery_percent(mv);
}

#if defined(TAIKONGREN_ENABLE_BATTERY) && (TAIKONGREN_ENABLE_BATTERY == 1)

static BOOL_T sg_ready = FALSE;

static BOOL_T __read_pin(TUYA_GPIO_NUM_E pin, TUYA_GPIO_LEVEL_E active)
{
    TUYA_GPIO_LEVEL_E level = TUYA_GPIO_LEVEL_NONE;

    return (OPRT_OK == tkl_gpio_read(pin, &level) && level == active) ? TRUE : FALSE;
}

OPERATE_RET taikongren_battery_init(void)
{
    OPERATE_RET          rt   = OPRT_OK;
    TUYA_GPIO_BASE_CFG_T gpio = {.mode = TUYA_GPIO_FLOATING, .direct = TUYA_GPIO_INPUT};
    TUYA_ADC_BASE_CFG_T  adc  = {0};

    TUYA_CALL_ERR_RETURN(tkl_gpio_init(TAIKONGREN_PIN_USB_DETECT, &gpio));
    TUYA_CALL_ERR_RETURN(tkl_gpio_init(TAIKONGREN_PIN_CHARGING, &gpio));

    adc.ch_list.data = 1u << TAIKONGREN_BATTERY_ADC_CH;
    adc.ch_nums      = 1;
    adc.width        = 12;
    adc.mode         = TUYA_ADC_CONTINUOUS;
    adc.type         = TUYA_ADC_INNER_SAMPLE_VOL;
    adc.conv_cnt     = TAIKONGREN_BATT_SAMPLES;
    TUYA_CALL_ERR_RETURN(tkl_adc_init(TUYA_ADC_NUM_0, &adc));

    sg_ready = TRUE;
    return rt;
}

OPERATE_RET board_battery_read(BOARD_BATTERY_T *status)
{
    OPERATE_RET rt                         = OPRT_OK;
    int32_t     samples[TAIKONGREN_BATT_SAMPLES] = {0};

    if (NULL == status) {
        return OPRT_INVALID_PARM;
    }
    memset(status, 0, sizeof(*status));
    if (!sg_ready) {
        return OPRT_RESOURCE_NOT_READY;
    }

    status->charging    = __read_pin(TAIKONGREN_PIN_CHARGING, TUYA_GPIO_LEVEL_LOW);
    status->usb_present = (__read_pin(TAIKONGREN_PIN_USB_DETECT, TUYA_GPIO_LEVEL_HIGH) || status->charging) ? TRUE : FALSE;

    TAIKONGREN_BATT_RAW_T raw = {0};
    TUYA_CALL_ERR_RETURN(tkl_adc_read_voltage(TUYA_ADC_NUM_0, samples, TAIKONGREN_BATT_SAMPLES));
    status->pin_min_mv = status->pin_max_mv = samples[0];
    for (int i = 1; i < TAIKONGREN_BATT_SAMPLES; i++) {
        if (samples[i] < status->pin_min_mv) {
            status->pin_min_mv = samples[i];
        }
        if (samples[i] > status->pin_max_mv) {
            status->pin_max_mv = samples[i];
        }
    }
    if (taikongren_battery_convert(samples, TAIKONGREN_BATT_SAMPLES, status->usb_present, TAIKONGREN_BATTERY_TRIM_PERMILLE,
                             &status->mv, &raw)) {
        status->valid   = TRUE;
        status->percent = taikongren_battery_percent(status->mv);
    }
    status->raw_mv      = raw.battery_mv;
    status->pin_mean_mv = raw.mean_mv;
    return rt;
}

#else /* feature off */

OPERATE_RET taikongren_battery_init(void)
{
    return OPRT_OK;
}

OPERATE_RET board_battery_read(BOARD_BATTERY_T *status)
{
    (void)status;
    return OPRT_NOT_SUPPORTED;
}

#endif
