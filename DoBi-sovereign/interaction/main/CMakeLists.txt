set(hw "${CMAKE_CURRENT_LIST_DIR}/../../hardware-test/main")
set(audio "${CMAKE_CURRENT_LIST_DIR}/../audio")
idf_component_register(SRCS "interaction.cc" "${hw}/audio_codec.cc" "${hw}/es8311_audio_codec.cc"
    INCLUDE_DIRS "." "${hw}" PRIV_REQUIRES esp_driver_i2s esp_driver_i2c esp_driver_gpio
    esp_driver_rmt esp_wifi esp_event esp_netif esp_timer nvs_flash esp_http_client esp_http_server mbedtls esp_hw_support lwip)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    idf_build_get_property(PYTHON PYTHON)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${audio}/greeting.wav" "${audio}/wifi.wav" "${audio}/shutdown.wav" "${audio}/power_off.wav" "${audio}/pack.py")
    execute_process(COMMAND "${PYTHON}" "${audio}/pack.py" "${CMAKE_CURRENT_BINARY_DIR}/prompts.h"
        COMMAND_ERROR_IS_FATAL ANY)
    target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endif()
