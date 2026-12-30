/*
 * SPDX-License-Identifier: Apache-2.0
 * Shared types without SDK dependencies.
 */
#ifndef ASTRO_TYPES_H
#define ASTRO_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    ASTRO_STATE_BOOT = 0,
    ASTRO_STATE_NO_LICENCE,
    ASTRO_STATE_PAIRING,
    ASTRO_STATE_OFFLINE,
    ASTRO_STATE_IDLE,
    ASTRO_STATE_LISTEN,
    ASTRO_STATE_UPLOAD,
    ASTRO_STATE_THINK,
    ASTRO_STATE_SPEAK,
    ASTRO_STATE_LOW_BATTERY,
    ASTRO_STATE_AUTO_OFF, /* warning: will switch off soon */
    ASTRO_STATE_POWER_OFF,
    ASTRO_STATE_NUM,
} ASTRO_STATE_E;

typedef enum {
    ASTRO_SOUND_STARTUP = 0,
    ASTRO_SOUND_SHUTDOWN,
    ASTRO_SOUND_PAIRING,
    ASTRO_SOUND_ONLINE,
    ASTRO_SOUND_LOW_BATTERY,
    ASTRO_SOUND_AUTO_OFF,
    ASTRO_SOUND_NUM,
} ASTRO_SOUND_E;

#endif /* ASTRO_TYPES_H */
