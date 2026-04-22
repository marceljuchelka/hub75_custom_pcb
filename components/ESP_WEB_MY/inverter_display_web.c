#include "inverter_display_web.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "esp_spiffs.h"
#include "esp_web_my.h"
#include "../../main/main.h"

#define INVERTER_DISPLAY_FILE "/spiffs/inverter_display.json"
#define INVERTER_SLOTS_MAX 8
#define INVERTER_ACTIVE_MAX 8

static const char *TAG = "INVERTER_DISPLAY";

static const char *s_default_json =
    "{"
    "\"layout_mode\":1,"
    "\"slots\":["
    "{\"enabled\":1,\"label\":\"PW\",\"key\":\"pv_p\",\"min\":0,\"max\":3000,\"color_from\":80,\"color_to\":20},"
    "{\"enabled\":1,\"label\":\"AC\",\"key\":\"ac_p\",\"min\":0,\"max\":3000,\"color_from\":20,\"color_to\":80},"
    "{\"enabled\":1,\"label\":\"BW\",\"key\":\"bat_p\",\"min\":0,\"max\":1300,\"color_from\":0,\"color_to\":90},"
    "{\"enabled\":1,\"label\":\"B%\",\"key\":\"bat_soc\",\"min\":0,\"max\":100,\"color_from\":80,\"color_to\":20},"
    "{\"enabled\":1,\"label\":\"ET\",\"key\":\"energy_today\",\"min\":0,\"max\":20,\"color_from\":-1,\"color_to\":-1},"
    "{\"enabled\":0,\"label\":\"T\",\"key\":\"temp\",\"min\":0,\"max\":50,\"color_from\":-1,\"color_to\":-1},"
    "{\"enabled\":0,\"label\":\"H\",\"key\":\"hum\",\"min\":0,\"max\":100,\"color_from\":-1,\"color_to\":-1},"
    "{\"enabled\":1,\"label\":\"ST\",\"key\":\"status\",\"min\":0,\"max\":5,\"color_from\":-1,\"color_to\":-1}"
    "]"
    "}";

static esp_err_t inverter_display_write_file(const char *json) {
    FILE *f = fopen(INVERTER_DISPLAY_FILE, "w");
    if (!f) {
        ESP_LOGE(TAG, "nelze otevrit %s pro zapis", INVERTER_DISPLAY_FILE);
        return ESP_FAIL;
    }
    fputs(json ? json : "{}", f);
    fclose(f);
    return ESP_OK;
}

static char *inverter_display_read_file(void) {
    FILE *f = fopen(INVERTER_DISPLAY_FILE, "r");
    if (!f) {
        inverter_display_write_file(s_default_json);
        return strdup(s_default_json);
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len <= 0 || len > 4096) {
        fclose(f);
        inverter_display_write_file(s_default_json);
        return strdup(s_default_json);
    }

    char *buf = (char *)calloc((size_t)len + 1, 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t r = fread(buf, 1, (size_t)len, f);
    fclose(f);
    if (r != (size_t)len) {
        free(buf);
        inverter_display_write_file(s_default_json);
        return strdup(s_default_json);
    }
    buf[len] = '\0';
    return buf;
}

static bool is_label_char(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '%';
}

static void normalize_label(const char *s, char out[3]) {
    if (!out) return;
    out[0] = 'X';
    out[1] = '\0';
    out[2] = '\0';
    if (!s || !s[0]) return;

    int out_len = 0;
    for (int i = 0; s[i] && out_len < 2; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (!is_label_char(c)) continue;
        out[out_len++] = c;
    }
    out[out_len] = '\0';
    if (out_len == 0) {
        out[0] = 'X';
        out[1] = '\0';
    }
}

static bool json_get_int(cJSON *obj, const char *key, int *out) {
    cJSON *it = cJSON_GetObjectItem(obj, key);
    if (!cJSON_IsNumber(it)) return false;
    if (out) *out = it->valueint;
    return true;
}

static bool json_get_string(cJSON *obj, const char *key, const char **out) {
    cJSON *it = cJSON_GetObjectItem(obj, key);
    if (!cJSON_IsString(it) || !it->valuestring) return false;
    if (out) *out = it->valuestring;
    return true;
}

static bool json_get_bool01(cJSON *obj, const char *key, int *out) {
    cJSON *it = cJSON_GetObjectItem(obj, key);
    if (cJSON_IsBool(it)) {
        if (out) *out = cJSON_IsTrue(it) ? 1 : 0;
        return true;
    }
    if (cJSON_IsNumber(it)) {
        int v = it->valueint ? 1 : 0;
        if (out) *out = v;
        return true;
    }
    return false;
}

static esp_err_t inverter_display_send_json(httpd_req_t *req, const char *json) {
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, json ? json : "{}");
}

