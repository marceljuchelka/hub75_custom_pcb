/*
 * mk_wifi.c
 *
 *  Created on: 5 kwi 2022
 *      Author: Mirosław Kardaś
 *
 *      ver: 1.01
 *
 *      - 25.04.2022 dodano obsługę synchronizacji czasu przez SNTP
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"


#include "FreeRTOSConfig.h"

#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/i2c.h"
#include "freertos/event_groups.h"

#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_rom_sys.h"


#include "nvs.h"
#include "nvs_flash.h"

#include "lwip/sockets.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include <lwip/netdb.h>
#include <errno.h>

#include "lwip/dns.h"

#include "esp_err.h"
#include "esp_log.h"
#include "esp_app_desc.h"
#include "mdns.h"

#include <time.h>
#include <ctype.h>
#include "lwip/apps/sntp.h"
#include "esp_mac.h"
#include <sys/time.h>
#include "esp_smartconfig.h"
#include "../../main/main.h"
#include "display.h"
#include "../COMUNICATION/include/COMUNICATION.h"


//-----------------------------------------

#include "MK_WIFI.h"

#define MACSTR "%02x:%02x:%02x:%02x:%02x:%02x"

uint8_t my_wifi_ssid[32];      /**< SSID of target AP. */
uint8_t my_wifi_password[64];  /**< Password of target AP. */


static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
#define PORT_ENTER_CRITICAL 	portENTER_CRITICAL(&mux)
#define PORT_EXIT_CRITICAL 		portEXIT_CRITICAL(&mux)


static TSTA_GOT_IP_CB 		sta_got_ip_callback;
static TSTA_DISCONNECTED 	sta_disconnected_callback;
static TAP_JOIN_CB 			ap_join_callback;
static TAP_LEAVE_CB 		ap_leave_callback;


static const char *TAG = "MK WIFI: ";
static EventGroupHandle_t s_wifi_event_group;

esp_netif_t * mk_netif_sta;
esp_netif_t * mk_netif_ap;

/* The event group allows multiple bits for each event, but we only care about two events:
 * - we are connected to the AP with an IP
 * - we failed to connect after the maximum amount of retries */
#define WIFI_CONNECTED_BIT 	BIT0
#define WIFI_FAIL_BIT      	BIT1

static const int ESPTOUCH_DONE_BIT = BIT1;
static const int CONNECTED_BIT = BIT0;



static uint8_t wifi_connected;
static bool mdns_started = false;
static bool setup_ap_active = false;

#define STA_TRY_PENDING_KEY "STA_TRY_PENDING"

static bool mk_mdns_host_is_safe(const char *s) {
	if (!s) return false;
	size_t len = strnlen(s, MDNS_HOST_MAX_LEN + 2);
	if (len == 0 || len > MDNS_HOST_MAX_LEN) return false;
	if (s[0] == '-' || s[len - 1] == '-') return false;
	for (size_t i = 0; i < len; ++i) {
		unsigned char c = (unsigned char)s[i];
		if (isalnum(c) || c == '-') continue;
		return false;
	}
	return true;
}

static void build_sta_hostname_v2(char *out, size_t out_len) {
	const char *prefix = "hodiny-v2-";
	const char *ver = esp_app_get_description()->version;
	size_t pos = 0;

	if (!out || out_len == 0) return;
	out[0] = '\0';

	for (size_t i = 0; prefix[i] != '\0' && pos + 1 < out_len; ++i) {
		out[pos++] = prefix[i];
	}

	if (!ver || ver[0] == '\0') ver = "dev";
	for (size_t i = 0; ver[i] != '\0' && pos + 1 < out_len; ++i) {
		unsigned char c = (unsigned char)ver[i];
		if (isalnum(c) || c == '-') {
			out[pos++] = (char)tolower(c);
		}
	}

	if (pos > 0 && out[pos - 1] == '-') pos--;
	out[pos] = '\0';
}

