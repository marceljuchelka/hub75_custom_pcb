#include "alarm_web.h"

#include "ALARM.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_web_my.h"
#include <cJSON.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "ALARM_WEB";

static void *alarm_web_alloc_pref_psram(size_t size) {
    void *p = NULL;
#if defined(CONFIG_SPIRAM) && CONFIG_SPIRAM
    p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
    if (!p) p = malloc(size);
    return p;
}

static esp_err_t read_json_body(httpd_req_t *req, char *buf, size_t buf_size, cJSON **out_root) {
    size_t to_read = req->content_len;
    if (to_read == 0 || to_read >= buf_size) return ESP_FAIL;
    size_t got = 0;
    while (got < to_read) {
        int r = httpd_req_recv(req, buf + got, to_read - got);
        if (r <= 0) return ESP_FAIL;
        got += (size_t)r;
    }
    buf[got] = '\0';
    *out_root = cJSON_Parse(buf);
    return *out_root ? ESP_OK : ESP_FAIL;
}

static esp_err_t alarm_list_get_handler(httpd_req_t *req) {
    char *out = (char *)malloc(4096);
    if (!out) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "oom");
    esp_err_t err = alarm_get_alarms_json(out, 4096);
    if (err != ESP_OK) {
        free(out);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "alarms read failed");
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t send_err = httpd_resp_sendstr(req, out);
    free(out);
    return send_err;
}

static esp_err_t alarm_upsert_post_handler(httpd_req_t *req) {
    char buf[512];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid or too large json");
    }
    cJSON_Delete(root);
    esp_err_t err = alarm_upsert_alarm_from_json(buf);
    if (err != ESP_OK) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "save failed");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static esp_err_t alarm_delete_handler(httpd_req_t *req) {
    char q[64];
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) != ESP_OK) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "id missing");
    char id_buf[16];
    if (httpd_query_key_value(q, "id", id_buf, sizeof(id_buf)) != ESP_OK) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "id missing");
    int id = atoi(id_buf);
    esp_err_t err = alarm_delete_alarm(id);
    if (err != ESP_OK) return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "not found");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static esp_err_t melody_list_get_handler(httpd_req_t *req) {
    static const size_t k_try_caps[] = {65536, 32768, 16384, 8192, 4096};
    char *out = NULL;
    size_t out_cap = 0;
    for (size_t i = 0; i < (sizeof(k_try_caps) / sizeof(k_try_caps[0])); ++i) {
        out = (char *)alarm_web_alloc_pref_psram(k_try_caps[i]);
        if (out) {
            out_cap = k_try_caps[i];
            break;
        }
    }
    if (!out) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "oom");
    esp_err_t err = alarm_get_melodies_json(out, out_cap);
    if (err != ESP_OK) {
        free(out);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "melodies read failed");
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t send_err = httpd_resp_sendstr(req, out);
    free(out);
    return send_err;
}

static esp_err_t melody_upsert_post_handler(httpd_req_t *req) {
    char buf[4096];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid or too large json");
    }
    cJSON_Delete(root);
    esp_err_t err = alarm_upsert_melody_from_json(buf);
    if (err != ESP_OK) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "save failed");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static esp_err_t melody_delete_handler(httpd_req_t *req) {
    char q[64];
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) != ESP_OK) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "id missing");
    char id_buf[16];
    if (httpd_query_key_value(q, "id", id_buf, sizeof(id_buf)) != ESP_OK) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "id missing");
    int id = atoi(id_buf);
    esp_err_t err = alarm_delete_melody(id);
    if (err != ESP_OK) return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "not found");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static esp_err_t melody_reload_post_handler(httpd_req_t *req) {
    (void)req;
    esp_err_t err = alarm_reload_melodies();
    if (err != ESP_OK) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "reload failed");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static esp_err_t melody_test_post_handler(httpd_req_t *req) {
    char buf[256];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid or too large json");
    }
    cJSON *id = cJSON_GetObjectItem(root, "melody_id");
    int melody_id = cJSON_IsNumber(id) ? id->valueint : 1;
    cJSON_Delete(root);
    bool was_playing = alarm_is_test_playing();
    esp_err_t err = alarm_test_melody_async(melody_id);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "melody test failed: %s", esp_err_to_name(err));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "test failed");
    }
    httpd_resp_set_type(req, "application/json");
    if (was_playing) return httpd_resp_sendstr(req, "{\"ok\":true,\"stopped\":true}");
    return httpd_resp_sendstr(req, "{\"ok\":true,\"started\":true}");
}

