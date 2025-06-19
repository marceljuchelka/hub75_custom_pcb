/*

*/

#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* mereni ambientniho svetla   */
#define adc_channel_led_sensor	ADC_CHANNEL_4
#define LED_SENSOR_GPIO			GPIO_NUM_32
#define prumer_count 400
#define delay_sec		5
#define HYSTERESIS_THRESHOLD 2  // Nastavte podle potřeby
#define MAX_INTENSITY 15        // Maximální hodnota intenzity
#define MIN_INTENSITY 0         // Minimální hodnota intenzity
#define INTENSITY_RANGE	(MAX_INTENSITY - MIN_INTENSITY)
#define ADC_MIN 1        		// Minimální hodnota ADC
#define ADC_MAX 3000        	// Maximální hodnota ADC





#define SWAP_ENDIAN16(x) (((x) >> 8) | ((x) << 8))
#define SWAP_ENDIAN32(x) (((x) >> 24) | (((x) & 0x00FF0000) >> 8) | (((x) & 0x0000FF00) << 8) | ((x) << 24))

#define SW_1	GPIO_NUM_10
#define SW_2	GPIO_NUM_11

#define MAX_RESPONS_BUFFER	100
//#define NAME_DAY_SERVER "https://svatky.adresa.info/txt"
#define NAME_DAY_SERVER "https://fota.vipro.cz/svatky.php"
#define NAME_DAY_SERVER_DIAK "https://fota.vipro.cz/svatky_CS_SK.php"

extern char svatek[MAX_RESPONS_BUFFER];

extern TaskHandle_t	light_read;
extern TaskHandle_t	read_switch;
extern TaskHandle_t	ota_handle;




#define TIMER_SET	GPIO_NUM_17		//propoj level 0 = spusteni stopek
typedef struct{
	int64_t 	start;
	int64_t 	look;
	int64_t 	hold;
	int64_t 	stop;
	int32_t		debounce_timeout;
	uint32_t	digit;
}STOPKY_T;

#define TIMER_BUTTON_1	GPIO_NUM_32
#define TIMER_BUTTON_2	GPIO_NUM_33

typedef enum {
	stopky_reset,		//flag stopky jsou resetovany
	stopky_start,		//flag jsou li spusteny stopky
	stopky_run,			//flag stopky bezi
	stopky_pause,		//flag stopky pauza
}STOPKY_FLAG_T;

extern STOPKY_T stopky;

extern void vTasklightReadOneShot(void *arg);
extern void vTaskSwitchControl(void *arg);
extern void http_get_name_day_from_server();
extern void flash_data_write(char *flash_name, char *data);
extern  esp_err_t adc_cont_init(void);
extern void vTaskLightReadContinual(void *arg);