static void start_mdns_local_name(void) {
	const char *host = mk_mdns_host_is_safe(registry.mdns_host) ? registry.mdns_host : "display";

	if (!mdns_started) {
		esp_err_t init_err = mdns_init();
		if (init_err != ESP_OK && init_err != ESP_ERR_INVALID_STATE) {
			ESP_LOGW(TAG, "mDNS init failed: %s", esp_err_to_name(init_err));
			return;
		}
		mdns_started = true;
	}

	esp_err_t err = mdns_hostname_set(host);
	if (err == ESP_OK) {
		mdns_instance_name_set("Hodiny LED Matrix");
		ESP_LOGI(TAG, "mDNS hostname active: http://%s.local", host);
	} else {
		ESP_LOGW(TAG, "mDNS hostname set failed: %s", esp_err_to_name(err));
	}
}

void mk_mdns_apply_hostname_from_registry(void) {
	start_mdns_local_name();
}

bool mk_wifi_should_skip_sta_after_crash(void) {
	nvs_handle_t h;
	uint8_t pending = 0;
	if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return false;
	esp_err_t err = nvs_get_u8(h, STA_TRY_PENDING_KEY, &pending);
	nvs_close(h);
	if (err != ESP_OK || pending == 0) return false;

	esp_reset_reason_t reason = esp_reset_reason();
	return reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT;
}

void mk_wifi_mark_sta_try_pending(bool pending) {
	nvs_handle_t h;
	if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
	if (pending) {
		nvs_set_u8(h, STA_TRY_PENDING_KEY, 1);
	} else {
		nvs_erase_key(h, STA_TRY_PENDING_KEY);
	}
	nvs_commit(h);
	nvs_close(h);
}

/*  val=1 STA IP ON, val=0 STA IP OFF  */
static void set_sta_ip_state( int8_t val ) {

	PORT_ENTER_CRITICAL;
	wifi_connected = val;
	PORT_EXIT_CRITICAL;
}

uint8_t get_sta_ip_state( void ) {

	uint8_t res = 0;

	PORT_ENTER_CRITICAL;
	res = wifi_connected;
	PORT_EXIT_CRITICAL;

	return res;
}


#if USE_SNTP == 1

static bool mk_tz_rule_is_safe(const char *s) {
	if (!s) return false;
	size_t len = strnlen(s, TZ_RULE_MAX_LEN + 2);
	if (len == 0 || len > TZ_RULE_MAX_LEN) return false;
	for (size_t i = 0; i < len; ++i) {
		unsigned char c = (unsigned char)s[i];
		if (isalnum(c)) continue;
		if (c == '+' || c == '-' || c == ',' || c == '.' || c == '/' || c == ':' || c == '_') continue;
		return false;
	}
	return true;
}

/* inicjalizacja SNTP ze sterefą czasową dla Polski, i synchronizacja czasu co godzinę */
const char *mk_get_active_tz_rule(void) {
	if (registry.dst_mode == DST_MODE_OFF) {
		return TZ_RULE_STD;
	}
	if (registry.dst_mode == DST_MODE_SUMMER) {
		return TZ_RULE_DST;
	}
	if (registry.dst_mode == DST_MODE_CUSTOM && mk_tz_rule_is_safe(registry.tz_rule)) {
		return registry.tz_rule;
	}
	return TZ_RULE_EU;
}

void mk_apply_timezone_from_registry(void) {
	const char *tz = mk_get_active_tz_rule();
	setenv("TZ", tz, 1);
	tzset();
	ESP_LOGI(TAG, "Time zone set: %s", tz);
}

void mk_sntp_init( char * sntp_srv ) {

	sntp_stop();

    ESP_LOGI(TAG, "Initializing SNTP");
    sntp_setoperatingmode( SNTP_OPMODE_POLL );

    if( sntp_srv ) sntp_setservername(0, sntp_srv);
    else sntp_setservername(0, SNTP_server);

    sntp_init();

	mk_apply_timezone_from_registry();
}




