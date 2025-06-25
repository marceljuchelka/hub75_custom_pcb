


#define test_partition

/* BIN firmware - filename to download */
#ifdef test_partition
#define FIRMWARE_FILENAME	"hodiny_led_matrix_esp32"
#define FOTA_WEB_URL	"https://fota.vipro.cz/hodiny/"FIRMWARE_FILENAME".bin"
#else
#define FIRMWARE_FILENAME	"h_ma_esp32"
#define FIRMWARE_OTA_VERSION	"1_41"		/*ocekavana verze firmware ktera je na serveru*/
#define FOTA_WEB_URL	"https://fota.vipro.cz/hodiny/"FIRMWARE_FILENAME"v"FIRMWARE_OTA_VERSION".bin"
#endif




extern void vTaskRunOta(void *params);


