/*
 * knihovna pro MAX7219
 */

#include "esp_system.h"

//#define ESP32_S3	

//#define LED_MARTIX			8x8
#define SEGMENT_LED_Y		8		//pocet led na segmentu Y
#define SEGMENT_LED_X		8		//pocet led na segmentu X
#define MATRIX_SEGMENT_NUM	4		//kolik je segmentu v displeji
#define DISPLAY_X_PIXEL		SEGMENT_LED_X * MATRIX_SEGMENT_NUM	//pocet pixelu v radku x


#ifdef	ESP32_S3
#define MAX7219_DATA_PIN	4
#define MAX7219_CS_PIN		5
#define MAX7219_CLK_PIN		6


#else
#define MAX7219_DATA_PIN	25
#define MAX7219_CLK_PIN		26
#define MAX7219_CS_PIN		27
#endif

#define  CHAR_OFFSET		6
#define stopky_char_offset	46




/*
 * konstanty registru
 */

typedef	enum {
	No_Op,
	Digit_0,
	Digit_1,
	Digit_2,
	Digit_3,
	Digit_4,
	Digit_5,
	Digit_6,
	Digit_7,
	Decode_Mode,
	Intensity,
	Scan_Limit,
	Shutdown,
	Display_Test	=	0x0F
}MAX7219_CONTROL_REGISTER_T;

typedef union {
	uint64_t segment64;				//pocet led v segmentu
	uint8_t	raw[8];					//pocer radku v segmentu
	struct{
		uint8_t raw1;				//radek1
		uint8_t raw2;
		uint8_t raw3;
		uint8_t raw4;
		uint8_t raw5;
		uint8_t raw6;
		uint8_t raw7;
		uint8_t raw8;
	};
}MATRIX_SEGMENT_T;

typedef union{
	MATRIX_SEGMENT_T matrix_display[MATRIX_SEGMENT_NUM];
	uint8_t raw [MATRIX_SEGMENT_NUM * SEGMENT_LED_Y];
	struct{
		uint8_t pixel :1;
	};
}MATRIX_DISPLAY_T;


typedef struct{
	uint8_t hh;
	uint8_t mm;
	uint8_t ss;
}MY_TIME;

typedef enum {
    DIAC_NONE,
    DIAC_HACEK,
    DIAC_CARKA,
    DIAC_KROUZEK,
    DIAC_MEKCEN_L
} diakritika_t;

typedef struct {
    uint16_t unicode;
    char base_char;          // např. 'c'
    diakritika_t diak;
} cz_decompose_t;

typedef struct {
	uint8_t base_ascii;      // index do square5x8_diak[]
	uint8_t diakritika;      // DIAC_*
} utf8_cz_char_t;


extern const uint8_t stopky3x5[];
extern const uint8_t square5x5[];
extern const uint8_t square5x8_diak[];
extern const uint8_t diakritiky[][5];
extern const uint8_t stopky4x8[];

/* globalni promenna pro prenos intensity z led*/
extern uint8_t intensity_diasplay;


extern void max7219_init(void);
extern void max7219_send_word_2pin(uint16_t word);
extern void max7219_display_clear();
extern void max7219_send_matrix(uint8_t matrix_num, uint16_t word);
extern void max7219_set_matrix(uint16_t reg_max, uint8_t value );
extern void max7219_send_display_buf();
extern void max7219_display_pixel (int16_t x, int16_t y, uint8_t point);
extern void max7219_intensity_set(uint8_t var);
extern void max7219_send_char4x6 (int8_t x, int8_t y, uint8_t num);
extern void max7219_send_char3x5 (int8_t x, int8_t y, uint8_t num);
extern void max7219_send_char5x5 (int16_t x, int16_t y, uint8_t num);
extern void max7219_char (int16_t x, int16_t y, char c);
extern void max7219_str (int16_t x, int16_t y, char *c);
extern void max7219_str_roll(int16_t y, char *c, uint16_t incoming, uint16_t stay, uint16_t outgoing);
extern void max_7219_time_show(uint8_t hh, uint8_t mm, uint8_t ss);
extern void vTask_render_20ms(void * arg);
extern void max7219_str_roll_date(int16_t y, char *c);
extern void max7219_line_L2R_1s(int8_t x, int8_t y, int8_t len);
extern void max_7219_time_anim_vertical(uint8_t hh, uint8_t mm, uint8_t ss);
extern void max_7219_ful_time_show_anim(MY_TIME * time_anim);
extern void max7219_send_char3x5(int8_t x, int8_t y, uint8_t character);	//znakova sada pro stopky
extern void max7219_send_char4x8(int8_t x, int8_t y, uint8_t character);
extern void stopky_2_disp(void);
extern void func_stopky();
extern void test_spi(void);
/* funkce pro diakritiku */
extern void max7219_str_utf8(int16_t x, int16_t y, const char *str);
extern void max7219_str_utf8_roll(int16_t y, const char *str, uint16_t incoming, uint16_t stay, uint16_t outgoing);
extern void max7219_str_utf8(int16_t x, int16_t y, const char *str);
extern void test_utf8_char(const char *utf8str);
extern void max7219_str_utf8_roll_date(int16_t y, const char *str);
extern void max_729_send_percent (int8_t percent);



