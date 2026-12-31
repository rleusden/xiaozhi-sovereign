/* SPDX-License-Identifier: Apache-2.0 */
#ifndef ASTRO_APP_H
#define ASTRO_APP_H

#include "tuya_cloud_types.h"
#include "cJSON.h"
#include "tuya_iot.h"

#include "board_com_api.h"
#include "astro_logic.h"
#include "astro_types.h"

/* t = milliseconds since start. The clock in the SDK's own prefix jumps when
 * the time is set, so it cannot be used to measure anything. */
#define ASTRO_LOG(format, ...)                                                                                        \
    PR_NOTICE("[ASTRO] t=%lu " format, (unsigned long)tal_system_get_millisecond(), ##__VA_ARGS__)
#define ASTRO_ERR(format, ...)                                                                                        \
    PR_ERR("[ASTRO] t=%lu " format, (unsigned long)tal_system_get_millisecond(), ##__VA_ARGS__)

/* astro_auth.c: licence handling, key-value storage only */
OPERATE_RET astro_auth_init(void);
OPERATE_RET astro_auth_read(tuya_iot_license_t *licence);

/* astro_ui.c */
OPERATE_RET astro_ui_register(void);
void        astro_ui_set_state(ASTRO_STATE_E state);
void        astro_ui_set_online(BOOL_T online);

/* astro_sound.c */
OPERATE_RET astro_sound_init(void);
void        astro_sound_play(ASTRO_SOUND_E sound);
void        astro_sound_wait(uint32_t timeout_ms);

/* astro_power.c */
OPERATE_RET astro_power_init(void);
void        astro_power_off(const char *reason);
void        astro_power_activity(void); /* somebody uses the device */

/* astro_state.c: one place that updates screen and LED face together */
OPERATE_RET    astro_state_init(void);
void           astro_state_set(ASTRO_STATE_E state);
void           astro_state_rest(void); /* back to idle, offline or pairing */
ASTRO_STATE_E astro_state_get(void);

/* astro_chat.c */
OPERATE_RET astro_chat_init(void);
BOOL_T      astro_chat_online(void);
void        astro_chat_set_online(BOOL_T online);
void        astro_chat_press(void); /* short press: talk, or interrupt and talk */
void        astro_chat_end(void);   /* close the conversation, microphone off */

/* astro_main.c */
void astro_cloud_unpair(void);

/* astro_update.c: updates are installed only after approval */
void astro_update_init(void);
bool astro_update_approve(const cJSON *upgrade);

/* astro_dp.c: battery and charge status in the app */
void astro_dp_battery(int percent, int charge); /* percent -1: unknown */
void astro_dp_poll(BOOL_T online); /* from the network task, every second */

/* astro_net.c: where the connection stops, and recovery of a failed pairing */
OPERATE_RET astro_net_init(void);
BOOL_T      astro_net_ble_only(void); /* test images only */
void        astro_net_commands(void); /* test images only */
void        astro_net_activated(BOOL_T activated);
void        astro_net_pairing_started(void); /* the app has sent the credentials */
NET_STAGE_E astro_net_stage(void);
void        astro_net_unpair(void);

/* astro_console.c: UART0 */
typedef struct {
    const char *name;
    const char *help;
    void (*run)(int argc, char *argv[]);
} ASTRO_COMMAND_T;

OPERATE_RET astro_console_init(void);
void        astro_console_register(const ASTRO_COMMAND_T *commands, size_t count);
void        astro_console_write(const char *line);
void        astro_console_printf(const char *format, ...);

/* astro_petra.c: only in builds with ASTRO_PETRA */
#if defined(ASTRO_PETRA) && (ASTRO_PETRA == 1)
OPERATE_RET astro_petra_init(void);
void        astro_petra_request(const char *json, size_t length, bool too_long);
void        astro_petra_answer(const char *text, size_t length, bool end);
void        astro_petra_speech(bool open);
void        astro_petra_button(void);
#endif

/* astro_diag.c: only in builds with ASTRO_HW_TEST */
#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)
void astro_diag_init(void);
#endif

#endif /* ASTRO_APP_H */
