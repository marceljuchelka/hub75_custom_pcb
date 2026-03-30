/*
 * knihovna pro matrix led s MAX7219
 */



#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "driver/spi_common.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "../../main/main.h"
#include "driver/spi_master.h"
#include "MY_MAX7219.h"

#include "driver/gpio.h"
#include "../COMMAND/include/COMMAND.h"
#include "hal/spi_types.h"





/*
 * globalni promenna buffer pro diplay
 */

MATRIX_SEGMENT_T	display_buf[MATRIX_SEGMENT_NUM];

//uint8_t intensity_diasplay;		//hodnota intensity co se nastvuje v registrech displeje

SemaphoreHandle_t	xSendDisplay;					//semafor pro blokovani odesilani na displej mezi ulohami

/* povol kdyz chces pouzivat spi  hw na esp32   */
#define	HW_SPI


#define char_place (5)
void stopky_2_disp(void){


		stopky.digit = stopky.look %10;
		max7219_send_char4x8(26, 0, stopky.digit);
		stopky.look = stopky.look/10;
		stopky.digit = stopky.look %10;
		max7219_send_char4x8(21, 0, stopky.digit);
		stopky.look = stopky.look/10;
		stopky.digit = stopky.look %10;
		max7219_send_char4x8(16, 0, stopky.digit);
		stopky.look = stopky.look/10;
		stopky.digit = stopky.look %10;
		max7219_send_char4x8(11, 0, 11);
		max7219_send_char4x8(6, 0, stopky.digit);
		stopky.look = stopky.look/10;
		stopky.digit = stopky.look %10;
		max7219_send_char4x8(1, 0, stopky.digit);
		max7219_send_display_buf();
}

spi_device_handle_t spi_matrix;

void max7219_init(void){
	gpio_set_level(MAX7219_CLK_PIN, 0);
	gpio_set_level(MAX7219_DATA_PIN, 0);
	gpio_set_level(MAX7219_CS_PIN, 1);			//timto se zabrani rosviceni vsech segmentu naplno
	vTaskDelay(1);

	xSendDisplay = xSemaphoreCreateBinary();		//vytvoreni semaforu
	xSemaphoreGive(xSendDisplay);

#ifdef HW_SPI


#define MAX7219_SPI_HOST    SPI3_HOST
#define MAX7219_SPI_DMA_CHAN 
#define PIN_NUM_MOSI		MAX7219_DATA_PIN
#define PIN_NUM_CLK			MAX7219_CLK_PIN
#define PIN_NUM_CS			MAX7219_CS_PIN



// Příklad inicializační funkce pro nastavení SPI
    spi_bus_config_t buscfg = {
        .miso_io_num = -1, // MISO není použit
        .mosi_io_num = PIN_NUM_MOSI,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 0  // Výchozí velikost transferu
    };

    // Inicializace SPI bus
    spi_bus_initialize(MAX7219_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 4 * 1000 * 1000, // 1 MHz
        .mode = 0,          // SPI mode 0
        .spics_io_num = PIN_NUM_CS, // CS pin se ovládá softwarově
        .queue_size = 7,    // Fronta pro 7 transakcí
        .pre_cb = NULL,     // Callback před transakcí
        .post_cb = NULL     // Callback po transakci
    };

    // Připojení SPI zařízení k busu

    spi_bus_add_device(MAX7219_SPI_HOST, &devcfg, &spi_matrix);


#else
	gpio_config_t pGPIOConfig = {
			.pin_bit_mask = (1 << MAX7219_CLK_PIN)|(1 << MAX7219_CS_PIN)|(1 << MAX7219_DATA_PIN),
			.mode = GPIO_MODE_OUTPUT,
			.intr_type = GPIO_INTR_DISABLE,
	};
	gpio_config(&pGPIOConfig);

//	gpio_set_level(MAX7219_CS_PIN, 0);			//timto se zabrani rosviceni vsech segmentu nplno
//	gpio_set_level(MAX7219_CLK_PIN, 0);
//	gpio_set_level(MAX7219_DATA_PIN, 0);
	vTaskDelay(10);


#endif

	max7219_set_matrix(Display_Test, 0);
	vTaskDelay(1);
//	max7219_set_matrix(Display_Test, 1);
//	max7219_set_matrix(Shutdown, 0x02);
//	vTaskDelay(10);
	max7219_set_matrix(Scan_Limit, 7);
	max7219_set_matrix(Decode_Mode, 0);

	max7219_set_matrix(Intensity, 1);
//	vTaskDelay(30);

	max7219_set_matrix(Shutdown, 0x01);
	vTaskDelay(1);
//    xTaskCreate(vTask_render_20ms, "render20ms", 800, NULL, 5, &render_display);
	max7219_display_clear();
//	test_spi();

}

