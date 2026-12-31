/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Serial test commands (UART0, 115200 baud). They only use board functions and
 * SDK drivers, so a passed test says something about the hardware mapping.
 */
#include "astro_app.h"

#if defined(ASTRO_HW_TEST) && (ASTRO_HW_TEST == 1)

#include "tal_api.h"
#include "tal_wifi.h"

#include "board_com_api.h"

#if defined(TAIKONGREN_ENABLE_AMBIENT) && (TAIKONGREN_ENABLE_AMBIENT == 1)
#include "tdl_led_manage.h"
#endif

#if defined(ASTRO_BRINGUP) && (ASTRO_BRINGUP == 1)
#if defined(ENABLE_AUDIO_CODECS) && (ENABLE_AUDIO_CODECS == 1)
#define DIAG_AUDIO 1
#include "tdl_audio_manage.h"
#endif
#if defined(ENABLE_DISPLAY) && (ENABLE_DISPLAY == 1)
#define DIAG_LCD 1
#include "tdl_display_manage.h"
#endif
#endif

static void __result(const char *what, OPERATE_RET rt)
{
    if (OPRT_OK == rt) {
        astro_console_printf("%s: sent, check the device", what);
    } else {
        astro_console_printf("%s: failed or switched off in this build (%d)", what, rt);
    }
}

/* ---- LCD (bring-up only: later the portrait screen owns the display) ---- */
#if defined(DIAG_LCD)
#define LCD_SIDE 240

static void __lcd_fill(const char *name)
{
    static TDL_DISP_HANDLE_T      lcd;
    static TDL_DISP_FRAME_BUFF_T *frame;
    const uint32_t                bytes = LCD_SIDE * LCD_SIDE * 2;
    OPERATE_RET                   rt    = OPRT_OK;

    if (NULL == lcd) {
        lcd = tdl_disp_find_dev(DISPLAY_NAME);
        if (NULL == lcd || OPRT_OK != (rt = tdl_disp_dev_open(lcd))) {
            astro_console_printf("lcd: open failed (%d)", rt);
            lcd = NULL;
            return;
        }
        tdl_disp_set_brightness(lcd, 100);
        frame = tdl_disp_create_frame_buff(DISP_FB_TP_PSRAM, bytes);
        if (frame) {
            frame->fmt    = TUYA_PIXEL_FMT_RGB565;
            frame->width  = LCD_SIDE;
            frame->height = LCD_SIDE;
        }
    }
    if (NULL == frame) {
        astro_console_printf("lcd: no memory for a frame");
        return;
    }

    uint16_t *pixel = (uint16_t *)frame->frame;
    for (int y = 0; y < LCD_SIDE; y++) {
        for (int x = 0; x < LCD_SIDE; x++) {
            uint16_t c = 0;
            if (0 == strcmp(name, "red")) {
                c = 0xF800;
            } else if (0 == strcmp(name, "green")) {
                c = 0x07E0;
            } else if (0 == strcmp(name, "blue")) {
                c = 0x001F;
            } else if (0 == strcmp(name, "white")) {
                c = 0xFFFF;
            } else if (0 == strcmp(name, "test")) {
                /* White border, red top left, green top right, blue bottom
                 * left, grey bottom right: shows offset, rotation, colours. */
                if (x < 2 || y < 2 || x >= LCD_SIDE - 2 || y >= LCD_SIDE - 2) {
                    c = 0xFFFF;
                } else if (y < LCD_SIDE / 2) {
                    c = (x < LCD_SIDE / 2) ? 0xF800 : 0x07E0;
                } else {
                    c = (x < LCD_SIDE / 2) ? 0x001F : 0x7BEF;
                }
            }
            pixel[y * LCD_SIDE + x] = c;
        }
    }
    tdl_disp_dev_rgb565_swap(pixel, LCD_SIDE * LCD_SIDE);
    rt = tdl_disp_dev_flush(lcd, frame);
    __result("lcd", rt);
}
#endif

