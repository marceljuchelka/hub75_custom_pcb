#include "dirent.h"
#include "esp_adc/adc_continuous.h"
#include "esp_adc/adc_filter.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_spiffs.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_tls.h"
#include "esp_vfs.h"
#include "esp_vfs_fat.h"
#include "esp_wifi.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/projdefs.h"
#include "freertos/task.h"
#include "hal/adc_types.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <stdbool.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <cJSON.h>

#include "../../main/main.h"
#include "../../main/board.h"
#include "../COMUNICATION/include/COMUNICATION.h"
#include "../MJ_HDC1080/hdc1080.h"
#include "../MK_WIFI/include/MK_WIFI.h"
#include "display.h"
#include "../MY_MAX7219/include/MY_MAX7219.h"
#include "../MY_OTA/include/MY_OTA.h"
#include "../CONFIG/include/CONFIG.h"
#include "../ALARM/include/ALARM.h"
#include "COMMAND.h"

#include "soc/gpio_num.h"
#include "soc/soc_caps.h"
#include "time.h"

TaskHandle_t light_read;
TaskHandle_t read_switch;
TaskHandle_t ota_handle;

STOPKY_T stopky;

char svatek[MAX_RESPONS_BUFFER];

#define EVENTS_FILE_PATH SPIFFS_BASE_PATH "/events.json"
#define EVENTS_MAX_TODAY 8
#define PIEZO_PWM_MAX_DUTY 1023U

static char s_events_today[EVENTS_MAX_TODAY][MAX_RESPONS_BUFFER];
static uint8_t s_events_today_count;
static uint8_t s_events_today_index;
static bool s_piezo_idle_high;

static bool is_in_night_window(int hour_now, int min_now, int start_hh, int start_mm, int end_hh, int end_mm) {
	int now = hour_now * 60 + min_now;
	int start = start_hh * 60 + start_mm;
	int end = end_hh * 60 + end_mm;
	if (start == end) return true;
	if (start < end) return (now >= start && now < end);
	return (now >= start || now < end); // pres pulnoc
}

static int calc_display_intensity(int base_intensity) {
	int corrected = base_intensity + registry.ambient_offset;
	if (corrected < 0) corrected = 0;
	if (corrected > 255) corrected = 255;

	if (registry.night_mode_enable) {
		time_t now = 0;
		struct tm tm_now = {0};
		time(&now);
		localtime_r(&now, &tm_now);
		if (is_in_night_window(tm_now.tm_hour, tm_now.tm_min,
		    registry.night_start_hh, registry.night_start_mm,
		    registry.night_end_hh, registry.night_end_mm)) {
			corrected = registry.night_intensity;
		}
	}

	return corrected;
}

void piezo_sound_init(void) {
	ledc_timer_config_t timer_cfg = {
		.speed_mode = LEDC_LOW_SPEED_MODE,
		.duty_resolution = LEDC_TIMER_10_BIT,
		.timer_num = LEDC_TIMER_1,
		.freq_hz = 2000,
		.clk_cfg = LEDC_AUTO_CLK,
	};
	ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

	ledc_channel_config_t ch_cfg = {
		.gpio_num = PIEZO,
		.speed_mode = LEDC_LOW_SPEED_MODE,
		.channel = LEDC_CHANNEL_0,
		.intr_type = LEDC_INTR_DISABLE,
		.timer_sel = LEDC_TIMER_1,
		.duty = 0,
		.hpoint = 0,
	};
	ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));

	s_piezo_idle_high = (registry.piezo_idle_high != 0);
	piezo_set_idle_level(s_piezo_idle_high);
}

