#include "COMUNICATION.h"
#include "../../COMMAND/include/COMMAND.h"
#include "../../main/main.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "freertos/projdefs.h"
#include "mbedtls/md.h"
#include "string.h"
#include "time.h"
#include "esp_random.h"
#include <stdbool.h>
#include <stdio.h>

extern const char server_ca_cert_cer_start[] asm("_binary_ca_cert_cer_start");

const char *TAG = "https_send";

DEV_CONFIG_T device_config;

// Pomocná funkce pro konverzi jednoho hexadecimálního znaku na číslo
uint8_t hexCharToUint(char c) {
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return 0; // V případě neplatného vstupu
}

// Funkce pro konverzi hexadecimálního řetězce na uint8_t pole
void hexStringToUint8Array(const char *hex_string, uint8_t *byte_array,
		size_t byte_array_size) {
	size_t hex_string_length = strlen(hex_string);
	size_t i;
	for (i = 0; i < hex_string_length && i / 2 < byte_array_size; i += 2) {
		byte_array[i / 2] = (hexCharToUint(hex_string[i]) << 4)
				| hexCharToUint(hex_string[i + 1]);
	}
}

// Funkce pro ověření, zda je znak bezpečný pro URL
int is_url_safe(char ch) {
	if (isalnum((unsigned char) ch) || strchr("-_.~", ch) != NULL) {
		return 1;
	}
	return 0;
}

// Funkce pro URL kódování
char* urlencode(const char *src) {
	const char *hex = "0123456789ABCDEF";
	char *encoded = malloc(strlen(src) * 3 + 1); // Každý znak může být zakódován jako %xx
	char *dst = encoded;

	if (!encoded)
		return NULL;

	while (*src) {
		if (is_url_safe(*src)) {
			*dst++ = *src;
		} else {
			*dst++ = '%';
			*dst++ = hex[(*src >> 4) & 0xF];
			*dst++ = hex[*src & 0xF];
		}
		src++;
	}
	*dst = '\0';

	return encoded;
}

// Funkce pro převod dvou hexadecimálních znaků na číselnou hodnotu
int hex_to_decimal(char c) {
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

// Funkce pro URL dekódování
void urldecode(char *dst, const char *src) {
	char a, b;
	while (*src) {
		if ((*src == '%') && ((a = src[1]) && (b = src[2]))
				&& (isxdigit(a) && isxdigit(b))) {
			*dst++ = (char) (hex_to_decimal(a) << 4 | hex_to_decimal(b));
			src += 3;
		} else if (*src == '+') {
			*dst++ = ' ';
			src++;
		} else {
			*dst++ = *src++;
		}
	}
	*dst = '\0';
}

/*
 * 	data="Zpráva" //Co chcu poslat
 *	tag=hmac(key, data) //Podpis
 *  request=tag&kid&data //to co se posila pres POST v body (pridat hlavicku "Content-Type: application/x-www-form-urlencoded")
 * 	kid=nazev klice podle ktereho bude server vedet, jaky klic byl pouzit u mne hodiny
 */

/*
 * vypocti TAG
 * input pointer na zpravu pomoci ktere vytvarim podpis ve zprave odesila se jako tag
 * output vytvoreny klic
 */
void compute_tag(unsigned char *key, int key_length, unsigned char *input,
		int input_length, unsigned char output[32]) {
	char *TAG = "compute tag";
	mbedtls_md_context_t ctx;
	mbedtls_md_type_t md_type = MBEDTLS_MD_SHA256;
	int md_result = 0;

	mbedtls_md_init(&ctx);
	md_result = mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(md_type), 1);
	//	ESP_LOGI(TAG,"setup = %i",md_result);
	md_result = mbedtls_md_hmac_starts(&ctx, key, key_length);
	//	ESP_LOGI(TAG,"starts = %i",md_result);
	md_result = mbedtls_md_hmac_update(&ctx, input, input_length);
	//	ESP_LOGI(TAG,"update = %i",md_result);
	md_result = mbedtls_md_hmac_finish(&ctx, output);
	//	ESP_LOGI(TAG,"finish = %i",md_result);
	mbedtls_md_free(&ctx);
}

