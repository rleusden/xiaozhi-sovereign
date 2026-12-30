/* SPDX-License-Identifier: Apache-2.0 */
#include "tal_api.h"

#include "board_com_api.h"
#include "astro_app.h"
#include "astro_character.h"
#include "astro_logic.h"

static STATE_TRACK_T sg_track = {.shown = ASTRO_STATE_BOOT, .rest = ASTRO_STATE_BOOT};
static MUTEX_HANDLE  sg_lock;

static const char *const sg_names[ASTRO_STATE_NUM] = {
    "BOOT",   "NO_LICENCE", "PAIRING", "OFFLINE",     "IDLE",      "LISTEN",
    "UPLOAD", "THINK",      "SPEAK",   "LOW_BATTERY", "AUTO_OFF", "POWER_OFF",
};

OPERATE_RET astro_state_init(void)
{
    return tal_mutex_create_init(&sg_lock);
}

/* No lock: also called from the display task while it holds the screen. */
ASTRO_STATE_E astro_state_get(void)
{
    return sg_track.shown;
}

static void __show(ASTRO_STATE_E state)
{
    const CHARACTER_FACE_T *face = &g_character.state[state].face;
    switch (face->type) {
    case CHARACTER_FACE_EXPRESSION:
        board_face_expression(face->data[0]);
        break;
    case CHARACTER_FACE_BITMAP:
        board_face_bitmap(face->data);
        break;
    default:
        board_face_default();
        break;
    }
    astro_ui_set_state(state);
}

static void __set(ASTRO_STATE_E state, bool to_rest)
{
    /* Chat, network and power run in different tasks. */
    tal_mutex_lock(sg_lock);
    if (to_rest) {
        state = sg_track.rest;
    }
    if (state_track_set(&sg_track, state)) {
        ASTRO_LOG("state=%s", sg_names[state]);
        __show(state);
    }
    tal_mutex_unlock(sg_lock);
}

void astro_state_set(ASTRO_STATE_E state)
{
    __set(state, false);
}

void astro_state_rest(void)
{
    __set(ASTRO_STATE_IDLE, true);
}