static void piezo_set_duty(uint32_t duty, uint32_t duty_max) {
	if (duty > duty_max) duty = duty_max;
	uint32_t hw_duty = duty;
	if (s_piezo_idle_high) {
		hw_duty = PIEZO_PWM_MAX_DUTY - duty;
	}
	ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, hw_duty);
	ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void piezo_set_idle_level(bool high) {
	s_piezo_idle_high = high;
	const uint32_t idle_duty = s_piezo_idle_high ? PIEZO_PWM_MAX_DUTY : 0U;
	ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, idle_duty);
	ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void piezo_sound_envelope(uint32_t freq_hz, uint32_t ramp_ms, uint32_t hold_ms, uint32_t silence_ms, uint16_t duty_max) {
	if (freq_hz == 0) return;

	const uint32_t step_ms = 50;
	ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_1, freq_hz);

	// Fast path: bez nabehu/utlumu hraj presne hold_ms.
	// Pouziva se hlavne pro prehravani melodie, aby delka tonu odpovidala zadani.
	if (ramp_ms == 0) {
		piezo_set_duty(duty_max, duty_max);
		vTaskDelay(pdMS_TO_TICKS(hold_ms));
		piezo_set_idle_level(s_piezo_idle_high);
		vTaskDelay(pdMS_TO_TICKS(silence_ms));
		return;
	}

	uint32_t steps = ramp_ms / step_ms;
	if (steps == 0) steps = 1;

	for (uint32_t i = 0; i <= steps; ++i) {
		uint32_t duty = ((uint32_t)duty_max * i) / steps;
		piezo_set_duty(duty, duty_max);
		vTaskDelay(pdMS_TO_TICKS(step_ms));
	}

	vTaskDelay(pdMS_TO_TICKS(hold_ms));

	for (int32_t i = (int32_t)steps; i >= 0; --i) {
		uint32_t duty = ((uint32_t)duty_max * (uint32_t)i) / steps;
		piezo_set_duty(duty, duty_max);
		vTaskDelay(pdMS_TO_TICKS(step_ms));
	}

	piezo_set_idle_level(s_piezo_idle_high);
	vTaskDelay(pdMS_TO_TICKS(silence_ms));
}

void piezo_sound_test_cycle(void) {
	/* 5s nabeh, 1s plna hlasitost, 5s utlum, 1s ticho; max 50% duty */
	piezo_sound_envelope(2200, 5000, 1000, 1000, 512);
}

bool is_night_quiet_active_now(void) {
	if (!registry.night_mode_enable) return false;
	time_t now = 0;
	struct tm tm_now = {0};
	time(&now);
	localtime_r(&now, &tm_now);
	return is_in_night_window(tm_now.tm_hour, tm_now.tm_min,
	    registry.night_start_hh, registry.night_start_mm,
	    registry.night_end_hh, registry.night_end_mm);
}

void vTaskScLine(void *arg) {
	while (1) {
		if (!(xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_smartconfig_on))) {
			display_clear();
			display_render();
			sc_line_task = NULL;
			vTaskDelete(NULL);
		}
		display_text_scroll(1, "mobil start esp config!", 1, 100, 4); // napise hlasku na diplej
		for (uint8_t x = 1; x < 30; x++) {
			if (!(xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_smartconfig_on))) {
				display_clear();
				display_render();
				sc_line_task = NULL;
				vTaskDelete(NULL);
			}
			display_pixel(x, 4, 1);
			display_render();
			vTaskDelay(100);
		}
		display_clear();
	}
}

/*
 * nacteni okoli z LED diody  vysledek je 0-16
 */

#define ADC_CONT_BUFFER 2048
#define ADC_CONT_FRAME 2048

adc_continuous_handle_t adc_handle;

esp_err_t adc_cont_init(void) {

	adc_continuous_handle_cfg_t adc_handle_cfg = {.conv_frame_size = ADC_CONT_FRAME, .max_store_buf_size = ADC_CONT_BUFFER};

	ESP_ERROR_CHECK(adc_continuous_new_handle(&adc_handle_cfg, &adc_handle));

	/* zjisteni kanalu podle gpio kde je led */
	adc_unit_t unit = ADC_UNIT_1;
	adc_channel_t channel;

	ESP_ERROR_CHECK(adc_continuous_io_to_channel(LED_SENSOR_GPIO, &unit, &channel));
	ESP_LOGI("ADC_INIT", "unit %d  channel  %d \n", unit, channel);

	/* nastaveni prevodniku kanalu  kde je led*/
	adc_digi_pattern_config_t led_pattern = {.channel = channel, .unit = unit, .bit_width = ADC_BITWIDTH_11, .atten = ADC_ATTEN_DB_2_5};

	//	adc_continuous_iir_filter_enable(NULL);

	adc_continuous_config_t adc_led_cfg = {.conv_mode = ADC_CONV_SINGLE_UNIT_1, .format = ADC_DIGI_OUTPUT_FORMAT_TYPE1, .sample_freq_hz = SOC_ADC_SAMPLE_FREQ_THRES_LOW, .pattern_num = 1, .adc_pattern = &led_pattern};

	/* pridani led do handleru */
	ESP_ERROR_CHECK(adc_continuous_config(adc_handle, &adc_led_cfg));

	/* start adc*/
	ESP_ERROR_CHECK(adc_continuous_start(adc_handle));
	return ESP_OK;
}

