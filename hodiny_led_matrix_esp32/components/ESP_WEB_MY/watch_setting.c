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
#include "../CONFIG/include/CONFIG.h"

static const char *TAG = "WATCH_SETTING";

#define intensity_lo -15
#define intensity_hi 15

// helper na omezovani hodnoty do rozsahu
static inline int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}


// Handler pro získání ambient hodnoty
// Handler pro ziskani ambient hodnoty + offsetu
static esp_err_t ambient_light_handler(httpd_req_t *req) {
    char json[128];

    uint8_t amb = registry.ambient_sensor_light;
    int off = registry.ambient_offset;

    // jednoduchy clamp do 0..15, stejne jako pri nastavovani
    int intensity = amb + off;
    intensity = clamp_int(intensity, intensity_lo, intensity_hi);


    // ted vracime i ambient_offset (na to ceka initWatchSetting())
    snprintf(json, sizeof(json),
             "{\"ambient_sensor_light\": %u, \"ambient_offset\": %d, \"intensity\": %d}",
             (unsigned)amb, off, intensity);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// Handler pro nastaveni offsetu ambient intenzity


// POST /set_ambient_offset  body: {"offset": <int>}
static esp_err_t set_ambient_offset_handler(httpd_req_t *req)
{
    // precti cele telo (pozor: httpd_req_recv muze vracet po castech)
    char buf[128]; // staci; {"offset":-15} ma par bajtu
    size_t to_read = req->content_len;
    if (to_read >= sizeof(buf)) to_read = sizeof(buf) - 1;

    size_t got = 0;
    while (got < to_read) {
        int r = httpd_req_recv(req, buf + got, to_read - got);
        if (r <= 0) {
            // timeout nebo chyba; client zavrel spojeni
            return ESP_FAIL;
        }
	got += (size_t)r;
    }
    buf[got] = '\0';

    // parse JSON
    cJSON *root = cJSON_Parse(buf);
    if (!root) {
	httpd_resp_set_status(req, "400 Bad Request");
	httpd_resp_sendstr(req, "invalid json");
	return ESP_OK;
    }

    cJSON *offset = cJSON_GetObjectItem(root, "offset");
    if (!offset || !cJSON_IsNumber(offset)) {
	cJSON_Delete(root);
	httpd_resp_set_status(req, "400 Bad Request");
	httpd_resp_sendstr(req, "missing offset");
	return ESP_OK;
    }

    // uloz a prepocti intenzitu
    int new_off = clamp_int(offset->valueint, intensity_lo, intensity_hi); // slider mas -15..15
    registry.ambient_offset = new_off;

    int corrected = registry.ambient_sensor_light + registry.ambient_offset;
    corrected = clamp_int(corrected, 0, intensity_hi); // MAX7219 0..15
    max7219_intensity_set((uint8_t)corrected);

    ESP_LOGI(TAG, "Nastaven ambient_offset: %d, intensity: %d", registry.ambient_offset, corrected);

    cJSON_Delete(root);

    // vrat JSON odpoved (lepsi pro FE nez plain "OK")
    httpd_resp_set_type(req, "application/json");
    // pokud mas univerzalni add_cors(), uz se o hlavicky stara
    char resp[96];
    int n = snprintf(resp, sizeof(resp), "{\"ok\":true,\"ambient_offset\":%d,\"intensity\":%d}", registry.ambient_offset, corrected);
    httpd_resp_send(req, resp, n);
    return ESP_OK;
}

// --- ulozit vsechny popisane polozky do config.ini ---
static esp_err_t config_save_handler(httpd_req_t *req)
{
    esp_err_t r = config_save();
    if (r != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "save failed");
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

void register_watch_setting_handlers(httpd_handle_t server) {
    register_api(server, "/ambient.json",        HTTP_GET,  ambient_light_handler);
    register_api(server, "/set_ambient_offset",  HTTP_POST, set_ambient_offset_handler);
    register_api(server, "/config/save", HTTP_POST, config_save_handler);
    // preflight OPTIONS je globalni; lokalni OPTIONS uz neni treba
}