#endif

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {

	char buf[128];

	static int s_retry_num;

	if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
		if (!setup_ap_active) {
			esp_wifi_connect();
		}
	}
	
	if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_CONNECTED) {
		ESP_LOGI(TAG, "WIFI_EVENT_STA_CONNECTED - event");
	} else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {

		set_sta_ip_state(0);
		if (setup_ap_active) {
			ESP_LOGI(TAG, "setup AP active, STA reconnect skipped");
			return;
		}

		if (!MAXIMUM_RETRY) { // INFINITE
			if (sta_disconnected_callback) sta_disconnected_callback();
			esp_wifi_connect();
			ESP_LOGI(TAG, "retry to connect to the AP");
		} else if (s_retry_num < MAXIMUM_RETRY) { // max recconect = MAXIMUM_RETRY

			if (!s_retry_num) {
				if (sta_disconnected_callback) sta_disconnected_callback();
			}

			esp_wifi_connect();
			s_retry_num++;
			ESP_LOGI(TAG, "retry to connect to the AP");
		} else {
			xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
			s_retry_num = 0;
		}
		
		ESP_LOGI(TAG, "connect to the AP fail");
	}

	else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
		
		ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;

		ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));

		s_retry_num = 0;

		xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);

		set_sta_ip_state(1);
		start_mdns_local_name();

#if USE_SNTP == 1
		mk_sntp_init(NULL);
#endif
		if (sta_got_ip_callback) {
			sprintf(buf, IPSTR, IP2STR(&event->ip_info.ip));
			sta_got_ip_callback(buf);
		}
	} else if (event_id == WIFI_EVENT_AP_STACONNECTED) {
		wifi_event_ap_staconnected_t *event = (wifi_event_ap_staconnected_t *)event_data;
		ESP_LOGI(TAG, "station " MACSTR " join, AID=%d", MAC2STR(event->mac), event->aid);
		if (ap_join_callback) {
			sprintf(buf, MACSTR, MAC2STR(event->mac));
			ap_join_callback(buf);
		}
	} else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
		wifi_event_ap_stadisconnected_t *event = (wifi_event_ap_stadisconnected_t *)event_data;
		ESP_LOGI(TAG, "station " MACSTR " leave, AID=%d", MAC2STR(event->mac), event->aid);
		if (ap_leave_callback) {
			sprintf(buf, MACSTR, MAC2STR(event->mac));
			ap_leave_callback(buf);
		}
#if USE_SNTP == 1
		sntp_stop();
#endif
	}
}