void vTaskLightReadContinual(void *arg) {
	esp_err_t err;

	const char *TAG = "LIGHT READ CONT";
	int8_t last_ambient = 0;
	/* nastaveni adc prevodniku  */
	uint8_t intensity_led = 0;
	//	uint64_t adc_prumer = 0;
	uint8_t data[ADC_CONT_BUFFER] = {0};
	uint32_t data_len;
	uint16_t result = 0;
	float thresholds[] = LOAD_TRESHOLD;
	while (1) {

		err = adc_continuous_read(adc_handle, data, ADC_CONT_BUFFER, &data_len, 1000);

		if (err == ESP_OK) {
			uint32_t average = 0;
			uint32_t sample_count = data_len / SOC_ADC_DIGI_RESULT_BYTES;
			for (uint_fast16_t i = 0; i < data_len; i += SOC_ADC_DIGI_RESULT_BYTES) {
				adc_digi_output_data_t *frame = (adc_digi_output_data_t *)&data[i];
				//				uint32_t channel = frame->type2.channel;
				uint16_t data = frame->type2.data;
				//				printf("%d, \tchannel %d, \tdata %d,", i, (uint8_t)channel, data);
				//				if(counter++ %8 == 0) printf("\n");
				average += data;
			}
			result = average / sample_count;
		}
		/* rucni kalibrace na cervenou led */
		//		int32_t scaled = (int32_t)result - ADC_MIN;
		//		if (scaled < 0) scaled = 0;
		//		intensity_led = scaled * (INTENSITY_RANGE - 1) / (ADC_MAX - ADC_MIN);
		//		if (intensity_led > MAX_INTENSITY) intensity_led = MAX_INTENSITY;
		//		if (intensity_led < MIN_INTENSITY) intensity_led = MIN_INTENSITY;

		float percent_adc = 100.0f * (result - ADC_MIN) / (ADC_MAX - ADC_MIN);
		if (percent_adc > 100.0f) percent_adc = 100.0f; // ochrana proti přetečení

		for (intensity_led = 0; intensity_led < 15; intensity_led++) {
			if (percent_adc < thresholds[intensity_led]) break;
		}

		/*  vypis hodnot  */
		ESP_LOGI(TAG, "\n intensiti led = %d,  result = %d \n", intensity_led, result);
		//		char buf[10];
		//		sprintf(buf, "%d", result);
		//		max7219_display_clear();
		//		max7219_str(1, 1, buf);
		//		max7219_send_display_buf();

		// Aplikujte hysterezi pouze pokud rozdíl překročí prahovou hodnotu nebo pokud se blížíme k minimální či maximální hodnotě
		if (abs(intensity_led - last_ambient) >= HYSTERESIS_THRESHOLD || intensity_led >= MAX_INTENSITY || intensity_led == MIN_INTENSITY) {
			int diff = (int)intensity_led - (int)last_ambient;
			// Zrychleni reakce: vetsi krok pri velkem rozdilu, aby dobeh byl do 2-3 s.
			int step = abs(diff) / 5;
			if (step < 10) step = 10;
			if (step > 30) step = 30;

			if (diff > 0) {
				int next = (int)last_ambient + step;
				if (next > (int)intensity_led) next = (int)intensity_led;
				last_ambient = (uint8_t)next;
			} else if (diff < 0) {
				int next = (int)last_ambient - step;
				if (next < (int)intensity_led) next = (int)intensity_led;
				if (next < 0) next = 0;
				last_ambient = (uint8_t)next;
			}

			// Ujistěte se, že intenzita nepřekročí maximální hodnotu ani neklesne pod minimální
			if (last_ambient > MAX_INTENSITY) {
				last_ambient = MAX_INTENSITY;
			}
			registry.ambient_sensor_light = (uint8_t)last_ambient;
			ESP_LOGI(TAG, "last_ambient = %d  \tasl = %d\n", last_ambient, registry.ambient_sensor_light);

				// Nastavte intenzitu displeje
				int corrected_intensity = calc_display_intensity(last_ambient);
				display_set_brightness((uint8_t)corrected_intensity);

			//			ESP_LOGE(TAG, "intensity_led = %d, last ambient %d \n", intensity_led, last_ambient);
		}
		vTaskDelay(pdMS_TO_TICKS(50));
	}
}

