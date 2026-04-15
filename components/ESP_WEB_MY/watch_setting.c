/*
 * watch_setting.c
 *
 * User settings API (clock + display).
 */

#include "watch_setting.h"

#include "../../main/main.h"
#include "../CONFIG/include/CONFIG.h"
#include "../MK_WIFI/include/MK_WIFI.h"
#include "display.h"
#include "../COMMAND/include/COMMAND.h"
#include "../ALARM/include/ALARM.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_web_my.h"
#include "system_web.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <cJSON.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static const char *TAG = "WATCH_SETTING";
#define NVS_NS "storage"
extern void mk_apply_timezone_from_registry(void);
static bool is_valid_tz_rule(const char *s);
static bool normalize_mdns_host(const char *in, char *out, size_t out_size);

#define INTENSITY_OFFSET_LO -255
#define INTENSITY_OFFSET_HI 255
#define INTENSITY_MAX 255

static inline int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool is_in_night_window(int hour_now, int min_now, int start_hh, int start_mm, int end_hh, int end_mm) {
    int now = hour_now * 60 + min_now;
    int start = start_hh * 60 + start_mm;
    int end = end_hh * 60 + end_mm;
    if (start == end) return true;
    if (start < end) return (now >= start && now < end);
    return (now >= start || now < end); // cross-midnight
}

static void apply_current_intensity(void) {
    time_t now = 0;
    struct tm tm_now = {0};
    time(&now);
    localtime_r(&now, &tm_now);

    int corrected = registry.ambient_sensor_light + registry.ambient_offset;
    corrected = clamp_int(corrected, 0, INTENSITY_MAX);

    if (registry.night_mode_enable &&
        is_in_night_window(tm_now.tm_hour, tm_now.tm_min,
                           registry.night_start_hh, registry.night_start_mm,
                           registry.night_end_hh, registry.night_end_mm)) {
        corrected = clamp_int(registry.night_intensity, 0, INTENSITY_MAX);
    }

    display_set_brightness((uint8_t)corrected);
}

static esp_err_t read_json_body(httpd_req_t *req, char *buf, size_t buf_size, cJSON **out_root) {
    size_t to_read = req->content_len;
    if (to_read >= buf_size) to_read = buf_size - 1;

    size_t got = 0;
    while (got < to_read) {
        int r = httpd_req_recv(req, buf + got, to_read - got);
        if (r <= 0) return ESP_FAIL;
        got += (size_t)r;
    }
    buf[got] = '\0';

    cJSON *root = cJSON_Parse(buf);
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_sendstr(req, "invalid json");
        return ESP_FAIL;
    }
    *out_root = root;
    return ESP_OK;
}

static esp_err_t send_clock_settings_json(httpd_req_t *req) {
    char json[512];
    const char *tz_rule_out = is_valid_tz_rule(registry.tz_rule) ? registry.tz_rule : TZ_RULE_EU;
    const char *mdns_out = registry.mdns_host[0] ? registry.mdns_host : "display";
    int n = snprintf(json,
                     sizeof(json),
                     "{\"time_24h\":%s,\"show_ambient_bar\":%s,\"hourly_chime_enable\":%s,\"scroll_speed\":%u,"
                     "\"night_mode_enable\":%s,\"night_start_hh\":%u,\"night_start_mm\":%u,"
                     "\"night_end_hh\":%u,\"night_end_mm\":%u,"
                     "\"night_intensity\":%u,\"ambient_offset\":%d,\"display_theme\":%u,"
                     "\"display_bg_r\":%u,\"display_bg_g\":%u,\"display_bg_b\":%u,"
                     "\"display_clock_r\":%u,\"display_clock_g\":%u,\"display_clock_b\":%u,"
                     "\"dst_mode\":%u,\"tz_rule\":\"%s\",\"mdns_host\":\"%s\"}",
                     registry.time_24h ? "true" : "false",
                     registry.show_ambient_bar ? "true" : "false",
                     registry.hourly_chime_enable ? "true" : "false",
                     (unsigned)registry.scroll_speed,
                     registry.night_mode_enable ? "true" : "false",
                     (unsigned)registry.night_start_hh,
                     (unsigned)registry.night_start_mm,
                     (unsigned)registry.night_end_hh,
                     (unsigned)registry.night_end_mm,
                     (unsigned)registry.night_intensity,
                     (int)registry.ambient_offset,
                     (unsigned)registry.display_theme,
                     (unsigned)registry.display_bg_r,
                     (unsigned)registry.display_bg_g,
                     (unsigned)registry.display_bg_b,
                     (unsigned)registry.display_clock_r,
                     (unsigned)registry.display_clock_g,
                     (unsigned)registry.display_clock_b,
                     (unsigned)registry.dst_mode,
                     tz_rule_out,
                     mdns_out);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, n);
    return ESP_OK;
}