void mk_wifi_init( wifi_mode_t wifi_mode,
					TSTA_GOT_IP_CB got_ip_cb,
					TSTA_DISCONNECTED sta_discon_cb,
					TAP_JOIN_CB ap_join_cb,
					TAP_LEAVE_CB ap_leave_cb ) {

	sta_got_ip_callback 		= got_ip_cb;
	sta_disconnected_callback	= sta_discon_cb;
	ap_join_callback 			= ap_join_cb;
	ap_leave_callback 			= ap_leave_cb;

    s_wifi_event_group = xEventGroupCreate();

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;

    esp_netif_init();
    esp_event_loop_create_default();


	wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
	esp_wifi_init(&cfg);
	esp_wifi_restore();
	esp_wifi_set_storage(WIFI_STORAGE_RAM);
	esp_wifi_clear_fast_connect();


    esp_wifi_set_mode( wifi_mode );

	
    esp_event_handler_instance_register( WIFI_EVENT,
                                    ESP_EVENT_ANY_ID,
									&wifi_event_handler,
                                    NULL,
									&instance_any_id
                                    );

    /******* jesli ma być STA ? ****************************************************/
	    if( wifi_mode == WIFI_MODE_STA || wifi_mode == WIFI_MODE_APSTA ) {

	    	mk_netif_sta = esp_netif_create_default_wifi_sta();
		char sta_hostname[32];
		build_sta_hostname_v2(sta_hostname, sizeof(sta_hostname));
		esp_err_t hn_err = esp_netif_set_hostname(mk_netif_sta, sta_hostname);
	if (hn_err == ESP_OK) {
		const char *hn = NULL;
		esp_netif_get_hostname(mk_netif_sta, &hn);
		ESP_LOGI(TAG, "STA hostname set: %s", hn ? hn : "(null)");
	} else {
		ESP_LOGW(TAG, "STA hostname set failed: %s", esp_err_to_name(hn_err));
	}
    	esp_event_handler_instance_register(IP_EVENT,
									IP_EVENT_STA_GOT_IP,
									&wifi_event_handler,
									NULL,
									&instance_got_ip
									);

	wifi_config_t wifi_config = {0};
	snprintf((char *)wifi_config.sta.ssid, sizeof(wifi_config.sta.ssid), "%s", (char *)my_wifi_ssid);
	snprintf((char *)wifi_config.sta.password, sizeof(wifi_config.sta.password), "%s", (char *)my_wifi_password);
	wifi_config.sta.bssid_set = 0;
	wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
	wifi_config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;

	ESP_LOGI(TAG, "STASSID %s  STAPASS  %s", wifi_config.sta.ssid, wifi_config.sta.password);

	esp_wifi_set_config(WIFI_IF_STA, &wifi_config);

#if USE_STA_STATIC_IP == 1
	/* wyłącz DHCP */
	esp_netif_dhcpc_stop(mk_netif_sta);
	/* skonfiguruj statyczny IP */
	esp_netif_ip_info_t ip_info;
	ip_info.ip.addr = ipaddr_addr(STA_IP);
	ip_info.netmask.addr = ipaddr_addr(STA_MASK);
	ip_info.gw.addr = ipaddr_addr(STA_GW);
	esp_netif_set_ip_info(mk_netif_sta, &ip_info);
#endif
    }

    /******* jesli ma być AP ? ****************************************************/
    if (wifi_mode == WIFI_MODE_APSTA || wifi_mode == WIFI_MODE_AP) {

	mk_netif_ap = esp_netif_create_default_wifi_ap();

	wifi_config_t wifi_config = {
	    .ap = {.ssid = AP_SSID, .ssid_len = strlen(AP_SSID), .password = AP_PASS, .max_connection = AP_MAX_STA_CONN, .authmode = AP_AUTH},
	};

	if (!strlen(AP_PASS)) {
		wifi_config.ap.authmode = WIFI_AUTH_OPEN;
	}
	esp_wifi_set_config(ESP_IF_WIFI_AP, &wifi_config);
    }

#if USE_AP_USER_IP == 1

    /* wyłącz DHCP */
    esp_netif_dhcps_stop(mk_netif_ap);
    /* skonfiguruj statyczny IP */
    esp_netif_ip_info_t ip_info;
    ip_info.ip.addr = ipaddr_addr(AP_IP);
    ip_info.netmask.addr = ipaddr_addr(AP_MASK);
    ip_info.gw.addr = ipaddr_addr(AP_GW);
    esp_netif_set_ip_info(mk_netif_ap, &ip_info);

    /* wyłącz ponownie DHCP */
    esp_netif_dhcps_start(mk_netif_ap);
#endif

    esp_wifi_start();

    esp_wifi_connect();

    if (wifi_mode == WIFI_MODE_STA || wifi_mode == WIFI_MODE_APSTA) {
	ESP_LOGI(TAG, "[ STA MODE ] finished.");
    }

    if (wifi_mode == WIFI_MODE_APSTA || wifi_mode == WIFI_MODE_AP) {
	ESP_LOGI(TAG, "[ AP MODE ] finished. AP SSID: %s password: %s", AP_SSID, AP_PASS);
    }

    if (wifi_mode == WIFI_MODE_STA || wifi_mode == WIFI_MODE_APSTA) {
	/* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
	 * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
	EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(15000));

	/* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
	 * happened. */
	if (bits & WIFI_CONNECTED_BIT) {
		ESP_LOGI(TAG, "connected to ap SSID: %s password: %s", my_wifi_ssid, my_wifi_password);
	} else if (bits & WIFI_FAIL_BIT) {
		ESP_LOGI(TAG, "Failed to connect to SSID: %s, password: %s", my_wifi_ssid, my_wifi_password);
	} else {
		ESP_LOGE(TAG, "UNEXPECTED EVENT");
	}
    }
}

