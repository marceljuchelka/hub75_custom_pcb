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
#include <unistd.h>

#include "COMMAND.h"
#include "COMUNICATION.h"
#include "MK_WIFI.h"
#include "MY_MAX7219.h"
#include "MY_OTA.h"
#include "hdc1080.h"
#include "esp_web_my.h"
#include "main.h"
#include "time.h"

EventGroupHandle_t xEventStatusHandle; // promenna	handleru status eventu
STATUS_BIT_T uxFlagStatus;	       // promenna flagu
REGISTRY_T	registry;

TaskHandle_t time_print;


// TaskHandle_t	render_display;

//const char buildate[] = ("cd="__DATE__
//			 ",time = " __TIME__);
//const char builtime[] = ("time = " __TIME__);
//const char verze[] = "V1.42"; // verze firmware
// KRATKA verze pro displej
const char verze[]    = "V1.41";    // menis rucne jen pri release
const char buildate[] = __DATE__;
const char builtime[] = __TIME__;


uint16_t wifi_error_counter;

void mk_got_ip_cb(char *ip);
void mk_sta_disconnected_cb(void);
// void time_print();

/* wifi callbacky   */
void mk_got_ip_cb(char *ip) {
	const char *TAG = "CB WIFI pripojeno";
	esp_netif_ip_info_t ip_info;
	esp_netif_get_ip_info(mk_netif_sta, &ip_info);
	printf("[STA] IP: " IPSTR "\n", IP2STR(&ip_info.ip));
	printf("[STA] MASK: " IPSTR "\n", IP2STR(&ip_info.netmask));
	printf("[STA] GW: " IPSTR "\n", IP2STR(&ip_info.gw));

	esp_netif_get_ip_info(mk_netif_ap, &ip_info);
	printf("[AP] IP: " IPSTR "\n", IP2STR(&ip_info.ip));
	printf("[AP] MASK: " IPSTR "\n", IP2STR(&ip_info.netmask));
	printf("[AP] GW: " IPSTR "\n", IP2STR(&ip_info.gw));

	max7219_display_pixel(31, 8, 0);
	max7219_send_display_buf();
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_wifi_on));
	wifi_error_counter = 0;
	//	mk_sntp_init(NULL);
	ESP_LOGW(TAG, "start sntp");
	printf("cekam .....\n\n\n");

	while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) {
		vTaskDelay(10);
	}
	ESP_LOGW(TAG, "synchro smtp OK");
	/* spusteni nacteni svatku  po startu*/
	xTaskCreate(vTaskReadNameDay, "nacteni svatku", 4000, NULL, 1, NULL);
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_sntp_ok) | uxSetFlag(flag_time_on)); // nastavi flag na spustit ukazovani casu a nacten cas
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first));			   // nastaveni informace, ze se ma ukazat cely cas napoprve

	/*
	 * test https komunuikace
	 */
	//	https_send_with_tag("Hokus Pokus");
}

void mk_sta_disconnected_cb(void) {

	const char *TAG = "CB WIFI odpojeno";
	ESP_LOGE(TAG, "STA Disconnect %d\n", wifi_error_counter);

	max7219_display_pixel(31, 7, 1);
	max7219_send_display_buf();

	if (wifi_error_counter++ >= wifi_error_test) {
		uxFlagStatus.Status_flags = xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_wifi_on) | uxSetFlag(flag_sntp_ok) | uxSetFlag(flag_time_on));
		max7219_str_roll(1, "wifi not connect!", 1, 100, 3);
		wifi_error_counter = wifi_error_test;
	}

	if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_2_5s)) {
		xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_on) | uxSetFlag(flag_switch_2_5s)); // zastavi vykreslovani casu
		xTaskCreate(vTaskScLine, "SC line", 2000, NULL, 1, NULL);					 // spusti vykreslovani carky
		xTaskCreate(smartconfig_task, "smartconfig_task", 4096, NULL, 3, NULL);				 // spusti smartconfig
	}
}

/*
 * kontroluje cas a co sekundu posila novy cas na displej
 * pokud je povoleno ukazat cas tak pracuje jinak ceka
 * take se tady posila na displej datum svatky a teplota a vlhkost
 */