#ifdef HW_SPI
// Funkce pro odeslání 16bitových hodnot
void send_data_SPI(spi_device_handle_t spi, const uint16_t *data, int len) {
    spi_transaction_t t;
    memset(&t, 0, sizeof(t));       // Nulujeme transakci
    t.length = len * 16;            // Délka transakce v bitech
    t.tx_buffer = data;             // Data k odeslání
    t.user = (void*)0;              // User data pro callback (nepoužíváme)
    esp_err_t ret = spi_device_polling_transmit(spi, &t);  // Odesíláme data
    assert(ret == ESP_OK);          // Měli bychom zkontrolovat, zda nenastala chyba
}


void spi_data_ready(uint16_t data, uint8_t command){
	static uint8_t couter = 0;
	static uint16_t buffer[32] = {0};
	if(command == 1){
		memset(buffer,0,sizeof(buffer));
		couter = 0;
		return;
	}
	if(command == 2) send_data_SPI(spi_matrix, buffer, couter);

	buffer[couter++] = SWAP_ENDIAN16(data);
}

void max7219_send_matrix_SPI(uint8_t matrix_num, uint16_t word){
	spi_data_ready(0, 1);
	for(uint8_t i = 0; i < MATRIX_SEGMENT_NUM; i++ ){									//posilej data na vsechny segmenty za sebou
		if(i == MATRIX_SEGMENT_NUM - matrix_num) spi_data_ready(word,0);		//je li matrix_num az napr. 3 tak preskoc 0,1,2 pozice
		else spi_data_ready((No_Op << 8) + 0, 0);								//pozice 0,1,2 posli NO-OP funkci
	}
	spi_data_ready(0, 2);
}




void test_spi(void){
	uint16_t bufer_2B[32];
	uint8_t napln = 0;
	spi_data_ready(0, 1);
	while (1) {
		for (uint16_t i = 0; i < 32; i++) {
				napln++;
				bufer_2B[i] = SWAP_ENDIAN16((napln << 8) | 0xFF);
//				bufer_2B[i] = ((napln << 8) | 0xFF);
				if(napln == 8) napln = 0;


		}
		printf("bufer_2B =");
		for( uint8_t xx = 0; xx < 32; xx++){
			printf("%X, ", bufer_2B[xx]);
		}
		printf("\n");
		send_data_SPI(spi_matrix, bufer_2B, 32);
		memset(bufer_2B, 0, sizeof(bufer_2B));
		napln = 0;
		vTaskDelay(10);
	}

}


#else

/*
 * posila seriove 16 bitu z word na data a clock
 */
void max7219_send_word_2pin(uint16_t word) {
	int8_t bit = 0;
/* posila data od nejvyssiho k nejnizsimu   */
	for (bit = 15; bit >= 0; bit-- ) {
		gpio_set_level(MAX7219_DATA_PIN, (word >> bit) & 1L);			//je li bit 1 zvedne data do 1
		gpio_set_level(MAX7219_CLK_PIN, 1);								//je li bit 1 zvedne clock do 1
		gpio_set_level(MAX7219_CLK_PIN, 0);								//pote sunnda clock do 0
	}
	gpio_set_level(MAX7219_DATA_PIN, 0);								//na konci da data do nuly

}

/*	hardwarove odeslani pres nastavene piny
 * 	vyber pozice matrix displeje nastavuje CS
 * 	matrix_num 1-MATRIX_CASCADE_NUM
 *	posila se ve WORDu cislo radku 1-8 a hodnota 8bitu 0xx1FF je plny radek
 *	pro preskoceni matrixu displeje se pouziva NO-OP
 */
