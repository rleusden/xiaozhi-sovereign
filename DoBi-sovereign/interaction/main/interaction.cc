#include "sdkconfig.h"
#if !defined(CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG) || !CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
#error "DoBi requires primary USB Serial/JTAG console. GPIO20/21 are power pins."
#endif
#include <cstdio>
#include <cmath>
#include <algorithm>
#include "config.h"
#include "es8311_audio_codec.h"
#include "behavior.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include <atomic>
#include <cstring>

#include "led_strip.h"

static_assert(CONFIG_IDF_TARGET_ESP32C3);
static_assert(AUDIO_INPUT_SAMPLE_RATE == AUDIO_OUTPUT_SAMPLE_RATE);
static_assert(AUDIO_CODEC_ES8311_ADDR * 2 == ES8311_CODEC_DEFAULT_ADDR);
static i2c_master_bus_handle_t bus;
static void wait_ms(int ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

static bool i2c_ok(const char* step, esp_err_t err) {
    if (err == ESP_OK) return true;
    printf("I2C %s failed: %s\n", step, esp_err_to_name(err));
    return false;
}

static bool identify() {
    if (!bus) {
        i2c_master_bus_config_t b{};
        b.i2c_port = AUDIO_CODEC_I2C_PORT;
        b.sda_io_num = AUDIO_CODEC_I2C_SDA_PIN;
        b.scl_io_num = AUDIO_CODEC_I2C_SCL_PIN;
        b.clk_source = I2C_CLK_SRC_DEFAULT;
        b.glitch_ignore_cnt = 7;
        b.flags.enable_internal_pullup = true;
        i2c_master_bus_handle_t candidate = nullptr;
        if (!i2c_ok("init", i2c_new_master_bus(&b, &candidate))) return false;
        bus = candidate;
    }
    if (!i2c_ok("ES8311 probe", i2c_master_probe(bus, AUDIO_CODEC_ES8311_ADDR, 60))) return false;
    i2c_device_config_t cfg{};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = AUDIO_CODEC_ES8311_ADDR;
    cfg.scl_speed_hz = 100000;
    i2c_master_dev_handle_t dev;
    if (!i2c_ok("add", i2c_master_bus_add_device(bus,&cfg,&dev))) return false;
    bool complete = true;
    unsigned id=0;
    for (uint8_t reg : {0xfd,0xfe}) {
        uint8_t value=0;
        auto err=i2c_master_transmit_receive(dev,&reg,1,&value,1,100);
        if(err!=ESP_OK) { printf("ID read %s\n",esp_err_to_name(err)); complete=false; break; }
        id=(id<<8)|value;
    }
    if (!i2c_ok("remove", i2c_master_bus_rm_device(dev)) || !complete) return false;
    if (id != 0x8311) printf("ID=%04x expected 8311\n",id);
    return id==0x8311;
}

static void hold_power() {
    // Preload output before switching the pad to GPIO output.
    ESP_ERROR_CHECK(gpio_set_level(POWER_LATCH_GPIO, POWER_LATCH_ON));
    gpio_config_t latch{};
    latch.pin_bit_mask = 1ULL << POWER_LATCH_GPIO;
    latch.mode = GPIO_MODE_OUTPUT;
    latch.pull_up_en = GPIO_PULLUP_DISABLE;
    latch.pull_down_en = GPIO_PULLDOWN_DISABLE;
    latch.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&latch));
    ESP_ERROR_CHECK(gpio_set_level(POWER_LATCH_GPIO, POWER_LATCH_ON));

    gpio_config_t key{};
    key.pin_bit_mask = 1ULL << POWER_KEY_GPIO;
    key.mode = GPIO_MODE_INPUT;
    key.pull_up_en = GPIO_PULLUP_DISABLE;
    key.pull_down_en = GPIO_PULLDOWN_DISABLE;
    key.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&key));
}

static void show(Eyes color) {
    static led_strip_handle_t strip;
    if(!strip) {
        led_strip_config_t c{};
        c.strip_gpio_num=BUILTIN_LED_GPIO;
        c.max_leds=BUILTIN_LED_NUM;
        c.led_model=LED_MODEL_WS2812;
        c.color_component_format=LED_STRIP_COLOR_COMPONENT_FMT_GRB;
        led_strip_rmt_config_t r{};
        r.clk_src=RMT_CLK_SRC_DEFAULT;
        r.resolution_hz=10000000;
        ESP_ERROR_CHECK(led_strip_new_rmt_device(&c,&r,&strip));
    }
    static_assert(BUILTIN_LED_NUM == 4);
    for (auto eye : {right_eye, left_eye}) {
        for (int j = 0; j < 2; ++j) {
            ESP_ERROR_CHECK(led_strip_set_pixel(strip, eye[j], (color == Eyes::red || color == Eyes::release_key) ? 12 : 0,
                            color == Eyes::green ? 12 : 0, (color == Eyes::blue || color == Eyes::release_key) ? 12 : 0));
        }
    }
    ESP_ERROR_CHECK(led_strip_refresh(strip));
}

