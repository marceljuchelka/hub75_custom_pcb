/*
 * watch_setting.c
 *
 *  Created on: 3. 8. 2025
 *      Author: marcel
 */

#include "watch_setting.h"
#include "../../main/main.h"
#include "../MY_MAX7219/include/MY_MAX7219.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "system_web.h"
#include <stdint.h>

#include "watch_setting.h"
#include "esp_log.h"
#include "esp_web_my.h"
#include <cJSON.h>

static const char *TAG = "WATCH_SETTING";



// Handler pro získání ambient hodnoty
static esp_err_t ambient_light_handler(httpd_req_t *req) {
    char json[128];
    uint8_t ambient_to_web = registry.ambient_sensor_light;
//    ESP_LOGI("ambient_light_handler", "sensor %d\n", ambient_to_web);

    snprintf(json, sizeof(json), "{\"ambient_sensor_light\": %d}", ambient_to_web);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// Handler pro nastaveni offsetu ambient intenzity
static esp_err_t set_ambient_offset_handler(httpd_req_t *req) {
    char buf[64];
    int ret = httpd_req_recv(req, buf, sizeof(buf));
    if (ret <= 0) {
	    return ESP_FAIL;
    }
    buf[ret] = 0;

    cJSON *root = cJSON_Parse(buf);
    if (!root) return ESP_FAIL;

    cJSON *offset = cJSON_GetObjectItem(root, "offset");
    if (offset && cJSON_IsNumber(offset)) {
	    registry.ambient_offset = offset->valueint;

	    int corrected_intensity = registry.ambient_sensor_light + registry.ambient_offset;
	    if (corrected_intensity < 0) corrected_intensity = 0;
	    if (corrected_intensity > 15) corrected_intensity = 15;

	    max7219_intensity_set((uint8_t)corrected_intensity);

	    ESP_LOGI(TAG, "Nastaven ambient_offset: %d", registry.ambient_offset);
    }
    cJSON_Delete(root);
    httpd_resp_sendstr(req, "OK");
    return ESP_OK;
}

// Handler pro CORS OPTIONS
//static esp_err_t cors_options_handler(httpd_req_t *req) {
//    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
//    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "POST, OPTIONS");
//    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "Content-Type");
//    return httpd_resp_sendstr(req, "");
//}

// Registrace handleru pro tuto komponentu
//void register_watch_setting_handlers(httpd_handle_t server) {
//    ESP_LOGI(TAG, "Registruji nastavení hodin (ambient)");
//
//    httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/ambient.json", .method = HTTP_GET, .handler = ambient_light_handler});
//
//    httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/set_ambient_offset", .method = HTTP_POST, .handler = set_ambient_offset_handler});
//
//    httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/set_ambient_offset", .method = HTTP_OPTIONS, .handler = cors_options_handler});
//}

void register_watch_setting_handlers(httpd_handle_t server) {
    register_api(server, "/ambient.json",        HTTP_GET,  ambient_light_handler);
    register_api(server, "/set_ambient_offset",  HTTP_POST, set_ambient_offset_handler);
    // preflight OPTIONS je globalni; lokalni OPTIONS uz neni treba
}