void max7219_send_matrix(uint8_t matrix_num, uint16_t word){
	gpio_set_level(MAX7219_CS_PIN, 0);												//CS = 1

	for(uint8_t i = 0; i < MATRIX_SEGMENT_NUM; i++ ){									//posilej data na vsechny segmenty za sebou
		if(i == MATRIX_SEGMENT_NUM - matrix_num) max7219_send_word_2pin(word);		//je li matrix_num az napr. 3 tak preskoc 0,1,2 pozice
		else max7219_send_word_2pin((No_Op << 8) + 0);								//pozice 0,1,2 posli NO-OP funkci
	}
	gpio_set_level(MAX7219_CS_PIN, 1);												//CS = 0
}

#endif



/*
 * nastavovani registru max7219 u vsech segmentu najednou
 */
void max7219_set_matrix(uint16_t reg_max, uint8_t value) {
	if (xSemaphoreTake(xSendDisplay, 20) == pdTRUE) {
#ifndef HW_SPI
		for (uint8_t i = 1; i <= MATRIX_SEGMENT_NUM; i++) {				//pro vsechny segmenty displeje
			max7219_send_matrix(i,  (reg_max << 8) + value);
		}

#else
		for (uint8_t i = 1; i <= MATRIX_SEGMENT_NUM; i++) {				//pro vsechny segmenty displeje
			max7219_send_matrix_SPI(i,  (reg_max << 8) + value);
		}
		spi_data_ready(0, 2);

#endif
		xSemaphoreGive(xSendDisplay);
	}
}


/*
 * odeslani bufferu na displej
 */
void max7219_send_display_buf() {
	uint16_t word = 0;
	if (xSemaphoreTake(xSendDisplay, 20) == pdTRUE) {
#ifdef HW_SPI
		spi_data_ready(word,1);
#endif
		for (uint8_t segment = 0; segment < MATRIX_SEGMENT_NUM; segment++) {
			for (uint8_t raw = 0; raw < 8; raw++) {
				word = (uint16_t) ((raw + 1) << 8) + display_buf[segment].raw[raw];		//do msb hodnota registru do lsb hodnota radku

#ifdef HW_SPI
				max7219_send_matrix_SPI(segment + 1, word);
#else
				max7219_send_matrix(segment + 1, word);
#endif
			}
		}
		xSemaphoreGive(xSendDisplay);
	}
}

/*
 * nastaveni intensity sviceni displeje
 */
void max7219_intensity_set(uint8_t var){
	if( var <= 15 ) max7219_set_matrix(Intensity, var);
}




/*
 * mazani celeho bufferu
 */
void buffer_clear(){
	for(uint8_t segment = 0; segment < MATRIX_SEGMENT_NUM; segment++){
		display_buf[segment].segment64 = 0;
	}
}

/*
 * mazani 5 radku po textu. napr pri rolovani
 */
void buffer_raw_clear_char(uint8_t raw_y){
	for(uint8_t raw = raw_y; raw < raw_y + 5 ; raw++){
		for(uint8_t dispbuf = 0; dispbuf < MATRIX_SEGMENT_NUM; dispbuf++) display_buf[dispbuf].raw[raw] = 0;
	}
}






/*
 * ulozeni nebo smazani pixelu do bufferu
 */

void max7219_display_pixel(int16_t x, int16_t y, uint8_t point) {
	if ((x < 0 || x > DISPLAY_X_PIXEL) || (y < 0 || y > 7)) return; 	// je li pozice mimo display tak ukonci funkci 8
	if (point) display_buf[x / 8].raw[y] |= (1 << (x % 8));				// uloz do segmentu  napr 25/8 = 3segment 1 pozice
	else display_buf[x / 8].raw[y] &= ~(1 << (x % 8));
}

/*
 * mazani  a bufferu
 */
void max7219_display_clear() {
	buffer_clear();
//	max7219_send_display_buf();
}


/* znakova sada pro stopky  3x5 pixelu neco jako 7 segment */
void max7219_send_char3x5(int8_t x, int8_t y, uint8_t character) {
	for (uint8_t column_x = 0; column_x < 3; column_x++) {
		uint8_t char_byte = stopky3x5[character * 3 + column_x];
		char_byte = char_byte >> 3;
		for (uint8_t raw_y = 0; raw_y < 5; raw_y++) {
			max7219_display_pixel(column_x + x, raw_y + y, (char_byte >> (raw_y )) & 1L);
		}
	}
}