static esp_err_t inverter_display_get_handler(httpd_req_t *req) {
    char *json = inverter_display_read_file();
    if (!json) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "read failed");
    }
    esp_err_t err = inverter_display_send_json(req, json);
    free(json);
    return err;
}

static esp_err_t inverter_display_post_handler(httpd_req_t *req) {
    char buf[2048];
    int len = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (len <= 0) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "empty body");
    }
    buf[len] = '\0';

    cJSON *root = cJSON_Parse(buf);
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid json");
    }

    cJSON *slots = cJSON_GetObjectItem(root, "slots");
    if (!cJSON_IsArray(slots)) {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "slots missing");
    }

    int layout_mode = 1;
    cJSON *layout = cJSON_GetObjectItem(root, "layout_mode");
    if (cJSON_IsNumber(layout)) {
        layout_mode = layout->valueint;
    }
    if (layout_mode < 1 || layout_mode > 2) {
        layout_mode = 1;
    }

    int slot_count = cJSON_GetArraySize(slots);
    if (slot_count <= 0 || slot_count > INVERTER_SLOTS_MAX) {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "slots range");
    }

    cJSON *out_root = cJSON_CreateObject();
    cJSON *out_slots = cJSON_CreateArray();
    if (!out_root || !out_slots) {
        if (out_root) cJSON_Delete(out_root);
        if (out_slots) cJSON_Delete(out_slots);
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "alloc fail");
    }
    cJSON_AddItemToObject(out_root, "slots", out_slots);
    cJSON_AddNumberToObject(out_root, "layout_mode", layout_mode);

    int enabled_count = 0;
    for (int i = 0; i < slot_count; i++) {
        cJSON *it = cJSON_GetArrayItem(slots, i);
        if (!cJSON_IsObject(it)) continue;

        int enabled = 0;
        int vmin = 0, vmax = 0;
        int cfrom = -1, cto = -1;
        const char *key = NULL;
        const char *label_in = NULL;

        if (!json_get_bool01(it, "enabled", &enabled)) enabled = 0;
        if (!json_get_int(it, "min", &vmin)) vmin = 0;
        if (!json_get_int(it, "max", &vmax)) vmax = 0;
        if (!json_get_string(it, "key", &key)) key = "pv_p";
        if (!json_get_string(it, "label", &label_in)) label_in = "X";
        if (json_get_int(it, "color_from", &cfrom)) {
            if (cfrom < 0) cfrom = -1;
            if (cfrom > 100) cfrom = 100;
        } else {
            cfrom = -1;
        }
        if (json_get_int(it, "color_to", &cto)) {
            if (cto < 0) cto = -1;
            if (cto > 100) cto = 100;
        } else {
            cto = -1;
        }

        if (enabled) enabled_count++;
        if (vmax == vmin) vmax = vmin + 1;
        if (vmax < vmin) {
            int tmp = vmin;
            vmin = vmax;
            vmax = tmp;
        }

        char label_str[3];
        normalize_label(label_in, label_str);

        cJSON *out = cJSON_CreateObject();
        cJSON_AddBoolToObject(out, "enabled", enabled ? 1 : 0);
        cJSON_AddStringToObject(out, "label", label_str);
        cJSON_AddStringToObject(out, "key", key);
        cJSON_AddNumberToObject(out, "min", vmin);
        cJSON_AddNumberToObject(out, "max", vmax);
        cJSON_AddNumberToObject(out, "color_from", cfrom);
        cJSON_AddNumberToObject(out, "color_to", cto);
        cJSON_AddItemToArray(out_slots, out);
    }

    if (enabled_count > INVERTER_ACTIVE_MAX) {
        cJSON_Delete(out_root);
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "max 8 enabled");
    }

    char *out_json = cJSON_PrintUnformatted(out_root);
    cJSON_Delete(out_root);
    cJSON_Delete(root);
    if (!out_json) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json fail");
    }

    esp_err_t err = inverter_display_write_file(out_json);
    free(out_json);
    if (err != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "write failed");
    }

    return inverter_display_get_handler(req);
}