esp_err_t mk_wifi_start_setup_ap(void) {
	setup_ap_active = true;
	set_sta_ip_state(0);

	esp_wifi_disconnect();
	esp_wifi_stop();

	if (!mk_netif_ap) {
		mk_netif_ap = esp_netif_create_default_wifi_ap();
	}

	wifi_config_t wifi_config = {
	    .ap = {.ssid = AP_SSID, .ssid_len = strlen(AP_SSID), .password = AP_PASS, .max_connection = AP_MAX_STA_CONN, .authmode = AP_AUTH},
	};
	if (!strlen(AP_PASS)) {
		wifi_config.ap.authmode = WIFI_AUTH_OPEN;
	}

	esp_err_t err = esp_wifi_set_mode(WIFI_MODE_AP);
	if (err != ESP_OK) return err;
	err = esp_wifi_set_config(WIFI_IF_AP, &wifi_config);
	if (err != ESP_OK) return err;
	err = esp_wifi_start();
	if (err == ESP_OK) {
		ESP_LOGW(TAG, "setup AP active. SSID: %s password: %s", AP_SSID, AP_PASS);
	}
	return err;
}

bool mk_wifi_is_setup_ap_active(void) {
	return setup_ap_active;
}

esp_err_t mk_wifi_setup_ap_scan_begin(void) {
	if (!setup_ap_active) return ESP_OK;

	// Scan v AP rezimu potrebuje zapnutou STA cast radia, ale jen docasne.
	esp_err_t err = esp_wifi_set_mode(WIFI_MODE_APSTA);
	if (err == ESP_OK) {
		vTaskDelay(pdMS_TO_TICKS(150));
	}
	return err;
}

void mk_wifi_setup_ap_scan_end(void) {
	if (!setup_ap_active) return;

	esp_err_t err = esp_wifi_set_mode(WIFI_MODE_AP);
	if (err != ESP_OK) {
		ESP_LOGW(TAG, "setup AP scan restore failed: %s", esp_err_to_name(err));
	}
}

const char *mk_wifi_get_setup_ap_ssid(void) {
	return AP_SSID;
}

const char *mk_wifi_get_setup_ap_pass(void) {
	return AP_PASS;
}

/*
 *	Sposoby użycia:
 *
 *	1.) Wyszukanie wszystkich dostępnych AP w otoczeniu WIFI - mk_wifi_scan( NULL );
 *	2.) Wyszukanie/sprawdzenie konkretnego AP czy dostępny:
 *
 *	uint8_t myssid[] = "MirMUR";
 *	mk_wifi_scan( myssid );
 *
 *	albo
 *
 *	mk_wifi_scan( (uint8_t*)"MirMUR" );
 *
 */
esp_err_t mk_wifi_get_connected_ssid(char *out, size_t out_len) {
	if (!out || out_len == 0) {
		return ESP_ERR_INVALID_ARG;
	}

	wifi_ap_record_t ap_info = {0};
	esp_err_t err = esp_wifi_sta_get_ap_info(&ap_info);
	if (err != ESP_OK) {
		out[0] = '\0';
		return err;
	}

	snprintf(out, out_len, "%s", (const char *)ap_info.ssid);
	return ESP_OK;
}