/* znakova sada pro stopky  4x8 pixelu neco jako 7 segment */
void max7219_send_char4x8(int8_t x, int8_t y, uint8_t character) {
	for (uint8_t column_x = 0; column_x < 4; column_x++) {
		uint8_t char_byte = stopky4x8[character * 4 + column_x];
//		char_byte = char_byte >> 3;
		for (uint8_t raw_y = 0; raw_y < 8; raw_y++) {
			max7219_display_pixel(column_x + x, raw_y + y, (char_byte >> (raw_y )) & 1L);
		}
	}
}

void max7219_send_char5x5 (int16_t x, int16_t y, uint8_t num){
	uint8_t raw = 0;;
	for(uint8_t raw_i = 0;raw_i< 5; raw_i++){									//nanastavi 0 z 6 radku 0-5
		raw = square5x5[(num * 5) + (4 - raw_i)];								//nacte byte z fontu
		for(uint8_t bit_x = 0; bit_x < 5; bit_x++){
			max7219_display_pixel((x+bit_x), y+raw_i, (raw >> bit_x)& 1L);
		}
	}
}

/* procedura pro vykresleni znaku s diakritikou */
void max7219_send_char5x5_diak (int16_t x, int16_t y, uint8_t num, uint8_t diak){
//	printf("send char Znak: '%c', diakritika: %d\n", num, diak);
	for(uint8_t col = 0; col < 5; col++){
		uint8_t col_byte = square5x8_diak[num * 5 + col];
		if(diak) {
			col_byte |= (diakritiky[diak][col] >> 1); //je li nejaka diakritika - zacina od 1 tak vyber z tabulky
//			printf("byte %d = %X\t", col, col_byte);
		}
		for(uint8_t row = 0; row < 8; row++){
			max7219_display_pixel(x + col, y + row, (col_byte >> row) & 0x01);
		}
	}
}


utf8_cz_char_t decode_utf8_cz_char(const char **str) {
	uint8_t c = (uint8_t)(*(*str));
	utf8_cz_char_t out = { '?', DIAC_NONE };

	if (c < 0x80) {
		out.base_ascii = c;
		(*str)++;
		return out;
	}

	if ((c & 0xE0) == 0xC0) {
		uint8_t high = c;
		uint8_t low = (uint8_t)(*(*str + 1));
		uint16_t unicode = ((high & 0x1F) << 6) | (low & 0x3F);

		switch (unicode) {
			// 🔡 MALÁ PÍSMENA
			case 0x010D: out = (utf8_cz_char_t){'c', DIAC_HACEK}; break; // č
			case 0x010F: out = (utf8_cz_char_t){'d', DIAC_HACEK}; break; // ď
			case 0x011B: out = (utf8_cz_char_t){'e', DIAC_HACEK}; break; // ě
			case 0x0148: out = (utf8_cz_char_t){'n', DIAC_HACEK}; break; // ň
			case 0x0159: out = (utf8_cz_char_t){'r', DIAC_HACEK}; break; // ř
			case 0x0161: out = (utf8_cz_char_t){'s', DIAC_HACEK}; break; // š
			case 0x0165: out = (utf8_cz_char_t){'t', DIAC_HACEK}; break; // ť
			case 0x017E: out = (utf8_cz_char_t){'z', DIAC_HACEK}; break; // ž

			case 0x00E1: out = (utf8_cz_char_t){'a', DIAC_CARKA}; break; // á
			case 0x00E9: out = (utf8_cz_char_t){'e', DIAC_CARKA}; break; // é
			case 0x00ED: out = (utf8_cz_char_t){'i', DIAC_CARKA}; break; // í
			case 0x00F3: out = (utf8_cz_char_t){'o', DIAC_CARKA}; break; // ó
			case 0x00FA: out = (utf8_cz_char_t){'u', DIAC_CARKA}; break; // ú
			case 0x00FD: out = (utf8_cz_char_t){'y', DIAC_CARKA}; break; // ý

			case 0x016F: out = (utf8_cz_char_t){'u', DIAC_KROUZEK}; break; // ů
			
			case 0x013E: out = (utf8_cz_char_t){'l', DIAC_MEKCEN_L}; break; // ľ
			case 0x0155: out = (utf8_cz_char_t){'r', DIAC_CARKA}; break; // r s ,
			case 0x013A: out = (utf8_cz_char_t){'l', DIAC_CARKA}; break; // ĺ

			// 🔠 VELKÁ PÍSMENA
			case 0x010C: out = (utf8_cz_char_t){'C', DIAC_HACEK}; break; // Č
			case 0x010E: out = (utf8_cz_char_t){'D', DIAC_HACEK}; break; // Ď
			case 0x011A: out = (utf8_cz_char_t){'E', DIAC_HACEK}; break; // Ě
			case 0x0147: out = (utf8_cz_char_t){'N', DIAC_HACEK}; break; // Ň
			case 0x0158: out = (utf8_cz_char_t){'R', DIAC_HACEK}; break; // Ř
			case 0x0160: out = (utf8_cz_char_t){'S', DIAC_HACEK}; break; // Š
			case 0x0164: out = (utf8_cz_char_t){'T', DIAC_HACEK}; break; // Ť
			case 0x017D: out = (utf8_cz_char_t){'Z', DIAC_HACEK}; break; // Ž

			case 0x00C1: out = (utf8_cz_char_t){'A', DIAC_CARKA}; break; // Á
			case 0x00C9: out = (utf8_cz_char_t){'E', DIAC_CARKA}; break; // É
			case 0x00CD: out = (utf8_cz_char_t){'I', DIAC_CARKA}; break; // Í
			case 0x00D3: out = (utf8_cz_char_t){'O', DIAC_CARKA}; break; // Ó
			case 0x00DA: out = (utf8_cz_char_t){'U', DIAC_CARKA}; break; // Ú
			case 0x00DD: out = (utf8_cz_char_t){'Y', DIAC_CARKA}; break; // Ý

			case 0x016E: out = (utf8_cz_char_t){'U', DIAC_KROUZEK}; break; // Ů
			
			case 0x013D: out = (utf8_cz_char_t){'L', DIAC_MEKCEN_L}; break; // Ľ
			case 0x0154: out = (utf8_cz_char_t){'R', DIAC_CARKA}; break; // Ŕ
			case 0x0139: out = (utf8_cz_char_t){'L', DIAC_CARKA}; break; // Ĺ

			default: break;
		}

		(*str) += 2;
		return out;
	}

	(*str)++;
	return out;
}


