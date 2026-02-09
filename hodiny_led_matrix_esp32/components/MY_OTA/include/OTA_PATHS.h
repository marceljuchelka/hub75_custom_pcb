/*
 * ota_paths.h
 *
 *  Created on: 3. 9. 2025
 *      Author: marcel
 */

//#ifndef COMPONENTS_MY_OTA_INCLUDE_OTA_PATHS_H_
//#define COMPONENTS_MY_OTA_INCLUDE_OTA_PATHS_H_

/* ota_paths.h — build-time router pro OTA URL
 * Komentare cesky bez diakritiky.
 */

#pragma once

/* zaklad */
#define WEB_BASE_URL "esphodiny.eu"		//web adresa umisteni slozek pro upgradovani a pro nacitani svatku 
//#define OTA_BASE_URL "https://esphodiny.eu"
#define OTA_BASE_URL "https://" WEB_BASE_URL
#define OTA_ROOT     "ota"

/* ENV: test vs prod (default test, at si nikdy omylem netahas prod) */
#define OTA_ENV_TEST 1
#define OTA_ENV_PROD 2
#ifndef OTA_ENV
# define OTA_ENV OTA_ENV_PROD	//vyber bud PROD nebo TEST
#endif

#if   OTA_ENV == OTA_ENV_TEST
# define OTA_ENV_DIR "test"
#elif OTA_ENV == OTA_ENV_PROD
# define OTA_ENV_DIR "prod"
#else
# error "Neznama hodnota OTA_ENV"
#endif

/* CHIP DIR: v kazdem branchi nech napevno spravny retezec */
#ifndef OTA_CHIP_DIR
# define OTA_CHIP_DIR "esp32s3"   /* v esp32 branchi; v s3 branchi zmen na "esp32s3" */
#endif

/* nazvy souboru bez pripony a bez cesty */
#ifndef OTA_FW_NAME
# define OTA_FW_NAME "hodiny_esp32_s3_" OTA_ENV_DIR			//# define OTA_FW_NAME "hodiny_esp32_s3_prod"
#endif
#ifndef OTA_SPIFFS_NAME
# define OTA_SPIFFS_NAME "spiffs"		//jmeno souboru 
# define OTA_FILES_NAME "files"		//jmeno souboru
#endif

/* finalni URL podle tve slozkove struktury */
#define OTA_FW_URL     OTA_BASE_URL "/" OTA_ROOT "/" OTA_ENV_DIR "/" OTA_CHIP_DIR "/firmware/" OTA_FW_NAME     ".bin"
#define OTA_SPIFFS_URL OTA_BASE_URL "/" OTA_ROOT "/" OTA_ENV_DIR "/" OTA_CHIP_DIR "/spiffs/"   OTA_SPIFFS_NAME ".bin"
#define OTA_FILES_URL OTA_BASE_URL "/" OTA_ROOT "/" OTA_ENV_DIR "/" OTA_CHIP_DIR "/spiffs/"   OTA_FILES_NAME ".txt"
#define OTA_FILES_BASE_URL  OTA_BASE_URL "/" OTA_ROOT "/" OTA_ENV_DIR "/" OTA_CHIP_DIR "/spiffs"


/* compile-time kontrola: hezke echo do logu kompilace */
//#pragma message ("OTA FW URL: " OTA_FW_URL)
//#pragma message ("OTA SPIFFS URL: " OTA_SPIFFS_URL)


//#endif /* COMPONENTS_MY_OTA_INCLUDE_OTA_PATHS_H_ */
