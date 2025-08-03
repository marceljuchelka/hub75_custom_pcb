#include "esp_web_my.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include <stdio.h>

static const char *TAG = "WEB";

static esp_err_t index_get_handler(httpd_req_t *req) {
	FILE *f = fopen("/spiffs/index.html", "r");
	if (!f) {
		httpd_resp_send_404(req);
		return ESP_FAIL;
	}

	char line[128];
	while (fgets(line, sizeof(line), f)) {
		httpd_resp_send_chunk(req, line, strlen(line));
	}
	fclose(f);
	httpd_resp_send_chunk(req, NULL, 0);
	return ESP_OK;
}

void web_server_start(void) {
	httpd_handle_t server = NULL;
	httpd_config_t config = HTTPD_DEFAULT_CONFIG();
	config.uri_match_fn = httpd_uri_match_wildcard;
	config.max_uri_handlers = 16;
	if (httpd_start(&server, &config) == ESP_OK) {
		// registrace index.html
		httpd_uri_t index_uri = {.uri = "/", .method = HTTP_GET, .handler = index_get_handler, .user_ctx = NULL};
		httpd_register_uri_handler(server, &index_uri);
		// ostatni stranky
		register_system_web_handlers(server);
		register_watch_setting_handlers(server);
		
		register_spiffs_handlers(server); // registruje spiffs editor - musi byt vzdy posledni
		ESP_LOGI(TAG, "HTTP server started");

	} else {
		ESP_LOGE(TAG, "Failed to start HTTP server");
	}
}
