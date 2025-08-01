/*
 * spiffs_edit.c
 *
 *  Created on: 1. 8. 2025
 *      Author: marcel
 */


#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "esp_log.h"
#include "esp_vfs.h"
#include "esp_spiffs.h"
#include "esp_http_server.h"

#define BASE_PATH "/spiffs"
static const char *TAG = "spiffs_edit";

esp_err_t spiffs_list_handler(httpd_req_t *req) {
    DIR *dir = opendir(BASE_PATH);
    if (!dir) {
        ESP_LOGE(TAG, "Failed to open directory");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to open directory");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr_chunk(req, "[");

    struct dirent *entry;
    bool first = true;
    while ((entry = readdir(dir)) != NULL) {
        char filepath[512];
        snprintf(filepath, sizeof(filepath), BASE_PATH "/%s", entry->d_name);

        struct stat file_stat;
        if (stat(filepath, &file_stat) == -1) {
            ESP_LOGW(TAG, "Failed to stat file: %s", filepath);
            continue;
        }

        char fileinfo[512];
        snprintf(fileinfo, sizeof(fileinfo),
                 "%s{\"name\":\"%s\",\"size\":%ld}",
                 first ? "" : ",",
                 entry->d_name, file_stat.st_size);
        httpd_resp_sendstr_chunk(req, fileinfo);
        first = false;
    }
    closedir(dir);
    httpd_resp_sendstr_chunk(req, "]");
    httpd_resp_sendstr_chunk(req, NULL);
    return ESP_OK;
}

esp_err_t spiffs_load_handler(httpd_req_t *req) {
    char filepath[512];
    const char *filename = req->uri + strlen("/load/");
    snprintf(filepath, sizeof(filepath), BASE_PATH "/%s", filename);

    FILE *file = fopen(filepath, "r");
    if (!file) {
        ESP_LOGE(TAG, "Failed to open file for reading: %s", filepath);
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File not found");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "text/plain");
    char buffer[128];
    size_t read_bytes;
    while ((read_bytes = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        httpd_resp_send_chunk(req, buffer, read_bytes);
    }
    fclose(file);
    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

esp_err_t spiffs_upload_handler(httpd_req_t *req) {
    char filepath[512];
    const char *filename = req->uri + strlen("/upload/");
    snprintf(filepath, sizeof(filepath), BASE_PATH "/%s", filename);

    FILE *file = fopen(filepath, "w");
    if (!file) {
        ESP_LOGE(TAG, "Failed to open file for writing: %s", filepath);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to open file");
        return ESP_FAIL;
    }

    char buffer[256];
    int received;
    while ((received = httpd_req_recv(req, buffer, sizeof(buffer))) > 0) {
        fwrite(buffer, 1, received, file);
    }
    fclose(file);
    httpd_resp_sendstr(req, "File uploaded");
    return ESP_OK;
}

void register_spiffs_handlers(httpd_handle_t server) {
    httpd_uri_t list_uri = {
        .uri = "/list",
        .method = HTTP_GET,
        .handler = spiffs_list_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &list_uri);

    httpd_uri_t load_uri = {
        .uri = "/load/*",
        .method = HTTP_GET,
        .handler = spiffs_load_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &load_uri);

    httpd_uri_t upload_uri = {
        .uri = "/upload/*",
        .method = HTTP_POST,
        .handler = spiffs_upload_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &upload_uri);
}