uint8_t mk_wifi_scan( uint8_t * assid ) {

    esp_event_loop_create_default();

	wifi_init_config_t wifi_config = WIFI_INIT_CONFIG_DEFAULT();
	esp_wifi_init(&wifi_config);

	esp_wifi_start();// starts wifi usage

	wifi_scan_config_t scan_config = {
			.ssid = 0,
			.bssid = 0,
			.channel = 0,	/* 0--all channel scan */
			.show_hidden = 1,
			.scan_type = WIFI_SCAN_TYPE_ACTIVE,
			.scan_time.active.min = 120,
			.scan_time.active.max = 150,
    };

	if( assid ) {
		scan_config.ssid = assid;
	}

	esp_wifi_scan_start(&scan_config, true);

	uint16_t ap_num;
	wifi_ap_record_t ap_records[20];
	esp_wifi_scan_get_ap_num(&ap_num);
	esp_wifi_scan_get_ap_records(&ap_num, ap_records);

	printf("\n-------------------------------------------------------------------------\n");
	printf("|               SSID  (%02d)        | Channel | RSSI |       MAC          |\n", ap_num);
	printf("-------------------------------------------------------------------------\n");
	for(int i = 0; i < ap_num; i++) {
		printf("|%32s | %7d | %4d |  %02X:%02X:%02X:%02X:%02X:%02X |   \n", ap_records[i].ssid, ap_records[i].primary, ap_records[i].rssi , *ap_records[i].bssid, *(ap_records[i].bssid+1), *(ap_records[i].bssid+2), *(ap_records[i].bssid+3), *(ap_records[i].bssid+4), *(ap_records[i].bssid+5));
	}
	printf("-------------------------------------------------------------------------\n");


//	if( !res ) esp_event_loop_delete_default();

	return ap_num;
}


/*
 * hanler, ktery se nahraje do zakladni smycky loop
 * kontroluje se
 */
static void sc_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {
	if (event_base == SC_EVENT && event_id == SC_EVENT_SCAN_DONE) {
		ESP_LOGI(TAG, "Scan done");
	} else if (event_base == SC_EVENT && event_id == SC_EVENT_FOUND_CHANNEL) {
		ESP_LOGI(TAG, "Found channel");
	} else if (event_base == SC_EVENT && event_id == SC_EVENT_GOT_SSID_PSWD) {
		ESP_LOGI(TAG, "Got SSID and password");
		smartconfig_event_got_ssid_pswd_t *evt = (smartconfig_event_got_ssid_pswd_t*) event_data;
		wifi_config_t wifi_config;
		uint8_t ssid[33] = { 0 };
		uint8_t password[65] = { 0 };
		uint8_t rvd_data[33] = { 0 };

		bzero(&wifi_config, sizeof(wifi_config_t));
		memcpy(wifi_config.sta.ssid, evt->ssid, sizeof(wifi_config.sta.ssid));
		memcpy(wifi_config.sta.password, evt->password,	sizeof(wifi_config.sta.password));
		wifi_config.sta.bssid_set = evt->bssid_set;
		if (wifi_config.sta.bssid_set == true) {
			memcpy(wifi_config.sta.bssid, evt->bssid,sizeof(wifi_config.sta.bssid));
		}

		memcpy(ssid, evt->ssid, sizeof(evt->ssid));
		memcpy(password, evt->password, sizeof(evt->password));
		ESP_LOGI(TAG, "SSID:%s", ssid);
		ESP_LOGI(TAG, "PASSWORD:%s", password);
		if (evt->type == SC_TYPE_ESPTOUCH_V2) {
			ESP_ERROR_CHECK( esp_smartconfig_get_rvd_data(rvd_data, sizeof(rvd_data)));
			ESP_LOGI(TAG, "RVD_DATA:");
			for (int i = 0; i < 33; i++) {
				printf("%02x ", rvd_data[i]);
			}
			printf("\n");
		}

		//nastaveni typu uziti zapis a cteni a ulozeni do nvs promenne ssis a passs
		esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &my_flash_data) ;
		if (err != ESP_OK) {
			ESP_LOGE(TAG,"Error (%s) opening NVS handle!\n", esp_err_to_name(err));
		} else {
		    ESP_LOGI(TAG,NVS_NS" OK\n");
		    nvs_set_str(my_flash_data, "WIFI_SSID", (char*)&ssid);				//prepsani permanentni pameti wifi ssid a psw
		    nvs_set_str(my_flash_data, "WIFI_PASS", (char*)&password);
		    nvs_commit(my_flash_data);											//zapis do flash
			nvs_close(my_flash_data);
			// Nerestartuj hned. Restart prijde az po SC_EVENT_SEND_ACK_DONE (potvrzeni aplikace).
		}


		ESP_ERROR_CHECK(esp_wifi_disconnect());
		ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
		esp_wifi_connect();
	} else if (event_base == SC_EVENT && event_id == SC_EVENT_SEND_ACK_DONE) {
		xEventGroupSetBits(s_wifi_event_group, ESPTOUCH_DONE_BIT);
	}
}