void vTasklightReadOneShot(void *arg) {
	const char *TAG = "LIGHT READ ONE";
	uint8_t last_ambient = 0;
	uint32_t debug_ctr = 0;
	float ambient_filtered = 0.0f;
	const float alpha = 0.10f;
	/* nastaveni adc prevodniku  */
	uint8_t intensity_led = 0;
	uint64_t adc_prumer = 0;
	int raw_read = 0;
	//	static uint8_t counter = 0;
	adc_oneshot_unit_handle_t adc1_handle; // konfigurace adc
	adc_oneshot_unit_init_cfg_t init_config1 = {
	    .unit_id = ADC_UNIT_1,
	    .ulp_mode = ADC_ULP_MODE_DISABLE,
	};

	ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle)); // vytvoreni adc handleru

	adc_oneshot_chan_cfg_t config = {
	    .bitwidth = ADC_BITWIDTH_DEFAULT, // nastaveni bitove sirky mereni
	    .atten = ADC_ATTEN_DB_11,	 // nastaveni zesileni vstupu cidla (ledky)
	};
	ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, adc_channel_led_sensor, &config)); // nastaveni vstupu podle datasheetu

	/*spusteni procesu  */
	while (1) {
		/*
		 *	nacteni hodnot ze vstupu a ulozeni do pole
		 */
		adc_prumer = 0;
		for (uint16_t i = 0; i < prumer_count; i++) {
			esp_err_t ret = adc_oneshot_read(adc1_handle, adc_channel_led_sensor, &raw_read);
			if (ret == ESP_OK) {
				adc_prumer += (uint16_t)raw_read;
			} else {
				ESP_LOGE(TAG, "ADC read failed");
				continue; // Případně použijte výchozí hodnotu nebo proveďte další krok
			}
		}
		//		ESP_LOGI(TAG, "adc_prumer %lld\n", adc_prumer / prumer_count );
		uint16_t result = (uint16_t)(adc_prumer / prumer_count);
		float percent_adc = 100.0f * (result - ADC_MIN) / (ADC_MAX - ADC_MIN);
		if (percent_adc < 0.0f) percent_adc = 0.0f;
		if (percent_adc > 100.0f) percent_adc = 100.0f;
		intensity_led = (uint8_t)((percent_adc * MAX_INTENSITY) / 100.0f);
		if (ambient_filtered <= 0.0f) {
			ambient_filtered = (float)intensity_led;
		} else {
			ambient_filtered += ((float)intensity_led - ambient_filtered) * alpha;
		}
		uint8_t intensity_filtered = (uint8_t)ambient_filtered;
		// if ((++debug_ctr % 20U) == 0U) {
		// 	// Ladici vystup: raw ADC, mapovana intenzita a hodnota pro web (registry).
		// 	ESP_LOGI(TAG, "adc=%u pct=%.1f intensity=%u filt=%u web=%u",
		// 	    (unsigned)result, percent_adc,
		// 	    (unsigned)intensity_led, (unsigned)intensity_filtered,
		// 	    (unsigned)registry.ambient_sensor_light);
		// }

		// Aplikujte hysterezi pouze pokud rozdíl překročí prahovou hodnotu nebo pokud se blížíme k minimální či maximální hodnotě
		if (abs(intensity_filtered - last_ambient) >= HYSTERESIS_THRESHOLD || intensity_filtered >= MAX_INTENSITY || intensity_filtered == MIN_INTENSITY) {
			int diff = (int)intensity_filtered - (int)last_ambient;
			// Stabilita: mensi alpha + vyssi hystereze, krok stale rychly pro dobeh.
			int step = abs(diff) / 6;
			if (step < 8) step = 8;
			if (step > 20) step = 20;

			if (diff > 0) {
				int next = (int)last_ambient + step;
				if (next > (int)intensity_filtered) next = (int)intensity_filtered;
				last_ambient = (uint8_t)next;
			} else if (diff < 0) {
				int next = (int)last_ambient - step;
				if (next < (int)intensity_filtered) next = (int)intensity_filtered;
				if (next < 0) next = 0;
				last_ambient = (uint8_t)next;
			}

			// Ujistěte se, že intenzita nepřekročí maximální hodnotu ani neklesne pod minimální
			if (last_ambient > MAX_INTENSITY) {
				last_ambient = MAX_INTENSITY;
			}

				// Nastavte intenzitu displeje
				int corrected_intensity = calc_display_intensity(last_ambient);
				display_set_brightness((uint8_t)corrected_intensity);
			registry.ambient_sensor_light = (uint8_t)last_ambient;
			//			max7219_intensity_set(last_ambient);
			//			ESP_LOGE(TAG, "intensity_led = %d, last ambient %d \n", intensity_led, last_ambient);
		}
		vTaskDelay(pdMS_TO_TICKS(80));
	}
}