static bool json_get_bool01(cJSON *root, const char *key, uint8_t *out, bool *changed) {
    cJSON *it = cJSON_GetObjectItem(root, key);
    if (!it) return true;
    if (cJSON_IsBool(it)) {
        *out = cJSON_IsTrue(it) ? 1 : 0;
        *changed = true;
        return true;
    }
    if (cJSON_IsNumber(it) && (it->valueint == 0 || it->valueint == 1)) {
        *out = (uint8_t)it->valueint;
        *changed = true;
        return true;
    }
    return false;
}

static bool json_get_int_range(cJSON *root, const char *key, int *out, int lo, int hi, bool *changed) {
    cJSON *it = cJSON_GetObjectItem(root, key);
    if (!it) return true;
    if (!cJSON_IsNumber(it)) return false;
    int v = it->valueint;
    if (v < lo || v > hi) return false;
    *out = v;
    *changed = true;
    return true;
}

static bool json_get_string(cJSON *root, const char *key, char *out, size_t out_size, bool *changed) {
    cJSON *it = cJSON_GetObjectItem(root, key);
    if (!it) return true;
    if (!cJSON_IsString(it) || !it->valuestring) return false;
    size_t len = strnlen(it->valuestring, out_size);
    if (len >= out_size) return false;
    memcpy(out, it->valuestring, len);
    out[len] = '\0';
    *changed = true;
    return true;
}

static bool is_valid_tz_rule(const char *s) {
    if (!s) return false;
    size_t len = strnlen(s, TZ_RULE_MAX_LEN + 2);
    if (len == 0 || len > TZ_RULE_MAX_LEN) return false;

    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (isalnum(c)) continue;
        if (c == '+' || c == '-' || c == ',' || c == '.' || c == '/' || c == ':' || c == '_') continue;
        return false;
    }
    return true;
}

static bool normalize_mdns_host(const char *in, char *out, size_t out_size) {
    if (!in || !out || out_size < 2) return false;

    size_t len = strnlen(in, out_size + 8);
    if (len == 0 || len > MDNS_HOST_MAX_LEN) return false;

    size_t pos = 0;
    for (size_t i = 0; i < len && pos + 1 < out_size; ++i) {
        unsigned char c = (unsigned char)in[i];
        if (isalnum(c)) {
            out[pos++] = (char)tolower(c);
            continue;
        }
        if (c == '-') {
            out[pos++] = '-';
            continue;
        }
        return false;
    }
    if (pos == 0) return false;
    if (out[0] == '-' || out[pos - 1] == '-') return false;
    out[pos] = '\0';
    return true;
}

