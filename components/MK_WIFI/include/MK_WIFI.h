/*
 * mk_wifi.h
 *
 *  Created on: 5 kwi 2022
 *      Author: Mirosław Kardaś
 *
 *      ver: 1.01
 *
 *      - 25.04.2022 dodano obsługę synchronizacji czasu przez SNTP
 */

#ifndef COMPONENTS_MK_WIFI_MK_WIFI_H_
#define COMPONENTS_MK_WIFI_MK_WIFI_H_

#include "esp_wifi_types.h"
#include "esp_netif_types.h"
#include "esp_err.h"
#include "nvs.h"
#include <stdbool.h>
#include <stddef.h>

#define NVS_NS   "storage"  // shodne s tim co pouzivas v my_nvs_init()

/*----------------- USTAWIENIA SNTP ----------------------------*/

#define USE_SNTP					1		// 0-do not use SNTP, 1-use SNTP

/*----------------- USTAWIENIA WIFi STA ----------------------------*/
//#define TEST
#define PRODUCE
//#define TELEFON

#define MAXIMUM_RETRY  			0		// 0-infinite, maksymalna ilość prób łączenia się STA do AP
#define USE_STA_STATIC_IP		0		// 0-IP form DHCP, 1-Static IP


/* WiFi profil se urcuje z CMake (compile definitions) */

#if defined(WIFI_PROFILE_TEST)
  #define STA_SSID  "JUMAR2"
  #define STA_PASS  "Kejmil12345"
#elif defined(WIFI_PROFILE_PROD)
  #define STA_SSID  "IOT"
  #define STA_PASS  "12345678"
#elif defined(WIFI_PROFILE_PHONE)
  #define STA_SSID  "fraistechnology"
  #define STA_PASS  "Nejlepsimotor."
#else
  #error "Neni zvolen WIFI profil (WIFI_PROFILE_TEST/PROD/PHONE)"
#endif

#if USE_STA_STATIC_IP == 1

/*:::::::: dom ::::::::*/
#ifdef DOM
#define STA_IP		"192.168.2.170"
#define STA_GW		"192.168.2.2"
#define STA_MASK	"255.255.255.0"
#endif

/*:::::::: praca ::::::::*/
#ifdef PRACA
#define STA_IP		"192.168.1.170"
#define STA_GW		"192.168.1.1"
#define STA_MASK	"255.255.255.0"
#endif

/*:::::::: telefon ::::::::*/
#ifdef TELEFON
#define STA_IP		"10.0.0.2"
#define STA_GW		"10.0.0.1"
#define STA_MASK	"255.255.255.0"
#endif

#endif
/*----------------- USTAWIENIA STA KONIEC ---------------------*/



/*.................... USTAWIENIA AP ..............................*/
#define AP_SSID      		"display"
#define AP_PASS      		"12345678"
#define AP_AUTH				WIFI_AUTH_WPA_WPA2_PSK
#define AP_MAX_STA_CONN		5


#define USE_AP_USER_IP		0	// 0-Default IP for AP, 1-User IP for AP


#if USE_AP_USER_IP == 1

/*:::::::: Set USER IP for AP ::::::::*/
#define AP_IP		"10.0.0.1"					// domyślne ip: 192.168.4.1
#define AP_GW		"10.0.0.1"					// domyślna brama: 192.168.4.1
#define AP_MASK		"255.255.255.0"				// domyślna maska: 255.255.255.0

#endif
/*.................... USTAWIENIA AP KONIEC.......................*/



/*""""""""""" stałe na potrzeby obsługi czasu w RTOS """""""""""""""""""""""""""""""*/
#if USE_SNTP == 1
//	#define DEFAULT_NTP_SERVER			"ntp.certum.pl"
	#define SNTP_server				"pool.ntp.org"
#endif

#define CENTRAL_EUROPEAN_TIME_ZONE	"CET-1CEST,M3.5.0/2,M10.5.0/3"  // for Poland

#define CZ_TIME_ZONE			"CET-1CEST,M3.5.0,M10.5.0/3"
/*""""""""""" stałe na potrzeby obsługi czasu w RTOS - koniec """""""""""""""""""""""*/





extern esp_netif_t * mk_netif_sta;
extern esp_netif_t * mk_netif_ap;



//'''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''''









typedef void (*TSTA_GOT_IP_CB)( char * ip );
typedef void (*TSTA_DISCONNECTED)( void );
typedef void (*TAP_JOIN_CB)( char * mac );
typedef void (*TAP_LEAVE_CB)( char * mac );




extern void wifi_init_sta(void);


/*'''''''''''''''' dostępne funkcje ''''''''''''''''''''''''''''''*/

extern void mk_wifi_init( wifi_mode_t wifi_mode,
		TSTA_GOT_IP_CB got_ip_cb,
		TSTA_DISCONNECTED sta_discon_cb,
		TAP_JOIN_CB ap_join_cb,
		TAP_LEAVE_CB ap_leave_cb );


extern uint8_t get_sta_ip_state( void );
extern esp_err_t mk_wifi_start_setup_ap(void);
extern bool mk_wifi_is_setup_ap_active(void);
extern esp_err_t mk_wifi_setup_ap_scan_begin(void);
extern void mk_wifi_setup_ap_scan_end(void);
extern const char *mk_wifi_get_setup_ap_ssid(void);
extern const char *mk_wifi_get_setup_ap_pass(void);
extern bool mk_wifi_should_skip_sta_after_crash(void);
extern void mk_wifi_mark_sta_try_pending(bool pending);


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
extern uint8_t mk_wifi_scan( uint8_t * assid );
extern void smartconfig_task(void * parm);
extern esp_err_t mk_wifi_get_connected_ssid(char *out, size_t out_len);
extern void mk_mdns_apply_hostname_from_registry(void);


#if USE_SNTP == 1
	/* inicjalizacja SNTP ze sterefą czasową dla Polski, i synchronizacja czasu co godzinę */
		extern void mk_sntp_init( char * sntp_srv );
		extern const char *mk_get_active_tz_rule(void);
		extern void mk_apply_timezone_from_registry(void);
#endif


extern	nvs_handle_t	my_flash_data;
extern void my_nvs_init(void);

#endif /* COMPONENTS_MK_WIFI_MK_WIFI_H_ */

