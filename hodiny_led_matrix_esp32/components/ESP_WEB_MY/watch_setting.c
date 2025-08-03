/*
 * watch_setting.c
 *
 *  Created on: 3. 8. 2025
 *      Author: marcel
 */



#include "system_web.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "../../main/main.h"
#include <stdint.h>

static const char *TAG = "system_web";

// Data z verze
extern const char buildate[];
extern const char builtime[];
extern const char verze[];

// Handler pro /version.json
static esp_err_t ambient_light_handler(httpd_req_t *req) {
	char json[128];
	uint8_t var_to_web = registry.ambient_light;
	snprintf(json, sizeof(json), "{\"fw\":\"%s\",\"build\":\"%s\",\"time\":\"%s\"}", verze, buildate, builtime);

	httpd_resp_set_type(req, "application/json");
	httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
	return ESP_OK;
}

// Handler pro případné další info (/heap, /uptime...)

void register_watch_setting_handlers(httpd_handle_t server) {
    ESP_LOGI(TAG, "Registruji intenzita displeje");

    httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/events.json", .method = HTTP_GET, .handler = ambient_light_handler});

    // Další routy můžeš přidávat sem
}