char buffer_output[MAX_HTTP_OUTPUT_BUFFER];
esp_err_t _http_event_handler_tag(esp_http_client_event_t *evt) {
	static char *output_buffer; // Buffer to store response of http request from event handler
	static int output_len;	    // Stores number of bytes read
	switch (evt->event_id) {
	case HTTP_EVENT_ERROR:
		ESP_LOGD(TAG, "HTTP_EVENT_ERROR");
		break;
	case HTTP_EVENT_ON_CONNECTED:
		ESP_LOGD(TAG, "HTTP_EVENT_ON_CONNECTED");
		break;
	case HTTP_EVENT_HEADER_SENT:
		ESP_LOGD(TAG, "HTTP_EVENT_HEADER_SENT");
		break;
	case HTTP_EVENT_ON_HEADER:
		ESP_LOGD(TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key,
				evt->header_value);
		break;
	case HTTP_EVENT_ON_DATA:
		ESP_LOGD(TAG, "HTTP_EVENT_ON_DATA");
		if (!esp_http_client_is_chunked_response(evt->client)) {
			// If user_data buffer is configured, copy the response into the buffer
			if (evt->user_data) {
				memcpy(evt->user_data + output_len, evt->data, evt->data_len);
			} else {
				if (output_buffer == NULL) {
					output_buffer = (char*) malloc(
							esp_http_client_get_content_length(evt->client));
					output_len = 0;
					if (output_buffer == NULL) {
						ESP_LOGE(TAG,
								"Failed to allocate memory for output buffer");
						return ESP_FAIL;
					}
				}
				memcpy(output_buffer + output_len, evt->data, evt->data_len);
				ESP_LOGD("HTTP_HANDLE", "output_buffer on data = %s",
						output_buffer);
			}
			output_len += evt->data_len;
		} else
			memcpy(evt->user_data, evt->data, evt->data_len);
		break;
	case HTTP_EVENT_ON_FINISH:
		ESP_LOGD(TAG, "HTTP_EVENT_ON_FINISH");
		if (output_buffer != NULL) {
			memcpy(evt->user_data, output_buffer, strlen(output_buffer));
			//        	ESP_LOGD("HTTP_HANDLE","output_buffer on finish = %s", output_buffer);
			// Response is accumulated in output_buffer. Uncomment the below line to print the accumulated response
			// ESP_LOG_BUFFER_HEX(TAG, output_buffer, output_len);
			free(output_buffer);
			output_buffer = NULL;
		}
		output_len = 0;
		break;
	case HTTP_EVENT_DISCONNECTED:
		ESP_LOGD(TAG, "HTTP_EVENT_DISCONNECTED");
		if (output_buffer != NULL) {
			free(output_buffer);
			output_buffer = NULL;
		}
		output_len = 0;
		break;
	case HTTP_EVENT_REDIRECT: // Přidáno ošetření události přesměrování
		ESP_LOGD(TAG, "HTTP_EVENT_REDIRECT");
		break;
	}
	return ESP_OK;
}

void hex_string_to_bin(const char *hex_str, unsigned char *bin_out) {
	for (size_t i = 0; i < strlen(hex_str) / 2; i++) {
		sscanf(hex_str + 2 * i, "%2hhx", &bin_out[i]);
	}
}

/*
 * odeslani dat na webservery metodou post
 * http_post (char *server,char *data)
 */

void http_post(char *server, char *key, char *kid, char *data, char *response) { // char *message, char *tag
	const char *TAG = "HTTP-POST";
	//	ESP_LOGI(TAG,"start https send");
	esp_http_client_config_t config = { .url = server, .cert_pem =
			server_ca_cert_cer_start, .event_handler = _http_event_handler_tag,
			.user_data = response, .keep_alive_enable = false, .timeout_ms =
					15000, };
	esp_http_client_handle_t client;
	client = esp_http_client_init(&config);
	// prevedeni do urlencode
	char *encoded_text = urlencode(data);
	//    printf("urlencode text = %s\n", encoded_text);

	unsigned char tag[32];

	// Použití:
	unsigned char bin_key[32];
	hex_string_to_bin(key, bin_key); // prevod

	// Nyní můžete použít bin_key v mbedtls_md_hmac_starts
	compute_tag((unsigned char*) bin_key, KEY_LENGTH, (unsigned char*) data,
			strlen(data), tag);

	// zakodovany tag se prevede na string
	char hex_tag[65]; // 32 bytů * 2 znaky za byte + 1 pro null terminator
	for (int i = 0; i < 32; i++) {
		sprintf(hex_tag + (i * 2), "%02x", tag[i]);
	}
	hex_tag[64] = '\0'; // Ujistěte se, že řetězec je ukončen null znakem

	//    ESP_LOGI(TAG,"hex_tag = %s", hex_tag);

	char buffer[256] = { 0 };
	//	sprintf(buffer,"tag=%s&kid=%s&data=%s", hex_tag, kid ,data);
	sprintf(buffer, "tag=%s&kid=%s&data=%s", hex_tag, kid, encoded_text);
	//	ESP_LOGI(TAG,"buffer = %s", buffer);
	free(encoded_text);

	// Nastavení metody, typu obsahu a dat
	esp_http_client_set_method(client, HTTP_METHOD_POST);
	esp_http_client_set_header(client, "Content-Type",
			"application/x-www-form-urlencoded");
	//    esp_http_client_set_post_field(client, post_data, strlen(post_data));
	esp_http_client_set_post_field(client, buffer, strlen(buffer));

	// Odeslání požadavku
	esp_err_t err = ESP_OK;
	while (1) {
		err = esp_http_client_perform(client);
		if (err != ESP_ERR_HTTP_EAGAIN) {
			break;
		}
	}

	//    printf("key %s  devicename = %s \n", device_config.device_key, device_config.device_name);

	// Uvolnění zdrojů
	esp_http_client_close(client);   // <<< NUTNE zavrit pred cleanup
	esp_http_client_cleanup(client);
}