/*
 * preruseni obsluhy tlacitek
 */
static void IRAM_ATTR gpio_isr_handler(void *arg) { xTaskResumeFromISR(read_switch); }

/*
 * kontrola stisku tlacitek G34 a G35
 */
void vTaskSwitchControl(void *arg) {
	const char *TAG = "SWITCH";
	uint16_t counter_sw1 = 0, counter_sw2 = 0;

	gpio_config_t pGPIOConfig = {
	    .pin_bit_mask = ((1ULL << SW_1) | (1ULL << SW_2)),
	    .mode = GPIO_MODE_INPUT,
	    .pull_up_en = GPIO_PULLUP_ENABLE,
	    .pull_down_en = GPIO_PULLDOWN_DISABLE,
	    .intr_type = GPIO_INTR_NEGEDGE,
	};
	gpio_config(&pGPIOConfig);

	gpio_isr_register(gpio_isr_handler, NULL, 1, NULL);

	while (1) {
		gpio_intr_enable(SW_1); // spusti preruseni od tlacitek
		gpio_intr_enable(SW_2);
		vTaskSuspend(NULL);	 // suspendne se dokud se nevyvola preruseni
		gpio_intr_disable(SW_1); // vypne preruseni
		gpio_intr_disable(SW_2);

		do {
			if (!gpio_get_level(SW_1)) {
				// Pri zvoneni budiku ma SW1 prioritu: okamzite stop, bez dalsich akci.
				if (alarm_is_ringing()) {
					alarm_request_stop();
					while (!gpio_get_level(SW_1)) vTaskDelay(10);
					break;
				}
				xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_switch_1_1s));
				stopky.start = esp_timer_get_time() / 1000;
				if (counter_sw1++ % 10 == 0) {
					ESP_LOGW(TAG, "SW1 ON %d", counter_sw1);
				}
				if (counter_sw1 == 51) {
					xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_switch_1_5s));
					xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_1_1s));
				}
			}

			if (!gpio_get_level(SW_2)) {
				// Pri zvoneni budiku ma SW2 prioritu: okamzite stop, bez dalsich akci.
				if (alarm_is_ringing()) {
					alarm_request_stop();
					while (!gpio_get_level(SW_2)) vTaskDelay(10);
					break;
				}
				xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_switch_2_1s));
				if (counter_sw2++ % 10 == 0) {
					ESP_LOGW(TAG, "SW2 ON %d", counter_sw2);
				}
				if (counter_sw2 == 51) {
					xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_switch_2_5s));
					xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_2_1s));
				}
			}
			vTaskDelay(10);
		} while (!gpio_get_level(SW_1) || !gpio_get_level(SW_2));
		counter_sw1 = counter_sw2 = 0;
		xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_1_1s) | uxSetFlag(flag_switch_1_5s) | uxSetFlag(flag_switch_2_1s) | uxSetFlag(flag_switch_2_5s));
	}
}

