/* SPDX-License-Identifier: Apache-2.0 */
#include "taikongren_battery_math.h"

#define PIN_MV_MIN        200
#define PIN_MV_MAX        3300
#define PIN_RANGE_SPLIT   1800

/*
 * The stock firmware accepts two divider ranges. This board uses the first:
 * its log shows 877 to 955 mV at the pin. The second is kept as a safeguard.
 *
 * NOT CALIBRATED. 4.631 is 4.08 (probably the resistors) times 1.135, which is
 * probably a correction for the ADC reading of the stock software. The SDK used
 * here converts ADC values itself, so the second part may not apply.
 *   pin <  1800 mV: battery = pin * 4.631
 *   pin >= 1800 mV: battery = pin * 1.513
 */
#define LOW_RANGE_PERMILLE  4631
#define HIGH_RANGE_PERMILLE 1513

#define OUTLIER_MV        200 /* at the pin, distance from the median */

#define USB_LIFT_MV       50 /* charging raises the terminal voltage */

static const struct {
    uint16_t mv;
    uint8_t  pct;
} sg_curve[] = {
    {3300, 0}, {3500, 8}, {3600, 18}, {3700, 38}, {3800, 55}, {3900, 68}, {4000, 80}, {4100, 92}, {4180, 100},
};

bool taikongren_battery_convert(const int32_t *pin_mv, size_t count, bool usb_present, uint32_t trim_permille,
                          uint32_t *battery_mv, TAIKONGREN_BATT_RAW_T *raw)
{
    int32_t  sorted[TAIKONGREN_BATT_SAMPLES];
    int32_t  middle;
    size_t   used = 0, near = 0;
    uint32_t sum = 0, average, mv;

    if (NULL == pin_mv || NULL == battery_mv || count > TAIKONGREN_BATT_SAMPLES) {
        return false;
    }

    /* Keep plausible samples, insertion-sorted. */
    for (size_t i = 0; i < count; i++) {
        size_t j = used;
        if (pin_mv[i] < PIN_MV_MIN || pin_mv[i] > PIN_MV_MAX) {
            continue;
        }
        while (j > 0 && sorted[j - 1] > pin_mv[i]) {
            sorted[j] = sorted[j - 1];
            j--;
        }
        sorted[j] = pin_mv[i];
        used++;
    }
    if (used < TAIKONGREN_BATT_MIN_VALID) {
        return false;
    }

    /*
     * Median filter against outliers: drop what lies far from the median, then
     * take the mean. The median itself is not the result, because normal
     * samples already spread by 130 mV and their mean is much steadier.
     */
    middle = sorted[used / 2];
    for (size_t i = 0; i < used; i++) {
        if (sorted[i] >= middle - OUTLIER_MV && sorted[i] <= middle + OUTLIER_MV) {
            sum += (uint32_t)sorted[i];
            near++;
        }
    }
    average = sum / (uint32_t)near; /* the median itself is always near */

    mv = average * (average < PIN_RANGE_SPLIT ? LOW_RANGE_PERMILLE : HIGH_RANGE_PERMILLE) / 1000;
    mv = mv * trim_permille / 1000;
    if (raw) {
        raw->mean_mv    = average;
        raw->battery_mv = mv;
    }
    if (mv < TAIKONGREN_BATT_MV_MIN || mv > TAIKONGREN_BATT_MV_MAX) {
        return false;
    }
    if (usb_present) {
        mv -= USB_LIFT_MV;
    }
    *battery_mv = mv;
    return true;
}

uint8_t taikongren_battery_percent(uint32_t battery_mv)
{
    const size_t points = sizeof(sg_curve) / sizeof(sg_curve[0]);

    if (battery_mv <= sg_curve[0].mv) {
        return 0;
    }
    for (size_t i = 1; i < points; i++) {
        if (battery_mv < sg_curve[i].mv) {
            uint32_t span_mv  = (uint32_t)(sg_curve[i].mv - sg_curve[i - 1].mv);
            uint32_t span_pct = (uint32_t)(sg_curve[i].pct - sg_curve[i - 1].pct);
            return (uint8_t)(sg_curve[i - 1].pct + (battery_mv - sg_curve[i - 1].mv) * span_pct / span_mv);
        }
    }
    return 100;
}
