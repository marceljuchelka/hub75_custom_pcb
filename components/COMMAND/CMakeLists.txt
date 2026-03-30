idf_component_register(SRCS "COMMAND.c"
					REQUIRES "driver" "esp_https_ota" "esp_event" "esp_wifi" "nvs_flash" "vfs" "fatfs" "esp_adc" "mbedtls" "esp-tls" "esp_timer" "spiffs" "json" "DISPLAY"
                    INCLUDE_DIRS "include")

