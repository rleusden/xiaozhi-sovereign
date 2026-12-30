/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Portrait screen: full image, a coloured ring for the state, one status line
 * and a dot when the device is offline. All content comes from g_character.
 */
#include "tal_api.h"

#include "astro_app.h"

#if defined(ENABLE_COMP_AI_DISPLAY) && (ENABLE_COMP_AI_DISPLAY == 1) && defined(ENABLE_AI_CHAT_CUSTOM_UI) &&          \
    (ENABLE_AI_CHAT_CUSTOM_UI == 1)

#include "ai_ui_icon_font.h"
#include "ai_ui_manage.h"
#include "lv_vendor.h"
#include "lvgl.h"

#include "astro_character.h"
#include "astro_logic.h"

#define RING_WIDTH       6
#define STATUS_WIDTH     170 /* fits inside the circle at this height */
#define STATUS_BOTTOM    26
#define STATUS_TEXT_MAX  64

static lv_image_dsc_t sg_portrait;
static lv_obj_t      *sg_ring;
static lv_obj_t      *sg_status;
static lv_obj_t      *sg_offline_dot;
static bool           sg_ready = false;

/* Call with the display lock held. */
static void __set_status_text(const char *text)
{
    char shown[STATUS_TEXT_MAX];

    text_for_display(text, shown, sizeof(shown));
    lv_label_set_text(sg_status, shown);
    if (shown[0]) {
        lv_obj_remove_flag(sg_status, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(sg_status, LV_OBJ_FLAG_HIDDEN);
    }
}

static OPERATE_RET __ui_init(void)
{
    lv_vendor_init(DISPLAY_NAME);
    lv_vendor_start(5, 1024 * 8);

    lv_vendor_disp_lock();
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    if (g_character.portrait) {
        sg_portrait.header.magic  = LV_IMAGE_HEADER_MAGIC;
        sg_portrait.header.cf     = LV_COLOR_FORMAT_RGB565;
        sg_portrait.header.w      = g_character.portrait_width;
        sg_portrait.header.h      = g_character.portrait_height;
        sg_portrait.header.stride = g_character.portrait_width * 2;
        sg_portrait.data_size     = (uint32_t)g_character.portrait_width * g_character.portrait_height * 2;
        sg_portrait.data          = g_character.portrait;

        lv_obj_t *image = lv_image_create(screen);
        lv_image_set_src(image, &sg_portrait);
        lv_obj_center(image);
    }

    sg_ring = lv_obj_create(screen);
    lv_obj_remove_flag(sg_ring, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(sg_ring, LV_HOR_RES, LV_VER_RES);
    lv_obj_center(sg_ring);
    lv_obj_set_style_radius(sg_ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(sg_ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sg_ring, RING_WIDTH, 0);

    sg_status = lv_label_create(screen);
    lv_obj_set_style_text_font(sg_status, ai_ui_get_text_font(), 0);
    lv_obj_set_style_text_color(sg_status, lv_color_white(), 0);
    lv_obj_set_style_text_align(sg_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(sg_status, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(sg_status, LV_OPA_60, 0);
    lv_obj_set_style_radius(sg_status, 10, 0);
    lv_obj_set_style_pad_hor(sg_status, 10, 0);
    lv_obj_set_style_pad_ver(sg_status, 3, 0);
    lv_obj_set_style_max_width(sg_status, STATUS_WIDTH, 0);
    lv_obj_align(sg_status, LV_ALIGN_BOTTOM_MID, 0, -STATUS_BOTTOM);

    sg_offline_dot = lv_obj_create(screen);
    lv_obj_set_size(sg_offline_dot, 12, 12);
    lv_obj_set_style_radius(sg_offline_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(sg_offline_dot, 0, 0);
    lv_obj_set_style_bg_color(sg_offline_dot, lv_color_hex(0xE53935), 0);
    lv_obj_align(sg_offline_dot, LV_ALIGN_TOP_MID, 0, 14);

    sg_ready = true;
    lv_vendor_disp_unlock();

    astro_ui_set_state(astro_state_get());
    return OPRT_OK;
}

void astro_ui_set_state(ASTRO_STATE_E state)
{
    if (!sg_ready) {
        return;
    }
    lv_vendor_disp_lock();
    lv_obj_set_style_border_color(sg_ring, lv_color_hex(g_character.state[state].ring_color), 0);
    __set_status_text(g_character.state[state].text);
    lv_vendor_disp_unlock();
}

void astro_ui_set_online(BOOL_T online)
{
    if (!sg_ready) {
        return;
    }
    lv_vendor_disp_lock();
    if (online) {
        lv_obj_add_flag(sg_offline_dot, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(sg_offline_dot, LV_OBJ_FLAG_HIDDEN);
    }
    lv_vendor_disp_unlock();
}

OPERATE_RET astro_ui_register(void)
{
    /* Status and network texts from the SDK are ignored on purpose: the
     * application drives the screen through astro_state_set(). */
    static AI_UI_INTFS_T intfs = {.disp_init = __ui_init};

    return ai_ui_register(&intfs);
}

#else /* no portrait screen in this build */

OPERATE_RET astro_ui_register(void)
{
    return OPRT_OK;
}

void astro_ui_set_state(ASTRO_STATE_E state)
{
    (void)state;
}

void astro_ui_set_online(BOOL_T online)
{
    (void)online;
}

#endif
