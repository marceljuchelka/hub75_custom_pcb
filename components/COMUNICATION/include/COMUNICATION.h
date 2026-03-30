
/* co poslat Vaskovi na server XXXXXXXXX je tag, ktery se vygeneruje v compute_tag ***************************************************************
 * curl -X POST https://test.v108b.com/test.php -H "Content-Type: application/x-www-form-urlencoded" -d "tag=XXXXXXXX&kid=Device1&data=Hello C world"
 * key = ziskany klic od serveru init. ze zacatku se pouzije key preddefinovany delka 32 byte.
 * kid = ziskany verejny nazev zarizeni od serveru init ze zacatku se pouzije device	8 byte.
 */


/*data k uzivatelske flash na esp  */
#define FLASH_DEVICE_NAME	"DEVICE"
#define FLASH_DEVICE_KEY	"KEY"

#define device	"hodiny"
#define KEY_TEST "e1092665e17b870c569ba6922dd9ab1c6042d42d4d2b4374b901d19107277e95"			//string klice
#define KEY_INIT	"0011223344556677001122334455667700112233445566770011223344556677"
#define DEVICE_INIT	"init"
#define KEY_LENGTH 32

#define data_test "test hodin"

//
//#define HTTPS_TEST_SERVER		"https://test.v108b.com/test.php"
//#define ESP_VIPRO_REGISTRACE	"https://esp.vipro.cz/api/init" //vraci mi klic a CID
//#define ESP_VIPRO_DATA			"https://esp.vipro.cz/api/data" //server pro data
//#define ESP_VIPRO_OTP			"https://esp.vipro.cz/api/otp" //server pro data

/* vyber serveru */ 
//#define vipro_cz 
#define esphodiny_eu 


#ifdef vipro_cz
#define PANEL_BASE_URL "esp.vipro.cz" 
#endif 

#ifdef esphodiny_eu 
#define PANEL_BASE_URL "panel.esphodiny.eu" 
#endif 

#define HTTPS_TEST_SERVER "https://test.v108b.com/test.php" 
#define ESP_VIPRO_REGISTRACE "https://" PANEL_BASE_URL "/api/init" //vraci mi klic a CID 
#define ESP_VIPRO_DATA "https://" PANEL_BASE_URL "/api/data" //server pro data 
#define ESP_VIPRO_OTP "https://" PANEL_BASE_URL "/api/otp"


typedef struct{
	float send_data_temp;
	float send_data_hum;
} SEND_DATA_T;



typedef enum {
	init,
	data_write,
	data_read
}POST_COM_T;


#define MAX_HTTP_OUTPUT_BUFFER 512 // nastavte podle potřeby
extern char buffer_output[MAX_HTTP_OUTPUT_BUFFER];
extern SEND_DATA_T send_data;
extern void https_send_with_tag(char *message);
extern void http_post (char *server, char *key, char *kid, char *data, char *response);
extern void vTaskCommunicationInit(void *ARG);
extern void vTaskSendDataToServer (void *arg);
