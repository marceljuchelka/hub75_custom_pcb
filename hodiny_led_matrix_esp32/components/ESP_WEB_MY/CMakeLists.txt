idf_component_register(SRCS "esp_web_my.c" "spiffs_edit.c"
					REQUIRES esp_http_server spiffs vfs
                    INCLUDE_DIRS "include")