static void trim_text(char *s) {
	if (!s) return;

	char *start = s;
	while (*start && isspace((unsigned char)*start)) {
		start++;
	}

	if (start != s) {
		memmove(s, start, strlen(start) + 1);
	}

	size_t len = strlen(s);
	while (len > 0 && isspace((unsigned char)s[len - 1])) {
		s[--len] = '\0';
	}
}

void events_refresh_today(void) {
	s_events_today_count = 0;

	FILE *f = fopen(EVENTS_FILE_PATH, "rb");
	if (!f) {
		ESP_LOGI("EVENTS", "events.json nenalezen, preskakuji");
		return;
	}

	if (fseek(f, 0, SEEK_END) != 0) {
		fclose(f);
		return;
	}
	long sz = ftell(f);
	if (sz <= 0 || sz > 16384) {
		fclose(f);
		return;
	}
	rewind(f);

	char *json = malloc((size_t)sz + 1U);
	if (!json) {
		fclose(f);
		return;
	}
	size_t rd = fread(json, 1, (size_t)sz, f);
	fclose(f);
	json[rd] = '\0';

	cJSON *root = cJSON_Parse(json);
	free(json);
	if (!root || !cJSON_IsArray(root)) {
		if (root) cJSON_Delete(root);
		return;
	}

	time_t now;
	time(&now);
	struct tm tm_now;
	localtime_r(&now, &tm_now);
	const int target_mm = tm_now.tm_mon + 1;
	const int target_dd = tm_now.tm_mday;

	int count = cJSON_GetArraySize(root);
	for (int i = 0; i < count && s_events_today_count < EVENTS_MAX_TODAY; ++i) {
		cJSON *it = cJSON_GetArrayItem(root, i);
		if (!cJSON_IsObject(it)) continue;

		cJSON *date = cJSON_GetObjectItem(it, "date");
		cJSON *text = cJSON_GetObjectItem(it, "text");
		if (!cJSON_IsString(date) || !cJSON_IsString(text) || !date->valuestring || !text->valuestring) continue;
		if (strlen(date->valuestring) != 10 || date->valuestring[4] != '-' || date->valuestring[7] != '-') continue;

		int mm = atoi(date->valuestring + 5);
		int dd = atoi(date->valuestring + 8);
		// Eventy typu narozeniny: porovnavame jen mesic+den, rok ignorujeme.
		if (mm != target_mm || dd != target_dd) continue;

		strncpy(s_events_today[s_events_today_count], text->valuestring, MAX_RESPONS_BUFFER - 1);
		s_events_today[s_events_today_count][MAX_RESPONS_BUFFER - 1] = '\0';
		trim_text(s_events_today[s_events_today_count]);
		if (s_events_today[s_events_today_count][0] == '\0') continue;
		s_events_today_count++;
	}

	cJSON_Delete(root);
	if (s_events_today_count == 0) {
		s_events_today_index = 0;
	} else if (s_events_today_index >= s_events_today_count) {
		s_events_today_index = 0;
	}
	ESP_LOGI("EVENTS", "nacteno dnesnich eventu: %u", (unsigned)s_events_today_count);
}

bool events_get_next_text(char *out, size_t out_len) {
	if (!out || out_len == 0 || s_events_today_count == 0) return false;

	strncpy(out, s_events_today[s_events_today_index], out_len - 1);
	out[out_len - 1] = '\0';

	s_events_today_index = (uint8_t)((s_events_today_index + 1) % s_events_today_count);
	return true;
}

/*
 * nacteni ceskych svatku
 * promenna svatek se nuluje a nacita se nova hodnota
 * task nacteni svatku
 * opakuje co sekundu dokud neni svatek nenulovy
 */
