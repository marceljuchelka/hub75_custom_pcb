#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_tls.h"
#include "esp_vfs.h"
#include "esp_vfs_fat.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <unistd.h>

#include "COMMAND.h"
#include "COMUNICATION.h"
#include "MK_WIFI.h"
#include "ALARM.h"
#include "alarm_types.h"
#include "display.h"
#include "display_layout.h"
#include "display_renderer_clock.h"
#include "MY_MAX7219.h"
#include "MY_OTA.h"
#include "OTA_PATHS.h"
#include "esp_web_my.h"
#include "hdc1080.h"
#include "main.h"
#include "time.h"
#include "esp_app_desc.h"


EventGroupHandle_t xEventStatusHandle; // promenna	handleru status eventu
STATUS_BIT_T uxFlagStatus;	       // promenna flagu
REGISTRY_T registry;

TaskHandle_t time_print;
TaskHandle_t sc_line_task = NULL;

// TaskHandle_t	render_display;

// const char buildate[] = ("cd="__DATE__
//			 ",time = " __TIME__);
// const char builtime[] = ("time = " __TIME__);
// const char verze[] = "V1.42"; // verze firmware
//  KRATKA verze pro displej
const char verze[] = "S1.56"; // menis rucne jen pri release
const char buildate[] = __DATE__;
const char builtime[] = __TIME__;

uint16_t wifi_error_counter;

/* natazeni cisla verze z CmakeList.txt */
const char *fw_version_get(void)
{
    return esp_app_get_description()->version;
}

static bool svatek_text_valid(const char *txt) {
	if (!txt) return false;
	size_t len = strnlen(txt, MAX_RESPONS_BUFFER);
	if (len == 0 || len >= (MAX_RESPONS_BUFFER - 1)) return false;
	if (len > 48) return false; // svatek ma byt kratky text, ne HTML/chybovy dump

	for (size_t i = 0; i < len; ++i) {
		unsigned char c = (unsigned char)txt[i];
		if (c == '<' || c == '>' || c == '{' || c == '}' || c == '[' || c == ']'
			|| c == '/' || c == '\\' || c == '=' || c == '&') {
			return false;
		}
		if (c < 32 && c != ' ') return false;
	}
	return true;
}

static void display_clock_overlay_frame(void *ctx) {
	(void)ctx;
	time_t now;
	struct tm timeinfo;
	time(&now);
	localtime_r(&now, &timeinfo);

	int display_hour = timeinfo.tm_hour;
	if (!registry.time_24h) {
		display_hour = timeinfo.tm_hour % 12;
		if (display_hour == 0) display_hour = 12;
	}

	display_prepare_frame();
	display_renderer_clock_draw_static_layer((uint8_t)display_hour, (uint8_t)timeinfo.tm_min, (uint8_t)timeinfo.tm_sec, 1);
}

void mk_got_ip_cb(char *ip);
void mk_sta_disconnected_cb(void);
// void time_print();

