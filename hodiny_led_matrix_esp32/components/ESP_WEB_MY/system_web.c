/*
 * system_web.c
 *
 *  Created on: 2. 8. 2025
 *      Author: marcel
 */


#include "system_web.h"
#include "esp_http_server.h"
#include "esp_web_my.h"
#include "esp_log.h"
#include "../../main/main.h"
static const char *TAG = "system_web";

// komentare bez diakritiky

extern const char buildate[];
extern const char builtime[];


#ifndef GIT_BRANCH
#define GIT_BRANCH "unknown" // fallback kdyz git neni k dispozici
#endif

#ifndef BUILD_FLAVOR
#define BUILD_FLAVOR "unknown" // fallback kdyz build flavor neni k dispozici
#endif

static esp_err_t version_handler(httpd_req_t *req) {
	char json[192];
	//int len = snprintf(json, sizeof(json), "{\"fw\":\"%s\",\"build\":\"%s\",\"time\":\"%s\",\"branch\":\"%s\"}", device_config.device_ver, buildate, builtime, GIT_BRANCH);
	int len = snprintf(json, sizeof(json),
                   "{\"fw\":\"%s\",\"build\":\"%s\",\"time\":\"%s\",\"branch\":\"%s_%s\"}",
                   device_config.device_ver, buildate, builtime, GIT_BRANCH, BUILD_FLAVOR);

	httpd_resp_set_type(req, "application/json");
	return httpd_resp_send(req, json, len);
}

// void register_system_routes(httpd_handle_t server) {
//	register_cors_options(server); // jednou na cely server
//	register_api(server, "/version.json", HTTP_GET, version_handler);
// }

void register_system_web_handlers(httpd_handle_t server) {
	ESP_LOGI(TAG, "Registruji systemové routy");
	register_api(server, "/version.json", HTTP_GET, version_handler);

	// Další routy můžeš přidávat sem
}