/* vzkresleni stringu utf8 */
void max7219_str_utf8(int16_t x, int16_t y, const char *str) {
	while (*str) {
		utf8_cz_char_t znak = decode_utf8_cz_char(&str);
		if (znak.base_ascii >= 32 && znak.base_ascii <= 127) {
			max7219_send_char5x5_diak(x, y, znak.base_ascii - 32, znak.diakritika);
			x += CHAR_OFFSET;
		}
	}
}

void test_utf8_char(const char *utf8str) {
    const char *p = utf8str;
    utf8_cz_char_t znak = decode_utf8_cz_char(&p);

    printf("Znak: '%c', diakritika: %d\n", znak.base_ascii, znak.diakritika);

    // vykresli ho na displej (napr. x=0, y=0)
    max7219_display_clear();
    max7219_send_char5x5_diak(0, 0, znak.base_ascii - 32, znak.diakritika);
    max7219_send_display_buf();
}



/*
 * vezme znak a prevede na data z tabulky
 */
void max7219_char (int16_t x, int16_t y, char c){
//	printf("max7219_char = %d = %c\n", (uint8_t)c,c);
	max7219_send_char5x5_diak(x, y, c-32, 0);
}

/*
 * odesle string na displej
 */
void max7219_str(int16_t x, int16_t y, char *c) {
	int16_t xx = x;
	int16_t len = strlen(c);
	int16_t i = len;
	while (i) {
		max7219_char(xx, y, c[len - (i--)]);
		xx += CHAR_OFFSET;
	}
}


/*
 * rolovani stringu doleva na 0 se zbrzdi a odjede z obrazovky
 * nastaveni prilet prodleva odlet
 */
void max7219_str_roll(int16_t y, char *c, uint16_t incoming, uint16_t stay, uint16_t outgoing) {
	int16_t lenstring = 0L - ((strlen(c) * CHAR_OFFSET));			//pocet pixelu horizontalne k vykresleni
	for (int16_t pixel_x = 32; pixel_x > lenstring; pixel_x--) {
		max7219_str(pixel_x, y, c);
//		max7219_send_display_buf();
		if (pixel_x > 0) 	vTaskDelay(incoming);
		if (pixel_x == 0)	vTaskDelay(stay);
		if (pixel_x < 0)	vTaskDelay(outgoing);
		max7219_send_display_buf();
		max7219_display_clear();
//		buffer_raw_clear_char(y);
	}
}