// GET /ambient.json
static esp_err_t ambient_light_handler(httpd_req_t *req) {
    char json[128];

    uint8_t amb = registry.ambient_sensor_light;
    int off = registry.ambient_offset;
    int intensity = amb + off;
    intensity = clamp_int(intensity, 0, INTENSITY_MAX);

    snprintf(json,
             sizeof(json),
             "{\"ambient_sensor_light\": %u, \"ambient_offset\": %d, \"intensity\": %d}",
             (unsigned)amb,
             off,
             intensity);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// POST /set_ambient_offset body: {"offset": <int>}
static esp_err_t set_ambient_offset_handler(httpd_req_t *req) {
    char buf[128];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) return ESP_OK;

    cJSON *offset = cJSON_GetObjectItem(root, "offset");
    if (!offset || !cJSON_IsNumber(offset)) {
        cJSON_Delete(root);
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_sendstr(req, "missing offset");
        return ESP_OK;
    }

    int new_off = clamp_int(offset->valueint, INTENSITY_OFFSET_LO, INTENSITY_OFFSET_HI);
    registry.ambient_offset = (int16_t)new_off;
    apply_current_intensity();

    int corrected = registry.ambient_sensor_light + registry.ambient_offset;
    corrected = clamp_int(corrected, 0, INTENSITY_MAX);
    ESP_LOGI(TAG, "Ambient offset=%d intensity=%d", registry.ambient_offset, corrected);

    cJSON_Delete(root);
    httpd_resp_set_type(req, "application/json");
    char resp[96];
    int n = snprintf(resp,
                     sizeof(resp),
                     "{\"ok\":true,\"ambient_offset\":%d,\"intensity\":%d}",
                     registry.ambient_offset,
                     corrected);
    httpd_resp_send(req, resp, n);
    return ESP_OK;
}

// GET /clock/settings
static esp_err_t clock_settings_get_handler(httpd_req_t *req) { return send_clock_settings_json(req); }

// POST /clock/settings (partial update + validation)
static esp_err_t clock_settings_post_handler(httpd_req_t *req) {
    char buf[512];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) return ESP_OK;

    bool changed = false;
    uint8_t bval = 0;
    int ival = 0;

    if (!json_get_bool01(root, "time_24h", &bval, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "time_24h")) registry.time_24h = bval;

    if (!json_get_bool01(root, "show_ambient_bar", &bval, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "show_ambient_bar")) registry.show_ambient_bar = bval;

    if (!json_get_bool01(root, "hourly_chime_enable", &bval, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "hourly_chime_enable")) registry.hourly_chime_enable = bval;

    if (!json_get_int_range(root, "scroll_speed", &ival, 50, 300, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "scroll_speed")) registry.scroll_speed = (uint16_t)ival;

    if (!json_get_bool01(root, "night_mode_enable", &bval, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "night_mode_enable")) registry.night_mode_enable = bval;

    if (!json_get_int_range(root, "night_start_hh", &ival, 0, 23, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "night_start_hh")) registry.night_start_hh = (uint8_t)ival;

    if (!json_get_int_range(root, "night_start_mm", &ival, 0, 59, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "night_start_mm")) registry.night_start_mm = (uint8_t)ival;

    if (!json_get_int_range(root, "night_end_hh", &ival, 0, 23, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "night_end_hh")) registry.night_end_hh = (uint8_t)ival;

    if (!json_get_int_range(root, "night_end_mm", &ival, 0, 59, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "night_end_mm")) registry.night_end_mm = (uint8_t)ival;

    if (!json_get_int_range(root, "night_intensity", &ival, 0, INTENSITY_MAX, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "night_intensity")) registry.night_intensity = (uint8_t)ival;

    if (!json_get_int_range(root, "ambient_offset", &ival, INTENSITY_OFFSET_LO, INTENSITY_OFFSET_HI, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "ambient_offset")) registry.ambient_offset = (int16_t)ival;

    if (!json_get_int_range(root, "display_theme", &ival, 0, DISPLAY_THEME_MAX, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "display_theme")) registry.display_theme = (uint8_t)ival;

    if (!json_get_int_range(root, "display_bg_r", &ival, 0, 255, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "display_bg_r")) registry.display_bg_r = (uint8_t)ival;
    if (!json_get_int_range(root, "display_bg_g", &ival, 0, 255, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "display_bg_g")) registry.display_bg_g = (uint8_t)ival;
    if (!json_get_int_range(root, "display_bg_b", &ival, 0, 255, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "display_bg_b")) registry.display_bg_b = (uint8_t)ival;

    if (!json_get_int_range(root, "display_clock_r", &ival, 0, 255, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "display_clock_r")) registry.display_clock_r = (uint8_t)ival;
    if (!json_get_int_range(root, "display_clock_g", &ival, 0, 255, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "display_clock_g")) registry.display_clock_g = (uint8_t)ival;
    if (!json_get_int_range(root, "display_clock_b", &ival, 0, 255, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "display_clock_b")) registry.display_clock_b = (uint8_t)ival;

    if (!json_get_int_range(root, "dst_mode", &ival, DST_MODE_OFF, DST_MODE_SUMMER, &changed)) goto bad_request;
    if (cJSON_GetObjectItem(root, "dst_mode")) registry.dst_mode = (uint8_t)ival;

    char tz_rule[TZ_RULE_MAX_LEN + 1] = {0};
    bool tz_changed = false;
    if (!json_get_string(root, "tz_rule", tz_rule, sizeof(tz_rule), &tz_changed)) goto bad_request;
    if (tz_changed) {
        if (!is_valid_tz_rule(tz_rule)) goto bad_request;
        strncpy(registry.tz_rule, tz_rule, sizeof(registry.tz_rule) - 1);
        registry.tz_rule[sizeof(registry.tz_rule) - 1] = '\0';
    }
    if (registry.dst_mode == DST_MODE_CUSTOM && !is_valid_tz_rule(registry.tz_rule)) goto bad_request;

    char mdns_host[MDNS_HOST_MAX_LEN + 1] = {0};
    bool mdns_changed = false;
    if (!json_get_string(root, "mdns_host", mdns_host, sizeof(mdns_host), &mdns_changed)) goto bad_request;
    if (mdns_changed) {
        char normalized[MDNS_HOST_MAX_LEN + 1] = {0};
        if (!normalize_mdns_host(mdns_host, normalized, sizeof(normalized))) goto bad_request;
        strncpy(registry.mdns_host, normalized, sizeof(registry.mdns_host) - 1);
        registry.mdns_host[sizeof(registry.mdns_host) - 1] = '\0';
    }

    apply_current_intensity();
    mk_apply_timezone_from_registry();
    cJSON_Delete(root);
    return send_clock_settings_json(req);