/* ---- audio (bring-up only: later the chat components own the codec) ---- */
#if defined(DIAG_AUDIO)
#define REC_BYTES (16000 * 2 * 3) /* 3 s, 16 kHz, 16-bit mono */

static TDL_AUDIO_HANDLE_T sg_audio;
static uint8_t           *sg_record;
static volatile uint32_t  sg_record_pos = REC_BYTES;
static volatile int       sg_peak;
static volatile uint32_t  sg_first_ms, sg_last_ms, sg_gap_ms;

/* In the T5AI platform code, declared in no header. Works before opening only. */
extern void tkl_ai_disable_vendor_vad(void);

static void __mic_cb(TDL_AUDIO_FRAME_FORMAT_E type, TDL_AUDIO_STATUS_E status, uint8_t *data, uint32_t len)
{
    const int16_t *sample = (const int16_t *)data;

    (void)type;
    (void)status;
    for (uint32_t i = 0; i < len / 2; i++) {
        int value = sample[i] < 0 ? -sample[i] : sample[i];
        if (value > sg_peak) {
            sg_peak = value;
        }
    }
    if (sg_record && sg_record_pos + len <= REC_BYTES) {
        uint32_t now = (uint32_t)tal_system_get_millisecond();
        if (0 == sg_record_pos) {
            sg_first_ms = now;
            sg_gap_ms   = 0;
        } else if (now - sg_last_ms > sg_gap_ms) {
            sg_gap_ms = now - sg_last_ms;
        }
        sg_last_ms = now;
        memcpy(sg_record + sg_record_pos, data, len);
        sg_record_pos += len;
    }
}

static BOOL_T __audio_ready(void)
{
    OPERATE_RET rt;

    if (sg_audio) {
        return TRUE;
    }
    if (OPRT_OK != (rt = tdl_audio_find(AUDIO_CODEC_NAME, &sg_audio)) ||
        OPRT_OK != (rt = tdl_audio_open(sg_audio, __mic_cb))) {
        astro_console_printf("audio: open failed (%d)", rt);
        sg_audio = NULL;
        return FALSE;
    }
    tdl_audio_volume_set(sg_audio, 50);
    board_audio_opened();
    return TRUE;
}

static void __play_pcm(uint8_t *data, uint32_t len)
{
    const uint32_t chunk = 640; /* 20 ms */

    for (uint32_t pos = 0; pos + chunk <= len; pos += chunk) {
        tdl_audio_play(sg_audio, data + pos, chunk);
    }
}

static void __tone(void)
{
    /* One 1 kHz period at 16 kHz, moderate level. */
    static const int16_t wave[16] = {0, 2296, 4243, 5543, 6000, 5543, 4243, 2296, 0, -2296, -4243, -5543, -6000, -5543,
                                     -4243, -2296};
    int16_t              block[320];

    if (!__audio_ready()) {
        return;
    }
    for (int i = 0; i < 320; i++) {
        block[i] = wave[i % 16];
    }
    for (int i = 0; i < 50; i++) {
        tdl_audio_play(sg_audio, (uint8_t *)block, sizeof(block));
    }
    astro_console_printf("tone: 1 s at 1 kHz played");
}

static void __mic(void)
{
    if (!__audio_ready()) {
        return;
    }
    for (int i = 0; i < 10; i++) {
        sg_peak = 0;
        tal_system_sleep(500);
        astro_console_printf("mic peak %5d of 32767", sg_peak);
    }
}

/* "full" switches the chip's voice detector off: it passes no data on in
 * silence, so a normal recording is shorter than the time that has passed. */