/* rolovani stringu utf8 */
void max7219_str_utf8_roll(int16_t y, const char *str, uint16_t incoming, uint16_t stay, uint16_t outgoing) {
	const char *p = str;
	int16_t num_chars = 0;

	// 1) Spočítej znaky (i UTF-8) pro výpočet délky v pixelech
	while (*p) {
		decode_utf8_cz_char(&p);
		num_chars++;
	}

	int16_t len_px = 0L - (num_chars * CHAR_OFFSET); // šířka textu v pixelech

	// 2) Posouvej text zprava doleva
	for (int16_t pixel_x = 32; pixel_x > len_px; pixel_x--) {
		const char *p2 = str;
		int16_t x = pixel_x;

		// 3) Procházej znaky a vykresluj
		while (*p2) {
			utf8_cz_char_t znak = decode_utf8_cz_char(&p2);
			if (znak.base_ascii >= 32 && znak.base_ascii <= 127) {
				max7219_send_char5x5_diak(x, y, znak.base_ascii - 32, znak.diakritika);
				x += CHAR_OFFSET;
			}
		}

		// 4) Delay podle fáze pohybu
		if (pixel_x > 0)      vTaskDelay(incoming);
		else if (pixel_x == 0) vTaskDelay(stay);
		else                  vTaskDelay(outgoing);

		max7219_send_display_buf();
		max7219_display_clear();
	}
}


/*
 * rolovani stringu doleva na 0 se zbrzdi urceno pro datum
 */
void max7219_str_roll_date(int16_t y, char *c) {
	int16_t lenstring = 0L - ((strlen(c) * CHAR_OFFSET));			//pocet pixelu horizontalne k vykresleni
	uint16_t stay = registry.scroll_speed;
	if (stay < 50) stay = 50;
	if (stay > 300) stay = 300;
	for (int16_t pixel_x = 32; pixel_x > lenstring; pixel_x--) {
		max7219_str(pixel_x, y, c);
//		max7219_send_display_buf();
		if (pixel_x > 0) 	vTaskDelay(2);
		if (pixel_x == 0)	vTaskDelay(stay);
		if (pixel_x < 0)	vTaskDelay(3);
		max7219_send_display_buf();
		max7219_display_clear();
//		buffer_raw_clear_char(y);
	}
}

void max7219_str_utf8_roll_date(int16_t y, const char *str) {
	const char *p = str;
	int16_t num_chars = 0;
	uint16_t stay = registry.scroll_speed;
	if (stay < 50) stay = 50;
	if (stay > 300) stay = 300;

	// Spočítej znaky
	while (*p) {
		decode_utf8_cz_char(&p);
		num_chars++;
	}

	int16_t len_px = 0L - (num_chars * CHAR_OFFSET); // délka v pixelech

	for (int16_t pixel_x = 32; pixel_x > len_px; pixel_x--) {
		const char *p2 = str;
		int16_t x = pixel_x;

		while (*p2) {
			utf8_cz_char_t znak = decode_utf8_cz_char(&p2);
			if (znak.base_ascii >= 32 && znak.base_ascii <= 127) {
				max7219_send_char5x5_diak(x, y, znak.base_ascii - 32, znak.diakritika);
				x += CHAR_OFFSET;
			}
		}

		if (pixel_x > 0)      vTaskDelay(2);
		else if (pixel_x == 0) vTaskDelay(stay);
		else                  vTaskDelay(3);

		max7219_send_display_buf();
		max7219_display_clear();
	}
}



void max7219_line_L2R_1s(int8_t x, int8_t y, int8_t len){
	for(int8_t pozicex = x ; pozicex < x+len; pozicex++){
		max7219_display_pixel(pozicex, y, 1);
	}
}



/*
 * nastav do bufferu linku sekund
 */
void sec_bin_to_buf(uint8_t secundy){
	for(uint8_t i = 0;i < 8;i++) {
//		max7219_display_pixel(30-i, 7, (secundy>>i)&0b00000001);
		for(uint8_t line = 0; line < 14; line++) max7219_display_pixel(line, 7, 0);
		for(uint8_t dec_sec = 0; dec_sec < (secundy/10);dec_sec++ ) max7219_display_pixel(13-dec_sec, 7, 1);
		for(uint8_t jed_sec = 0; jed_sec < (secundy%10);jed_sec++ ) max7219_display_pixel(jed_sec, 7, 1);
	}
}

