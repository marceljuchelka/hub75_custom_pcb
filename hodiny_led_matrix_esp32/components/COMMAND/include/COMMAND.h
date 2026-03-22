/*

*/

#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* mereni ambientniho svetla   */


#define prumer_count 100
#define delay_sec		5
#define HYSTERESIS_THRESHOLD 6  // Nastavte podle potreby
#define MAX_INTENSITY 255       // Maximální hodnota intenzity
#define MIN_INTENSITY 0         // Minimální hodnota intenzity
#define INTENSITY_RANGE	(MAX_INTENSITY - MIN_INTENSITY)
#define ADC_MIN 700        		// Minimální hodnota ADC (kalibrace pro LED senzor)
#define ADC_MAX 1600        	// Maximální hodnota ADC (kalibrace pro LED senzor)

#define LOAD_TRESHOLD_S3 {0.33f, 0.67f, 1.33f, 2.67f, 3.33f, 5.0f, 10.0f, 15.0f, 30.0f, 40.0f, 53.33f, 60.0f, 73.33f, 86.67f, 93.33f}
#define LOAD_TRESHOLD {6.0f, 12.0f, 18.0f, 24.0f, 30.0f, 36.0f, 42.0f, 48.0f, 54.0f, 60.0f, 66.0f, 72.0f, 78.0f, 84.0f, 93.33f}


#define SWAP_ENDIAN16(x) (((x) >> 8) | ((x) << 8))
#define SWAP_ENDIAN32(x) (((x) >> 24) | (((x) & 0x00FF0000) >> 8) | (((x) & 0x0000FF00) << 8) | ((x) << 24))


#define WEB_BASE_URL "esphodiny.eu"
#define MAX_RESPONS_BUFFER	256
//#define NAME_DAY_SERVER "https://svatky.adresa.info/txt"
#define NAME_DAY_SERVER "https://" WEB_BASE_URL "/svatky.php"
#define NAME_DAY_SERVER_DIAK "https://" WEB_BASE_URL "/svatky_CS_SK.php"

extern char svatek[MAX_RESPONS_BUFFER];

extern TaskHandle_t	light_read;
extern TaskHandle_t	read_switch;
extern TaskHandle_t	ota_handle;





typedef struct{
	int64_t 	start;
	int64_t 	look;
	int64_t 	hold;
	int64_t 	stop;
	int32_t		debounce_timeout;
	uint32_t	digit;
}STOPKY_T;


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
extern void spiffs_init(void);
extern void events_refresh_today(void);
extern bool events_get_next_text(char *out, size_t out_len);
extern bool is_night_quiet_active_now(void);
extern void piezo_sound_init(void);
extern void piezo_set_idle_level(bool high);
extern void piezo_sound_envelope(uint32_t freq_hz, uint32_t ramp_ms, uint32_t hold_ms, uint32_t silence_ms, uint16_t duty_max);
extern void piezo_sound_test_cycle(void);
