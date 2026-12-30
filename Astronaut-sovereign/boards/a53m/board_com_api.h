/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Board interface used by the application. Nothing in here names a pin or a
 * character, so another board can implement the same functions.
 *
 * A function for a feature that is switched off returns OPRT_NOT_SUPPORTED.
 */
#ifndef __BOARD_COM_API_H__
#define __BOARD_COM_API_H__

#include "tuya_cloud_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- start-up ---- */

/* Keep the supply on. Call first: before this, the device only runs while the
 * button is held (or USB is connected). Safe to call more than once. */
void board_power_latch(void);

/* Register audio, buttons, LCD, ambient light and start the LED face. */
OPERATE_RET board_register_hardware(void);

/* Extra amplifier set-up; call once after the audio driver has been opened. */
void board_audio_opened(void);

/* ---- power ---- */

/* Switch everything off. On battery this does not return. With USB connected
 * the module stays powered, so it returns and the caller must wait. */
void board_power_off(void);

/* The only button. Always FALSE while its level is not confirmed (Kconfig). */
BOOL_T board_button_pressed(void);

/* For hardware tests: electrical level, 0 = low, 1 = high, -1 = not readable. */
typedef enum { BOARD_INPUT_BUTTON = 0, BOARD_INPUT_SECOND, BOARD_INPUT_USB, BOARD_INPUT_CHARGING } BOARD_INPUT_E;
int board_input_level(BOARD_INPUT_E input);

typedef struct {
    BOOL_T   valid; /* FALSE: the voltage could not be measured */
    uint32_t mv;
    uint8_t  percent;
    BOOL_T   usb_present;
    BOOL_T   charging;
    uint32_t raw_mv; /* before the plausibility check; for calibration only */
    uint32_t pin_mean_mv;
    int32_t  pin_min_mv; /* lowest and highest raw reading: the input is noisy */
    int32_t  pin_max_mv;
} BOARD_BATTERY_T;

OPERATE_RET board_battery_read(BOARD_BATTERY_T *status);

/* ---- LED face ---- */

#define BOARD_FACE_EXPRESSIONS 6
#define BOARD_FACE_BITMAP_LEN  5

OPERATE_RET board_face_default(void);
OPERATE_RET board_face_expression(uint8_t index);
OPERATE_RET board_face_bitmap(const uint8_t bitmap[BOARD_FACE_BITMAP_LEN]);

#ifdef __cplusplus
}
#endif

#endif /* __BOARD_COM_API_H__ */