/* wifi callbacky   */
void mk_got_ip_cb(char *ip) {
	const char *TAG = "CB WIFI pripojeno";

	// Pokud bezime ve SmartConfig flow, nechceme rozjizdet bezny rezim hodin.
	// Jen zalogujeme IP a pockame na dokonceni SmartConfig tasku (WiFi OK + restart).
	if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_smartconfig_on)) {
		ESP_LOGI(TAG, "SmartConfig mode: got IP %s", ip ? ip : "");
		return;
	}

	esp_netif_ip_info_t ip_info;
	esp_netif_get_ip_info(mk_netif_sta, &ip_info);
	printf("[STA] IP: " IPSTR "\n", IP2STR(&ip_info.ip));
	printf("[STA] MASK: " IPSTR "\n", IP2STR(&ip_info.netmask));
	printf("[STA] GW: " IPSTR "\n", IP2STR(&ip_info.gw));

	esp_netif_get_ip_info(mk_netif_ap, &ip_info);
	printf("[AP] IP: " IPSTR "\n", IP2STR(&ip_info.ip));
	printf("[AP] MASK: " IPSTR "\n", IP2STR(&ip_info.netmask));
	printf("[AP] GW: " IPSTR "\n", IP2STR(&ip_info.gw));

	display_pixel(31, 8, 0);
	display_render();
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_wifi_on));
	wifi_error_counter = 0;
	//	mk_sntp_init(NULL);
	ESP_LOGW(TAG, "start sntp");
	printf("cekam .....\n\n\n");

	while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) {
		vTaskDelay(10);
	}
	ESP_LOGW(TAG, "synchro smtp OK");
	events_refresh_today();
	/* spusteni nacteni svatku  po startu*/
	xTaskCreate(vTaskReadNameDay, "nacteni svatku", 8192, NULL, 1, NULL);
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_sntp_ok) | uxSetFlag(flag_time_on)); // nastavi flag na spustit ukazovani casu a nacten cas
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first));			   // nastaveni informace, ze se ma ukazat cely cas napoprve

	/*
	 * test https komunuikace
	 */
	//	https_send_with_tag("Hokus Pokus");
}

void mk_sta_disconnected_cb(void) {

	const char *TAG = "CB WIFI odpojeno";

	// Behem SmartConfig flow ignoruj standardni disconnect obsluhu.
	if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_smartconfig_on)) {
		return;
	}

	ESP_LOGE(TAG, "STA Disconnect %d\n", wifi_error_counter);

	display_pixel(31, 7, 1);
	display_render();

	if (wifi_error_counter++ >= wifi_error_test) {
		uxFlagStatus.Status_flags = xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_wifi_on) | uxSetFlag(flag_sntp_ok) | uxSetFlag(flag_time_on));
		display_text_scroll(1, "wifi not connect!", 1, 100, 3);
		wifi_error_counter = wifi_error_test;
	}

	if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_2_5s)) {
		// Prechod do SmartConfig rezimu: zastav bezny beh hodin.
		xEventGroupClearBits(xEventStatusHandle,
		    uxSetFlag(flag_wifi_on) | uxSetFlag(flag_sntp_ok) | uxSetFlag(flag_time_on) | uxSetFlag(flag_switch_2_5s));
		if (!(xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_smartconfig_on))) {
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_smartconfig_on));
			xTaskCreate(vTaskScLine, "SC line", 2000, NULL, 1, &sc_line_task);					 // spusti vykreslovani carky
			xTaskCreate(smartconfig_task, "smartconfig_task", 4096, NULL, 3, NULL);				 // spusti smartconfig
		}
	}
}

/*
 * kontroluje cas a co sekundu posila novy cas na displej
 * pokud je povoleno ukazat cas tak pracuje jinak ceka
 * take se tady posila na displej datum svatky a teplota a vlhkost
 */

