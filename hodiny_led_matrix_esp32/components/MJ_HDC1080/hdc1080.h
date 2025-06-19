/*                  e-gadget.header
 * hdc1080.h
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

#ifndef MJ_HDC1080_HDC1080_H_
#define MJ_HDC1080_HDC1080_H_

#include <esp_system.h>
#include <stdint.h>


/* nastaveni bus*/
#define I2C_SCL_PIN         	22               /*!< gpio number for I2C master clock */
#define I2C_SDA_PIN        		21              /*!< gpio number for I2C master data  */
#define I2C_MASTER_NUM 			I2C_NUM_0 				/*cislo portu i2c */
#define I2C_MASTER_TX_BUF_DISABLE   0                          /*!< I2C master doesn't need buffer */
#define I2C_MASTER_RX_BUF_DISABLE   0                          /*!< I2C master doesn't need buffer */
#define I2C_MASTER_TX_BUF   		2                          /*!< I2C master doesn't need buffer */
#define I2C_MASTER_RX_BUF   		2                          /*!< I2C master doesn't need buffer */
#define test
/* nastaveni zarizeni na sbernici */
#define hdc_1080_address 		0x40
#define hdc_1080_freq_hz        100000      /*frekvece zarizeni */

typedef union{
	uint16_t BYTES2;
	struct{
		uint8_t LSB;
		uint8_t	MSB;
	};
}SWAP16;

typedef union{
	uint8_t bytes[4];
	struct{
		uint16_t temp_r;
		uint16_t humid_r;
	};
}HDC1080_READ_VALUE;

typedef struct{
	uint8_t register_device;
	uint16_t register_var;
} HDC__REG_SAVE_T;




enum{
	HDC_temperature,
	HDC_humidy,
};

enum {
	_i2c_write,
	_i2c_read,

};

/* mapa registru obsahuje datov� z�znamy, kter� obsahuj� informace o konfiguraci,
 * v�sledky m��en� teploty a vlhkosti a stavov� informace. */
typedef enum {
	reg_Temperature 	= 	0x00,
	reg_Humidity 		= 	0x01,
	reg_Configuration 	=	0x02,
	reg_SerialID1 		= 	0xFB,
	reg_SerialID2 		= 	0xFC,
	reg_SerialID3 		=	0xFD,
	reg_ManufacturerID	=	0xFE,
	reg_DeviceID 		=	0xFF,
}reg_map;

/* nasaveni konfiguracniho registru v bitech
 * Tento registr konfiguruje funk�nost za��zen� a vrac� stav. */
typedef enum {
	HRES = 	8,				//0x0100,
	TRES = 	10,				//0x0400,
	BTST = 	11,				//0x0800,
	MODE = 	12,				//0x1000,
	HEAT =	13,				//0x2000,
	RST = 	15,				//0x8000,
}dev_config;

typedef enum{
	mode_1 = 0,
	mode_2 = 1,
}dev_mode;

typedef enum {
	TempMR_11_bit = 0,
	TempMR_14_bit = 1,
}temp_res;

typedef enum {
	HumMR_14_bit = 0b00,
	HumMR_11_bit = 0b01,
	HumMR_8_bit = 0b10,
}hum_res;

extern void hdc1080_init();
//extern esp_err_t my_i2c_config();
extern uint16_t swap_uint16(uint16_t swap_num);
extern uint16_t hdc1080_read_register(reg_map set_register);
extern float hdc1080_read_hum();
extern float hdc1080_read_temp();
extern esp_err_t hdc1080_measure(float *temp, float *hum);
extern int hdc1080_test();
extern esp_err_t hdc1080_read_both(float *temperature, float *humidity);
#endif /* MJ_HDC1080_HDC1080_H_ */

