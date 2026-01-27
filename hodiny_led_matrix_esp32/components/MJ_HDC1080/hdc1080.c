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

i2c_master_dev_handle_t hdc_1080_handle;
i2c_master_bus_handle_t master_bus_handle;

static char *TAG = "hdc1080";
	
/*konfigurace i2c na ESP  vcetne driveru*/
esp_err_t my_i2c_config() {
	esp_err_t err;
	/* nastaveni sbernice i2c */
	i2c_master_bus_config_t i2c__master_bus_conf = {
	    .clk_source = I2C_CLK_SRC_DEFAULT, .sda_io_num = I2C_SDA_PIN, .scl_io_num = I2C_SCL_PIN, .i2c_port = I2C_MASTER_NUM, .flags.enable_internal_pullup = true, .glitch_ignore_cnt = 7};

	ESP_ERROR_CHECK(i2c_new_master_bus(&i2c__master_bus_conf, &master_bus_handle));

	i2c_device_config_t i2c_hdc1080_device_cfg = {
	    .device_address = hdc_1080_address,
	    .dev_addr_length = I2C_ADDR_BIT_LEN_7,
	    .scl_speed_hz = hdc_1080_freq_hz,
	};

	ESP_ERROR_CHECK(i2c_master_bus_add_device(master_bus_handle, &i2c_hdc1080_device_cfg, &hdc_1080_handle));
	err = i2c_master_probe(master_bus_handle, hdc_1080_address, 100);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "HDC1080 nenalezeno na %xx", hdc_1080_address);
		return err;
	} else {
		ESP_LOGI(TAG, "HDC1080 nalezeno na %xx", hdc_1080_address);
	}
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
	if(!(xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_hdc1080))){
		ESP_LOGE(TAG, "HDC1080 neni pripojen");
		return ESP_ERR_NOT_FOUND;
	}
	
	uint8_t reg = 0;
	uint8_t data[4];

	esp_err_t err = i2c_master_transmit(hdc_1080_handle, &reg, 1, 100 / portTICK_PERIOD_MS);
	if (err != ESP_OK) return err;

	vTaskDelay(pdMS_TO_TICKS(20)); // Čekání na konverzi

	err = i2c_master_receive(hdc_1080_handle, &data[0], 4, 100 / portTICK_PERIOD_MS);
	if (err != ESP_OK) return err;

//	printf("RAW TEMP: 0x%02X%02X, RAW HUM: 0x%02X%02X\n", data[0], data[1], data[2], data[3]);

	uint16_t raw_temp = (data[0] << 8) | data[1];
	uint16_t raw_hum = (data[2] << 8) | data[3];

	*temperature = ((float)raw_temp / 65536.0f) * 165.0f - 40.0f;
	*humidity = ((float)raw_hum / 65536.0f) * 100.0f;

	return ESP_OK;
}

/*zapis hodnot do registru programovani HDC1080*/
void hdc1080_write_register(reg_map reg_, uint16_t reg_value) {}

esp_err_t hdc1080_measure(float *temp, float *hum) { return ESP_OK; }

void hdc1080_init() {
	esp_err_t err;
	err = my_i2c_config();
	if (err) {
		xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_hdc1080));
		return;
	}
	else{
		xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_hdc1080));
	}
	uint16_t config = (1 << MODE) | (TempMR_14_bit << TRES) | (HumMR_14_bit << HRES);
	uint8_t config_data[3] = {
	    reg_Configuration,
	    (config >> 8) & 0xFF, // MSB
	    config & 0xFF	  // LSB
	};
	ESP_ERROR_CHECK(i2c_master_transmit(hdc_1080_handle, config_data, 3, 100 / portTICK_PERIOD_MS));
}

float hdc1080_read_hum() { return 0; };

float hdc1080_read_temp() { return 0; };
