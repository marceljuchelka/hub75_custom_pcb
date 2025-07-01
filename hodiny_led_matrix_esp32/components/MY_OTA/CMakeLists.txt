idf_component_register(SRCS "MY_OTA.c"
					REQUIRES "esp_https_ota" "esp_event" "esp_wifi" "nvs_flash" "app_update"
                    INCLUDE_DIRS "include"
                    EMBED_TXTFILES ${project_dir}/server_certs/ca_cert.cer)
#set(COMPONENT_EMBED_TXTFILES ../../server_certs/ca_cert.cer)

