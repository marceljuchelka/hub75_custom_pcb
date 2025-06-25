#include <stdbool.h>
#include <stdio.h>

#include "MY_OTA.h"
#include <stdio.h>
#include <string.h>
#include "esp_err.h"
#include "esp_event_base.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
//#include "freertos/semphr.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "../../main/main.h"
#include "../MY_MAX7219/include/MY_MAX7219.h"


extern const char server_ca_cert_cer_start[]  asm("_binary_ca_cert_cer_start");
//const char *TAG = "FOTA";




esp_err_t client_event_handler(esp_http_client_event_t *evt) {
	const char *TAG = "CLIENT_EVENT_HANDLER";

	static uint32_t len = 0;

    switch(evt->event_id) {
        case HTTP_EVENT_ERROR:
        	ESP_LOGE(TAG, "HTTP_EVENT_ERROR");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            ESP_LOGI(TAG, "HTTP_EVENT_ON_CONNECTED");
            break;
        case HTTP_EVENT_HEADER_SENT:
        	ESP_LOGI(TAG, "HTTP_EVENT_HEADER_SENT");
            break;
        case HTTP_EVENT_ON_HEADER:
        	ESP_LOGI(TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key, evt->header_value);
            break;
        case HTTP_EVENT_ON_DATA:
//        	ESP_LOGI(TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
        	len += evt->data_len;
//        	printf( "[9;LL]""Downloaded bytes: %ld\n", len -16843031);
        	max7219_line_L2R_1s(1, 7, (len -16843031)/31250);
        	max7219_send_display_buf();
            break;
        case HTTP_EVENT_ON_FINISH:
        	ESP_LOGI(TAG, "HTTP_EVENT_ON_FINISH");
            break;
        case HTTP_EVENT_DISCONNECTED:
        	ESP_LOGI(TAG, "HTTP_EVENT_DISCONNECTED");
            break;
        case HTTP_EVENT_REDIRECT:
        	ESP_LOGI(TAG, "HTTP_EVENT_REDIRECT");
            break;
    }
    return ESP_OK;
}

/* Event handler for catching system events */
static void ota_event_handler(void* arg, esp_event_base_t event_base,
                        int32_t event_id, void* event_data)
{
	const char *TAG = "CLIENT_EVENT_HANDLER";
    if (event_base == ESP_HTTPS_OTA_EVENT) {
        switch (event_id) {
            case ESP_HTTPS_OTA_START:
                ESP_LOGI(TAG, "OTA started");
                break;
            case ESP_HTTPS_OTA_CONNECTED:
                ESP_LOGI(TAG, "Connected to server");
                break;
            case ESP_HTTPS_OTA_GET_IMG_DESC:
                ESP_LOGI(TAG, "Reading Image Description");
                break;
            case ESP_HTTPS_OTA_VERIFY_CHIP_ID:
                ESP_LOGI(TAG, "Verifying chip id of new image: %d", *(esp_chip_id_t *)event_data);
                break;
            case ESP_HTTPS_OTA_DECRYPT_CB:
                ESP_LOGI(TAG, "Callback to decrypt function");
                break;
            case ESP_HTTPS_OTA_WRITE_FLASH:
                ESP_LOGD(TAG, "Writing to flash: %d written", *(int *)event_data);
                break;
            case ESP_HTTPS_OTA_UPDATE_BOOT_PARTITION:
                ESP_LOGI(TAG, "Boot partition updated. Next Partition: %d", *(esp_partition_subtype_t *)event_data);
                break;
            case ESP_HTTPS_OTA_FINISH:
                ESP_LOGI(TAG, "OTA finish");
                break;
            case ESP_HTTPS_OTA_ABORT:
                ESP_LOGI(TAG, "OTA abort");
                break;
        }
    }
}

esp_event_base_t ota_event_base;

/* Event handler for catching system events */
static void event_handler(void* arg, esp_event_base_t event_base,
                        int32_t event_id, void* event_data)
{
	const char *TAG = "OTA_EVENT_HANDLER";
    if (event_base == ESP_HTTPS_OTA_EVENT) {
        switch (event_id) {
            case ESP_HTTPS_OTA_START:
                ESP_LOGI(TAG, "OTA started");
                break;
            case ESP_HTTPS_OTA_CONNECTED:
                ESP_LOGI(TAG, "Connected to server");
                break;
            case ESP_HTTPS_OTA_GET_IMG_DESC:
                ESP_LOGI(TAG, "Reading Image Description");
                break;
            case ESP_HTTPS_OTA_VERIFY_CHIP_ID:
                ESP_LOGI(TAG, "Verifying chip id of new image: %d", *(esp_chip_id_t *)event_data);
                break;
            case ESP_HTTPS_OTA_DECRYPT_CB:
                ESP_LOGI(TAG, "Callback to decrypt function");
                break;
            case ESP_HTTPS_OTA_WRITE_FLASH:
                ESP_LOGD(TAG, "Writing to flash: %d written", *(int *)event_data);
                break;
            case ESP_HTTPS_OTA_UPDATE_BOOT_PARTITION:
                ESP_LOGI(TAG, "Boot partition updated. Next Partition: %d", *(esp_partition_subtype_t *)event_data);
                break;
            case ESP_HTTPS_OTA_FINISH:
                ESP_LOGI(TAG, "OTA finish");
                break;
            case ESP_HTTPS_OTA_ABORT:
                ESP_LOGI(TAG, "OTA abort");
                break;
        }
    }
}



void start_fota_https( void ) {
	const char *TAG = "FOTA_START";


	/*********************************************************************************
	 * 			F O T A   ----->    H T T P S										 *
	 *********************************************************************************/
//			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_on));
//			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_ota_start));
			
			
			ESP_LOGI(TAG,"hledam soubor %s", FOTA_WEB_URL);
			esp_http_client_config_t clientConfig = {
					.url = FOTA_WEB_URL,
					.cert_pem = server_ca_cert_cer_start,
					.event_handler = client_event_handler,
			};
			esp_https_ota_config_t ota_config = {
				.http_config = &clientConfig,
				.bulk_flash_erase = false
			};



			esp_err_t ret = esp_https_ota( &ota_config );
			if(  ret == ESP_OK ) {
				printf("restarting in 5 seconds\n");
				max7219_str_roll(1, "download firmware ok - reboot",0, 10, 3 );
				vTaskDelay(pdMS_TO_TICKS(1000));
				esp_restart();
			}
			ESP_LOGE(TAG, "esp_https_ota failed with error %d", ret);
			max7219_str_roll(1, "download firmware failed", 1,100,5);
			vTaskDelay(pdMS_TO_TICKS(1000));
			esp_restart();
	/********************************************************** FOTA HTTPS end ********/

}


void vTaskRunOta(void *params) {
	const char *TAG = "FOTA_RUN";

	xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_on));
	max7219_str_roll(1, "search new fw", 1, 100, 3);

	while (1) {

		ESP_LOGI(TAG, "Invoking OTA");
		start_fota_https();
		xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_on));
		vTaskDelete(NULL);

	}
}
