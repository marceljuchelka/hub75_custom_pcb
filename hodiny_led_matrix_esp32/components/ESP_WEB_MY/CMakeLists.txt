idf_component_register(SRCS "esp_web_my.c" "spiffs_browser.c" "system_web.c" "watch_setting.c"
					REQUIRES esp_http_server spiffs vfs json
                    INCLUDE_DIRS "include" )