/*
 * spusteni smartconfig
 * na mob. aplikaci esp touch navolit 2,4 GHz wifi a zadat heslo. pototm spustit connect
 */
void smartconfig_task(void * parm)
{

	static const char *TAG = "smartconfig";
    EventBits_t uxBits;
    bool connected = false;
    TickType_t connected_since = 0;
    bool done_ack = false;
    bool wifi_ok_shown = false;

	    xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_smartconfig_on));
	    ESP_ERROR_CHECK( esp_event_handler_register(SC_EVENT, ESP_EVENT_ANY_ID, &sc_event_handler, NULL) );	//registrace smartconfig handler

			    ESP_ERROR_CHECK( esp_smartconfig_set_type(SC_TYPE_ESPTOUCH) );
			    smartconfig_start_config_t cfg = SMARTCONFIG_START_CONFIG_DEFAULT();
			    ESP_ERROR_CHECK( esp_smartconfig_start(&cfg) );
		    while (1) {
		        uxBits = xEventGroupWaitBits(s_wifi_event_group, CONNECTED_BIT | ESPTOUCH_DONE_BIT, true, false, pdMS_TO_TICKS(500));
		        if(uxBits & CONNECTED_BIT) {
		            if (!connected) {
		            	ESP_LOGI(TAG, "WiFi Connected to ap");
		            	connected = true;
		            	connected_since = xTaskGetTickCount();

		            	// Zastav SC animaci a nech na displeji jen finalni stav.
		            	if (sc_line_task != NULL) {
		            		vTaskDelete(sc_line_task);
		            		sc_line_task = NULL;
		            	}
			            	display_clear();
			            	display_text_scroll(1, "WIFI CONNECTED", 1, 100, 4);
		            	wifi_ok_shown = true;
		            }
		        }
		        if(uxBits & ESPTOUCH_DONE_BIT) {
		            done_ack = true;
		            ESP_LOGI(TAG, "smartconfig over (ACK)");
		            break;
		        }

		        // Fallback: nektere app nevrati SEND_ACK_DONE, i kdyz je WiFi uz pripojena.
		        if (connected && (xTaskGetTickCount() - connected_since) > pdMS_TO_TICKS(8000)) {
		        	ESP_LOGW(TAG, "ACK timeout, pokracuji po WiFi pripojeni");
		        	break;
		        }
		    }

				    ESP_ERROR_CHECK(esp_smartconfig_stop());
				    ESP_ERROR_CHECK( esp_event_handler_unregister(SC_EVENT, ESP_EVENT_ANY_ID, &sc_event_handler) );	//smartconfig
					if (!connected) {
						esp_wifi_connect();
				    	EventBits_t conn_bits = xEventGroupWaitBits(s_wifi_event_group, CONNECTED_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(10000));
				    	if (conn_bits & CONNECTED_BIT) {
				    		if (sc_line_task != NULL) {
				    			vTaskDelete(sc_line_task);
				    			sc_line_task = NULL;
				    		}
					    		display_clear();
					    		display_text_scroll(1, "WIFI CONNECTED", 1, 100, 4);
					    		wifi_ok_shown = true;
				    	} else {
				    		ESP_LOGW(TAG, "WiFi not connected before restart");
				    	}
					}
					    if (connected && !wifi_ok_shown) {
						    	display_clear();
						    	display_text_scroll(1, "WIFI CONNECTED", 1, 100, 4);
					    	wifi_ok_shown = true;
					    }
				    if (wifi_ok_shown) {
				    	vTaskDelay(pdMS_TO_TICKS(2000));
				    }
			    if (done_ack) {
			    	ESP_LOGI(TAG, "konec, restart po ACK");
			    } else {
			    	ESP_LOGI(TAG, "konec, restart po timeout ACK");
		    }
		    esp_restart();
		    vTaskDelete(NULL);
}




