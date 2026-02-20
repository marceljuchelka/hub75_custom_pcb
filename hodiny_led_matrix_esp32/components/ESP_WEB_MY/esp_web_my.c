/********************************************************
**		start webserveru
**		registrce URI handleru pro index
**		registrace jednotlivych handlelu  u stranek
********************************************************/

#include "esp_web_my.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_err.h"
#include "events_web.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "WEB";

// --- CORS helper (pouzijeme pro kazdou odpoved) ---
static inline void add_cors(httpd_req_t *req) {
	httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
	httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
	httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "Content-Type");
	httpd_resp_set_hdr(req, "Connection", "close"); // zavri keep-alive, setri sockety
}

// univerzalni OPTIONS handler pro preflight
static esp_err_t cors_options_handler(httpd_req_t *req) {
	add_cors(req);
	return httpd_resp_sendstr(req, "");
}

// wrapper, ktery prida CORS a zavola skutecny handler
static esp_err_t cors_wrapper(httpd_req_t *req) {
	add_cors(req);
	const route_ctx_t *ctx = (const route_ctx_t *)req->user_ctx;
	return ctx->fn(req);
}

// pohodlna registrace jedne cesty pres wrapper
void register_api(httpd_handle_t server, const char *uri, httpd_method_t method, api_handler_t fn) {
	static route_ctx_t ctxs[32]; // jednoduchy pool; uprav velikost dle potreby
	static size_t used = 0;
	if (used >= (sizeof(ctxs) / sizeof(ctxs[0]))) {
		ESP_LOGE(TAG, "Route ctx pool full, cannot register %s (method=%d)", uri, method);
		return;
	}
	route_ctx_t *ctx = &ctxs[used++];
	ctx->fn = fn;

	httpd_uri_t u = {.uri = uri, .method = method, .handler = cors_wrapper, .user_ctx = ctx};
	esp_err_t err = httpd_register_uri_handler(server, &u);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Failed to register URI %s (method=%d): %s", uri, method, esp_err_to_name(err));
	}
}

// zavolej pri startu serveru, jednou registruje univerzalni OPTIONS
void register_cors_options(httpd_handle_t server) {
	httpd_uri_t opt = {.uri = "/*", .method = HTTP_OPTIONS, .handler = cors_options_handler, .user_ctx = NULL};
	httpd_register_uri_handler(server, &opt);
}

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
	config.max_uri_handlers = 32;
	config.stack_size = 8192;
	// dulezite proti zablokovani accept()
	config.lru_purge_enable = true; // vyhodi nejstarsi spojeni kdyz dochazi sloty
	config.recv_wait_timeout = 5;	// s
	config.send_wait_timeout = 5;	// s
	
	if (httpd_start(&server, &config) == ESP_OK) {
		// registrace cors
		register_cors_options(server); // <<< jednou globalne

		// registrace index.html
		httpd_uri_t index_uri = {.uri = "/", .method = HTTP_GET, .handler = index_get_handler};
		httpd_register_uri_handler(server, &index_uri);

		// ostatni stranky
		register_system_web_handlers(server);
		register_watch_setting_handlers(server);
		register_events_web_handlers(server);
		register_spiffs_handlers(server); // registruje spiffs editor - musi byt vzdy posledni
		ESP_LOGI(TAG, "HTTP server started");

	} else {
		ESP_LOGE(TAG, "Failed to start HTTP server");
	}
}

