idf_component_register(
    SRCS "COMMAND.c"
    REQUIRES "esp_https_ota" "esp_event" "esp_wifi" "nvs_flash" "vfs" "fatfs" "esp_adc" "mbedtls" "esp-tls" "esp_timer" "spiffs" "json" "esp_driver_ledc"
    INCLUDE_DIRS "include"
)

