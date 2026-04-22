/*
 * main.h
 *
 *  Created on: 25. 5. 2023
 *      Author: marcel
 */

#ifndef MAIN_MAIN_H_
#define MAIN_MAIN_H_
#include "esp_err.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include <stddef.h>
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

#define INVERTER_BRIDGE_TARGET_LEN 64
#define INVERTER_BRIDGE_ID_LEN 32
#define INVERTER_BRIDGE_NAME_LEN 64
#define INVERTER_BRIDGE_HOST_LEN 64
#define INVERTER_BRIDGE_HOST_LOCAL_LEN 80
#define INVERTER_BRIDGE_API_LEN 40

typedef struct {
    uint8_t configured;
    char target[INVERTER_BRIDGE_TARGET_LEN];
    char id[INVERTER_BRIDGE_ID_LEN];
    char name[INVERTER_BRIDGE_NAME_LEN];
    char host[INVERTER_BRIDGE_HOST_LEN];
    char host_local[INVERTER_BRIDGE_HOST_LOCAL_LEN];
    char api_inverter[INVERTER_BRIDGE_API_LEN];
} inverter_bridge_config_t;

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
void inverter_bridge_get_config(inverter_bridge_config_t *out);
esp_err_t inverter_bridge_save_config(const inverter_bridge_config_t *cfg);
bool inverter_bridge_test_target(const char *target, inverter_bridge_config_t *out, char *err, size_t err_len);
int inverter_bridge_discover(inverter_bridge_config_t *out, size_t max_count);
int inverter_display_get_layout_mode(void);

typedef struct{
	char device_name[9];
	char device_key[65];
	char device_ver[10];
}DEV_CONFIG_T;

extern DEV_CONFIG_T	device_config;	//promenna struktura nastaveni hodin v mk_wifi

extern void vTaskScLine(void *arg);
extern void vTaskReadNameDay(void *arg);

#endif /* MAIN_MAIN_H_ */