void vTaskTime_print(void *arg) {
	const char *TAG = "Time print";
	time_t now;
	uint8_t last_second = 0, last_day = 0;
	char buffer[120];
	struct tm timeinfo;

	while (1) {
		xEventGroupWaitBits(xEventStatusHandle, uxSetFlag(flag_time_on), pdFALSE, pdFALSE, portMAX_DELAY); // cekani na povoleni ukazovat cas

		time(&now); // nacte novy cas

		localtime_r(&now, &timeinfo);

		/* odesli na displej pouze pri zmene sekundy  */
		if (last_second != timeinfo.tm_sec) {
			last_second = timeinfo.tm_sec;
			//			max_7219_time_show(timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);  // ukaz hodiny
			if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_time_first)) {
				MY_TIME my_timenow = {.hh = timeinfo.tm_hour, .mm = timeinfo.tm_min, .ss = timeinfo.tm_sec};
				max_7219_ful_time_show_anim(&my_timenow);
				xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_first));
			} else
				max_7219_time_anim_vertical(timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec); // ukaz hodiny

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
			if (timeinfo.tm_sec == 10) { // ukaz datum
				//				if (timeinfo.tm_hour >= 6 && timeinfo.tm_hour < 22) {}						//v noci neukazovat

				sprintf(buffer, "%02i.%02i. %s", timeinfo.tm_mday, timeinfo.tm_mon + 1, svatek);
				//				ESP_LOGI(TAG, "datum: %s\n", buffer);
				xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first)); // nastaveni informace, ze se ma ukazat cely cas napoprve
												    //				max7219_str_roll_date(1, buffer);
				max7219_str_utf8_roll_date(1, buffer);
			}

			/* spusteni nacteni svatku  kazdy novy den*/
			if (timeinfo.tm_mday != last_day) {
				last_day = timeinfo.tm_mday;
				xTaskCreate(vTaskReadNameDay, "nacteni svatku", 4000, NULL, 1, NULL);
			}

			/* poslani teploty a vlhkosti na displej v 30 sekunde   */
			if (timeinfo.tm_sec == 30) { // ukaz teplotu a vlhkost
				float temp = 0, hum = 0;
				float static last_hum = 0;
				hdc1080_read_both(&temp, &hum);
				//				printf("teplota = %0.2f vlhkost = %0.2f\n", temp, hum);

				if (hum >= 99.9) {
					hum = last_hum;
				} else
					last_hum = hum;

				// misto & %26  misto =  %3D pridat timestamp
				if (temp < 125.00) {
					struct timeval tv_now;
					gettimeofday(&tv_now, NULL); // Získání aktuálního času

					// Konverze času na mikrosekundy (sekundy * 1 000 000 + mikrosekundy)
					sprintf(buffer, "teplota=%0.1f&vlhkost=%0.f&verze=%s&timestamp=%lli&devicename=%s", temp, hum, verze, tv_now.tv_sec, device_config.device_name);
//					printf("http send %s\n", buffer);
					//					http_post(HTTPS_TEST_SERVER, KEY_TEST,device,buffer);
					char response_data[MAX_HTTP_OUTPUT_BUFFER];
					http_post(ESP_VIPRO_DATA, device_config.device_key, device_config.device_name, buffer, response_data);
//					printf("response_data = %s\n", response_data);
					sprintf(buffer, "Tem:%0.1fC", temp);
					max7219_str_roll(1, buffer, 1, 100, 4);
//					ESP_LOGI(TAG, "teplota = %s\n", buffer);
					sprintf(buffer, "Hum:%0.f%c", hum, '%');
//					ESP_LOGI(TAG, "vlhkost = %s\n", buffer);
					max7219_str_roll(1, buffer, 1, 100, 4);
					xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first)); // nastaveni informace, ze se ma ukazat cely cas napoprve
				}
			}
		}
		vTaskDelay(10);
	}
}

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

#ifndef GIT_BRANCH
#define GIT_BRANCH "unknown"   // fallback kdyz git neni k dispozici
#endif

void print_version(void) {
    printf("FW version: %s\n", APP_VERSION);
}