void vTaskReadNameDay(void *arg) {
	static bool task_running = false;
	const char *TAG = "SVATEK";
	const int max_retry = 10;
	const TickType_t retry_delay = pdMS_TO_TICKS(5000);

	if (task_running) {
		ESP_LOGW(TAG, "task uz bezi, novy start preskakuji");
		vTaskDelete(NULL);
		return;
	}
	task_running = true;

	for (int attempt = 1; attempt <= max_retry; ++attempt) {
		char request_buf[MAX_RESPONS_BUFFER];

		memset(svatek, 0, sizeof(svatek));
		memset(request_buf, 0, sizeof(request_buf));
		snprintf(request_buf, sizeof(request_buf), NAME_DAY_SERVER_DIAK "?diak=yes");
		http_post(request_buf, device_config.device_key, device_config.device_name, request_buf, svatek);
		if (strlen(svatek) > 0) {
			task_running = false;
			vTaskDelete(NULL);
			return;
		}

		ESP_LOGW(TAG, "nenacten svatek (%d/%d)", attempt, max_retry);
		vTaskDelay(retry_delay);
	}

	ESP_LOGE(TAG, "svatek stale nedostupny, task konci");
	task_running = false;
	vTaskDelete(NULL);
}

/********* stopky   ***************
 * po spojeni TIMER_SET na 0
 * se spusti stopky napisem timer
 **********************************/
#define START_WAIT 1000
void func_stopky() {
	static STOPKY_FLAG_T status = stopky_reset;
	/* test je jsou li propojeny piny   */
	gpio_config_t config; // nastaveni pinu na vystup

	config.pin_bit_mask = (1ULL << TIMER_SET) | (1ULL << TIMER_BUTTON_1) | (1ULL << TIMER_BUTTON_2);
	config.mode = GPIO_MODE_INPUT; // nastaveni pinu na vstup
	config.pull_up_en = GPIO_PULLUP_ENABLE;
	config.pull_down_en = GPIO_PULLDOWN_DISABLE;
	config.intr_type = GPIO_INTR_DISABLE;
	gpio_config(&config);
	vTaskDelay(1);

	if (gpio_get_level(TIMER_SET)) { // test na propoj
		return;
	}

	gpio_intr_disable(SW_1); // vypne preruseni
	gpio_intr_disable(SW_2);

	/* jsou li propojeny pokracuj   */

	display_text(1, 1, "timer");
	display_render();

	while (1) {
		vTaskDelay(1);
		if (gpio_get_level(TIMER_SET)) {
			gpio_intr_enable(SW_1); // zapne preruseni
			gpio_intr_enable(SW_2);
			return;
		}
		display_set_brightness(10);
		/*               ***********   stopky rezim    *************
		 * pro TIMER_BUTTON_1
		 * 1. stisknuti - reset
		 * 2. stisknuti
		 * - spusti stopky
		 * - dokud se drzi switch tak stopuji
		 * - po uvolneni stopky stoji a ukazuji namereny cas
		 * 3. stisknuti - reset
		 *  ***********************/

		if ((!(gpio_get_level(TIMER_BUTTON_1)))) {
			switch (status) {
			case stopky_reset: // reset stopek
				display_clear();
				stopky.look = 0;
				stopky_2_disp();
				while (!(gpio_get_level(TIMER_BUTTON_1)))
					;
				status = stopky_start;
				break;
			case stopky_start: // start stopek
				stopky.start = esp_timer_get_time() / 1000;
				while (true) {
					stopky.look = (esp_timer_get_time() / 1000) - stopky.start;
					stopky.debounce_timeout = stopky.look;
					stopky_2_disp(); // vypisuj hodnoty stopek
					if (stopky.debounce_timeout > 1) {
						if (gpio_get_level(TIMER_BUTTON_1)) break;
					}
				}
				status = stopky_reset; // pauza stopek
				break;
			case stopky_pause: // pauza stopek
				while (!(gpio_get_level(TIMER_BUTTON_1)))
					;
				status = stopky_reset;
				break;
			default:
				break;
			}
		}

		/*                     ********* pivo rezim  ************
		 * pro TIMER_BUTTON_2  stisk L, pusteni H
		 * 1. stisknuti - reset - napis start - po 1s nuly po dobu stisnuti ceka na start
		 * 2. uvolneni - spusteni mereni
		 * - spusti stopky
		 * - dokud je switch vypnut tak stopuji
		 * - po stisnuti stopky stoji a ukazuji namereny cas
		 * 3. stisknuti - opakuje se od 1.
		 *  ***********************/

		if (!(gpio_get_level(TIMER_BUTTON_2))) { // stisk switch je v 0
			switch (status) {
			case stopky_reset:
				//				stopky.look = 0;
				//				max7219_display_clear();
				//				stopky_2_disp();									//posle nuly na display
				//				while (!(gpio_get_level(TIMER_BUTTON_2)));				//cekej dokud je sw v 0
				status = stopky_start;
				break;
			case stopky_start:				    // pri druhem stisku
				stopky.start = esp_timer_get_time() / 1000; // yapise hodnotu do start
				display_clear();		    // vymaze buffer
				display_text(1, 1, "start");
				display_render(); // napise start
				while (stopky.look < START_WAIT && (!(gpio_get_level(TIMER_BUTTON_2)))) {
					stopky.look = esp_timer_get_time() / 1000 - stopky.start; // cekej START_WAIT (s) a dokud je v 0
				}

				if (stopky.look < START_WAIT) { // napise error kdyz je doba spusteni kratsi nez start_wait
					display_text(1, 1, "error");
					display_render();
					status = stopky_start; // nastavi stopky na start
					break;
				} else {
					display_clear(); // nuluje displej
					stopky.look = 0;
					stopky_2_disp();
				}
				while (!(gpio_get_level(TIMER_BUTTON_2)))
					; // cekej dokud je v 0

				/* po pusteni switche spousti pocitani  */
				stopky.start = esp_timer_get_time() / 1000; // zapis hodnotu start casu
				while (true) {				    // cekej dokud je v H
					stopky.look = (esp_timer_get_time() / 1000) - stopky.start;
					stopky.debounce_timeout = stopky.look;
					stopky_2_disp(); // vypisuj hodnoty stopek
					if (stopky.debounce_timeout > 1) {
						if (!gpio_get_level(TIMER_BUTTON_2)) break;
					}
				}
				vTaskDelay(1);
				while (!(gpio_get_level(TIMER_BUTTON_2)))
					; // cekej dokud je v 0
				status = stopky_start;
				break;

			default:
				break;
			}
		}
	}
}

