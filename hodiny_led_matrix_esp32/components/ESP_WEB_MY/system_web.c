/*
 * system_web.c
 *
 *  Created on: 2. 8. 2025
 *      Author: marcel
 */


#include "system_web.h"
#include "esp_http_server.h"
#include "esp_log.h"

static const char *TAG = "system_web";

// Data z verze
extern const char buildate[];
extern const char builtime[];
extern const char verze[];

// Handler pro /version.json
static esp_err_t version_handler(httpd_req_t *req) {
    char json[128];
    snprintf(json, sizeof(json),
        "{\"fw\":\"%s\",\"build\":\"%s\",\"time\":\"%s\"}",
        verze, buildate, builtime);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// Handler pro případné další info (/heap, /uptime...)

void register_system_web_handlers(httpd_handle_t server) {
    ESP_LOGI(TAG, "Registruji systemové routy");

    httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/version.json", .method = HTTP_GET, .handler = version_handler});

    // Další routy můžeš přidávat sem
}
