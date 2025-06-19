



/* BIN firmware - filename to download */
#define FIRMWARE_FILENAME	"led_matrix"
#define FIRMWARE_OTA_VERSION	"1_33"		//ocekavana verze firmware ktera je na serveru


//#define FOTA_WEB_URL	"https://fota.vipro.cz/"FIRMWARE_FILENAME".bin"
#define FOTA_WEB_URL	"https://fota.vipro.cz/hodiny/"FIRMWARE_FILENAME""FIRMWARE_OTA_VERSION".bin"


extern void vTaskRunOta(void *params);


