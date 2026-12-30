/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Pin map of PCB "taikongren_20260331_V1.2" (A53M AI Astronaut).
 *
 * [C] confirmed: the stock V2.0.6 firmware uses the pin for this function.
 * [P] probable : follows from elimination or platform defaults.
 * [U] unknown  : the stock firmware drives the pin, its role is not known.
 * None of these pins has been measured on the board yet. See docs/hardware.md.
 */
#ifndef A53M_PINS_H
#define A53M_PINS_H

#include "tuya_cloud_types.h"

/* Power */
#define A53M_PIN_POWER_LATCH  TUYA_GPIO_NUM_8  /* [C] high = stay powered */
#define A53M_PIN_BUTTON       TUYA_GPIO_NUM_9  /* [C] pin; level: see A53M_BUTTON_* in Kconfig */
#define A53M_PIN_AUX_A        TUYA_GPIO_NUM_12 /* [U] high from start */
#define A53M_PIN_AUX_B        TUYA_GPIO_NUM_20 /* [U] high while active */

/* The device has one button. The stock firmware also reads P13 as a talk key;
 * whether that input is connected is not known. It is only shown by 'hw keys'. */
#define A53M_PIN_SECOND_INPUT TUYA_GPIO_NUM_13 /* [C] active low, [U] connection */

/* LCD on SPI0. SCK, CS and MOSI are the platform defaults of SPI0. */
#define A53M_LCD_SPI_PORT     TUYA_SPI_NUM_0   /* [C] */
#define A53M_PIN_LCD_CS       TUYA_GPIO_NUM_15 /* [P]  (SCK P14, MOSI P16) */
#define A53M_PIN_LCD_DC       TUYA_GPIO_NUM_17 /* [C] */
#define A53M_PIN_LCD_RST      TUYA_GPIO_NUM_46 /* [C] active low */
#define A53M_PIN_LCD_BL       TUYA_GPIO_NUM_34 /* [C] active high */

/* LED face: UART2, platform default pins RX P30, TX P31 [P] */
#define A53M_FACE_UART        TUYA_UART_NUM_2  /* [C] */
#define A53M_FACE_BAUD        9600             /* [C] */

/* Ambient lights on P24. P24 is PWM4 of the chip, which TuyaOpen calls channel
 * 1 (channel 4 is P36). The stock log confirms "PWM(ch=1, pin=24)". */
#define A53M_AMBIENT_PWM      TUYA_PWM_NUM_1   /* [C] pin, [P] function */

/* Audio */
#define A53M_PIN_AMP_ENABLE   TUYA_GPIO_NUM_40 /* [C] high = on */

/* Battery */
#define A53M_BATTERY_ADC_CH   6                /* [C] P21 */
#define A53M_PIN_USB_DETECT   TUYA_GPIO_NUM_22 /* [C] high = USB present */
#define A53M_PIN_CHARGING     TUYA_GPIO_NUM_23 /* [C] low = charging */

#endif /* A53M_PINS_H */