void vTaskTime_print(void *arg) {
	const char *TAG = "Time print";
	const display_layout_t *layout = display_layout_get();
	time_t now;
	uint8_t last_second = 0, last_day = 0;
	int last_chime_hour = -1;
	int last_chime_yday = -1;
	char buffer[MAX_RESPONS_BUFFER + 32];
	struct tm timeinfo;

	while (1) {
		xEventGroupWaitBits(xEventStatusHandle, uxSetFlag(flag_time_on), pdFALSE, pdFALSE, portMAX_DELAY); // cekani na povoleni ukazovat cas

		time(&now); // nacte novy cas

		localtime_r(&now, &timeinfo);

		/* odesli na displej pouze pri zmene sekundy  */
		if (last_second != timeinfo.tm_sec) {
			last_second = timeinfo.tm_sec;
			bool night_quiet = is_night_quiet_active_now();

				if (registry.hourly_chime_enable && !night_quiet && !alarm_is_ringing() && timeinfo.tm_min == 0 && timeinfo.tm_sec == 0) {
					if (!(last_chime_hour == timeinfo.tm_hour && last_chime_yday == timeinfo.tm_yday)) {
						piezo_sound_envelope(2200, 0, 70, 0, alarm_get_volume_duty_max());
						last_chime_hour = timeinfo.tm_hour;
						last_chime_yday = timeinfo.tm_yday;
					}
				}
			int display_hour = timeinfo.tm_hour;
			if (!registry.time_24h) {
				display_hour = timeinfo.tm_hour % 12;
				if (display_hour == 0) display_hour = 12;
			}
			//			max_7219_time_show(timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);  // ukaz hodiny
			if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_time_first)) {
					if (night_quiet) {
						display_time_anim_vertical((uint8_t)display_hour, timeinfo.tm_min, timeinfo.tm_sec);
					} else {
						display_time_t my_timenow = {.hh = (uint8_t)display_hour, .mm = timeinfo.tm_min, .ss = timeinfo.tm_sec};
						display_full_time_show_anim(&my_timenow);
					}
				xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_first));
				} else {
					display_time_anim_vertical((uint8_t)display_hour, timeinfo.tm_min, timeinfo.tm_sec); // ukaz hodiny
				}

			if ((timeinfo.tm_sec == 0) && (timeinfo.tm_min % 30 == 0)) { // nacitani SNTP co 30 minut
				mk_sntp_init(NULL);
			}

			/*
			 * zobrazeni v 1 minute
			 * */
			if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
				ESP_LOGW(TAG, "synchro smtp OK %d:%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
			}

			/* poslani datumu na displej v 10 sekunde   */
			if (!night_quiet && timeinfo.tm_sec == 10) { // ukaz datum
				//				if (timeinfo.tm_hour >= 6 && timeinfo.tm_hour < 22) {}						//v noci neukazovat

					events_refresh_today();
					char event_txt[MAX_RESPONS_BUFFER];
					bool has_svatek = svatek_text_valid(svatek);
					bool show_event = has_svatek && (timeinfo.tm_min % 2) && events_get_next_text(event_txt, sizeof(event_txt));
					if (show_event) {
						snprintf(buffer, sizeof(buffer), "%02i.%02i. %s", timeinfo.tm_mday, timeinfo.tm_mon + 1, event_txt);
					} else {
						const char *svatek_txt = has_svatek ? svatek : "svatek N/A";
						snprintf(buffer, sizeof(buffer), "%02i.%02i. %s", timeinfo.tm_mday, timeinfo.tm_mon + 1, svatek_txt);
					}
				//				ESP_LOGI(TAG, "datum: %s\n", buffer);
				xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first)); // nastaveni informace, ze se ma ukazat cely cas napoprve
												    //				max7219_str_roll_date(1, buffer);
					uint16_t stay = registry.scroll_speed;
					if (stay < 50) stay = 50;
					if (stay > 300) stay = 300;
					display_prepare_frame();
					display_text_utf8_scroll_overlay(layout->date_scroll_y, buffer, 2, stay, 3, display_clock_overlay_frame, NULL);
					display_render();
					vTaskDelay(1000);
			}

			/* spusteni nacteni svatku  kazdy novy den*/
			if (timeinfo.tm_mday != last_day) {
				last_day = timeinfo.tm_mday;
				xTaskCreate(vTaskReadNameDay, "nacteni svatku", 8192, NULL, 1, NULL);
				events_refresh_today();
			}

			if (timeinfo.tm_sec % 10 == 0) {
			}
			
			/* poslani teploty a vlhkosti na displej v 30 sekunde   */
			if (!night_quiet && timeinfo.tm_sec == 30) { // ukaz teplotu a vlhkost
				float temp = 0, hum = 0;
				float static last_hum = 0;

				// kdyz senzor neni pritomen, zkus ho znovu najit a nakonfigurovat
				if (!(xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_hdc1080))) {
					hdc1080_init();
				}
				esp_err_t res = hdc1080_read_both(&temp, &hum);
				if (res != ESP_OK) {
					// flag uz se ma shodit uvnitr driveru, tady jen preskoc
					continue;
				}
				
				if (hum >= 99.9) {
					hum = last_hum;
				} else
					last_hum = hum;

				// misto & %26  misto =  %3D pridat timestamp
				if (temp < 125.00) {
					send_data.send_data_hum = hum;
					send_data.send_data_temp = temp;		
//					xTaskCreate(vTaskSendDataToServer, "SEND TO SERVER", 8000, NULL, 1, NULL);	
							snprintf(buffer, sizeof(buffer), "Tem:%0.1fC", temp);
							display_text_utf8_scroll_overlay(layout->temp_scroll_y, buffer, 1, registry.scroll_speed, 4, display_clock_overlay_frame, NULL);
					//					ESP_LOGI(TAG, "teplota = %s\n", buffer);
							snprintf(buffer, sizeof(buffer), "Hum:%0.f%c", hum, '%');
						//					ESP_LOGI(TAG, "vlhkost = %s\n", buffer);
							display_text_utf8_scroll_overlay(layout->hum_scroll_y, buffer, 1, registry.scroll_speed, 4, display_clock_overlay_frame, NULL);
					xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first)); // nastaveni informace, ze se ma ukazat cely cas napoprve
				}
			}
		}
		vTaskDelay(10);
	}
}