void app_main(void) {
	const char *TAG = "main";

	/*vytvoreni status handle  */
	xEventStatusHandle = xEventGroupCreate();
	if (xEventStatusHandle == NULL)
		ESP_LOGE(TAG, "status handler nebyl vytvoren");
	else
		ESP_LOGI(TAG, "status handler byl vytvoren");
	xTaskCreate(vTaskSwitchControl, "READ SWITCH", 4000, NULL, 1, &read_switch); // spusteni kontroly stisku tlacitek

	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_end));

	/* display init */
	max7219_init();

	ESP_LOGI(TAG, "build %s %s", buildate, builtime);
	//	max7219_str_roll(1, (char*) builtime );
	max7219_display_clear();
	max7219_str(1, 1, (char *)verze);
	max7219_send_display_buf();
	ESP_LOGI(TAG, "version %s", verze);
	ESP_LOGI(TAG, "branch %s", GIT_BRANCH);
	vTaskDelay(100);
	//	func_stopky();
	max7219_display_clear();
	max7219_str(0, 1, "wifi?");
	max7219_send_display_buf();
	vTaskDelay(100);

	max7219_display_clear();
	max7219_send_display_buf();
	//	vTaskDelay(100);

	//	test_spi();

	/* wifi conect  */
	my_nvs_init();
	nvs_flash_init();
	mk_wifi_init(WIFI_MODE_STA, mk_got_ip_cb, mk_sta_disconnected_cb, NULL, NULL);

	spiffs_init();
	
	web_server_start();
	//	max7219_str_roll(1, "wifi search", 0, 100, 3);
	/* vypise na displej verzi software  */

	hdc1080_init();

	//	max7219_str(0, 1, "AHOJ");
	//	max7219_send_display_buf();
	//	vTaskDelay(100);

	max7219_display_clear();

	/* testovani nacteni svatku v diakritice */
	//	char request_buf[100];
	//	char response_buf[100];
	//	for (uint8_t mesic = 1; mesic < 13; mesic++) {
	//		for (uint8_t den = 1; den < 32; den++) {
	//
	//			//		http_get_name_day_from_server();
	//			memset(request_buf, 0, sizeof(request_buf));
	//			memset(response_buf, 0, sizeof(response_buf));
	//			sprintf(request_buf, NAME_DAY_SERVER_DIAK "?date=%02d/%02d&diak=yes", den, mesic);
	//			http_post(request_buf, device_config.device_key, device_config.device_name, request_buf, response_buf);
	//			if (strlen(response_buf) == 0)
	//				ESP_LOGI("wifi_got_ip", "nenacten svatek");
	//			else {
	//				ESP_LOGI(TAG, "nacteny svatek %d.%d =%s\n",den, mesic, response_buf);
	//				max7219_str_utf8_roll(0, response_buf, 1, 100, 4);
	////				vTaskDelay(100);
	//			}
	//		}
	//	}

	//	max7219_str_utf8_roll(1, "příliš žluťoučký kůň úpěl ďábelské ódy", 1, 100, 4);
	//	vTaskDelay(200);

	/* spousti nacitani adc prevodniku s ledkou aby mohl nastavovat jas podle okolniho svetla  */
	//	adc_cont_init();
	//	xTaskCreate(vTaskLightReadContinual, "read ambient", 5000, NULL, 2, &light_read);
	xTaskCreate(vTasklightReadOneShot, "read ambient", 3000, NULL, 2, &light_read);

	/* spousti task na vypisovani casu a datumu  */
	xTaskCreate(vTaskTime_print, "tisk casu", 8096, NULL, 2, &time_print);

	uint32_t starystatus = uxFlagStatus.Status_flags;
	char buffer[33], buffer_out[33];

	xEventGroupWaitBits(xEventStatusHandle, uxSetFlag(flag_wifi_on), pdFALSE, pdFALSE, portMAX_DELAY);

	xTaskCreate(vTaskCommunicationInit,
	    "COM_INIT_TASK",
	    10240, // 10 kB stack (většinou stačí i pro mbedtls)
	    NULL,
	    5,	   // priorita – vyšší než idle, ale nižší než logger
	    NULL); // jádro 1 (nebo -1 pro libovolné)

	while (true) {
		//		communication_init();
		//		if(uxFlagStatus.Status_flags & uxSetFlag(flag_sntp_ok)) xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_on));
		//		else {
		//			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_on));
		//		}

		//		ESP_LOGI(TAG,"pamet time print = %d\n",uxTaskGetStackHighWaterMark(time_print));
		//		ESP_LOGI(TAG,"pamet read switch = %d\n",uxTaskGetStackHighWaterMark(read_switch));
		//		ESP_LOGI(TAG,"pamet render = %d\n",uxTaskGetStackHighWaterMark(render_display));
		//		ESP_LOGI(TAG, "volna pamet = %d\n", (UBaseType_t )esp_get_free_heap_size());

		/*
		 * cekani na stisk tglacitek
		 */
		if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_1_5s)) {
			ESP_LOGE(TAG, "********  sw34_ON  *********");
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_1_5s) | uxSetFlag(flag_time_on));
			xTaskCreate(vTaskRunOta, "run ota", 20000, NULL, 5, &ota_handle);
		}

		/* zjisteni OTP a poslani na displej   */
		if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_2_5s)) {
			ESP_LOGE(TAG, "********  sw35_ON  *********");
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_2_5s) | uxSetFlag(flag_time_on));
			struct timeval tv_now;
			gettimeofday(&tv_now, NULL); // Získání aktuálního času
			sprintf(buffer, "&timestamp=%lli", tv_now.tv_sec);
			printf("buffer otp in = %s\n", buffer);
			memset(buffer_out, 0, sizeof(buffer_out));
			http_post(ESP_VIPRO_OTP, device_config.device_key, device_config.device_name, buffer, buffer_out);
			max7219_display_clear();
			uint32_t num = (uint32_t)strtoul(buffer_out, NULL, 10);
			uint8_t sub_x = DISPLAY_X_PIXEL;
			for (uint8_t pozice = 1; pozice < 7; pozice++) {
				uint8_t posic_num = num % 10;
				if (pozice == 4) sub_x--;
				max7219_send_char4x8(sub_x - (pozice * 5), 0, posic_num);
				num /= 10;
			}
			max7219_send_display_buf();
			vTaskDelay(1000);
			max7219_display_clear();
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
