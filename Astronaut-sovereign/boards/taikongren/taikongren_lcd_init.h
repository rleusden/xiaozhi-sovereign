/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * ST7789P3 register set-up for the 240x240 round panel, in the table format of
 * TuyaOpen's ST7789 driver: { data bytes + 1, delay ms, command, data... }.
 *
 * The register values are the panel's electrical settings (porch, gate, VCOM,
 * gamma). They match what the stock device programs and Tuya's published
 * ST7789P3 example. See decision D-06 in docs/decisions.md.
 */
#ifndef TAIKONGREN_LCD_INIT_H
#define TAIKONGREN_LCD_INIT_H

#include "tdd_disp_st7789.h"

#if defined(TAIKONGREN_LCD_ROTATE_180) && (TAIKONGREN_LCD_ROTATE_180 == 1)
#define TAIKONGREN_LCD_MADCTL 0xC0
#else
#define TAIKONGREN_LCD_MADCTL 0x00
#endif

/* clang-format off */
static const uint8_t cTAIKONGREN_LCD_INIT_SEQ[] = {
    /* The SDK driver waits 100 ms after reset; the controller needs 120 ms
     * before SLPOUT, otherwise it stays asleep: picture black, memory filled. */
    1,  100, ST7789_NOP,
    1,  120, ST7789_SLPOUT,
    2,  0,   ST7789_MADCTL,    TAIKONGREN_LCD_MADCTL,
    2,  0,   ST7789_COLMOD,    0x05,                         /* RGB565 */
    6,  0,   ST7789_PORCTRL,   0x0C, 0x0C, 0x00, 0x33, 0x33,
    2,  0,   ST7789_GCTRL,     0x35,
    2,  0,   ST7789_VCOMS,     0x35,
    2,  0,   ST7789_LCMCTRL,   0x2C,
    2,  0,   ST7789_VDVVRHEN,  0x01,
    2,  0,   ST7789_VRHS,      0x13,
    2,  0,   ST7789_VDVSET,    0x20,
    2,  0,   ST7789_FRCTR2,    0x0F,
    3,  0,   ST7789_PWCTRL1,   0xA4, 0xA1,
    2,  0,   0xD6,             0xA1,
    15, 0,   ST7789_PVGAMCTRL, 0xF0, 0x00, 0x04, 0x04, 0x04, 0x05, 0x29, 0x33, 0x3E, 0x38, 0x12, 0x12, 0x28, 0x30,
    15, 0,   ST7789_NVGAMCTRL, 0xF0, 0x07, 0x0A, 0x0D, 0x0B, 0x07, 0x28, 0x33, 0x3E, 0x36, 0x14, 0x14, 0x29, 0x32,
    1,  0,   ST7789_INVON,
    1,  20,  ST7789_DISPON,
    0
};
/* clang-format on */

#endif /* TAIKONGREN_LCD_INIT_H */