struct Clip { const int16_t *data; size_t length; };
#include "prompts.h"
static std::atomic<bool> online{false};
static std::atomic<bool> connecting{false};
static int64_t now_ms() { return esp_timer_get_time() / 1000; }

static void network_event(void*, esp_event_base_t base, int32_t id, void*) {
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        online = true;
        connecting = false;
    } else {
        online = false;
        connecting = false;
    }
}

static void start_wifi() {
    // Wi-Fi driver uses RAM. Persist only verified credentials in our own namespace.
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_netif_create_default_wifi_sta() ? ESP_OK : ESP_FAIL);
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wmissing-field-initializers"
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    #pragma GCC diagnostic pop
    init.nvs_enable = 0;
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, network_event, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, network_event, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, network_event, nullptr));
    ESP_ERROR_CHECK(esp_wifi_start());
}

static int volume = 50;
static Button key;
static Hold hold;
static LocalLimits limits;
static bool manual_pending = false;
static void speak(bool connected, bool bedtime = false, bool manual = false);
static void await_release() {
    ReleaseGate gate;
    while (!gate.ready(gpio_get_level(POWER_KEY_GPIO) == 0, now_ms())) wait_ms(10);
}

[[noreturn]] static void power_off(bool manual = false) {
    // Stay latched during shutdown. Never return to the idle LED loop.
    gpio_set_level(AUDIO_CODEC_PA_PIN, 0);
    if (manual) {
        show(Eyes::release_key);
        puts("OFF requested: release GPIO20");
        esp_wifi_stop();
        await_release();
        speak(false, false, true);
        if (gpio_get_level(POWER_KEY_GPIO) == 0) show(Eyes::release_key);
    } else {
        show(Eyes::dark);
    }
    await_release();
    show(Eyes::dark);
    puts("OFF: GPIO20 released for 300 ms, dropping GPIO21");
    ESP_ERROR_CHECK(gpio_set_level(POWER_LATCH_GPIO, 0));
    wait_ms(2000);
    puts("OFF: CPU still powered after 2 seconds (USB or latch)");
    for (;;) wait_ms(1000);
}
static bool poll_key() {
    const auto ms = now_ms();
    bool down = gpio_get_level(POWER_KEY_GPIO) == 0;
    bool released = key.released(down, ms);
    if (hold.shutdown(key.stable, ms) && down) manual_pending = true;
    return released;
}

static void menu() {
    printf("\nDoBi interaction 0.5.5 | WiFi %s | volume %d\n",
           online.load() ? "online" : "offline", volume);
    puts("w WiFi instellen | ? menu | +/- volume | h melding | m microfoon 3s");
    puts("a tijdelijk wifi-portaal | f vergeet wifi | g gatewaytest | v gesprek");
    puts("Aan/uit 5 s vasthouden, loslaten bij paarse ogen.");
}

// The codec driver stops both channels on close. Restore the same I2S
// state as on first open before the driver's reconfiguration sequence.
class PromptCodec : public Es8311AudioCodec {
public:
    using Es8311AudioCodec::Es8311AudioCodec;
    bool resume() {
        auto tx = i2s_channel_enable(tx_handle_);
        auto rx = i2s_channel_enable(rx_handle_);
        if ((tx == ESP_OK || tx == ESP_ERR_INVALID_STATE) &&
            (rx == ESP_OK || rx == ESP_ERR_INVALID_STATE)) return true;
        printf("I2S resume TX %s RX %s\n", esp_err_to_name(tx), esp_err_to_name(rx));
        if (tx == ESP_OK) i2s_channel_disable(tx_handle_);
        if (rx == ESP_OK) i2s_channel_disable(rx_handle_);
        return false;
    }
};
static PromptCodec *codec;
static bool init_audio() {
    if (codec) return codec->resume();
    if (!identify()) return false;
    ESP_ERROR_CHECK(gpio_set_level(AUDIO_CODEC_PA_PIN, 0));
    ESP_ERROR_CHECK(gpio_set_direction(AUDIO_CODEC_PA_PIN, GPIO_MODE_OUTPUT));
    codec = new PromptCodec(bus, AUDIO_CODEC_I2C_PORT,
        AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
        AUDIO_I2S_GPIO_MCLK, AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS,
        AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN, GPIO_NUM_NC,
        ES8311_CODEC_DEFAULT_ADDR, AUDIO_CODEC_USE_MCLK, AUDIO_CODEC_PA_INVERTED);
    codec->SetOutputVolume(volume);
    return true;
}

