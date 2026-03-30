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
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_web_my.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../CONFIG/include/CONFIG.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

//#define BASE_PATH "/spiffs"
//#define BASE_PATH SPIFFS_BASE_PATH
static const char *TAG = "spiffs_edit";


static const char* mime_from_path(const char* path) {
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";
    if (strcasecmp(ext, ".html") == 0) return "text/html; charset=utf-8";
    if (strcasecmp(ext, ".css")  == 0) return "text/css";
    if (strcasecmp(ext, ".js")   == 0) return "application/javascript";
    if (strcasecmp(ext, ".json") == 0) return "application/json";
    if (strcasecmp(ext, ".png")  == 0) return "image/png";
    if (strcasecmp(ext, ".jpg")  == 0 || strcasecmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcasecmp(ext, ".svg")  == 0) return "image/svg+xml";
    if (strcasecmp(ext, ".ico")  == 0) return "image/x-icon";
    if (strcasecmp(ext, ".txt")  == 0) return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

static esp_err_t static_file_handler(httpd_req_t *req) {
    char filepath[540];
    snprintf(filepath, sizeof(filepath), "/spiffs%s", req->uri);

    FILE *f = fopen(filepath, "rb");
    if (!f) { httpd_resp_send_404(req); return ESP_FAIL; }

    httpd_resp_set_type(req, mime_from_path(filepath));
    // optional: CORS i pro staticke GET (pro fetch z jineho puvodu)
    // httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    uint8_t *buf = malloc(1024);
    if (!buf) { fclose(f); return httpd_resp_send_500(req); }

    size_t n;
    while ((n = fread(buf, 1, 1024, f)) > 0) {
        if (httpd_resp_send_chunk(req, (const char*)buf, n) != ESP_OK) {
            free(buf); fclose(f); return ESP_FAIL;
        }
    }
    free(buf);
    fclose(f);
    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

esp_err_t spiffs_list_handler(httpd_req_t *req) {

	DIR *dir = opendir(SPIFFS_BASE_PATH);
	if (!dir) {
		ESP_LOGE(TAG, "Nelze otevrit %s", SPIFFS_BASE_PATH);
		return httpd_resp_send_500(req);
	}

	cJSON *root = cJSON_CreateArray();
	struct dirent *entry;
	while ((entry = readdir(dir)) != NULL) {
		cJSON_AddItemToArray(root, cJSON_CreateString(entry->d_name));
	}
	closedir(dir);

	char *json = cJSON_PrintUnformatted(root);
	if (!json) {
		cJSON_Delete(root);
		return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json oom");
	}
	httpd_resp_set_type(req, "application/json");
	httpd_resp_sendstr(req, json);
	free(json);
	cJSON_Delete(root);
	return ESP_OK;
}

esp_err_t spiffs_file_handler(httpd_req_t *req) {

	char query[128];
	char filename[64];

	if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK || httpd_query_key_value(query, "name", filename, sizeof(filename)) != ESP_OK) {
		httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chybi jmeno souboru");
		return ESP_FAIL;
	}

	char filepath[128];
	snprintf(filepath, sizeof(filepath), SPIFFS_BASE_PATH "/%s", filename);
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

	char query[128];
	char filename[64];

	if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK || httpd_query_key_value(query, "name", filename, sizeof(filename)) != ESP_OK) {
		httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chybi jmeno souboru");
		return ESP_FAIL;
	}

	char filepath[128];
	snprintf(filepath, sizeof(filepath), SPIFFS_BASE_PATH "/%s", filename);
	if (unlink(filepath) == 0) {
		return httpd_resp_sendstr(req, "OK");
	} else {
		return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Mazani selhalo");
	}
}