/*
posli do bufferu info  o intenzite jasu z ledky
*/
#define START_PIXEL 16
void intensity_bin_to_buf(void){
	for(uint8_t line_X = START_PIXEL; line_X < START_PIXEL + 16; line_X++){
		max7219_display_pixel(line_X, 7, 0);
	}
	for(uint8_t line_X = START_PIXEL; line_X < START_PIXEL + registry.ambient_sensor_light; line_X++){
		max7219_display_pixel(line_X, 7, 1);
	}
}

/*
 * vykresli cas do bufferu a
 * blika dvojtecku v zavislosti,
 * jestli je sekunda suda, nebo licha
 */
void max_7219_time_show(uint8_t hh, uint8_t mm, uint8_t ss){
	char time_buf[10];
	max7219_display_clear();
	if(ss %2) max7219_char(14, 1, ':');
	else max7219_char(13, 1, ' ');
	sprintf(time_buf,"%02d",hh);
	max7219_str(2, 1, time_buf);
	sprintf(time_buf,"%02d",mm);
	max7219_str(19, 1, time_buf);
}

/*
 * vertikalni animace cisla dolu
 */
void num_anim_ver(int8_t x, int8_t y, uint8_t num) {
	max7219_char(x, y, ' ');

	for (int8_t yy = 7; yy >= y; --yy) {
		max7219_char(x, yy + 1, ' ');
		max7219_char(x, yy, (num % 10) + 48);
		max7219_send_display_buf();
		vTaskDelay(3);
	}
}

void max_7219_ful_time_show_anim(MY_TIME * time_anim){
	num_anim_ver(19 + 6, 1, (time_anim->mm %10));
	num_anim_ver(19, 1, (time_anim->mm /10));
	num_anim_ver(2 + 6, 1, (time_anim->hh %10));
	num_anim_ver(2, 1, (time_anim->hh /10));
}


void max_7219_time_anim_vertical(uint8_t hh, uint8_t mm, uint8_t ss){
	static MY_TIME last_time = {0};
	bool night_quiet = is_night_quiet_active_now();
	if (night_quiet) {
		char hh_buf[3];
		char mm_buf[3];
		hh_buf[0] = (char)('0' + ((hh / 10) % 10));
		hh_buf[1] = (char)('0' + (hh % 10));
		hh_buf[2] = '\0';
		mm_buf[0] = (char)('0' + ((mm / 10) % 10));
		mm_buf[1] = (char)('0' + (mm % 10));
		mm_buf[2] = '\0';
		max7219_str(2, 1, hh_buf);
		max7219_char(14, 1, ':');
		max7219_str(19, 1, mm_buf);
		for (uint8_t line = 0; line < 14; line++) max7219_display_pixel(line, 7, 0);
	} else {
		if(ss %2) max7219_char(14, 1, ':');
		else max7219_char(14, 1, ' ');
		if(last_time.mm %10 != mm %10){
			num_anim_ver(19 + 6, 1, mm %10);
		}
		if(last_time.mm /10 != mm /10){
			num_anim_ver(19, 1, mm / 10);
		}
		if(last_time.hh %10 != hh %10){
			num_anim_ver(2 + 6, 1, hh %10);
		}
		if(last_time.hh /10 != hh /10){
			num_anim_ver(2, 1, hh /10);
		}
		sec_bin_to_buf(ss);
	}
	if (!night_quiet && registry.show_ambient_bar) {
		intensity_bin_to_buf();
	} else {
		for(uint8_t line_X = START_PIXEL; line_X < START_PIXEL + 16; line_X++) {
			max7219_display_pixel(line_X, 7, 0);
		}
	}
	max7219_send_display_buf();
	last_time.hh = hh;
	last_time.mm = mm;
	last_time.ss = ss;
}

void max_729_send_percent (int8_t percent){
			// vypis %na diplej
		char percent_str[6];
		snprintf(percent_str, sizeof(percent_str), "%3d%%", percent);
		max7219_display_clear();
		max7219_str(1, 1, percent_str);
		max7219_send_display_buf();
}
