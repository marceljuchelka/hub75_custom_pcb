idf_component_register(SRCS "MK_WIFI.c"
					REQUIRES "driver" "esp_wifi" "nvs_flash" "app_update" "mdns"
                    INCLUDE_DIRS "include")