static void speak(bool connected, bool bedtime, bool manual) {
    const bool closing = bedtime || manual;
    puts(manual ? "Fijn dat je er was. Tot de volgende keer!" : bedtime ? "Ik ben moe. Ik ga even slapen." :
        (connected ? "Hallo, ik ben Handige Harry, jouw virtuele maatje." : "Configureer de WiFi"));
    Clip clip = manual ? prompt_power_off : bedtime ? prompt_shutdown : (connected ? prompt_greeting : prompt_wifi);
    if (!clip.length) { puts("Missing local WAV"); return; }
    if (!init_audio()) return;
    codec->EnableOutput(true);
    if (!codec->output_enabled()) return;
    show(eyes(connected, Activity::speaking, 0));
    ESP_ERROR_CHECK(gpio_set_level(AUDIO_CODEC_PA_PIN, 1));
    wait_ms(50);
    std::vector<int16_t> block(480);
    for (size_t pos = 0; pos < clip.length; pos += 480) {
        block.resize(std::min<size_t>(480, clip.length - pos));
        std::copy_n(clip.data + pos, block.size(), block.begin());
        if (!closing && limits.due(now_ms()) != Limit::none) break;
        if (!closing) { poll_key(); if (manual_pending) break; }
        codec->OutputData(block);
    }
    wait_ms(100);
    ESP_ERROR_CHECK(gpio_set_level(AUDIO_CODEC_PA_PIN, 0));
    codec->EnableOutput(false);
}

static void listen() {
    if (!init_audio()) return;
    codec->EnableInput(true);
    if (!codec->input_enabled()) return;
    show(eyes(online.load(), Activity::listening, 0));
    std::vector<int16_t> block(480);
    for (int i = 0; i < 150; ++i) {
        if (limits.due(now_ms()) != Limit::none) break;
        poll_key();
        if (manual_pending) break;
        codec->InputData(block);
    }
    codec->EnableInput(false);
}

#include "gateway.hpp"
#include "portal.hpp"
#include "storage.hpp"
#include "esp_netif_sntp.h"
static bool clock_started;
static void check_clock() {
    if (!clock_started) {
        esp_sntp_config_t cfg=ESP_NETIF_SNTP_DEFAULT_CONFIG(time_server);
        clock_started=esp_netif_sntp_init(&cfg)==ESP_OK;
        puts(clock_started ? "SNTP started" : "SNTP unavailable");
    }
}
// USB console only. Read two lines without printing their contents.
struct Setup {
    wifi_config_t config{};
    int field = 0;
    size_t count = 0;
    bool configured = false;
    bool pending = false;
    void disconnect() {
        esp_wifi_disconnect();
        online = false;
        connecting = false;
        configured = pending = false;
        reset();
    }
    void apply(wifi_config_t& cfg, bool save) {
        configured = esp_wifi_set_config(WIFI_IF_STA,&cfg)==ESP_OK;
        pending = save && configured;
        puts(configured ? "WiFi verbinden..." : "WiFi geweigerd. Typ w.");
    }
    void restore() {
        wifi_config_t cfg{};
        if (stored(&cfg,false)) { puts("WiFi NVS loaded"); apply(cfg,false); }
        else puts("WiFi NVS missing or unreadable");
    }
    void reset() {
        config = {};
        count = 0;
        field = 0;
    }
    void begin() {
        disconnect();
        field = 1;
        puts("WiFi instellen (opslag na DHCP) | ESC annuleert | SSID + Enter:");
    }
    void feed(int ch) {
        if (ch == 27) { reset(); restore(); menu(); return; }
        auto dest = field == 1 ? config.sta.ssid : config.sta.password;
        if (ch == 8 || ch == 127) { if (count && --count < (field == 1 ? 32U : 63U)) dest[count] = 0; return; }
        if (ch == '\r' || ch == '\n') {
            if (!count) return;
            if (field == 1 && count > 32) { puts("Invalid SSID length"); count = 0; config = {}; return; }
            if (field == 1) { field = 2; count = 0; puts("WPA2-wachtwoord + Enter (invoer verborgen):"); return; }
            if (count < 8 || count > 63) { puts("Invalid password length"); reset(); return; }
            config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
            apply(config,true);
            reset();
        } else if (ch >= 32) {
            if (count < (field == 1 ? 32U : 63U)) dest[count] = ch;
            ++count;
        }
    }
};