static const char *status_text_from_code(int code) {
	switch (code) {
		case 3: return "RUN";
		case 2: return "STANDBY";
		case 1: return "FAULT";
		default: return "OFF";
	}
}

static esp_err_t inverter_current_get_handler(httpd_req_t *req) {
	inverter_snapshot_t snap = {0};
	inverter_get_current_snapshot(&snap);

	cJSON *root = cJSON_CreateObject();
	if (!root) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "alloc fail");

	cJSON_AddBoolToObject(root, "valid", snap.valid ? 1 : 0);
	cJSON_AddBoolToObject(root, "stale", snap.stale ? 1 : 0);
	cJSON_AddNumberToObject(root, "pv_p", snap.pv_p);
	cJSON_AddNumberToObject(root, "ac_p", snap.ac_p);
	cJSON_AddNumberToObject(root, "grid_p", snap.grid_p);
	cJSON_AddNumberToObject(root, "bat_soc", snap.bat_soc);
	cJSON_AddNumberToObject(root, "bat_p", snap.bat_p);
	cJSON_AddNumberToObject(root, "energy_today", snap.energy_today);
	cJSON_AddNumberToObject(root, "energy_total", snap.energy_total);
	cJSON_AddNumberToObject(root, "pv_v", snap.pv_v);
	cJSON_AddNumberToObject(root, "pv_i", snap.pv_i);
	cJSON_AddNumberToObject(root, "ac_v", snap.ac_v);
	cJSON_AddNumberToObject(root, "ac_i", snap.ac_i);
	cJSON_AddNumberToObject(root, "ac_f", snap.ac_f);
	cJSON_AddNumberToObject(root, "status_code", snap.status_code);
	cJSON_AddStringToObject(root, "status_text", status_text_from_code(snap.status_code));

	char *json = cJSON_PrintUnformatted(root);
	cJSON_Delete(root);
	if (!json) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json fail");

	httpd_resp_set_type(req, "application/json");
	esp_err_t err = httpd_resp_sendstr(req, json);
	free(json);
	return err;
}

static cJSON *bridge_config_to_json_object(const inverter_bridge_config_t *cfg) {
	cJSON *root = cJSON_CreateObject();
	if (!root) return NULL;
	cJSON_AddBoolToObject(root, "configured", cfg && cfg->configured ? 1 : 0);
	cJSON_AddStringToObject(root, "target", (cfg && cfg->target[0]) ? cfg->target : "bridge.local");
	cJSON_AddStringToObject(root, "id", cfg ? cfg->id : "");
	cJSON_AddStringToObject(root, "name", cfg ? cfg->name : "");
	cJSON_AddStringToObject(root, "host", cfg ? cfg->host : "");
	cJSON_AddStringToObject(root, "host_local", cfg ? cfg->host_local : "");
	cJSON_AddStringToObject(root, "api_inverter", (cfg && cfg->api_inverter[0]) ? cfg->api_inverter : "/api/inverter");
	return root;
}

static esp_err_t send_bridge_config(httpd_req_t *req, const inverter_bridge_config_t *cfg) {
	cJSON *root = bridge_config_to_json_object(cfg);
	if (!root) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "alloc fail");
	char *json = cJSON_PrintUnformatted(root);
	cJSON_Delete(root);
	if (!json) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json fail");
	httpd_resp_set_type(req, "application/json");
	esp_err_t err = httpd_resp_sendstr(req, json);
	free(json);
	return err;
}

static esp_err_t inverter_bridge_get_handler(httpd_req_t *req) {
	inverter_bridge_config_t cfg = {0};
	inverter_bridge_get_config(&cfg);
	return send_bridge_config(req, &cfg);
}

static bool recv_json_body(httpd_req_t *req, char *buf, size_t buf_len) {
	if (!req || !buf || buf_len == 0) return false;
	int len = httpd_req_recv(req, buf, buf_len - 1);
	if (len <= 0) return false;
	buf[len] = '\0';
	return true;
}

