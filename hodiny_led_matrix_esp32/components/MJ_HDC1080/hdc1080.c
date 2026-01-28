/*                  e-gadget.header
 * hdc1080.c
 *
 *  Created on: 10.06.2021
 *    Modyfied: 10.06.2021 15:38:32
 *      Author: Marcel Juchelka
 *
 * Project name: "test_HDC1080_I2C"
 *
 *
 *          MCU: ATmega328P
 *        F_CPU: 8 000 000 Hz
 *
 *    Flash: 3 588 bytes   [ 10,9 % ]
 *      RAM:  11 bytes   [ 0,5 % ]
 *   EEPROM:  0 bytes   [ 0,0 % ]
 *
 */

#include "hdc1080.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include <driver/i2c_types.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "../../main/main.h"
#include "rom/ets_sys.h"

i2c_master_dev_handle_t hdc_1080_handle;
i2c_master_bus_handle_t master_bus_handle;

static char *TAG = "hdc1080";

/*konfigurace i2c na ESP  vcetne driveru*/
esp_err_t my_i2c_config(void) {
	esp_err_t err;

	if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_i2c_bus_init)) {
		return ESP_OK; // uz inicializovano
	}

	i2c_master_bus_config_t bus_cfg = {
	    .clk_source = I2C_CLK_SRC_DEFAULT, .sda_io_num = I2C_SDA_PIN, .scl_io_num = I2C_SCL_PIN, .i2c_port = I2C_MASTER_NUM, .flags.enable_internal_pullup = true, .glitch_ignore_cnt = 7};

	err = i2c_new_master_bus(&bus_cfg, &master_bus_handle);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "i2c bus init fail: %s", esp_err_to_name(err));
		return err;
	}

	i2c_device_config_t dev_cfg = {.device_address = hdc_1080_address, .dev_addr_length = I2C_ADDR_BIT_LEN_7, .scl_speed_hz = hdc_1080_freq_hz};

	err = i2c_master_bus_add_device(master_bus_handle, &dev_cfg, &hdc_1080_handle);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "add device fail: %s", esp_err_to_name(err));
		return err;
	}

	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_i2c_bus_init));
	return ESP_OK;
}

	uint16_t swap_uint16(uint16_t swap_num) {
		uint8_t byte_A;
		SWAP16 byte_swap;
		byte_swap.BYTES2 = swap_num;
		byte_A = byte_swap.MSB;
		byte_swap.MSB = byte_swap.LSB;
		byte_swap.LSB = byte_A;
		return byte_swap.BYTES2;
	}

	esp_err_t hdc1080_read_both(float *temperature, float *humidity) {
		if (temperature == NULL || humidity == NULL) {
		return ESP_ERR_INVALID_ARG;
		}

		if (!(xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_hdc1080))) {
		ESP_LOGE(TAG, "HDC1080 neni pripojen");
		return ESP_ERR_NOT_FOUND;
		}

		uint8_t reg = 0;
		uint8_t data[4];

		esp_err_t err = i2c_master_transmit(hdc_1080_handle, &reg, 1, 100 / portTICK_PERIOD_MS);
		if (err != ESP_OK) {
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_hdc1080));
			return err;
		}
		vTaskDelay(pdMS_TO_TICKS(20)); // Čekání na konverzi

		err = i2c_master_receive(hdc_1080_handle, &data[0], 4, 100 / portTICK_PERIOD_MS);
		if (err != ESP_OK) {
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_hdc1080));
			return err;
			}

		//	printf("RAW TEMP: 0x%02X%02X, RAW HUM: 0x%02X%02X\n", data[0], data[1], data[2], data[3]);

		uint16_t raw_temp = (data[0] << 8) | data[1];
		uint16_t raw_hum = (data[2] << 8) | data[3];

		*temperature = ((float)raw_temp / 65536.0f) * 165.0f - 40.0f;
		*humidity = ((float)raw_hum / 65536.0f) * 100.0f;

		return ESP_OK;
	}

	/*zapis hodnot do registru programovani HDC1080*/
	void hdc1080_write_register(reg_map reg_, uint16_t reg_value) {
	}

	esp_err_t hdc1080_measure(float *temp, float *hum) {
		return ESP_OK;
	}

	void hdc1080_init(void) {
		esp_err_t err;

		if (my_i2c_config() != ESP_OK) {
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_hdc1080));
			return;
		}

		err = i2c_master_probe(master_bus_handle, hdc_1080_address, 100);
		if (err != ESP_OK) {
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_hdc1080));
			ESP_LOGW(TAG, "HDC1080 neni pritomen");
			return;
		}

		uint16_t config = (1U << MODE) | ((uint16_t)TempMR_14_bit << TRES) | ((uint16_t)HumMR_14_bit << HRES);

		uint8_t cfg_data[3] = {reg_Configuration, (uint8_t)((config >> 8) & 0xFF), (uint8_t)(config & 0xFF)};

		err = i2c_master_transmit(hdc_1080_handle, cfg_data, 3, 100 / portTICK_PERIOD_MS);
		if (err != ESP_OK) {
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_hdc1080));
			ESP_LOGE(TAG, "HDC1080 config fail");
			return;
		}

		xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_hdc1080));
		ESP_LOGI(TAG, "HDC1080 OK");
	}

	float hdc1080_read_hum() { return 0; };

	float hdc1080_read_temp() { return 0; };