extern "C" void app_main() {
    hold_power();
    printf("BOOT DoBi 0.5.5 reset=%d\n", static_cast<int>(esp_reset_reason()));
    setvbuf(stdin, nullptr, _IONBF, 0);
    show(Eyes::blue);
    start_wifi();
    menu();
    int64_t reminder = now_ms() + 10000;
    bool previous = false;
    bool armed = gpio_get_level(POWER_KEY_GPIO) != 0;
    Setup setup;
    setup.restore();
    bool clock_reported=false;
    uint8_t mac[6]{};
    if (esp_read_mac(mac,ESP_MAC_WIFI_STA)==ESP_OK)
        printf("Device-Id %02x:%02x:%02x:%02x:%02x:%02x\n",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);

    int64_t retry = 0;
    Eyes last = Eyes::blue;
    for (;;) {
        auto ms = now_ms();
        Limit limit = limits.due(ms);
        if (limit != Limit::none) {
            puts(limit == Limit::idle ? "Idle timeout" : "Session limit");
            esp_wifi_stop();
            speak(false, true);
            power_off();
        }
        if (portal::server) {
            wifi_config_t incoming{};
            if (xQueueReceive(portal::submitted,&incoming,0)==pdTRUE) {
                wait_ms(250);
                portal::close();
                setup.apply(incoming,true);
                retry=0;
            } else if (ms>=portal::deadline) {
                portal::close();
                setup.restore();
            }
        }
        bool connected = online.load() && !setup.field && !portal::server;
        if (connected) {
            check_clock();
            if (setup.pending) {
                wifi_config_t cfg{};
                const bool saved=esp_wifi_get_config(WIFI_IF_STA,&cfg)==ESP_OK && stored(&cfg,true);
                puts(saved?"WiFi stored in NVS":"WiFi save failed");
                setup.pending=false;
            }
            if (!clock_reported && time(nullptr)>=1704067200) {
                printf("Clock ready epoch=%lld\n",(long long)time(nullptr));
                clock_reported=true;
            }
        }
        if (connected != previous || (!setup.field && !connected && ms >= reminder)) {
            if (!setup.field) menu();
            previous = connected;
            reminder = ms + 10000;
        }
        auto next = eyes(connected, Activity::idle, ms);
        if (next != last) { show(next); last = next; }
        if (setup.configured && !connected && !connecting.load() && ms >= retry) {
            retry = ms + 5000;
            connecting = true;
            if (esp_wifi_connect() != ESP_OK) connecting = false;
        }
        clearerr(stdin);
        int ch = harry::pending_command;
        harry::pending_command=-1;
        if (ch<0) ch=getchar();
        if (setup.field && ch >= 0) { limits.activity(ms); setup.feed(ch); ch = -1; }
        if (ch=='a' && !portal::server) {
            limits.activity(ms);
            setup.disconnect();
            portal::open();
            connected=false;
        }
        if (ch=='f') {
            if(portal::server) portal::close();
            setup.disconnect();
            puts(stored(nullptr,true)?"WiFi forgotten":"NVS error");
            connected=false;
        }
        if (ch == '?' || ch == 'W' || ch == 'w') {
            if (ch == '?') menu();
            else ch = 'w';
        }
        if (ch == '+' || ch == '-') {
            volume = std::clamp(volume + (ch == '+' ? 5 : -5), 5, 75);
            if (codec) codec->SetOutputVolume(volume);
            menu();
        }
        if (ch == 'w') { if(portal::server) portal::close(); limits.activity(ms); setup.begin(); connected = false; }
        const bool released = poll_key();
        const bool requested = released && armed;
        if (!key.stable && gpio_get_level(POWER_KEY_GPIO) != 0) armed = true;
        if (manual_pending) power_off(true);
        if ((requested && !setup.field) || ch == 'h' || ch == 'm' || ch == 'v' || ch == 'g') {
            limits.activity(ms);
            if (ch == 'm') listen();
            else if (ch=='h' || !connected) speak(connected);
            else {
                if (requested) speak(true);
                if (!manual_pending && limits.due(now_ms())==Limit::none)
                    harry::talk(ch=='g');
            }
            if (manual_pending) power_off(true);
            last = eyes(online.load() && !setup.field, Activity::idle, now_ms());
            show(last);
            menu();
        }
        wait_ms(10);
    }
}
