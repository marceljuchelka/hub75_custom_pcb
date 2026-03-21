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

/*  pro esp32-s3 */

/* piny display*/
#define MAX7219_DATA_PIN	4
#define MAX7219_CS_PIN		5
#define MAX7219_CLK_PIN		6

/* piny i2c */
#define I2C_SCL_PIN         	2               /*!< gpio number for I2C master clock */
#define I2C_SDA_PIN        		1              /*!< gpio number for I2C master data  */
#define I2C_MASTER_NUM 			I2C_NUM_0 				/*cislo portu i2c */

/* piny ambient led
 * Pro HUB75 variantu zatim nepouzito. Puvodni GPIO3 koliduje s HUB75 D.
 * Nechano na pozdejsi samostatne rozhodnuti nad vhodnym ADC pinem.
 */
#define adc_channel_led_sensor	ADC_CHANNEL_2
#define LED_SENSOR_GPIO			GPIO_NUM_NC

/* piny sw1 a sw2 */
#define SW_1	GPIO_NUM_12
#define SW_2	GPIO_NUM_13

/* piny stopek
 * Zvolene mimo aktivni HUB75 pinout. Zatim nejsou osazene.
 */
#define TIMER_SET	GPIO_NUM_38					// propoj level 0 = spusteni stopek
#define TIMER_BUTTON_1	GPIO_NUM_39
#define TIMER_BUTTON_2	GPIO_NUM_40

/* pin piezo */
#define PIEZO	GPIO_NUM_21



#endif /* MAIN_BOARD_H_ */