esp_err_t spiffs_upload_handler(httpd_req_t *req) {
    // --- dotaz ?name= ---
    char query[128];
    char filename[64];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "name", filename, sizeof(filename)) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chybi parametr 'name'");
    }
    for (char *p = filename; *p; ++p) if (*p == '/' || *p == '\\') *p = '_';

    char path[128], tmp[140];
    snprintf(path, sizeof(path), SPIFFS_BASE_PATH "/%s", filename);
    snprintf(tmp,  sizeof(tmp),  "%s.part", path);

    FILE *f = fopen(tmp, "wb"); // binarne
    if (!f) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Nelze otevrit soubor");

    // --- buffer na heapu, ne na stacku ---
    uint8_t *buf = malloc(2048);
    if (!buf) { fclose(f); unlink(tmp); return httpd_resp_send_500(req); }

    size_t to_read = req->content_len;
    while (to_read > 0) {
        size_t want = to_read > 2048 ? 2048 : to_read;
        int r = httpd_req_recv(req, (char*)buf, want);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;   // retry
        if (r <= 0) { free(buf); fclose(f); unlink(tmp); return ESP_FAIL; }

        size_t w = fwrite(buf, 1, (size_t)r, f);
        if (w != (size_t)r) { free(buf); fclose(f); unlink(tmp); return ESP_FAIL; }

        to_read -= (size_t)r;
    }

    free(buf);
    fflush(f);
    // fsync(fileno(f)); // volitelne, pokud chces
    fclose(f);

    unlink(path);                // safe replace
    if (rename(tmp, path) != 0) { unlink(tmp); return ESP_FAIL; }

    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, "Upload OK");
    return ESP_OK;
}

esp_err_t ota_upload_handler(httpd_req_t *req) {
    const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);
    if (!update_partition) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA partition");
    }

    if (req->content_len <= 0) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Empty body");
    }

    esp_ota_handle_t ota_handle = 0;
    esp_err_t err = esp_ota_begin(update_partition, req->content_len, &ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_begin failed: %s", esp_err_to_name(err));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "ota_begin failed");
    }

    uint8_t *buf = (uint8_t *)malloc(2048);
    if (!buf) {
        esp_ota_end(ota_handle);
        return httpd_resp_send_500(req);
    }

    size_t remaining = (size_t)req->content_len;
    bool first_chunk = true;
    while (remaining > 0) {
        size_t want = (remaining > 2048) ? 2048 : remaining;
        int r = httpd_req_recv(req, (char *)buf, want);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (r <= 0) {
            free(buf);
            esp_ota_end(ota_handle);
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "recv failed");
        }

        if (first_chunk) {
            first_chunk = false;
            if (buf[0] != 0xE9) {
                free(buf);
                esp_ota_end(ota_handle);
                return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "not esp image");
            }
        }

        err = esp_ota_write(ota_handle, buf, (size_t)r);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_ota_write failed: %s", esp_err_to_name(err));
            free(buf);
            esp_ota_end(ota_handle);
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "ota_write failed");
        }
        remaining -= (size_t)r;
    }

    free(buf);

    err = esp_ota_end(ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_end failed: %s", esp_err_to_name(err));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "ota_end failed");
    }

    err = esp_ota_set_boot_partition(update_partition);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_set_boot_partition failed: %s", esp_err_to_name(err));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "set_boot failed");
    }

    ESP_LOGI(TAG, "OTA upload OK, rebooting");
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, "OTA OK");
    vTaskDelay(pdMS_TO_TICKS(200));
    esp_restart();
    return ESP_OK;
}

esp_err_t cors_preflight_handler(httpd_req_t *req) {
//	add_cors_headers(req);
	return httpd_resp_send(req, NULL, 0);
}

void register_spiffs_handlers(httpd_handle_t server) {
	static httpd_uri_t static_get_uri = {.uri = "/*", .method = HTTP_GET, .handler = static_file_handler, .user_ctx = NULL};
	register_api(server, "/spiffs_list", HTTP_GET, spiffs_list_handler);
	register_api(server, "/spiffs_file", HTTP_GET, spiffs_file_handler);
	register_api(server, "/spiffs_upload", HTTP_POST, spiffs_upload_handler);
	register_api(server, "/ota_upload", HTTP_POST, ota_upload_handler);
	register_api(server, "/spiffs_delete", HTTP_DELETE, spiffs_delete_handler); // <<< hlavni
	register_api(server, "/spiffs_delete", HTTP_GET, spiffs_delete_handler);    // optional: dovol i GET
	httpd_register_uri_handler(server, &static_get_uri);
}
