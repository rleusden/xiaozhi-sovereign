/*
 * SPDX-License-Identifier: Apache-2.0
 * Local sounds from the character pack.
 */
#include "tal_api.h"

#include "astro_app.h"

#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)

#include "ai_audio_player.h"

#include "astro_character.h"

static OPERATE_RET __alert_cb(AI_AUDIO_ALERT_TYPE_E type)
{
    switch (type) {
    case AI_AUDIO_ALERT_NETWORK_CFG:
        astro_sound_play(ASTRO_SOUND_PAIRING);
        break;
    case AI_AUDIO_ALERT_NETWORK_CONNECTED:
        astro_sound_play(ASTRO_SOUND_ONLINE);
        break;
    case AI_AUDIO_ALERT_BATTERY_LOW:
        astro_sound_play(ASTRO_SOUND_LOW_BATTERY);
        break;
    default:
        PR_DEBUG("alert %d has no sound", type);
        break;
    }
    return OPRT_OK;
}

OPERATE_RET astro_sound_init(void)
{
    return ai_audio_player_reg_alert_cb(__alert_cb);
}

void astro_sound_play(ASTRO_SOUND_E sound)
{
    if ((unsigned)sound >= ASTRO_SOUND_NUM || NULL == g_character.sound[sound].data) {
        return;
    }
    OPERATE_RET rt = ai_audio_play_data(AI_AUDIO_CODEC_MP3, (uint8_t *)g_character.sound[sound].data,
                                        g_character.sound[sound].size);
    if (OPRT_OK != rt) {
        PR_ERR("sound %d failed: %d", sound, rt);
    }
}

void astro_sound_wait(uint32_t timeout_ms)
{
    uint32_t waited = 200;

    tal_system_sleep(200); /* let playback start */
    while (waited < timeout_ms && ai_audio_player_is_playing()) {
        tal_system_sleep(50);
        waited += 50;
    }
}

#else

OPERATE_RET astro_sound_init(void)
{
    return OPRT_OK;
}

void astro_sound_play(ASTRO_SOUND_E sound)
{
    (void)sound;
}

void astro_sound_wait(uint32_t timeout_ms)
{
    (void)timeout_ms;
}

#endif
