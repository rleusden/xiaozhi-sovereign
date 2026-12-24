#include "sdkconfig.h"
#if !defined(CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG) || !CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
#error "DoBi requires primary USB Serial/JTAG console. GPIO20/21 are power pins."
#endif
#include <cstdio>
#include <cmath>
#include <algorithm>
#include "config.h"
#include "es8311_audio_codec.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_flash.h"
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
    bool found = false;
    for (int a : {0x18,0x19,0x40,0x41,0x42,0x43}) {
        auto err = i2c_master_probe(bus,a,60);
        if (a == AUDIO_CODEC_ES8311_ADDR && err == ESP_OK) found = true;
        printf("I2C %02x %s\n",a,esp_err_to_name(err));
    }
    if (!found) { puts("No ACK at codec address, skipping ID"); return false; }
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
    printf("ID=%04x expected 8311\n",id);
    return id==0x8311;
}

static void leds() {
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
    for(int i=0;i<BUILTIN_LED_NUM;i++) {
        printf("LED %d RGB\n",i+1);
        for(int j=0;j<3;j++){
            ESP_ERROR_CHECK(led_strip_set_pixel(strip,i,j==0?12:0,j==1?12:0,j==2?12:0));
            ESP_ERROR_CHECK(led_strip_refresh(strip));
            wait_ms(350);
        }
        ESP_ERROR_CHECK(led_strip_clear(strip));
    }
}

static void battery() {
    adc_oneshot_unit_init_cfg_t u{};
    u.unit_id=BATTERY_ADC_UNIT;
    adc_oneshot_unit_handle_t h;
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&u,&h));
    adc_oneshot_chan_cfg_t c{};
    c.atten=ADC_ATTEN_DB_12;
    c.bitwidth=ADC_BITWIDTH_DEFAULT;
    ESP_ERROR_CHECK(adc_oneshot_config_channel(h,BATTERY_ADC_CHANNEL,&c));
    for(int i=0;i<10;i++){
        int raw;
        ESP_ERROR_CHECK(adc_oneshot_read(h,BATTERY_ADC_CHANNEL,&raw));
        printf("ADC raw %d\n",raw);
        wait_ms(200);
    }
    ESP_ERROR_CHECK(adc_oneshot_del_unit(h));
}

static void capture(bool replay) {
    static Es8311AudioCodec *codec;
    if(!codec) {
        if(!identify()) return;
        ESP_ERROR_CHECK(gpio_set_level(AUDIO_CODEC_PA_PIN,AUDIO_CODEC_PA_INVERTED));
        ESP_ERROR_CHECK(gpio_set_direction(AUDIO_CODEC_PA_PIN,GPIO_MODE_OUTPUT));
        // Keep the PA under test control, including during codec startup.
        codec=new Es8311AudioCodec(bus,AUDIO_CODEC_I2C_PORT,
            AUDIO_INPUT_SAMPLE_RATE,AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_MCLK,AUDIO_I2S_GPIO_BCLK,AUDIO_I2S_GPIO_WS,
            AUDIO_I2S_GPIO_DOUT,AUDIO_I2S_GPIO_DIN,GPIO_NUM_NC,
            ES8311_CODEC_DEFAULT_ADDR,AUDIO_CODEC_USE_MCLK,AUDIO_CODEC_PA_INVERTED);
        codec->SetOutputVolume(20);
    }
    std::vector<int16_t> pcm(AUDIO_INPUT_SAMPLE_RATE);
    codec->EnableInput(true);
    if(!codec->input_enabled()) { puts("codec unavailable"); return; }
    std::vector<int16_t> drain(240);
    for(int i=0;i<20;i++) codec->InputData(drain);
    puts("REC 1s");
    codec->InputData(pcm);
    double sum=0,sq=0;
    int peak=0;
    for(int x:pcm){ sum+=x; sq+=double(x)*x; peak=std::max(peak,std::abs(x)); }
    double mean=sum/pcm.size();
    printf("AC RMS %.1f peak %d DC %.1f\n",sqrt(std::max(0.,sq/pcm.size()-mean*mean)),peak,mean);
    if(replay && peak>0){
        codec->EnableOutput(true);
        ESP_ERROR_CHECK(gpio_set_level(AUDIO_CODEC_PA_PIN,!AUDIO_CODEC_PA_INVERTED));
        wait_ms(50);
        codec->OutputData(pcm);
        wait_ms(150);
        ESP_ERROR_CHECK(gpio_set_level(AUDIO_CODEC_PA_PIN,AUDIO_CODEC_PA_INVERTED));
        codec->EnableOutput(false);
    }
    codec->EnableInput(false);
    std::fill(pcm.begin(),pcm.end(),0);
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

static void watch_key() {
    puts("GPIO20: release, press briefly, release (10 s)");
    int previous = -1;
    const TickType_t start = xTaskGetTickCount();
    while (xTaskGetTickCount() - start < pdMS_TO_TICKS(10000)) {
        const int level = gpio_get_level(POWER_KEY_GPIO);
        if (level != previous) {
            printf("%lu ms GPIO20=%d\n",
                   (unsigned long)((xTaskGetTickCount()-start)*portTICK_PERIOD_MS),level);
            previous = level;
        }
        wait_ms(20);
    }
    puts("Key observation complete");
}

extern "C" void app_main() {
    hold_power();
    puts("DoBi 0.3.1 | GPIO21 HIGH requested | GPIO20 raw input");
    uint32_t size=0;
    ESP_ERROR_CHECK(esp_flash_get_physical_size(nullptr,&size));
    printf("DoBi C3 flash %lu bytes\n",(unsigned long)size);
    if(size!=8388608){ puts("Unexpected flash. STOP"); return; }
    setvbuf(stdin,nullptr,_IONBF,0);
    for(;;){
        puts("w power key GPIO20 | x then Y release power latch");
        puts("? help | i ID | l LEDs | b ADC | m mic | p record + replay | k GPIO9");
        int ch;
        do { wait_ms(30); clearerr(stdin); ch=getchar(); } while(ch<=32);
        switch(ch){
            case 'w': watch_key(); break;
            case 'x': {
                puts("Send uppercase Y within 5 seconds to release GPIO21");
                const TickType_t start = xTaskGetTickCount();
                int answer = -1;
                while(xTaskGetTickCount()-start < pdMS_TO_TICKS(5000)){
                    wait_ms(30);
                    clearerr(stdin);
                    answer = getchar();
                    if(answer > 32) break;
                }
                if(answer == 'Y'){
                    puts("Releasing latch. If still powered, reset to restart.");
                    fflush(stdout);
                    wait_ms(150);
                    ESP_ERROR_CHECK(gpio_set_level(POWER_LATCH_GPIO, !POWER_LATCH_ON));
                    for(;;) wait_ms(1000);
                }
                puts("Cancelled");
                break;
            }
            case 'i':  identify(); break;
            case 'l': leds(); break;
            case 'b': battery(); break;
            case 'm': capture(false); break;
            case 'p': capture(true); break;
            case 'k':
                ESP_ERROR_CHECK(gpio_input_enable(BOOT_BUTTON_GPIO));
                for(int i=0;i<50;i++){
                    printf("GPIO9 %d\n",gpio_get_level(BOOT_BUTTON_GPIO));
                    wait_ms(100);
                }
                break;
        }
    }
}