/* task pro zjisteni jmena ze serveru 
 *	je li jmeno "init"" tak proved celou proceduru jinak ukonci proceduru
 */
void vTaskCommunicationInit(void *ARG) {
	char response_buffer[MAX_HTTP_OUTPUT_BUFFER];// nastaveni prijimaciho bufferu
	if (strcmp(device_config.device_name, DEVICE_INIT) != 0) { // kontrola na defaultni nastaveni init a key
		//		ESP_LOGI("COM_INIT","device_name = %s", device_config.device_name);
		//		return  ESP_OK;		//je li device_config.device_name jiny nez DEVICE_INIT tak return
		vTaskDelete(NULL); // automatické ukončení tasku
	}

	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_init_web_service));
	uint8_t mac[6];
	char buf[30];
	esp_err_t err = esp_efuse_mac_get_default(mac);
	if (err != ESP_OK)
		printf("nelze ziskat mac adresu");
	else {
		sprintf(buf, "hwid=%02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1],
				mac[2], mac[3], mac[4], mac[5]);
		ESP_LOGI("COM_INIT", "mac = %s", buf);
	}
	http_post(ESP_VIPRO_REGISTRACE, device_config.device_key,
			device_config.device_name, buf, response_buffer);
	ESP_LOGV("COM_INIT", "device_name = %s", device_config.device_name);
	ESP_LOGI("COM_INIT", "response = %s len %d", response_buffer,
			strlen(response_buffer));

	char *device_inp, *key_inp;
	device_inp = strtok(response_buffer, ":");
	key_inp = strtok(NULL, ":");
	if (key_inp) {
		// Zkopíruj max 64 znaků SHA256 a přidej '\0'
//		strncpy(device_config.device_key, key_inp, 65);
//		device_config.device_key[64] = '\0'; // Přesně ručně ukončit!
		key_inp[64] = '\0';
	}
	if (device_inp && key_inp) {
		printf("DEVICE: %s\n", device_inp);
		printf("KEY: %s len %d\n", key_inp, strlen(key_inp));
	} else {
		fprintf(stderr, "Chyba při rozdělování řetězce\n");
	}

	strcpy(device_config.device_name, device_inp);
	strcpy(device_config.device_key, key_inp);
	flash_data_write(FLASH_DEVICE_NAME, device_config.device_name); // ulozi prijate jmeno a key do flash
	flash_data_write(FLASH_DEVICE_KEY, device_config.device_key);
	//	return ESP_OK;
	vTaskDelete(NULL); // automatické ukončení tasku
}

SEND_DATA_T send_data;

#define BASE_MS   (1 * 60 * 1000)   // 5 minut
#define JITTER_MS (3 * 60 * 1000)   // 0-3 minuty nahodne

void vTaskSendDataToServer(void *arg) {
	char buffer[120];
	char *TAG = "DATA_SEND";
	while (true) {
		struct timeval tv_now;
		gettimeofday(&tv_now, NULL); // ziskani aktualniho casu
		if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_hdc1080)) {
			sprintf(buffer,
					"teplota=%0.1f&vlhkost=%0.f&verze=%s&timestamp=%lli&devicename=%s",
					send_data.send_data_temp, send_data.send_data_hum,
					device_config.device_ver, (long long) tv_now.tv_sec,
					device_config.device_name);
		} else {
			sprintf(buffer, "verze=%s&timestamp=%lli&devicename=%s&pripojeno=OK",
					device_config.device_ver, (long long) tv_now.tv_sec,
					device_config.device_name);
		}
		char response_data[MAX_HTTP_OUTPUT_BUFFER];
		http_post(ESP_VIPRO_DATA, device_config.device_key,
				device_config.device_name, buffer, response_data);

		// nahodny delay 5-8 minut, aby se nezahltoval server
		uint32_t delay_ms = BASE_MS + (esp_random() % JITTER_MS);
		vTaskDelay(pdMS_TO_TICKS(delay_ms));
		ESP_LOGI(TAG, "Odeslano timestamp=%lli",(long long) tv_now.tv_sec);
	}
}
