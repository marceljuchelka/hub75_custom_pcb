/*
 * spiffs_edit.c
 *
 *  Created on: 1. 8. 2025
 *      Author: marcel
 */

#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "esp_vfs.h"
#include "esp_web_my.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>

#define BASE_PATH "/spiffs"
static const char *TAG = "spiffs_edit";

static inline void add_cors_headers(httpd_req_t *req) {
	httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
	httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "Content-Type");
	httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
}

static esp_err_t static_file_handler(httpd_req_t *req) {
	char filepath[521];
	snprintf(filepath, sizeof(filepath), "/spiffs%s", req->uri);

	FILE *f = fopen(filepath, "r");
	if (!f) {
		ESP_LOGW(TAG, "Soubor nenalezen: %s", filepath);
		httpd_resp_send_404(req);
		return ESP_FAIL;
	}

	const char *ext = strrchr(filepath, '.');
	if (ext) {
		if (strcmp(ext, ".html") == 0)
			httpd_resp_set_type(req, "text/html");
		else if (strcmp(ext, ".css") == 0)
			httpd_resp_set_type(req, "text/css");
		else if (strcmp(ext, ".js") == 0)
			httpd_resp_set_type(req, "application/javascript");
		else
			httpd_resp_set_type(req, "text/plain");
	}

	char line[256];
	while (fgets(line, sizeof(line), f)) {
		httpd_resp_send_chunk(req, line, strlen(line));
	}
	fclose(f);
	httpd_resp_send_chunk(req, NULL, 0);
	return ESP_OK;
}

esp_err_t spiffs_list_handler(httpd_req_t *req) {
//	add_cors_headers(req);
	DIR *dir = opendir(BASE_PATH);
	if (!dir) {
		ESP_LOGE(TAG, "Nelze otevrit %s", BASE_PATH);
		return httpd_resp_send_500(req);
	}

	cJSON *root = cJSON_CreateArray();
	struct dirent *entry;
	while ((entry = readdir(dir)) != NULL) {
		cJSON_AddItemToArray(root, cJSON_CreateString(entry->d_name));
	}
	closedir(dir);

	char *json = cJSON_PrintUnformatted(root);
	httpd_resp_set_type(req, "application/json");
	httpd_resp_sendstr(req, json);
	free(json);
	cJSON_Delete(root);
	return ESP_OK;
}

esp_err_t spiffs_file_handler(httpd_req_t *req) {
//	add_cors_headers(req);
	char query[128];
	char filename[64];

	if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK || httpd_query_key_value(query, "name", filename, sizeof(filename)) != ESP_OK) {
		httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chybi jmeno souboru");
		return ESP_FAIL;
	}

	char filepath[128];
	snprintf(filepath, sizeof(filepath), BASE_PATH "/%s", filename);
	FILE *file = fopen(filepath, "r");
	if (!file) {
		httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Soubor nenalezen");
		return ESP_FAIL;
	}

	httpd_resp_set_type(req, "text/plain");
	char line[128];
	while (fgets(line, sizeof(line), file)) {
		httpd_resp_sendstr_chunk(req, line);
	}
	fclose(file);
	httpd_resp_sendstr_chunk(req, NULL);
	return ESP_OK;
}

esp_err_t spiffs_delete_handler(httpd_req_t *req) {
//	add_cors_headers(req);
	char query[128];
	char filename[64];

	if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK || httpd_query_key_value(query, "name", filename, sizeof(filename)) != ESP_OK) {
		httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chybi jmeno souboru");
		return ESP_FAIL;
	}

	char filepath[128];
	snprintf(filepath, sizeof(filepath), BASE_PATH "/%s", filename);
	if (unlink(filepath) == 0) {
		return httpd_resp_sendstr(req, "OK");
	} else {
		return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Mazani selhalo");
	}
}

esp_err_t spiffs_upload_handler(httpd_req_t *req) {
//	add_cors_headers(req);
	char query[128];
	char filename[64];
	char filepath[128] = BASE_PATH "/";

	if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK && httpd_query_key_value(query, "name", filename, sizeof(filename)) == ESP_OK) {
		strncat(filepath, filename, sizeof(filepath) - strlen(filepath) - 1);
	} else {
		httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chybi parametr 'name'");
		return ESP_FAIL;
	}

	FILE *file = fopen(filepath, "w");
	if (!file) {
		httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Nelze otevrit soubor");
		return ESP_FAIL;
	}

	char buf[512];
	int received;
	while ((received = httpd_req_recv(req, buf, sizeof(buf))) > 0) {
		fwrite(buf, 1, received, file);
	}
	fclose(file);
	ESP_LOGI(TAG, "Soubor %s nahran", filepath);
	httpd_resp_sendstr(req, "Upload OK");
	return ESP_OK;
}

esp_err_t cors_preflight_handler(httpd_req_t *req) {
//	add_cors_headers(req);
	return httpd_resp_send(req, NULL, 0);
}

void register_spiffs_handlers(httpd_handle_t server) {
	//	register_api(server, "/spiffs_delete",        HTTP_GET,  spiffs_delete_handler);
	//	register_api(server, "/spiffs_list",        HTTP_GET,  spiffs_list_handler);
	//	httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/spiffs_list", .method = HTTP_GET, .handler = spiffs_list_handler});
	//	httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/spiffs_file", .method = HTTP_GET, .handler = spiffs_file_handler});
	//	httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/spiffs_upload", .method = HTTP_POST, .handler = spiffs_upload_handler});
	//	httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/spiffs_delete", .method = HTTP_DELETE, .handler = spiffs_delete_handler});
	//		httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/*", .method = HTTP_OPTIONS, .handler = cors_preflight_handler});
	//	httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/*", .method = HTTP_GET, .handler = static_file_handler});

	// API registruj pres wrapper (ten ti prida CORS automaticky)
	register_api(server, "/spiffs_list", HTTP_GET, spiffs_list_handler);
	register_api(server, "/spiffs_file", HTTP_GET, spiffs_file_handler);
	register_api(server, "/spiffs_upload", HTTP_POST, spiffs_upload_handler);
	register_api(server, "/spiffs_delete", HTTP_DELETE, spiffs_delete_handler); // <<< hlavni
	register_api(server, "/spiffs_delete", HTTP_GET, spiffs_delete_handler);    // optional: dovol i GET
	httpd_register_uri_handler(server, &(httpd_uri_t){.uri = "/*", .method = HTTP_GET, .handler = static_file_handler});
}