void print_my_ip_on_display(void) {
	char buf[80];
	char ssid[33];
	char mdns_host[MDNS_HOST_MAX_LEN + 1] = {0};
	const char *local_host = "hodiny2";
	if (mk_wifi_get_connected_ssid(ssid, sizeof(ssid)) == ESP_OK && ssid[0] != '\0') {
		snprintf(buf, sizeof(buf), "WiFi: %s", ssid);
			display_text_scroll(1, buf, 3, 3, 3);
	}

	if (registry.mdns_host[0] != '\0') {
		size_t in_len = strnlen(registry.mdns_host, sizeof(registry.mdns_host));
		size_t pos = 0;
		bool valid = true;
		for (size_t i = 0; i < in_len && pos + 1 < sizeof(mdns_host); ++i) {
			unsigned char c = (unsigned char)registry.mdns_host[i];
			if (isalnum(c) || c == '-') {
				mdns_host[pos++] = (char)tolower(c);
			} else {
				valid = false;
				break;
			}
		}
		mdns_host[pos] = '\0';
		if (valid && pos > 0 && mdns_host[0] != '-' && mdns_host[pos - 1] != '-') {
			local_host = mdns_host;
		}
	}

	snprintf(buf, sizeof(buf), "Web: %s.local", local_host);
	display_text_scroll(1, buf, 3, 3, 3);

	esp_netif_ip_info_t ip_info;
	esp_netif_get_ip_info(mk_netif_sta, &ip_info);
	snprintf(buf, sizeof(buf), "IP: " IPSTR, IP2STR(&ip_info.ip));
	display_text_scroll(1, buf, 3, 3, 3);
}

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

#ifndef GIT_BRANCH
#define GIT_BRANCH "unknown" // fallback kdyz git neni k dispozici
#endif

void print_version(void) { printf("FW version: %s\n", APP_VERSION); }

