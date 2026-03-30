idf_component_register(SRCS "watch_setting.c" "esp_web_my.c" "spiffs_browser.c" "system_web.c" "events_web.c" "alarm_web.c" "inverter_display_web.c"
						REQUIRES esp_http_server spiffs vfs json esp_wifi nvs_flash app_update ALARM DISPLAY
	                    INCLUDE_DIRS "include" )