bad_request:
    cJSON_Delete(root);
    httpd_resp_set_status(req, "400 Bad Request");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"ok\":false,\"error\":\"invalid value or range\"}");
    return ESP_OK;
}

// POST /config/save and /clock/settings/save
static esp_err_t config_save_handler(httpd_req_t *req) {
    esp_err_t r = config_save();
    if (r != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "save failed");
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static void tone_test_task(void *arg) {
    (void)arg;
    // Stejny ton jako hodinove pipnuti v main.c (v celou)
    piezo_sound_envelope(2200, 0, 70, 0, alarm_get_volume_duty_max());
    vTaskDelete(NULL);
}

// POST /clock/test_tone
static esp_err_t clock_test_tone_handler(httpd_req_t *req) {
    BaseType_t ok = xTaskCreate(tone_test_task, "tone_test", 2048, NULL, 1, NULL);
    if (ok != pdPASS) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "tone task failed");
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true,\"started\":true}");
}

static void delayed_restart_task(void *arg) {
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
}

// GET /wifi/scan
static esp_err_t wifi_scan_handler(httpd_req_t *req) {
    bool setup_ap_scan = mk_wifi_is_setup_ap_active();
    wifi_scan_config_t scan_cfg = {
        .ssid = 0,
        .bssid = 0,
        .channel = 0,
        .show_hidden = 0,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time.active.min = 120,
        .scan_time.active.max = 150,
    };

    if (setup_ap_scan) {
        esp_err_t mode_err = mk_wifi_setup_ap_scan_begin();
        if (mode_err != ESP_OK) {
            ESP_LOGW(TAG, "setup AP scan mode failed: %s", esp_err_to_name(mode_err));
            httpd_resp_set_status(req, "500 Internal Server Error");
            httpd_resp_set_type(req, "application/json");
            httpd_resp_sendstr(req, "{\"ok\":false,\"error\":\"scan mode failed\"}");
            return ESP_OK;
        }
    }

    esp_err_t err = esp_wifi_scan_start(&scan_cfg, true);
    if (err != ESP_OK) {
        if (setup_ap_scan) mk_wifi_setup_ap_scan_end();
        ESP_LOGW(TAG, "wifi scan failed: %s", esp_err_to_name(err));
        httpd_resp_set_status(req, "500 Internal Server Error");
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, "{\"ok\":false,\"error\":\"scan failed\"}");
        return ESP_OK;
    }

    uint16_t ap_num = 0;
    esp_wifi_scan_get_ap_num(&ap_num);
    if (ap_num > 20) ap_num = 20;

    wifi_ap_record_t ap_records[20];
    memset(ap_records, 0, sizeof(ap_records));
    if (ap_num > 0) {
        err = esp_wifi_scan_get_ap_records(&ap_num, ap_records);
        if (err != ESP_OK) {
            if (setup_ap_scan) mk_wifi_setup_ap_scan_end();
            ESP_LOGW(TAG, "wifi scan records failed: %s", esp_err_to_name(err));
            httpd_resp_set_status(req, "500 Internal Server Error");
            httpd_resp_set_type(req, "application/json");
            httpd_resp_sendstr(req, "{\"ok\":false,\"error\":\"scan records failed\"}");
            return ESP_OK;
        }
    }
    if (setup_ap_scan) mk_wifi_setup_ap_scan_end();

    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_CreateArray();
    if (!root || !arr) {
        if (root) cJSON_Delete(root);
        if (arr) cJSON_Delete(arr);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json oom");
    }
    cJSON_AddBoolToObject(root, "ok", true);
    cJSON_AddItemToObject(root, "networks", arr);

    for (uint16_t i = 0; i < ap_num; ++i) {
        if (ap_records[i].ssid[0] == '\0') continue;
        cJSON *it = cJSON_CreateObject();
        if (!it) continue;
        cJSON_AddStringToObject(it, "ssid", (const char *)ap_records[i].ssid);
        cJSON_AddNumberToObject(it, "rssi", ap_records[i].rssi);
        cJSON_AddNumberToObject(it, "channel", ap_records[i].primary);
        cJSON_AddItemToArray(arr, it);
    }

    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json encode");

    httpd_resp_set_type(req, "application/json");
    esp_err_t send_err = httpd_resp_sendstr(req, json);
    free(json);
    return send_err;
}

