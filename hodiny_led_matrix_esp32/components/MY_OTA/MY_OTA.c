#include <inttypes.h> // nahoru do MY_OTA.c
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "MY_OTA.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_event_base.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_spiffs.h"
#include "esp_wifi.h"
#include "esp_crt_bundle.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "OTA_PATHS.h"
#include <stdio.h>
#include <string.h>
// #include "freertos/semphr.h"
#include "../../main/main.h"
#include "../MK_WIFI/include/MK_WIFI.h"
#include "../MY_MAX7219/include/MY_MAX7219.h"
#include "freertos/event_groups.h"


// PEM cert embed – pozor na spravny nazev symbolu (soubor .pem)
extern const char server_ca_cert_cer_start[] asm("_binary_ca_cert_cer_start");

extern const uint8_t server_ca_cert_pem_start[] asm("_binary_ca_cert_pem_start");
extern const uint8_t server_ca_cert_pem_end[]   asm("_binary_ca_cert_pem_end");

 const char *TAG_FS = "FOTA";

// nastavi flag, aby se po rebootu spustil FS OTA
void schedule_fs_ota_after_fw(uint8_t flag) {
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, OTA_NVS_KEY, flag);

        nvs_commit(h);
        nvs_close(h);
        ESP_LOGI("OTA_FLAG", "flag = %d", flag);
    }
}


uint8_t check_fs_ota_flag(void) {
    nvs_handle_t h;
    uint8_t v = 0;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, OTA_NVS_KEY, &v);
        nvs_close(h);
    }
    return v;
}



void custom_ota_update(void) {
	const char *TAG = "CUSTOM_OTA";

	esp_http_client_config_t config = {
	    .url = OTA_FW_URL,
	    .timeout_ms = 5000,
	    .cert_pem = server_ca_cert_cer_start,
	};

	esp_http_client_handle_t client = esp_http_client_init(&config);
	if (client == NULL) {
		ESP_LOGE(TAG, "Failed to initialise HTTP connection");
		return;
	}

	esp_err_t err = esp_http_client_open(client, 0);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Failed to open HTTP connection: %s", esp_err_to_name(err));
		esp_http_client_cleanup(client);
		return;
	}

	esp_http_client_fetch_headers(client);
	int content_length = esp_http_client_get_content_length(client);
	ESP_LOGI(TAG, "Content length: %d", content_length);

	const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);
	ESP_LOGI(TAG, "Writing to partition: %s at offset 0x%" PRIx32, update_partition->label, update_partition->address);

	esp_ota_handle_t ota_handle;
	err = esp_ota_begin(update_partition, content_length, &ota_handle);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "esp_ota_begin failed: %s", esp_err_to_name(err));
		esp_http_client_cleanup(client);
		return;
	}

	uint8_t ota_buff[1024];
	int bytes_read;
	int total_written = 0;

	while ((bytes_read = esp_http_client_read(client, (char *)ota_buff, sizeof(ota_buff))) > 0) {

		err = esp_ota_write(ota_handle, ota_buff, bytes_read);
		if (err != ESP_OK) {
			ESP_LOGE(TAG, "esp_ota_write failed: %s", esp_err_to_name(err));
			esp_ota_end(ota_handle);
			esp_http_client_cleanup(client);
			return;
		}

		total_written += bytes_read;
		int percent = (total_written * 100) / content_length;

		// vypis na diplej
		char percent_str[6];
		snprintf(percent_str, sizeof(percent_str), "%3d%%", percent);
		max7219_display_clear();
		max7219_str(1, 1, percent_str);
		max7219_send_display_buf();

		//		ESP_LOGI(TAG, "Written: %d / %d", total_written, content_length);
	}

	if (bytes_read < 0) {
		ESP_LOGE(TAG, "esp_http_client_read failed");
		max7219_display_clear();
		max7219_str(1, 1, "Err");
		max7219_send_display_buf();
		esp_ota_end(ota_handle);
		esp_http_client_cleanup(client);
		return;
	}

	err = esp_ota_end(ota_handle);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "esp_ota_end failed: %s", esp_err_to_name(err));
		esp_http_client_cleanup(client);
		return;
	}

	err = esp_ota_set_boot_partition(update_partition);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "esp_ota_set_boot_partition failed: %s", esp_err_to_name(err));
		return;
	}

	ESP_LOGI(TAG, "OTA update successful, restarting...");
	schedule_fs_ota_after_fw(1);
	vTaskDelay(pdMS_TO_TICKS(1000));
	esp_restart();
}

void vTaskRunOta(void *params) {
	const char *TAG = "FOTA_RUN";

	xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_on));
	max7219_str_roll(1, "search new fw", 1, 100, 3);

	while (1) {

		ESP_LOGI(TAG, "Invoking OTA");
		//		start_fota_https();
		custom_ota_update();
		xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_on));
		vTaskDelete(NULL);
	}
}