static void vTaskDisplayBringup(void *arg) {
	(void)arg;
	const char *TAG = "display_bringup";
	ESP_LOGI(TAG, "bring-up loop started");

	display_clear();

#if defined(CONFIG_DISPLAY_BRINGUP_PATTERN_RGB_SQUARES_4X4) && CONFIG_DISPLAY_BRINGUP_PATTERN_RGB_SQUARES_4X4
	// RGB ctverce 4x4 po cele plose - kontrola zarovnani.
	for (int y = 0; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
		for (int x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
			int bx = x / 4;
			int by = y / 4;
			int sel = (bx + by) % 3;
			// 2=R, 4=G, 3=B (u HUB75 S3 backendu)
			uint8_t c = (sel == 0) ? 2U : (sel == 1) ? 4U : 3U;
			display_pixel(x, y, c);
		}
	}
	display_render();
	ESP_LOGI(TAG, "bring-up pattern: RGB squares 4x4");
#else
	for (int x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
		display_pixel(x, 0, 1);
		display_pixel(x, DISPLAY_VIEW_HEIGHT_PX - 1, 1);
	}

	for (int y = 0; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
		display_pixel(0, y, 1);
		display_pixel(DISPLAY_VIEW_WIDTH_PX - 1, y, 1);
	}

	for (int x = 0; x < DISPLAY_VIEW_WIDTH_PX; x += 2) {
		display_pixel(x, DISPLAY_VIEW_HEIGHT_PX / 2, 1);
	}

	display_time_anim_vertical(12, 34, 56);
	display_render();
	ESP_LOGI(TAG, "bring-up pattern: time frame 12:34:56");
#endif

	while (1) {
		vTaskDelay(pdMS_TO_TICKS(1000));
	}
}
/****************************************************************************************
 ************************  hlavni program    ********************************************
*************************************************************************************** */
void app_main(void) {
	const char *TAG = "main";
	strcpy(device_config.device_ver, fw_version_get());

#if CONFIG_DISPLAY_BRINGUP_MODE
	ESP_LOGW(TAG, "DISPLAY_BRINGUP_MODE active: display-only boot");
	display_init();
	ESP_LOGI(TAG, "build %s: %s | %s : %s", buildate, builtime,  fw_version_get(), GIT_BRANCH);
	vTaskDisplayBringup(NULL);
	while (1) {
		vTaskDelay(pdMS_TO_TICKS(1000));
	}
#endif
	
	/*vytvoreni status handle  */
	xEventStatusHandle = xEventGroupCreate();
	if (xEventStatusHandle == NULL)
		ESP_LOGE(TAG, "status handler nebyl vytvoren");
	else
		ESP_LOGI(TAG, "status handler byl vytvoren");

#if !CONFIG_DISPLAY_BRINGUP_MODE
	// spusteni kontroly stisku tlacitek
	xTaskCreate(vTaskSwitchControl, "READ SWITCH", 4000, NULL, 1, &read_switch);
#endif

	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_end));

	/* inicializace display init */
	display_init();

	// vypsani verze do logu
	ESP_LOGI(TAG, "build %s: %s | %s : %s", buildate, builtime,  fw_version_get(), GIT_BRANCH);

	//	max7219_str_roll(1, (char*) builtime );
	display_clear();
	display_text(1, 1, (char *)device_config.device_ver);
	display_render();

	vTaskDelay(100);

	/* funkce stopek */
	//func_stopky();
	
	
	display_clear();
	display_text(0, 1, "wifi?");
	display_render();
	vTaskDelay(100);

	//	max7219_display_clear();
	//	max7219_send_display_buf();
	//	vTaskDelay(100);

	/* wifi conect  */
	// inicializace nvs
	my_nvs_init();

	// inicializace nvs flash
	nvs_flash_init();

	// spustei wifi init - nastaveni wifi
	mk_wifi_init(WIFI_MODE_STA, mk_got_ip_cb, mk_sta_disconnected_cb, NULL, NULL);

	// >>> Pockej na WiFi/IP driv, nez spustis cokoli dalsiho co sahne na web/FS
	xEventGroupWaitBits(xEventStatusHandle, uxSetFlag(flag_wifi_on), pdFALSE, pdFALSE, portMAX_DELAY);

	/**********************************************	*
	 *	spiffs inicializace souborovy  oddil. 		*
	 *	webove stranky 								*
	 *	config.ini      							*
	 ***********************************************	*/
	spiffs_init();

	/* konfigurace - kontrola config.ini, vytvoreni/nacteni */
	config_init();
	mk_mdns_apply_hostname_from_registry();
	mk_apply_timezone_from_registry();
	events_refresh_today();
	alarm_init();

	// >>> FS OTA: zpracuj flag nastaveny po FW OTA
	uint8_t need = check_fs_ota_flag();

	if (need) {
			display_text_scroll(1, "update web site", 2, 30, 4);
		xTaskCreatePinnedToCore(vTaskFsUpdate, "FS_OTA", 12288, NULL, 5, NULL, tskNO_AFFINITY);

		// a tady uz nic nepoustej (web server apod.), cekej na restart
		vTaskDelay(portMAX_DELAY);
	}

	/**************************************************	*
	 *	start web serveru								*
	 *	nastaveni ruznych routovani odkazu z frontendu	*
	 ***************************************************	*/
	web_server_start();

	/* inicializace teplotniho a tlakoveho sensoru	*/
	hdc1080_init();

	display_clear();

	//	max7219_str_utf8_roll(1, "příliš žluťoučký kůň úpěl ďábelské ódy", 1, 100, 4);
	//	vTaskDelay(200);

	/* Ambient read je pro HUB75 variantu zatim vypnute.
	 * Puvodni ADC pin kolidoval s adresovou linkou panelu a novy ADC pin jeste neni zvoleny.
	 */
	// adc_cont_init();
	// xTaskCreate(vTaskLightReadContinual, "read ambient", 5000, NULL, 2, &light_read);
	xTaskCreate(vTasklightReadOneShot, "read ambient", 3000, NULL, 2, &light_read);

	// ukaze na disleji IPadresu
	// print_my_ip_on_display();

	/* spousti task na vypisovani casu a datumu  */
	xTaskCreate(vTaskTime_print, "tisk casu", 8096, NULL, 2, &time_print);

	uint32_t starystatus = uxFlagStatus.Status_flags;
	// Zvysujeme buffer kvuli delsim labelum budiku s UTF-8 diakritikou.
	char buffer[ALARM_LABEL_MAX + 32], buffer_out[33];
	const display_layout_t *layout = display_layout_get();
	bool alarm_ui_active = false;
	int64_t alarm_banner_last_us = 0;

	xEventGroupWaitBits(xEventStatusHandle, uxSetFlag(flag_wifi_on), pdFALSE, pdFALSE, portMAX_DELAY);

	xTaskCreate(vTaskCommunicationInit,
	    "COM_INIT_TASK",
	    10240, // 10 kB stack (většinou stačí i pro mbedtls)
	    NULL,
	    5,	   // priorita – vyšší než idle, ale nižší než logger
	    NULL); // jádro 1 (nebo -1 pro libovolné)
	    
	xTaskCreate(vTaskSendDataToServer, "SEND TO SERVER", 8000, NULL, 1, NULL);	
	
	ESP_LOGI("OTA", "fw name: %s", OTA_FW_NAME);

	while (true) {
		if (alarm_is_ringing() || alarm_is_test_playing()) {
			int64_t now_us = esp_timer_get_time();
			bool alarm_test_active = alarm_is_test_playing() && !alarm_is_ringing();
			if (!alarm_ui_active) {
				alarm_ui_active = true;
				alarm_banner_last_us = 0;
				xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_on));
			}
			if ((now_us - alarm_banner_last_us) > 3000000) {
				uint8_t ah = 0, am = 0;
				char alarm_label[ALARM_LABEL_MAX] = {0};
				if (alarm_test_active) {
					snprintf(buffer, sizeof(buffer), "BUDIK TEST");
				} else {
					alarm_get_active_label(alarm_label, sizeof(alarm_label));
					if (alarm_get_active_time(&ah, &am) == ESP_OK) {
						if (alarm_label[0] != '\0') {
							snprintf(buffer, sizeof(buffer), "BUDIK %02u:%02u %s", (unsigned)ah, (unsigned)am, alarm_label);
						} else {
							snprintf(buffer, sizeof(buffer), "BUDIK %02u:%02u", (unsigned)ah, (unsigned)am);
						}
					} else {
						if (alarm_label[0] != '\0') {
							snprintf(buffer, sizeof(buffer), "BUDIK %s", alarm_label);
						} else {
							snprintf(buffer, sizeof(buffer), "BUDIK");
						}
					}
				}
					display_text_utf8_scroll(layout->alarm_banner_y, buffer, 1, 50, 3);
				alarm_banner_last_us = now_us;
			}

			EventBits_t bits = xEventGroupGetBits(xEventStatusHandle);
			if (bits & (uxSetFlag(flag_switch_1_1s) | uxSetFlag(flag_switch_2_1s) | uxSetFlag(flag_switch_1_5s) | uxSetFlag(flag_switch_2_5s))) {
				alarm_request_stop();
				alarm_request_test_stop();
				xEventGroupClearBits(xEventStatusHandle,
				    uxSetFlag(flag_switch_1_1s) | uxSetFlag(flag_switch_2_1s) | uxSetFlag(flag_switch_1_5s) | uxSetFlag(flag_switch_2_5s));
			}
		} else if (alarm_ui_active) {
			alarm_ui_active = false;
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_on) | uxSetFlag(flag_time_first));
		}

		/*
		 * cekani na stisk tglacitek
		 */
		if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_1_5s)) {
			ESP_LOGE(TAG, "********  SW1_ON  *********");
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_1_5s) | uxSetFlag(flag_time_on));
			xTaskCreate(vTaskRunOta, "run ota", 20000, NULL, 5, &ota_handle);
		}

		/* zjisteni OTP a poslani na displej   */
		if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_2_5s)) {
			ESP_LOGE(TAG, "********  SW2_ON  *********");
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_2_5s) | uxSetFlag(flag_time_on));
			struct timeval tv_now;
			gettimeofday(&tv_now, NULL); // Získání aktuálního času
			sprintf(buffer, "&timestamp=%lli", tv_now.tv_sec);
			printf("buffer otp in = %s\n", buffer);
			memset(buffer_out, 0, sizeof(buffer_out));
			http_post(ESP_VIPRO_OTP, device_config.device_key, device_config.device_name, buffer, buffer_out);
			display_clear();
			uint32_t num = (uint32_t)strtoul(buffer_out, NULL, 10);
			uint8_t sub_x = DISPLAY_VIEW_WIDTH_PX;
			for (uint8_t pozice = 1; pozice < 7; pozice++) {
				uint8_t posic_num = num % 10;
				if (pozice == 4) sub_x--;
				display_char4x8(sub_x - (pozice * 5), 0, posic_num);
				num /= 10;
			}
			display_render();
			vTaskDelay(1000);
			display_clear();
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_on));
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first));
		}

		if (starystatus != uxFlagStatus.Status_flags) {
			starystatus = uxFlagStatus.Status_flags;
			itoa(uxFlagStatus.Status_flags, buffer, 2);
			ESP_LOGI(TAG, "uxFlagStatus = %s\n", buffer);
		}

		//		if (xEventGroupGetBits(xEventStatusHandle) & (uxSetFlag(flag_wifi_on) | uxSetFlag(flag_sntp_ok))){
		//			const uint8_t counter = 0;
		//
		//			http_post(HTTPS_DATA_SERVER, "toto je prvni zakodovana zprava");
		//			vTaskDelay(1000);
		//		}
		//		float hum, temp;
		//		hdc1080_read_both(&temp, &hum);
		//		printf("teplota = %0.2f vlhkost = %0.2f\n", temp, hum);
		vTaskDelay(100);
	}
}
