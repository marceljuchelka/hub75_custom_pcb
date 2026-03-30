/*
 * main.h
 *
 *  Created on: 25. 5. 2023
 *      Author: marcel
 */

#ifndef MAIN_MAIN_H_
#define MAIN_MAIN_H_
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include <stdint.h>
#include "../components/CONFIG/include/CONFIG.h"



#define wifi_error_test	3600

#define uxSetFlag(id)	(1<< (id))





typedef union {
	EventBits_t Status_flags;
	struct {
		uint32_t wifi_on :1;
		uint32_t time_on :1;
		uint32_t string_on :1;
		uint32_t sntp_ok :1;
		uint32_t matrix_render : 1;
	};
}STATUS_BIT_T;




typedef enum {
	flag_i2c_bus_init,		//sbernice je nastavena
	flag_hdc1080,			//je pripojen senzor hdc1080?
	flag_wifi_on,			//pripojeni na wifi
	flag_time_on,			//povoleni okazovat cas
	flag_time_first,		//prvni zobrazeni casu na displeji
	flag_string_on,
	flag_sntp_ok,			//je nastaven spravny cas
	flag_render_on,
	flag_smartconfig_on,	//nastavtovani setupu konfigurace wifi
	flag_ota_start,			//nastartovani OTA aktualizace firmware
	flag_switch_1_1s,		//flag tlacitka GPIO34 1s stisknuto
	flag_switch_2_1s,		//flag tlacitka GPIO34 1s stisknuto
	flag_switch_1_5s,		//flag tlacitka GPIO34 5s stisknuto
	flag_switch_2_5s,		//flag tlacitka GPIO35 5s stisknuto
	flag_init_web_service,
	flag_spiffs_download,
	flag_end,
	flag_max
}FLAGS_ID_T;


extern STATUS_BIT_T	uxFlagStatus;
extern EventGroupHandle_t xEventStatusHandle;			//promenna	handleru status eventu
extern REGISTRY_T	registry;
extern TaskHandle_t sc_line_task;

// Snapshot hodnot z bridge pro webove zobrazeni.
typedef struct {
    uint8_t valid;
    uint8_t stale;
    int pv_p;
    int ac_p;
    int grid_p;
    int bat_soc;
    int bat_p;
    int energy_today;
    int energy_total;
    int pv_v;
    int pv_i;
    int ac_v;
    int ac_i;
    int ac_f;
    int status_code;
} inverter_snapshot_t;

// Vrati aktualni hodnoty z bridge (false = neni platne nebo je to stare).
bool inverter_get_current_snapshot(inverter_snapshot_t *out);

typedef struct{
	char device_name[9];
	char device_key[65];
	char device_ver[10];
}DEV_CONFIG_T;

extern DEV_CONFIG_T	device_config;	//promenna struktura nastaveni hodin v mk_wifi

extern void vTaskScLine(void *arg);
extern void vTaskReadNameDay(void *arg);

#endif /* MAIN_MAIN_H_ */