static esp_err_t melody_test_pattern_post_handler(httpd_req_t *req) {
    char buf[4096];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid or too large json");
    }
    cJSON *p = cJSON_GetObjectItem(root, "pattern");
    if (!cJSON_IsString(p) || !p->valuestring || p->valuestring[0] == '\0') {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "pattern required");
    }
    bool was_playing = alarm_is_test_playing();
    esp_err_t err = alarm_test_pattern_async(p->valuestring);
    cJSON_Delete(root);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "melody test pattern failed: %s", esp_err_to_name(err));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "test failed");
    }
    httpd_resp_set_type(req, "application/json");
    if (was_playing) return httpd_resp_sendstr(req, "{\"ok\":true,\"stopped\":true}");
    return httpd_resp_sendstr(req, "{\"ok\":true,\"started\":true}");
}

static esp_err_t alarm_volume_get_handler(httpd_req_t *req) {
    char out[96];
    int n = snprintf(out, sizeof(out),
                     "{\"ok\":true,\"volume_pct\":%u,\"piezo_idle_high\":%u}",
                     (unsigned)alarm_get_volume_percent(),
                     (unsigned)alarm_get_piezo_idle_high());
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, out, n);
}

static esp_err_t alarm_volume_post_handler(httpd_req_t *req) {
    char buf[128];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid or too large json");
    }
    cJSON *v = cJSON_GetObjectItem(root, "volume_pct");
    cJSON *idle = cJSON_GetObjectItem(root, "piezo_idle_high");
    const bool has_volume = cJSON_IsNumber(v);
    const bool has_idle_bool = cJSON_IsBool(idle);
    const bool has_idle_num = cJSON_IsNumber(idle);

    if (!has_volume && !has_idle_bool && !has_idle_num) {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "volume_pct or piezo_idle_high required");
    }
    if (has_volume && (v->valueint < 0 || v->valueint > 100)) {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "volume 0..100 required");
    }

    esp_err_t err = ESP_OK;
    if (has_volume) {
        err = alarm_set_volume_percent((uint8_t)v->valueint);
        if (err != ESP_OK) {
            cJSON_Delete(root);
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "save failed");
        }
    }
    if (has_idle_bool || has_idle_num) {
        int idle_v = has_idle_bool ? (cJSON_IsTrue(idle) ? 1 : 0) : (idle->valueint != 0 ? 1 : 0);
        err = alarm_set_piezo_idle_high((uint8_t)idle_v);
        if (err != ESP_OK) {
            cJSON_Delete(root);
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "save failed");
        }
    }
    cJSON_Delete(root);
    if (err != ESP_OK) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "save failed");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static esp_err_t alarm_volume_preview_post_handler(httpd_req_t *req) {
    char buf[128];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid or too large json");
    }
    cJSON *v = cJSON_GetObjectItem(root, "volume_pct");
    if (!cJSON_IsNumber(v) || v->valueint < 0 || v->valueint > 100) {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "volume 0..100 required");
    }
    esp_err_t err = alarm_set_volume_percent_runtime((uint8_t)v->valueint);
    cJSON_Delete(root);
    if (err != ESP_OK) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "preview failed");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

void register_alarm_web_handlers(httpd_handle_t server) {
    register_api(server, "/alarm/list", HTTP_GET, alarm_list_get_handler);
    register_api(server, "/alarm/upsert", HTTP_POST, alarm_upsert_post_handler);
    register_api(server, "/alarm/delete", HTTP_DELETE, alarm_delete_handler);
    register_api(server, "/melody/list", HTTP_GET, melody_list_get_handler);
    register_api(server, "/melody/upsert", HTTP_POST, melody_upsert_post_handler);
    register_api(server, "/melody/delete", HTTP_DELETE, melody_delete_handler);
    register_api(server, "/melody/reload", HTTP_POST, melody_reload_post_handler);
    register_api(server, "/melody/test", HTTP_POST, melody_test_post_handler);
    register_api(server, "/melody/test_pattern", HTTP_POST, melody_test_pattern_post_handler);
    register_api(server, "/alarm/volume", HTTP_GET, alarm_volume_get_handler);
    register_api(server, "/alarm/volume", HTTP_POST, alarm_volume_post_handler);
    register_api(server, "/alarm/volume_preview", HTTP_POST, alarm_volume_preview_post_handler);
}
