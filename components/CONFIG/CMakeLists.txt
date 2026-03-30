idf_component_register(SRCS "CONFIG.c"
					REQUIRES esp_http_server spiffs vfs json
                    INCLUDE_DIRS "include")