static esp_err_t inverter_bridge_test_common(httpd_req_t *req, bool save) {
	char body[384];
	if (!recv_json_body(req, body, sizeof(body))) {
		return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "empty body");
	}

	cJSON *root_in = cJSON_Parse(body);
	if (!root_in || !cJSON_IsObject(root_in)) {
		if (root_in) cJSON_Delete(root_in);
		return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid json");
	}
	const char *target = NULL;
	json_get_string(root_in, "target", &target);
	if (!target || !target[0]) {
		cJSON_Delete(root_in);
		return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "target missing");
	}

	inverter_bridge_config_t found = {0};
	char err_msg[96] = {0};
	bool ok = inverter_bridge_test_target(target, &found, err_msg, sizeof(err_msg));
	cJSON_Delete(root_in);
	if (!ok) {
		cJSON *err_root = cJSON_CreateObject();
		if (!err_root) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "alloc fail");
		cJSON_AddBoolToObject(err_root, "ok", 0);
		cJSON_AddStringToObject(err_root, "error", err_msg[0] ? err_msg : "Bridge nenalezen.");
		char *json = cJSON_PrintUnformatted(err_root);
		cJSON_Delete(err_root);
		if (!json) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json fail");
		httpd_resp_set_type(req, "application/json");
		httpd_resp_set_status(req, "400 Bad Request");
		esp_err_t send_err = httpd_resp_sendstr(req, json);
		free(json);
		return send_err;
	}

	if (save) {
		esp_err_t err = inverter_bridge_save_config(&found);
		if (err != ESP_OK) {
			return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "write failed");
		}
	}

	cJSON *out_root = cJSON_CreateObject();
	cJSON *bridge = bridge_config_to_json_object(&found);
	if (!out_root || !bridge) {
		if (out_root) cJSON_Delete(out_root);
		if (bridge) cJSON_Delete(bridge);
		return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "alloc fail");
	}
	cJSON_AddBoolToObject(out_root, "ok", 1);
	cJSON_AddItemToObject(out_root, "bridge", bridge);
	char *json = cJSON_PrintUnformatted(out_root);
	cJSON_Delete(out_root);
	if (!json) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json fail");

	httpd_resp_set_type(req, "application/json");
	esp_err_t send_err = httpd_resp_sendstr(req, json);
	free(json);
	return send_err;
}

static esp_err_t inverter_bridge_test_handler(httpd_req_t *req) {
	return inverter_bridge_test_common(req, false);
}

static esp_err_t inverter_bridge_save_handler(httpd_req_t *req) {
	return inverter_bridge_test_common(req, true);
}

static esp_err_t inverter_bridge_discover_handler(httpd_req_t *req) {
	inverter_bridge_config_t bridges[8];
	int count = inverter_bridge_discover(bridges, 8);

	cJSON *root = cJSON_CreateObject();
	cJSON *arr = cJSON_CreateArray();
	if (!root || !arr) {
		if (root) cJSON_Delete(root);
		if (arr) cJSON_Delete(arr);
		return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "alloc fail");
	}
	cJSON_AddBoolToObject(root, "ok", 1);
	cJSON_AddItemToObject(root, "bridges", arr);

	for (int i = 0; i < count; i++) {
		cJSON *item = bridge_config_to_json_object(&bridges[i]);
		if (item) cJSON_AddItemToArray(arr, item);
	}

	char *json = cJSON_PrintUnformatted(root);
	cJSON_Delete(root);
	if (!json) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "json fail");
	httpd_resp_set_type(req, "application/json");
	esp_err_t err = httpd_resp_sendstr(req, json);
	free(json);
	return err;
}

void register_inverter_display_handlers(httpd_handle_t server) {
    register_api(server, "/inverter/display", HTTP_GET, inverter_display_get_handler);
    register_api(server, "/inverter/display", HTTP_POST, inverter_display_post_handler);
    register_api(server, "/inverter/current", HTTP_GET, inverter_current_get_handler);
    register_api(server, "/inverter/bridge", HTTP_GET, inverter_bridge_get_handler);
    register_api(server, "/inverter/bridge", HTTP_POST, inverter_bridge_save_handler);
    register_api(server, "/inverter/bridge/test", HTTP_POST, inverter_bridge_test_handler);
    register_api(server, "/inverter/bridge/discover", HTTP_GET, inverter_bridge_discover_handler);
}

