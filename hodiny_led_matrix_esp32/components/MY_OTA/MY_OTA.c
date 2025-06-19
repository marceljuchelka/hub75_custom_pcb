#include <stdio.h>

#include "MY_OTA.h"
#include <stdio.h>
#include <string.h>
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
	const char *TAG = "FOTA_HANDLER";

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
			esp_https_ota_config_t ota_config = {.http_config = &clientConfig};



			if( esp_https_ota( &ota_config ) == ESP_OK ) {
				printf("restarting in 5 seconds\n");
				max7219_str_roll(1, "download firmware ok - reboot",0, 10, 3 );
				vTaskDelay(pdMS_TO_TICKS(1000));
				esp_restart();
			}
			max7219_str_roll(1, "download firmware failed", 1,100,5);
			ESP_LOGE(TAG, "Failed to update firmware");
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