nvs_handle_t	my_flash_data;

void my_nvs_init(void){
	const char *TAG = "my nvs init";


	// Initialize NVS
	esp_err_t err = nvs_flash_init();
	if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
	    // NVS partition was truncated and needs to be erased
	    // Retry nvs_flash_init
	    ESP_ERROR_CHECK(nvs_flash_erase());
	    err = nvs_flash_init();
	}
	ESP_ERROR_CHECK( err );

	//nastaveni typu uziti zapis a cteni
	err = nvs_open(NVS_NS, NVS_READWRITE, &my_flash_data) ;
	if (err != ESP_OK) {
		ESP_LOGE(TAG,"Error (%s) opening NVS handle!\n", esp_err_to_name(err));
	} else {
	    ESP_LOGI(TAG,NVS_NS" OK\n");
	}

	//kontrola wifi parametru, kdyz chybi SSID doplni se z preddefinovaneho SSIS a PASS
	size_t lenght = sizeof(my_wifi_ssid);
	err = nvs_get_str(my_flash_data, "WIFI_SSID", (char*)&my_wifi_ssid, &lenght);
	if(err == ESP_ERR_NVS_NOT_FOUND){
		ESP_LOGW(TAG, "no found WIFI SSID, setup AP will be used");
		my_wifi_ssid[0] = '\0';
		my_wifi_password[0] = '\0';
	}
	else {
		lenght = sizeof(my_wifi_password);
		err = nvs_get_str(my_flash_data, "WIFI_PASS", (char*) &my_wifi_password, &lenght);
		if (err == ESP_ERR_NVS_NOT_FOUND) {
			my_wifi_password[0] = '\0';
		}
		ESP_LOGI(TAG, "found WIFI SSID: %s PASS: %s ", my_wifi_ssid, my_wifi_password);
	}

	//nejsou li vztvorene promenne DEVICE a KEY vytvori je a naplni defaulnimi hodnotami
	lenght = sizeof(device_config.device_name);
	err = nvs_get_str(my_flash_data, FLASH_DEVICE_NAME, device_config.device_name, &lenght);
	if (err == ESP_ERR_NVS_NOT_FOUND) {
		ESP_LOGE(TAG, "no found device name errno %i", err);
		nvs_set_str(my_flash_data, FLASH_DEVICE_NAME, DEVICE_INIT);
		ESP_LOGE(TAG, "save device %s errno %i", DEVICE_INIT, err);
		nvs_set_str(my_flash_data, FLASH_DEVICE_KEY, KEY_INIT);
		ESP_LOGE(TAG, "save key %s  errno %i", KEY_INIT, err);
		nvs_commit(my_flash_data);
	} else {
		lenght = sizeof(device_config.device_name);
		err = nvs_get_str(my_flash_data, FLASH_DEVICE_NAME, device_config.device_name, &lenght);
		lenght = sizeof(device_config.device_key);
		err = nvs_get_str(my_flash_data, FLASH_DEVICE_KEY, device_config.device_key, &lenght);
		ESP_LOGI(TAG, "found device name: %s key: %s\n", device_config.device_name, device_config.device_key);
	}
	nvs_close(my_flash_data);
}
