/* zapis promenne do flash pameti v esp32   */
void flash_data_write(char *flash_name, char *data) {
	const char *TAG = "flash-write";
	esp_err_t err = nvs_open("storage", NVS_READWRITE, &my_flash_data);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Error (%s) opening NVS handle!\n", esp_err_to_name(err));
	} else {
		ESP_LOGI(TAG, "Storage OK\n");
	}

	err = nvs_set_str(my_flash_data, flash_name, data);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Error (%s) write data!\n", esp_err_to_name(err));
	} else {
		ESP_LOGI(TAG, "Write OK\n");
	}
	nvs_close(my_flash_data);
}

void spiffs_init(void) {
	esp_vfs_spiffs_conf_t conf = {.base_path = SPIFFS_BASE_PATH, .partition_label = "spiffs", .max_files = 5, .format_if_mount_failed = true};

	esp_err_t ret = esp_vfs_spiffs_register(&conf);

	if (ret != ESP_OK) {
		ESP_LOGE("SPIFFS", "SPIFFS mount failed: %s", esp_err_to_name(ret));
	} else {
		size_t total = 0, used = 0;
		esp_spiffs_info(NULL, &total, &used);
		ESP_LOGI("SPIFFS", "SPIFFS mounted. Size: %d, Used: %d", total, used);

		// Výpis obsahu složky
		DIR *dir = opendir(SPIFFS_BASE_PATH);
		if (dir == NULL) {
			ESP_LOGE("SPIFFS", "Nepodarilo se otevrit %s", SPIFFS_BASE_PATH);
		} else {
			struct dirent *entry;
			ESP_LOGI("SPIFFS", "Obsah SPIFFS:");
			while ((entry = readdir(dir)) != NULL) {
				ESP_LOGI("SPIFFS", "  - %s", entry->d_name);
			}
			closedir(dir);
		}
	}
}
