/*
 * board.h
 *
 *  Created on: 28. 9. 2025
 *      Author: marcel
 */

#ifndef MAIN_BOARD_H_
#define MAIN_BOARD_H_


/**********************************************
**** rozpis pinu pro jednotlive esp32**********
****   esp 32  a esp 32-s3 N16/r8 *************
***********************************************/

/* piny display*/
#define MAX7219_DATA_PIN	25
#define MAX7219_CLK_PIN		26
#define MAX7219_CS_PIN		27

/* piny i2c */
#define I2C_SCL_PIN         	22               /*!< gpio number for I2C master clock */
#define I2C_SDA_PIN        		21              /*!< gpio number for I2C master data  */
#define I2C_MASTER_NUM 			I2C_NUM_0 				/*cislo portu i2c */

/* piny ambient led
 * GPIO32 je vyhrazen pro ambient ADC (nepouzivat pro tlacitko stopek). */
#define adc_channel_led_sensor	ADC_CHANNEL_4
#define LED_SENSOR_GPIO			GPIO_NUM_32

/* piny sw1 a sw2*/
#define SW_1	GPIO_NUM_34
#define SW_2	GPIO_NUM_35

/* piny stopek (funkcni pro ESP32 v teto verzi):
 * TIMER_SET=GPIO17, BUTTON1=GPIO16, BUTTON2=GPIO33 */
#define TIMER_SET		GPIO_NUM_17					//propoj level 0 = spusteni stopek
#define TIMER_BUTTON_1	GPIO_NUM_16
#define TIMER_BUTTON_2	GPIO_NUM_33

/* pin piezo  */
/* POZN: GPIO7 je na ESP32 vazany na SPI flash, nepouzivat pro piezo.
 * Docasne pouzivame bezpecny volny GPIO4, finalni pin doladime dle HW. */
#define PIEZO	GPIO_NUM_4




#endif /* MAIN_BOARD_H_ */