// GET /wifi/current
static esp_err_t wifi_current_handler(httpd_req_t *req) {
    wifi_ap_record_t ap_info = {0};
    esp_err_t err = esp_wifi_sta_get_ap_info(&ap_info);
    char ip_buf[20] = "";
    bool ip_ok = false;

    if (mk_netif_sta) {
        esp_netif_ip_info_t ip_info = {0};
        if (esp_netif_get_ip_info(mk_netif_sta, &ip_info) == ESP_OK && ip_info.ip.addr != 0) {
            snprintf(ip_buf, sizeof(ip_buf), IPSTR, IP2STR(&ip_info.ip));
            ip_ok = true;
        }
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json oom");

    cJSON_AddBoolToObject(root, "ok", true);
    if (err == ESP_OK && ap_info.ssid[0] != '\0') {
        cJSON_AddBoolToObject(root, "connected", true);
        cJSON_AddStringToObject(root, "ssid", (const char *)ap_info.ssid);
        cJSON_AddStringToObject(root, "ip", ip_ok ? ip_buf : "");
    } else {
        cJSON_AddBoolToObject(root, "connected", false);
        cJSON_AddStringToObject(root, "ssid", "");
        cJSON_AddStringToObject(root, "ip", "");
    }

    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json encode");

    httpd_resp_set_type(req, "application/json");
    esp_err_t send_err = httpd_resp_sendstr(req, json);
    free(json);
    return send_err;
}

// POST /wifi/settings { "ssid":"...", "password":"..." }
static esp_err_t wifi_settings_post_handler(httpd_req_t *req) {
    char buf[256];
    cJSON *root = NULL;
    if (read_json_body(req, buf, sizeof(buf), &root) != ESP_OK) return ESP_OK;

    cJSON *ssid_j = cJSON_GetObjectItem(root, "ssid");
    cJSON *pass_j = cJSON_GetObjectItem(root, "password");
    cJSON *mdns_j = cJSON_GetObjectItem(root, "mdns_host");
    const char *ssid = (cJSON_IsString(ssid_j) && ssid_j->valuestring) ? ssid_j->valuestring : "";
    const char *pass = (cJSON_IsString(pass_j) && pass_j->valuestring) ? pass_j->valuestring : "";
    const char *mdns_in = (cJSON_IsString(mdns_j) && mdns_j->valuestring) ? mdns_j->valuestring : NULL;
    bool has_ssid_change = (ssid[0] != '\0');
    bool has_mdns_change = (mdns_in && mdns_in[0] != '\0');

    size_t ssid_len = strlen(ssid);
    size_t pass_len = strlen(pass);
    if (has_ssid_change && (ssid_len > 32 || pass_len > 63)) {
        cJSON_Delete(root);
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, "{\"ok\":false,\"error\":\"invalid ssid/password length\"}");
        return ESP_OK;
    }

    if (!has_ssid_change && !has_mdns_change) {
        cJSON_Delete(root);
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, "{\"ok\":false,\"error\":\"nothing to update\"}");
        return ESP_OK;
    }

    if (mdns_in) {
        char normalized[MDNS_HOST_MAX_LEN + 1] = {0};
        if (!normalize_mdns_host(mdns_in, normalized, sizeof(normalized))) {
            cJSON_Delete(root);
            httpd_resp_set_status(req, "400 Bad Request");
            httpd_resp_set_type(req, "application/json");
            httpd_resp_sendstr(req, "{\"ok\":false,\"error\":\"invalid mdns host\"}");
            return ESP_OK;
        }
        strncpy(registry.mdns_host, normalized, sizeof(registry.mdns_host) - 1);
        registry.mdns_host[sizeof(registry.mdns_host) - 1] = '\0';
    }

    esp_err_t err = ESP_OK;
    if (has_ssid_change) {
        nvs_handle_t h;
        err = nvs_open(NVS_NS, NVS_READWRITE, &h);
        if (err != ESP_OK) {
            cJSON_Delete(root);
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "nvs open failed");
        }
        err = nvs_set_str(h, "WIFI_SSID", ssid);
        if (err == ESP_OK) err = nvs_set_str(h, "WIFI_PASS", pass);
        if (err == ESP_OK) err = nvs_commit(h);
        nvs_close(h);
    }
    cJSON_Delete(root);

    if (err != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "nvs save failed");
    }

    if (config_save() != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "config save failed");
    }

    ESP_LOGI(TAG, "WiFi updated, restart scheduled");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"ok\":true,\"restart\":true}");
    xTaskCreate(delayed_restart_task, "wifi_rst", 2048, NULL, 1, NULL);
    return ESP_OK;
}

void register_watch_setting_handlers(httpd_handle_t server) {
    register_api(server, "/ambient.json", HTTP_GET, ambient_light_handler);
    register_api(server, "/set_ambient_offset", HTTP_POST, set_ambient_offset_handler);
    register_api(server, "/config/save", HTTP_POST, config_save_handler);

    register_api(server, "/clock/settings", HTTP_GET, clock_settings_get_handler);
    register_api(server, "/clock/settings", HTTP_POST, clock_settings_post_handler);
    register_api(server, "/clock/settings/save", HTTP_POST, config_save_handler);
    register_api(server, "/clock/test_tone", HTTP_POST, clock_test_tone_handler);
    register_api(server, "/wifi/scan", HTTP_GET, wifi_scan_handler);
    register_api(server, "/wifi/current", HTTP_GET, wifi_current_handler);
    register_api(server, "/wifi/settings", HTTP_POST, wifi_settings_post_handler);
}