static void __loop(const char *arg)
{
    if (0 == strcmp(arg, "full")) {
        if (sg_audio) {
            astro_console_printf("loop: restart the device first, then type hw loop full");
            return;
        }
        tkl_ai_disable_vendor_vad();
    }
    if (!__audio_ready()) {
        return;
    }
    if (NULL == sg_record && NULL == (sg_record = tal_psram_malloc(REC_BYTES))) {
        astro_console_printf("loop: no memory");
        return;
    }
    memset(sg_record, 0, REC_BYTES);
    astro_console_printf("loop: speak now, 3 s");
    uint32_t start = (uint32_t)tal_system_get_millisecond();
    sg_record_pos  = 0;
    tal_system_sleep(3300);
    uint32_t bytes = sg_record_pos;
    sg_record_pos  = REC_BYTES; /* stop recording before playback */
    astro_console_printf("loop: %u of %u bytes = %u ms of sound", bytes, REC_BYTES, bytes / 32);
    if (bytes > 0) {
        astro_console_printf("loop: first data after %u ms, last after %u ms, longest gap %u ms", sg_first_ms - start,
                              sg_last_ms - start, sg_gap_ms);
    }
    __play_pcm(sg_record, bytes);
}
#endif

/* ---- commands ---- */

static void __face(const char *arg)
{
    static const uint8_t all_on[BOARD_FACE_BITMAP_LEN] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t row[BOARD_FACE_BITMAP_LEN]    = {0xFF, 0, 0, 0, 0};
    static const uint8_t bit[BOARD_FACE_BITMAP_LEN]    = {0x01, 0x01, 0x01, 0x01, 0x01};
    static const uint8_t none[BOARD_FACE_BITMAP_LEN]   = {0};

    if (0 == strcmp(arg, "default")) {
        __result("face", board_face_default());
    } else if (0 == strcmp(arg, "on")) {
        __result("face", board_face_bitmap(all_on));
    } else if (0 == strcmp(arg, "off")) {
        __result("face", board_face_bitmap(none));
    } else if (0 == strcmp(arg, "byte0")) {
        __result("face", board_face_bitmap(row));
    } else if (0 == strcmp(arg, "bit0")) {
        __result("face", board_face_bitmap(bit));
    } else if (arg[0] >= '0' && arg[0] < '0' + BOARD_FACE_EXPRESSIONS && '\0' == arg[1]) {
        __result("face", board_face_expression((uint8_t)(arg[0] - '0')));
    } else {
        astro_console_printf("face: use 0..5, default, on, off, byte0 or bit0");
    }
}

static void __ambient(const char *arg)
{
#if defined(TAIKONGREN_ENABLE_AMBIENT) && (TAIKONGREN_ENABLE_AMBIENT == 1)
    static BOOL_T    opened = FALSE;
    TDL_LED_HANDLE_T led    = tdl_led_find_dev(LED_NAME);

    if (led && !opened) {
        opened = (OPRT_OK == tdl_led_open(led));
    }
    __result("light", led ? tdl_led_set_status(led, 0 == strcmp(arg, "on") ? TDL_LED_ON : TDL_LED_OFF)
                          : OPRT_NOT_FOUND);
#else
    (void)arg;
    __result("light", OPRT_NOT_SUPPORTED);
#endif
}

static void __battery(void)
{
    BOARD_BATTERY_T b;
    OPERATE_RET     rt = board_battery_read(&b);

    if (OPRT_OK != rt) {
        __result("batt", rt);
        return;
    }
    astro_console_printf("batt: P22=%d P23=%d (levels), so usb=%d charging=%d", board_input_level(BOARD_INPUT_USB),
                          board_input_level(BOARD_INPUT_CHARGING), b.usb_present, b.charging);
    astro_console_printf("batt: pin mean=%u mV, range %d..%d", b.pin_mean_mv, b.pin_min_mv, b.pin_max_mv);
    if (b.valid) {
        astro_console_printf("batt: battery=%u mV, %u%% (not calibrated)", b.mv, b.percent);
    } else {
        astro_console_printf("batt: scaled=%u mV, refused as implausible", b.raw_mv);
    }
    astro_console_write("batt: factor = multimeter mV / pin mean (assumed 4.631)");
}

static void __wifi_event(WF_EVENT_E event, void *arg)
{
    (void)event;
    (void)arg;
}

