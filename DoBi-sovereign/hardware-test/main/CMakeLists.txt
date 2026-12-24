idf_component_register(SRCS "test.cc" "audio_codec.cc" "es8311_audio_codec.cc"
    INCLUDE_DIRS "." PRIV_REQUIRES esp_driver_i2s esp_driver_i2c esp_driver_gpio esp_adc spi_flash esp_driver_rmt)
