/*
 * SPDX-License-Identifier: Apache-2.0
 * Battery conversion, no SDK dependencies so it can be tested on a PC.
 */
#ifndef TAIKONGREN_BATTERY_MATH_H
#define TAIKONGREN_BATTERY_MATH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TAIKONGREN_BATT_SAMPLES   32 /* the most the SDK can take: ADC_BUF_SIZE in tkl_adc.c */
#define TAIKONGREN_BATT_MIN_VALID 16
#define TAIKONGREN_BATT_MV_MIN    2500 /* outside this window the reading is rejected */
#define TAIKONGREN_BATT_MV_MAX    4300 /* highest plausible cell voltage; a higher result means a wrong scale */

/*
 * Convert ADC readings (mV at the pin) to battery mV.
 * Returns false if too few readings are usable or the result is implausible.
 * raw receives the mean and the unchecked result, for calibration.
 */
typedef struct {
    uint32_t mean_mv;    /* at the pin, without outliers */
    uint32_t battery_mv; /* scaled, not checked, no USB correction */
} TAIKONGREN_BATT_RAW_T;

bool taikongren_battery_convert(const int32_t *pin_mv, size_t count, bool usb_present, uint32_t trim_permille,
                          uint32_t *battery_mv, TAIKONGREN_BATT_RAW_T *raw);

/* Generic single-cell Li-ion estimate, 0..100. Not calibrated for this cell. */
uint8_t taikongren_battery_percent(uint32_t battery_mv);

#endif /* TAIKONGREN_BATTERY_MATH_H */