/* Radio check without credentials: does the antenna receive anything? */
static void __wifi(const char *ssid)
{
    static BOOL_T ready = FALSE;
    AP_IF_S      *list  = NULL;
    uint32_t      count = 0;
    int           best  = -127;

    if (!ready) {
        ready = (OPRT_OK == tal_wifi_init(__wifi_event) && OPRT_OK == tal_wifi_set_work_mode(WWM_STATION));
    }
    OPERATE_RET rt = tal_wifi_all_ap_scan(&list, &count);
    if (OPRT_OK != rt) {
        astro_console_printf("wifi: scan failed (%d)", rt);
        return;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (list[i].rssi > best) {
            best = list[i].rssi;
        }
        if (ssid[0] && 0 == strcmp(ssid, (const char *)list[i].ssid)) {
            astro_console_printf("wifi: your network: %d dBm, channel %d", list[i].rssi, list[i].channel);
        }
    }
    astro_console_printf("wifi: %u networks, strongest %d dBm", count, best);
    tal_wifi_release_ap(list);
}

static void __keys(void)
{
    int last = -2;

    astro_console_printf("keys: levels, 0 = low, 1 = high. Press the button, 10 s");
    for (int i = 0; i < 200; i++) {
        int button = board_input_level(BOARD_INPUT_BUTTON);
        int second = board_input_level(BOARD_INPUT_SECOND);
        if (button * 4 + second != last) {
            astro_console_printf("keys: P9=%d P13=%d", button, second);
            last = button * 4 + second;
        }
        tal_system_sleep(50);
    }
    astro_console_printf("keys: done");
}

static void __cmd_hw(int argc, char *argv[])
{
    const char *test = argc > 1 ? argv[1] : "";
    const char *arg  = argc > 2 ? argv[2] : "";

    if (0 == strcmp(test, "batt")) {
        __battery();
    } else if (0 == strcmp(test, "keys")) {
        __keys();
    } else if (0 == strcmp(test, "face")) {
        __face(arg);
    } else if (0 == strcmp(test, "light")) {
        __ambient(arg);
    } else if (0 == strcmp(test, "wifi")) {
        __wifi(arg);
    } else if (0 == strcmp(test, "off")) {
        astro_power_off("command");
#if defined(DIAG_LCD)
    } else if (0 == strcmp(test, "lcd")) {
        __lcd_fill(arg);
#endif
#if defined(DIAG_AUDIO)
    } else if (0 == strcmp(test, "tone")) {
        __tone();
    } else if (0 == strcmp(test, "mic")) {
        __mic();
    } else if (0 == strcmp(test, "loop")) {
        __loop(arg);
#endif
    } else {
        astro_console_printf("hw batt | keys | off | wifi [network name]");
        astro_console_printf("hw face 0..5|default|on|off|byte0|bit0");
        astro_console_printf("hw light on|off");
#if defined(DIAG_LCD)
        astro_console_printf("hw lcd test|red|green|blue|white|black");
#endif
#if defined(DIAG_AUDIO)
        astro_console_printf("hw tone | mic | loop | loop full");
#endif
    }
}

#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)
static void __cmd_talk(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    if (!astro_chat_online()) {
        astro_console_printf("talk: not online yet (%s)", net_stage_name(astro_net_stage()));
        return;
    }
    astro_power_activity();
    astro_chat_press();
    astro_console_write("talk: speak now");
}

static void __cmd_net(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    astro_console_printf("net: %s", net_stage_name(astro_net_stage()));
}

static void __cmd_unpair(int argc, char *argv[])
{
    if (argc != 2 || strcmp(argv[1], "yes")) {
        astro_console_write("Removes pairing and Wi-Fi settings. To confirm: unpair yes");
        return;
    }
    astro_console_write("unpair: requested, the device restarts");
    astro_net_unpair();
}
#endif

void astro_diag_init(void)
{
    static const ASTRO_COMMAND_T commands[] = {
        {"hw", "hw           hardware tests, type hw for the list", __cmd_hw},
#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)
        {"talk", "talk         start listening, like the button", __cmd_talk},
        {"net", "net          where the connection stops", __cmd_net},
        {"unpair", "unpair yes   remove pairing and Wi-Fi settings", __cmd_unpair},
#endif
    };
    astro_console_register(commands, sizeof(commands) / sizeof(commands[0]));
}

#endif /* ASTRO_HW_TEST */
