#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_tls.h"
#include "esp_vfs.h"
#include "esp_vfs_fat.h"
#include "esp_http_client.h"
#include "esp_wifi.h"
#include "mdns.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <cJSON.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <unistd.h>

#include "COMMAND.h"
#include "COMUNICATION.h"
#include "MK_WIFI.h"
#include "ALARM.h"
#include "alarm_types.h"
#include "display.h"
#include "display_layout.h"
#include "display_palette.h"
#include "display_renderer_clock.h"
#include "display_scene.h"
#include "MY_MAX7219.h"
#include "MY_OTA.h"
#include "OTA_PATHS.h"
#include "esp_web_my.h"
#include "hdc1080.h"
#include "main.h"
#include "time.h"
#include "esp_app_desc.h"


EventGroupHandle_t xEventStatusHandle; // promenna	handleru status eventu
STATUS_BIT_T uxFlagStatus;	       // promenna flagu
REGISTRY_T registry;

TaskHandle_t time_print;
TaskHandle_t sc_line_task = NULL;
static bool s_setup_ap_mode = false;

// TaskHandle_t	render_display;

// const char buildate[] = ("cd="__DATE__
//			 ",time = " __TIME__);
// const char builtime[] = ("time = " __TIME__);
// const char verze[] = "V1.42"; // verze firmware
//  KRATKA verze pro displej
const char verze[] = "S1.56"; // menis rucne jen pri release
const char buildate[] = __DATE__;
const char builtime[] = __TIME__;

uint16_t wifi_error_counter;

#define INVERTER_BRIDGE_FILE "/spiffs/inverter_bridge.json"
#define INVERTER_BRIDGE_DEFAULT_TARGET "bridge.local"
#define INVERTER_BRIDGE_DEFAULT_API "/api/inverter"
#define INVERTER_BRIDGE_TYPE "bridge_esp_modbus_canbus"
#define INVERTER_BRIDGE_MDNS_SERVICE "_bridge-inverter"
#define INVERTER_BRIDGE_MDNS_PROTO "_tcp"
#define INVERTER_URL_MAX 160
#define INVERTER_POLL_MS 5000
#define INVERTER_STALE_US (20000000)
#define INVERTER_DISPLAY_FILE "/spiffs/inverter_display.json"
#define INVERTER_SLOTS_MAX 8
#define INVERTER_ACTIVE_MAX 8

typedef struct {
	bool valid;
	int pv_w;
	int ac_w;
	int grid_w;
	int bat_soc;
	int bat_w;
	int pv_v;
	int pv_i;
	int ac_v;
	int ac_i;
	int ac_f;
	int energy_today;
	int energy_total;
	int status_code;
	int64_t last_update_us;
} inverter_data_t;

static inverter_data_t s_inverter = {0};
static portMUX_TYPE s_inverter_lock = portMUX_INITIALIZER_UNLOCKED;

typedef struct {
	uint8_t enabled;
	char label[3];
	char key[16];
	int min;
	int max;
	int color_from;
	int color_to;
} inverter_slot_t;

typedef struct {
	int layout_mode;
	inverter_slot_t slots[INVERTER_SLOTS_MAX];
	int64_t last_load_us;
} inverter_display_cfg_t;

static inverter_display_cfg_t s_inverter_cfg = {0};
static portMUX_TYPE s_inverter_cfg_lock = portMUX_INITIALIZER_UNLOCKED;

static inverter_bridge_config_t s_bridge_cfg = {0};
static bool s_bridge_cfg_loaded = false;
static portMUX_TYPE s_bridge_cfg_lock = portMUX_INITIALIZER_UNLOCKED;

/* natazeni cisla verze z CmakeList.txt */
const char *fw_version_get(void)
{
    return esp_app_get_description()->version;
}

static bool svatek_text_valid(const char *txt) {
	if (!txt) return false;
	size_t len = strnlen(txt, MAX_RESPONS_BUFFER);
	if (len == 0 || len >= (MAX_RESPONS_BUFFER - 1)) return false;
	if (len > 48) return false; // svatek ma byt kratky text, ne HTML/chybovy dump

	for (size_t i = 0; i < len; ++i) {
		unsigned char c = (unsigned char)txt[i];
		if (c == '<' || c == '>' || c == '{' || c == '}' || c == '[' || c == ']'
			|| c == '/' || c == '\\' || c == '=' || c == '&') {
			return false;
		}
		if (c < 32 && c != ' ') return false;
	}
	return true;
}

static void display_clock_overlay_frame(void *ctx) {
	(void)ctx;
	time_t now;
	struct tm timeinfo;
	time(&now);
	localtime_r(&now, &timeinfo);

	int display_hour = timeinfo.tm_hour;
	if (!registry.time_24h) {
		display_hour = timeinfo.tm_hour % 12;
		if (display_hour == 0) display_hour = 12;
	}

	display_prepare_frame();
	display_renderer_clock_draw_static_layer((uint8_t)display_hour, (uint8_t)timeinfo.tm_min, (uint8_t)timeinfo.tm_sec, 1);
}

static uint8_t display_get_hour(const struct tm *timeinfo) {
	if (!timeinfo) return 0;
	int display_hour = timeinfo->tm_hour;
	if (!registry.time_24h) {
		display_hour = timeinfo->tm_hour % 12;
		if (display_hour == 0) display_hour = 12;
	}
	return (uint8_t)display_hour;
}

// Forward deklarace: pouziva se v overlay callbacku.
static void inverter_draw_bottom_info(void);


static int clamp_int(int value, int lo, int hi) {
	if (value < lo) return lo;
	if (value > hi) return hi;
	return value;
}

static void inverter_bridge_set_default(inverter_bridge_config_t *cfg) {
	if (!cfg) return;
	memset(cfg, 0, sizeof(*cfg));
	snprintf(cfg->target, sizeof(cfg->target), "%s", INVERTER_BRIDGE_DEFAULT_TARGET);
	snprintf(cfg->api_inverter, sizeof(cfg->api_inverter), "%s", INVERTER_BRIDGE_DEFAULT_API);
}

static bool inverter_bridge_target_valid_char(char c) {
	return isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_' || c == ':';
}

static bool inverter_bridge_normalize_target(const char *in, char *out, size_t out_len) {
	if (!in || !out || out_len == 0) return false;
	while (*in && isspace((unsigned char)*in)) in++;
	if (strncmp(in, "http://", 7) == 0) in += 7;
	else if (strncmp(in, "https://", 8) == 0) in += 8;

	size_t len = 0;
	while (in[len] && !isspace((unsigned char)in[len]) && in[len] != '/') {
		if (!inverter_bridge_target_valid_char(in[len])) return false;
		len++;
	}
	if (len == 0 || len >= out_len) return false;
	for (size_t i = 0; i < len; i++) out[i] = in[i];
	out[len] = '\0';
	return true;
}

static void inverter_bridge_copy_json_string(cJSON *root, const char *key, char *out, size_t out_len) {
	if (!root || !key || !out || out_len == 0) return;
	cJSON *it = cJSON_GetObjectItem(root, key);
	if (cJSON_IsString(it) && it->valuestring) {
		snprintf(out, out_len, "%s", it->valuestring);
	}
}

static bool inverter_bridge_load_file(inverter_bridge_config_t *cfg) {
	if (!cfg) return false;
	inverter_bridge_set_default(cfg);

	FILE *f = fopen(INVERTER_BRIDGE_FILE, "r");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	long len = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (len <= 0 || len > 2048) {
		fclose(f);
		return false;
	}

	char *buf = (char *)calloc((size_t)len + 1, 1);
	if (!buf) {
		fclose(f);
		return false;
	}
	size_t r = fread(buf, 1, (size_t)len, f);
	fclose(f);
	if (r != (size_t)len) {
		free(buf);
		return false;
	}
	buf[len] = '\0';

	cJSON *root = cJSON_Parse(buf);
	free(buf);
	if (!root || !cJSON_IsObject(root)) {
		if (root) cJSON_Delete(root);
		return false;
	}

	inverter_bridge_copy_json_string(root, "target", cfg->target, sizeof(cfg->target));
	inverter_bridge_copy_json_string(root, "id", cfg->id, sizeof(cfg->id));
	inverter_bridge_copy_json_string(root, "name", cfg->name, sizeof(cfg->name));
	inverter_bridge_copy_json_string(root, "host", cfg->host, sizeof(cfg->host));
	inverter_bridge_copy_json_string(root, "host_local", cfg->host_local, sizeof(cfg->host_local));
	inverter_bridge_copy_json_string(root, "api_inverter", cfg->api_inverter, sizeof(cfg->api_inverter));
	cJSON *configured = cJSON_GetObjectItem(root, "configured");
	cfg->configured = cJSON_IsTrue(configured) || (cJSON_IsNumber(configured) && configured->valueint) ? 1 : 0;
	if (cfg->target[0] == '\0') snprintf(cfg->target, sizeof(cfg->target), "%s", INVERTER_BRIDGE_DEFAULT_TARGET);
	if (cfg->api_inverter[0] == '\0') snprintf(cfg->api_inverter, sizeof(cfg->api_inverter), "%s", INVERTER_BRIDGE_DEFAULT_API);

	cJSON_Delete(root);
	return true;
}

static void inverter_bridge_store_ram(const inverter_bridge_config_t *cfg) {
	if (!cfg) return;
	taskENTER_CRITICAL(&s_bridge_cfg_lock);
	s_bridge_cfg = *cfg;
	s_bridge_cfg_loaded = true;
	taskEXIT_CRITICAL(&s_bridge_cfg_lock);
}

void inverter_bridge_get_config(inverter_bridge_config_t *out) {
	if (!out) return;
	bool need_load = false;
	taskENTER_CRITICAL(&s_bridge_cfg_lock);
	need_load = !s_bridge_cfg_loaded;
	if (!need_load) *out = s_bridge_cfg;
	taskEXIT_CRITICAL(&s_bridge_cfg_lock);

	if (need_load) {
		inverter_bridge_config_t tmp = {0};
		inverter_bridge_load_file(&tmp);
		inverter_bridge_store_ram(&tmp);
		*out = tmp;
	}
}

esp_err_t inverter_bridge_save_config(const inverter_bridge_config_t *cfg) {
	if (!cfg) return ESP_ERR_INVALID_ARG;
	cJSON *root = cJSON_CreateObject();
	if (!root) return ESP_ERR_NO_MEM;
	cJSON_AddBoolToObject(root, "configured", cfg->configured ? 1 : 0);
	cJSON_AddStringToObject(root, "target", cfg->target);
	cJSON_AddStringToObject(root, "id", cfg->id);
	cJSON_AddStringToObject(root, "name", cfg->name);
	cJSON_AddStringToObject(root, "host", cfg->host);
	cJSON_AddStringToObject(root, "host_local", cfg->host_local);
	cJSON_AddStringToObject(root, "api_inverter", cfg->api_inverter[0] ? cfg->api_inverter : INVERTER_BRIDGE_DEFAULT_API);

	char *json = cJSON_PrintUnformatted(root);
	cJSON_Delete(root);
	if (!json) return ESP_ERR_NO_MEM;

	FILE *f = fopen(INVERTER_BRIDGE_FILE, "w");
	if (!f) {
		free(json);
		return ESP_FAIL;
	}
	fputs(json, f);
	fclose(f);
	free(json);
	inverter_bridge_store_ram(cfg);
	return ESP_OK;
}

static void inverter_bridge_build_url(const inverter_bridge_config_t *cfg, const char *api_path, char *out, size_t out_len) {
	if (!out || out_len == 0) return;
	const char *target = (cfg && cfg->target[0]) ? cfg->target : INVERTER_BRIDGE_DEFAULT_TARGET;
	const char *path = (api_path && api_path[0]) ? api_path : INVERTER_BRIDGE_DEFAULT_API;
	snprintf(out, out_len, "http://%s%s%s", target, (path[0] == '/') ? "" : "/", path);
}

static bool inverter_bridge_parse_info(const char *target, const char *json, inverter_bridge_config_t *out) {
	if (!target || !json || !out) return false;
	cJSON *root = cJSON_Parse(json);
	if (!root || !cJSON_IsObject(root)) {
		if (root) cJSON_Delete(root);
		return false;
	}

	cJSON *type = cJSON_GetObjectItem(root, "type");
	if (!cJSON_IsString(type) || !type->valuestring || strcmp(type->valuestring, INVERTER_BRIDGE_TYPE) != 0) {
		cJSON_Delete(root);
		return false;
	}

	inverter_bridge_set_default(out);
	out->configured = 1;
	snprintf(out->target, sizeof(out->target), "%s", target);
	inverter_bridge_copy_json_string(root, "id", out->id, sizeof(out->id));
	inverter_bridge_copy_json_string(root, "name", out->name, sizeof(out->name));
	inverter_bridge_copy_json_string(root, "host", out->host, sizeof(out->host));
	inverter_bridge_copy_json_string(root, "host_local", out->host_local, sizeof(out->host_local));
	cJSON *api = cJSON_GetObjectItem(root, "api");
	if (cJSON_IsObject(api)) {
		inverter_bridge_copy_json_string(api, "inverter", out->api_inverter, sizeof(out->api_inverter));
	}
	if (out->api_inverter[0] == '\0') {
		snprintf(out->api_inverter, sizeof(out->api_inverter), "%s", INVERTER_BRIDGE_DEFAULT_API);
	}

	cJSON_Delete(root);
	return true;
}

static const char *inverter_bridge_txt_value(const mdns_result_t *res, const char *key) {
	if (!res || !key) return NULL;
	for (size_t i = 0; i < res->txt_count; i++) {
		if (res->txt[i].key && strcmp(res->txt[i].key, key) == 0) {
			return res->txt[i].value;
		}
	}
	return NULL;
}

static bool inverter_bridge_result_to_cfg(const mdns_result_t *res, inverter_bridge_config_t *out) {
	if (!res || !out) return false;
	inverter_bridge_set_default(out);
	out->configured = 0;

	bool has_target = false;
	for (mdns_ip_addr_t *a = res->addr; a; a = a->next) {
		if (a->addr.type == ESP_IPADDR_TYPE_V4) {
			snprintf(out->target, sizeof(out->target), IPSTR, IP2STR(&a->addr.u_addr.ip4));
			has_target = true;
			break;
		}
	}
	if (!has_target && res->hostname && res->hostname[0]) {
		snprintf(out->target, sizeof(out->target), "%s.local", res->hostname);
		has_target = true;
	}
	if (!has_target) return false;

	if (res->hostname && res->hostname[0]) {
		snprintf(out->host, sizeof(out->host), "%s", res->hostname);
		snprintf(out->host_local, sizeof(out->host_local), "%s.local", res->hostname);
	}
	if (res->instance_name && res->instance_name[0]) {
		snprintf(out->name, sizeof(out->name), "%s", res->instance_name);
	}

	const char *id = inverter_bridge_txt_value(res, "id");
	const char *name = inverter_bridge_txt_value(res, "name");
	const char *api = inverter_bridge_txt_value(res, "api");
	if (id && id[0]) snprintf(out->id, sizeof(out->id), "%s", id);
	if (name && name[0]) snprintf(out->name, sizeof(out->name), "%s", name);
	if (api && api[0]) snprintf(out->api_inverter, sizeof(out->api_inverter), "%s", api);
	if (out->api_inverter[0] == '\0') snprintf(out->api_inverter, sizeof(out->api_inverter), "%s", INVERTER_BRIDGE_DEFAULT_API);

	return true;
}

int inverter_bridge_discover(inverter_bridge_config_t *out, size_t max_count) {
	if (!out || max_count == 0) return 0;
	memset(out, 0, sizeof(inverter_bridge_config_t) * max_count);

	mdns_result_t *results = NULL;
	esp_err_t err = mdns_query_ptr(INVERTER_BRIDGE_MDNS_SERVICE, INVERTER_BRIDGE_MDNS_PROTO, 2500, max_count, &results);
	if (err != ESP_OK || !results) {
		if (results) mdns_query_results_free(results);
		return 0;
	}

	int count = 0;
	for (mdns_result_t *r = results; r && count < (int)max_count; r = r->next) {
		inverter_bridge_config_t cfg = {0};
		if (!inverter_bridge_result_to_cfg(r, &cfg)) continue;
		bool dup = false;
		for (int i = 0; i < count; i++) {
			if (strcmp(out[i].target, cfg.target) == 0) {
				dup = true;
				break;
			}
		}
		if (dup) continue;
		out[count++] = cfg;
	}
	mdns_query_results_free(results);
	return count;
}

bool inverter_bridge_test_target(const char *target, inverter_bridge_config_t *out, char *err, size_t err_len) {
	char normalized[INVERTER_BRIDGE_TARGET_LEN] = {0};
	if (!inverter_bridge_normalize_target(target, normalized, sizeof(normalized))) {
		if (err && err_len) snprintf(err, err_len, "Neplatna IP nebo host.");
		return false;
	}

	inverter_bridge_config_t tmp = {0};
	inverter_bridge_set_default(&tmp);
	snprintf(tmp.target, sizeof(tmp.target), "%s", normalized);
	char url[INVERTER_URL_MAX];
	inverter_bridge_build_url(&tmp, "/api/info", url, sizeof(url));

	esp_http_client_config_t cfg = {
		.url = url,
		.timeout_ms = 2000,
		.method = HTTP_METHOD_GET,
	};

	esp_http_client_handle_t client = esp_http_client_init(&cfg);
	if (!client) {
		if (err && err_len) snprintf(err, err_len, "HTTP klient nejde vytvorit.");
		return false;
	}

	esp_err_t open_err = esp_http_client_open(client, 0);
	if (open_err != ESP_OK) {
		esp_http_client_cleanup(client);
		if (err && err_len) snprintf(err, err_len, "Bridge neodpovida.");
		return false;
	}

	esp_http_client_fetch_headers(client);
	int status = esp_http_client_get_status_code(client);
	if (status != 200) {
		esp_http_client_close(client);
		esp_http_client_cleanup(client);
		if (err && err_len) snprintf(err, err_len, "Bridge vratil HTTP %d.", status);
		return false;
	}

	char buf[768];
	int total = 0;
	int r = 0;
	while ((r = esp_http_client_read(client, buf + total, (int)sizeof(buf) - 1 - total)) > 0) {
		total += r;
		if (total >= (int)sizeof(buf) - 1) break;
	}
	buf[total] = '\0';

	esp_http_client_close(client);
	esp_http_client_cleanup(client);

	if (total <= 0 || !inverter_bridge_parse_info(normalized, buf, out)) {
		if (err && err_len) snprintf(err, err_len, "Odpoved neni bridge /api/info.");
		return false;
	}
	return true;
}

static inverter_data_t inverter_get_copy(void) {
	inverter_data_t out;
	taskENTER_CRITICAL(&s_inverter_lock);
	out = s_inverter;
	taskEXIT_CRITICAL(&s_inverter_lock);
	return out;
}

static void inverter_store(const inverter_data_t *in) {
	if (!in) return;
	taskENTER_CRITICAL(&s_inverter_lock);
	s_inverter = *in;
	taskEXIT_CRITICAL(&s_inverter_lock);
}

bool inverter_get_current_snapshot(inverter_snapshot_t *out) {
	if (!out) return false;
	inverter_data_t inv = inverter_get_copy();
	int64_t now_us = esp_timer_get_time();
	bool stale = (!inv.valid) || ((now_us - inv.last_update_us) > INVERTER_STALE_US);

	memset(out, 0, sizeof(*out));
	out->valid = inv.valid ? 1 : 0;
	out->stale = stale ? 1 : 0;
	out->pv_p = inv.pv_w;
	out->ac_p = inv.ac_w;
	out->grid_p = inv.grid_w;
	out->bat_soc = inv.bat_soc;
	out->bat_p = inv.bat_w;
	out->energy_today = inv.energy_today;
	out->energy_total = inv.energy_total;
	out->pv_v = inv.pv_v;
	out->pv_i = inv.pv_i;
	out->ac_v = inv.ac_v;
	out->ac_i = inv.ac_i;
	out->ac_f = inv.ac_f;
	out->status_code = inv.status_code;

	return (out->valid && !out->stale);
}

static inverter_display_cfg_t inverter_cfg_get_copy(void) {
	inverter_display_cfg_t out;
	taskENTER_CRITICAL(&s_inverter_cfg_lock);
	out = s_inverter_cfg;
	taskEXIT_CRITICAL(&s_inverter_cfg_lock);
	return out;
}

int inverter_display_get_layout_mode(void) {
	taskENTER_CRITICAL(&s_inverter_cfg_lock);
	int mode = s_inverter_cfg.layout_mode;
	taskEXIT_CRITICAL(&s_inverter_cfg_lock);
	return mode;
}

static void inverter_cfg_store(const inverter_display_cfg_t *in) {
	if (!in) return;
	taskENTER_CRITICAL(&s_inverter_cfg_lock);
	s_inverter_cfg = *in;
	taskEXIT_CRITICAL(&s_inverter_cfg_lock);
}

static void inverter_cfg_set_default(inverter_display_cfg_t *cfg) {
	if (!cfg) return;
	memset(cfg, 0, sizeof(*cfg));
	cfg->layout_mode = 1;
	cfg->slots[0] = (inverter_slot_t){1, "PW", "pv_p", 0, 3000, 80, 20};
	cfg->slots[1] = (inverter_slot_t){1, "AC", "ac_p", 0, 3000, 20, 80};
	cfg->slots[2] = (inverter_slot_t){1, "BW", "bat_p", 0, 1300, 0, 90};
	cfg->slots[3] = (inverter_slot_t){1, "B%", "bat_soc", 0, 100, 80, 20};
	cfg->slots[4] = (inverter_slot_t){1, "ET", "energy_today", 0, 20, -1, -1};
	cfg->slots[5] = (inverter_slot_t){0, "T", "temp", 0, 50, -1, -1};
	cfg->slots[6] = (inverter_slot_t){0, "H", "hum", 0, 100, -1, -1};
	cfg->slots[7] = (inverter_slot_t){1, "ST", "status", 0, 5, -1, -1};
}

static bool inverter_cfg_load(inverter_display_cfg_t *cfg) {
	if (!cfg) return false;
	FILE *f = fopen(INVERTER_DISPLAY_FILE, "r");
	if (!f) {
		inverter_cfg_set_default(cfg);
		return false;
	}
	fseek(f, 0, SEEK_END);
	long len = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (len <= 0 || len > 4096) {
		fclose(f);
		inverter_cfg_set_default(cfg);
		return false;
	}
	char *buf = (char *)calloc((size_t)len + 1, 1);
	if (!buf) {
		fclose(f);
		inverter_cfg_set_default(cfg);
		return false;
	}
	size_t r = fread(buf, 1, (size_t)len, f);
	fclose(f);
	if (r != (size_t)len) {
		free(buf);
		inverter_cfg_set_default(cfg);
		return false;
	}
	buf[len] = '\0';

	cJSON *root = cJSON_Parse(buf);
	free(buf);
	if (!root || !cJSON_IsObject(root)) {
		if (root) cJSON_Delete(root);
		inverter_cfg_set_default(cfg);
		return false;
	}

	cJSON *layout_mode = cJSON_GetObjectItem(root, "layout_mode");
	cJSON *slots = cJSON_GetObjectItem(root, "slots");
	if (!cJSON_IsArray(slots)) {
		cJSON_Delete(root);
		inverter_cfg_set_default(cfg);
		return false;
	}

	inverter_cfg_set_default(cfg);
	if (cJSON_IsNumber(layout_mode)) {
		cfg->layout_mode = layout_mode->valueint;
	}
	if (cfg->layout_mode < 1 || cfg->layout_mode > 2) {
		cfg->layout_mode = 1;
	}
	int count = cJSON_GetArraySize(slots);
	if (count > INVERTER_SLOTS_MAX) count = INVERTER_SLOTS_MAX;
	int enabled_count = 0;

	for (int i = 0; i < count; i++) {
		cJSON *it = cJSON_GetArrayItem(slots, i);
		if (!cJSON_IsObject(it)) continue;

		cJSON *en = cJSON_GetObjectItem(it, "enabled");
		cJSON *label = cJSON_GetObjectItem(it, "label");
		cJSON *key = cJSON_GetObjectItem(it, "key");
		cJSON *vmin = cJSON_GetObjectItem(it, "min");
		cJSON *vmax = cJSON_GetObjectItem(it, "max");
		cJSON *cfrom = cJSON_GetObjectItem(it, "color_from");
		cJSON *cto = cJSON_GetObjectItem(it, "color_to");

		inverter_slot_t *s = &cfg->slots[i];
		if (cJSON_IsBool(en)) s->enabled = cJSON_IsTrue(en) ? 1 : 0;
		else if (cJSON_IsNumber(en)) s->enabled = en->valueint ? 1 : 0;

		if (cJSON_IsString(label) && label->valuestring && label->valuestring[0]) {
			int out_len = 0;
			for (int j = 0; label->valuestring[j] && out_len < 2; j++) {
				char c = label->valuestring[j];
				if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
				if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '%') {
					s->label[out_len++] = c;
				}
			}
			s->label[out_len] = '\0';
			if (out_len == 0) {
				snprintf(s->label, sizeof(s->label), "X");
			}
		}
		if (cJSON_IsString(key) && key->valuestring) {
			snprintf(s->key, sizeof(s->key), "%s", key->valuestring);
		}
		if (cJSON_IsNumber(vmin)) s->min = (int)vmin->valuedouble;
		if (cJSON_IsNumber(vmax)) s->max = (int)vmax->valuedouble;
		if (cJSON_IsNumber(cfrom)) s->color_from = (int)cfrom->valuedouble;
		if (cJSON_IsNumber(cto)) s->color_to = (int)cto->valuedouble;
		if (s->color_from < 0) s->color_from = -1;
		if (s->color_from > 100) s->color_from = 100;
		if (s->color_to < 0) s->color_to = -1;
		if (s->color_to > 100) s->color_to = 100;
		if (s->max == s->min) s->max = s->min + 1;
		if (s->max < s->min) {
			int tmp = s->min;
			s->min = s->max;
			s->max = tmp;
		}
		if (s->enabled) enabled_count++;
	}

	if (enabled_count > INVERTER_ACTIVE_MAX) {
		// Omez aktivni sloty podle poradi.
		int left = INVERTER_ACTIVE_MAX;
		for (int i = 0; i < INVERTER_SLOTS_MAX; i++) {
			if (!cfg->slots[i].enabled) continue;
			if (left > 0) {
				left--;
			} else {
				cfg->slots[i].enabled = 0;
			}
		}
	}

	cJSON_Delete(root);
	return true;
}

static bool inverter_parse_json(const char *json, inverter_data_t *out) {
	if (!json || !out) return false;

	cJSON *root = cJSON_Parse(json);
	if (!root || !cJSON_IsObject(root)) {
		if (root) cJSON_Delete(root);
		return false;
	}

	cJSON *pv = cJSON_GetObjectItem(root, "pv");
	cJSON *ac = cJSON_GetObjectItem(root, "ac");
	cJSON *grid = cJSON_GetObjectItem(root, "grid");
	cJSON *bat = cJSON_GetObjectItem(root, "bat");
	cJSON *energy = cJSON_GetObjectItem(root, "energy");
	cJSON *status = cJSON_GetObjectItem(root, "status");
	if (!cJSON_IsObject(pv) || !cJSON_IsObject(ac) || !cJSON_IsObject(grid) || !cJSON_IsObject(bat)) {
		cJSON_Delete(root);
		return false;
	}

	cJSON *pv_p = cJSON_GetObjectItem(pv, "p");
	cJSON *pv_v = cJSON_GetObjectItem(pv, "v");
	cJSON *pv_i = cJSON_GetObjectItem(pv, "i");
	cJSON *ac_p = cJSON_GetObjectItem(ac, "p");
	cJSON *ac_v = cJSON_GetObjectItem(ac, "v");
	cJSON *ac_i = cJSON_GetObjectItem(ac, "i");
	cJSON *ac_f = cJSON_GetObjectItem(ac, "f");
	cJSON *grid_imp = cJSON_GetObjectItem(grid, "import");
	cJSON *grid_exp = cJSON_GetObjectItem(grid, "export");
	cJSON *bat_soc = cJSON_GetObjectItem(bat, "soc");
	cJSON *bat_p = cJSON_GetObjectItem(bat, "p");
	cJSON *energy_today = energy ? cJSON_GetObjectItem(energy, "today") : NULL;
	cJSON *energy_total = energy ? cJSON_GetObjectItem(energy, "total") : NULL;
	if (!cJSON_IsNumber(pv_p) || !cJSON_IsNumber(ac_p) ||
	    !cJSON_IsNumber(grid_imp) || !cJSON_IsNumber(grid_exp) ||
	    !cJSON_IsNumber(bat_soc)) {
		cJSON_Delete(root);
		return false;
	}

	out->pv_w = (int)pv_p->valuedouble;
	out->ac_w = (int)ac_p->valuedouble;
	out->grid_w = (int)grid_exp->valuedouble - (int)grid_imp->valuedouble;
	out->bat_soc = (int)bat_soc->valuedouble;
	out->bat_w = cJSON_IsNumber(bat_p) ? (int)bat_p->valuedouble : 0;
	out->pv_v = cJSON_IsNumber(pv_v) ? (int)pv_v->valuedouble : 0;
	out->pv_i = cJSON_IsNumber(pv_i) ? (int)pv_i->valuedouble : 0;
	out->ac_v = cJSON_IsNumber(ac_v) ? (int)ac_v->valuedouble : 0;
	out->ac_i = cJSON_IsNumber(ac_i) ? (int)ac_i->valuedouble : 0;
	out->ac_f = cJSON_IsNumber(ac_f) ? (int)ac_f->valuedouble : 0;
	out->energy_today = cJSON_IsNumber(energy_today) ? (int)energy_today->valuedouble : 0;
	out->energy_total = cJSON_IsNumber(energy_total) ? (int)energy_total->valuedouble : 0;
	out->status_code = 0;
	if (cJSON_IsString(status) && status->valuestring) {
		if (strcmp(status->valuestring, "RUN") == 0) out->status_code = 3;
		else if (strcmp(status->valuestring, "STANDBY") == 0) out->status_code = 2;
		else if (strcmp(status->valuestring, "FAULT") == 0) out->status_code = 1;
		else out->status_code = 0;
	}
	out->valid = true;
	out->last_update_us = esp_timer_get_time();

	cJSON_Delete(root);
	return true;
}

static bool inverter_fetch_once(inverter_data_t *out) {
	if (!out) return false;

	inverter_bridge_config_t bridge = {0};
	inverter_bridge_get_config(&bridge);
	char url[INVERTER_URL_MAX];
	inverter_bridge_build_url(&bridge, bridge.api_inverter, url, sizeof(url));

	esp_http_client_config_t cfg = {
		.url = url,
		.timeout_ms = 1500,
		.method = HTTP_METHOD_GET,
	};

	esp_http_client_handle_t client = esp_http_client_init(&cfg);
	if (!client) return false;

	esp_err_t err = esp_http_client_open(client, 0);
	if (err != ESP_OK) {
		esp_http_client_cleanup(client);
		return false;
	}

	esp_http_client_fetch_headers(client);
	int status = esp_http_client_get_status_code(client);
	if (status != 200) {
		esp_http_client_close(client);
		esp_http_client_cleanup(client);
		return false;
	}

	char buf[512];
	int total = 0;
	int r = 0;
	while ((r = esp_http_client_read(client, buf + total, (int)sizeof(buf) - 1 - total)) > 0) {
		total += r;
		if (total >= (int)sizeof(buf) - 1) break;
	}
	buf[total] = '\0';

	esp_http_client_close(client);
	esp_http_client_cleanup(client);

	if (total <= 0) return false;
	return inverter_parse_json(buf, out);
}

static void vTaskInverterPoll(void *arg) {
	(void)arg;
	while (1) {
		inverter_data_t tmp = {0};
		if (inverter_fetch_once(&tmp)) {
			inverter_store(&tmp);
		}
		int64_t now_us = esp_timer_get_time();
		inverter_display_cfg_t cfg = {0};
		inverter_display_cfg_t current = inverter_cfg_get_copy();
		if ((now_us - current.last_load_us) > 5000000) {
			if (!inverter_cfg_load(&cfg)) {
				inverter_cfg_set_default(&cfg);
			}
			cfg.last_load_us = now_us;
			inverter_cfg_store(&cfg);
		}
		vTaskDelay(pdMS_TO_TICKS(INVERTER_POLL_MS));
	}
}

static int inverter_slot_value(const inverter_slot_t *s, const inverter_data_t *inv) {
	if (!s || !inv) return 0;
	if (strcmp(s->key, "pv_p") == 0) return inv->pv_w;
	if (strcmp(s->key, "ac_p") == 0) return inv->ac_w;
	if (strcmp(s->key, "grid_p") == 0) return inv->grid_w;
	if (strcmp(s->key, "bat_soc") == 0) return inv->bat_soc;
	if (strcmp(s->key, "bat_p") == 0) return inv->bat_w;
	if (strcmp(s->key, "energy_today") == 0) return inv->energy_today;
	if (strcmp(s->key, "energy_total") == 0) return inv->energy_total;
	if (strcmp(s->key, "pv_v") == 0) return inv->pv_v;
	if (strcmp(s->key, "pv_i") == 0) return inv->pv_i;
	if (strcmp(s->key, "ac_v") == 0) return inv->ac_v;
	if (strcmp(s->key, "ac_i") == 0) return inv->ac_i;
	if (strcmp(s->key, "ac_f") == 0) return inv->ac_f;
	if (strcmp(s->key, "status") == 0) return inv->status_code;
	return 0;
}

static void inverter_format_value_text(const inverter_slot_t *s, int value, char *out, size_t out_len) {
	if (!out || out_len == 0) return;
	out[0] = '\0';
	if (!s) return;

	int abs_value = value < 0 ? -value : value;
	if (strcmp(s->key, "grid_p") == 0 || strcmp(s->key, "bat_p") == 0) {
		snprintf(out, out_len, "%d", abs_value);
		return;
	}

	if (strcmp(s->key, "energy_today") == 0 || strcmp(s->key, "energy_total") == 0) {
		if (abs_value >= 10000) {
			snprintf(out, out_len, "%dk", abs_value / 1000);
		} else {
			snprintf(out, out_len, "%d", abs_value);
		}
		return;
	}

	snprintf(out, out_len, "%d", value);
}

static uint8_t inverter_slot_color(const inverter_slot_t *s, int value) {
	if (!s) return DISPLAY_COLOR_WHITE;
	if (strcmp(s->key, "pv_p") == 0) return DISPLAY_COLOR_GREEN;
	if (strcmp(s->key, "ac_p") == 0) return DISPLAY_COLOR_AMBER;
	if (strcmp(s->key, "grid_p") == 0) return (value >= 0) ? DISPLAY_COLOR_BLUE : DISPLAY_COLOR_RED;
	if (strcmp(s->key, "bat_soc") == 0) return DISPLAY_COLOR_WHITE;
	if (strcmp(s->key, "bat_p") == 0) return (value >= 0) ? DISPLAY_COLOR_WHITE : DISPLAY_COLOR_AMBER;
	if (strcmp(s->key, "status") == 0) {
		if (value == 3) return DISPLAY_COLOR_GREEN;
		if (value == 2) return DISPLAY_COLOR_AMBER;
		if (value == 1) return DISPLAY_COLOR_RED;
		return DISPLAY_COLOR_WHITE;
	}

	if (s->color_from >= 0 && s->color_to >= 0 && s->color_from != s->color_to) {
		int lo = s->color_from < s->color_to ? s->color_from : s->color_to;
		int hi = s->color_from < s->color_to ? s->color_to : s->color_from;
		int percent = 0;
		if (s->max != s->min) {
			percent = (int)(((float)(value - s->min) / (float)(s->max - s->min)) * 100.0f + 0.5f);
		}
		if (percent <= lo) return (s->color_from < s->color_to) ? DISPLAY_COLOR_GREEN : DISPLAY_COLOR_RED;
		if (percent >= hi) return (s->color_from < s->color_to) ? DISPLAY_COLOR_RED : DISPLAY_COLOR_GREEN;
		return DISPLAY_COLOR_AMBER;
	}

	return DISPLAY_COLOR_WHITE;
}

static int16_t inverter_tiny3x5_width_px(const char *text) {
	if (!text || !text[0]) return 0;
	return (int16_t)((strlen(text) * 4) - 1);
}

static void inverter_draw_tiny3x5_centered(int16_t tile_x, int16_t tile_y, int16_t tile_w, const char *text, uint8_t color) {
	if (!text || !text[0]) return;
	int16_t text_w = inverter_tiny3x5_width_px(text);
	int16_t x = tile_x;
	if (text_w > 0 && text_w < tile_w) {
		x = (int16_t)(tile_x + ((tile_w - text_w) / 2));
	}
	display_text_tiny3x5_abs_color(x, tile_y, text, color);
}

static void inverter_draw_bottom_layout1(void) {
#if CONFIG_DISPLAY_BACKEND_HUB75
	const display_layout_t *layout = display_layout_get();
	inverter_data_t inv = inverter_get_copy();
	int64_t now_us = esp_timer_get_time();
	bool stale = (!inv.valid) || ((now_us - inv.last_update_us) > INVERTER_STALE_US);
	inverter_display_cfg_t cfg = inverter_cfg_get_copy();

	// Vymazeme spodni oblast pro bar + pismena (dynamicky podle vysky grafu).
	uint8_t bg = display_scene_background();
	const int letter_y = DISPLAY_VIEW_HEIGHT_PX - 5;
	// Nechame 1px mezeru mezi grafem a pismeny.
	const int bar_bottom = letter_y - 2;
	const int bar_max_h = 10;
	int clear_top = bar_bottom - (bar_max_h - 1);
	if (clear_top < 0) clear_top = 0;
	for (int16_t y = (int16_t)clear_top; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
		for (int16_t x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
			display_pixel(x, y, bg);
		}
	}

	if (stale) {
		return;
	}

	int enabled_count = 0;
	for (int i = 0; i < INVERTER_SLOTS_MAX; i++) {
		if (cfg.slots[i].enabled) enabled_count++;
	}
	if (enabled_count <= 0) return;
	if (enabled_count > INVERTER_ACTIVE_MAX) enabled_count = INVERTER_ACTIVE_MAX;

	const int side_margin = layout->inverter.side_margin;
	int slot_w = (DISPLAY_VIEW_WIDTH_PX - (side_margin * 2)) / enabled_count;
	if (slot_w < 1) slot_w = 1;
	int total_w = enabled_count * slot_w;
	int start_x = side_margin + ((DISPLAY_VIEW_WIDTH_PX - (side_margin * 2) - total_w) / 2);
	if (start_x < side_margin) start_x = side_margin;

	// letter_y, bar_bottom a bar_max_h uz jsou vypocitane vyse kvuli clearu.

	int slot_idx = 0;
	for (int i = 0; i < INVERTER_SLOTS_MAX; i++) {
		inverter_slot_t *s = &cfg.slots[i];
		if (!s->enabled) continue;

		int value = 0;
		if (strcmp(s->key, "pv_p") == 0) value = inv.pv_w;
		else if (strcmp(s->key, "ac_p") == 0) value = inv.ac_w;
		else if (strcmp(s->key, "grid_p") == 0) value = inv.grid_w;
		else if (strcmp(s->key, "bat_soc") == 0) value = inv.bat_soc;
		else if (strcmp(s->key, "bat_p") == 0) value = inv.bat_w;
		else if (strcmp(s->key, "energy_today") == 0) value = inv.energy_today;
		else if (strcmp(s->key, "energy_total") == 0) value = inv.energy_total;
		else if (strcmp(s->key, "pv_v") == 0) value = inv.pv_v;
		else if (strcmp(s->key, "pv_i") == 0) value = inv.pv_i;
		else if (strcmp(s->key, "ac_v") == 0) value = inv.ac_v;
		else if (strcmp(s->key, "ac_i") == 0) value = inv.ac_i;
		else if (strcmp(s->key, "ac_f") == 0) value = inv.ac_f;
		else if (strcmp(s->key, "temp") == 0) value = 0;
		else if (strcmp(s->key, "hum") == 0) value = 0;
		else if (strcmp(s->key, "status") == 0) value = inv.status_code;

		int vmin = s->min;
		int vmax = s->max;
		if (vmax == vmin) vmax = vmin + 1;
		if (vmax < vmin) {
			int tmp = vmin;
			vmin = vmax;
			vmax = tmp;
		}

		float ratio = (float)(value - vmin) / (float)(vmax - vmin);
		if (ratio < 0.0f) ratio = 0.0f;
		if (ratio > 1.0f) ratio = 1.0f;
		int steps_max = bar_max_h * 3;
		int steps = (int)(ratio * steps_max + 0.5f);
		if (ratio > 0.0f && steps == 0) {
			// I mala nenulova hodnota musi aspon slabě svitit (jinak to vypada jako nula).
			steps = 1;
		}
		if (steps < 0) steps = 0;
		if (steps > steps_max) steps = steps_max;

		uint8_t color = DISPLAY_COLOR_WHITE;
		if (strcmp(s->key, "pv_p") == 0) color = DISPLAY_COLOR_GREEN;
		else if (strcmp(s->key, "ac_p") == 0) color = DISPLAY_COLOR_AMBER;
		else if (strcmp(s->key, "grid_p") == 0) color = (value >= 0) ? DISPLAY_COLOR_BLUE : DISPLAY_COLOR_RED;
		else if (strcmp(s->key, "bat_soc") == 0) color = DISPLAY_COLOR_WHITE;

		int slot_x = start_x + (slot_idx * slot_w);
		int bar_x = slot_x + (slot_w - 3) / 2;
		bool is_status = (strcmp(s->key, "status") == 0);
		if (is_status) {
			if (value == 3) color = DISPLAY_COLOR_GREEN;        // RUN
			else if (value == 2) color = DISPLAY_COLOR_AMBER;   // STANDBY
			else if (value == 1) color = DISPLAY_COLOR_RED;     // FAULT
			else color = DISPLAY_COLOR_WHITE;                  // OFF
		} else if (s->color_from >= 0 && s->color_to >= 0 && s->color_from != s->color_to) {
			// Zmena barvy podle procent (0-100) a smeru prechodu.
			int percent = (int)(ratio * 100.0f + 0.5f);
			int lo = s->color_from < s->color_to ? s->color_from : s->color_to;
			int hi = s->color_from < s->color_to ? s->color_to : s->color_from;
			uint8_t c_lo = (s->color_from < s->color_to) ? DISPLAY_COLOR_GREEN : DISPLAY_COLOR_RED;
			uint8_t c_hi = (s->color_from < s->color_to) ? DISPLAY_COLOR_RED : DISPLAY_COLOR_GREEN;
			if (percent <= lo) color = c_lo;
			else if (percent >= hi) color = c_hi;
			else color = DISPLAY_COLOR_AMBER;
		}

		if (is_status) {
			if (value == 0) {
				// OFF: nechame svitit jen pismeno, graf zhasneme.
			} else {
				// Status kontrolka: 3x5 blok.
				for (int h = 0; h < 5; h++) {
					int y = bar_bottom - h;
					display_pixel(bar_x, y, color);
					display_pixel(bar_x + 1, y, color);
					display_pixel(bar_x + 2, y, color);
				}
			}
		} else {
			int full_rows = steps / 3;
			int rem = steps % 3;
			for (int h = 0; h < bar_max_h; h++) {
				int level = 0;
				if (h < full_rows) level = 3;
				else if (h == full_rows) level = rem;
				else level = 0;

				if (level <= 0) continue;
				int y = bar_bottom - h;
				if (level == 1) {
					display_pixel(bar_x + 1, y, color);
				} else if (level == 2) {
					display_pixel(bar_x, y, color);
					display_pixel(bar_x + 1, y, color);
				} else {
					display_pixel(bar_x, y, color);
					display_pixel(bar_x + 1, y, color);
					display_pixel(bar_x + 2, y, color);
				}
			}
		}

		const char *label_ptr = (s->label[0] != '\0') ? s->label : "X";
		int label_len = (int)strlen(label_ptr);
		if (label_len > 2) label_len = 2;
		int label_w = (label_len == 2) ? 7 : 3;
		int letter_x = slot_x + (slot_w - label_w) / 2;
		display_text_tiny3x5_abs_color(letter_x, letter_y, label_ptr, color);

		slot_idx++;
		if (slot_idx >= enabled_count) break;
	}
#endif
}

static void inverter_draw_bottom_layout2(void) {
#if CONFIG_DISPLAY_BACKEND_HUB75
	const display_layout_t *layout = display_layout_get();
	inverter_data_t inv = inverter_get_copy();
	int64_t now_us = esp_timer_get_time();
	bool stale = (!inv.valid) || ((now_us - inv.last_update_us) > INVERTER_STALE_US);
	inverter_display_cfg_t cfg = inverter_cfg_get_copy();

	// Textovy layout potrebuje cistejsi spodni prostor.
	uint8_t bg = display_scene_background();
	const int clear_top = layout->inverter.clear_top;
	for (int16_t y = (int16_t)clear_top; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
		for (int16_t x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
			display_pixel(x, y, bg);
		}
	}

	if (stale) {
		return;
	}

	int enabled_count = 0;
	for (int i = 0; i < INVERTER_SLOTS_MAX; i++) {
		if (cfg.slots[i].enabled) enabled_count++;
	}
	if (enabled_count <= 0) return;
	if (enabled_count > INVERTER_ACTIVE_MAX) enabled_count = INVERTER_ACTIVE_MAX;

	const int cols = layout->inverter.cols;
	const int side_margin = layout->inverter.side_margin;
	const int slot_w = (DISPLAY_VIEW_WIDTH_PX - (side_margin * 2)) / cols;
	const int slot_h = layout->inverter.slot_h;
	const int label_y_off = layout->inverter.label_y_off;
	const int value_y_off = layout->inverter.value_y_off;

	int slot_idx = 0;
	for (int i = 0; i < INVERTER_SLOTS_MAX; i++) {
		inverter_slot_t *s = &cfg.slots[i];
		if (!s->enabled) continue;

		int value = inverter_slot_value(s, &inv);
		uint8_t color = inverter_slot_color(s, value);
		int row = slot_idx / cols;
		if (row >= layout->inverter.rows) break;

		int col = slot_idx % cols;
		int row_start = row * cols;
		int row_slots = enabled_count - row_start;
		if (row_slots > cols) row_slots = cols;
		if (row_slots <= 0) row_slots = 1;
		int row_x = side_margin + ((cols - row_slots) * slot_w) / 2;
		if (row_x < side_margin) row_x = side_margin;
		int slot_x = row_x + (col * slot_w);
		int slot_y = clear_top - 1 + (row * slot_h);

		const char *label_ptr = (s->label[0] != '\0') ? s->label : "X";
		char value_buf[12];
		inverter_format_value_text(s, value, value_buf, sizeof(value_buf));

		inverter_draw_tiny3x5_centered(slot_x, slot_y + label_y_off, slot_w, label_ptr, color);
		inverter_draw_tiny3x5_centered(slot_x, slot_y + value_y_off, slot_w, value_buf, color);

		slot_idx++;
		if (slot_idx >= enabled_count) break;
	}
#endif
}

static void inverter_draw_bottom_info(void) {
#if CONFIG_DISPLAY_BACKEND_HUB75
	inverter_display_cfg_t cfg = inverter_cfg_get_copy();
	if (cfg.layout_mode == 2) {
		inverter_draw_bottom_layout2();
	} else {
		inverter_draw_bottom_layout1();
	}
#endif
}

static void display_clock_and_inverter(uint8_t hh, uint8_t mm, uint8_t ss) {
#if CONFIG_DISPLAY_BACKEND_HUB75
	display_prepare_frame();
	display_renderer_clock_draw_layer(hh, mm, ss, 1);
	inverter_draw_bottom_info();
	display_render();
#else
	(void)hh;
	(void)mm;
	(void)ss;
#endif
}

void mk_got_ip_cb(char *ip);
void mk_sta_disconnected_cb(void);
// void time_print();

/* wifi callbacky   */
void mk_got_ip_cb(char *ip) {
	const char *TAG = "CB WIFI pripojeno";

	// Pokud bezime ve SmartConfig flow, nechceme rozjizdet bezny rezim hodin.
	// Jen zalogujeme IP a pockame na dokonceni SmartConfig tasku (WiFi OK + restart).
	if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_smartconfig_on)) {
		ESP_LOGI(TAG, "SmartConfig mode: got IP %s", ip ? ip : "");
		return;
	}

	esp_netif_ip_info_t ip_info;
	esp_netif_get_ip_info(mk_netif_sta, &ip_info);
	printf("[STA] IP: " IPSTR "\n", IP2STR(&ip_info.ip));
	printf("[STA] MASK: " IPSTR "\n", IP2STR(&ip_info.netmask));
	printf("[STA] GW: " IPSTR "\n", IP2STR(&ip_info.gw));

	esp_netif_get_ip_info(mk_netif_ap, &ip_info);
	printf("[AP] IP: " IPSTR "\n", IP2STR(&ip_info.ip));
	printf("[AP] MASK: " IPSTR "\n", IP2STR(&ip_info.netmask));
	printf("[AP] GW: " IPSTR "\n", IP2STR(&ip_info.gw));

	display_pixel(31, 8, 0);
	display_render();
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_wifi_on));
	mk_wifi_mark_sta_try_pending(false);
	wifi_error_counter = 0;
	//	mk_sntp_init(NULL);
	ESP_LOGW(TAG, "start sntp");
	printf("cekam .....\n\n\n");

	while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) {
		vTaskDelay(10);
	}
	ESP_LOGW(TAG, "synchro smtp OK");
	events_refresh_today();
	/* spusteni nacteni svatku  po startu*/
	xTaskCreate(vTaskReadNameDay, "nacteni svatku", 8192, NULL, 1, NULL);
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_sntp_ok) | uxSetFlag(flag_time_on)); // nastavi flag na spustit ukazovani casu a nacten cas
	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first));			   // nastaveni informace, ze se ma ukazat cely cas napoprve

	/*
	 * test https komunuikace
	 */
	//	https_send_with_tag("Hokus Pokus");
}

void mk_sta_disconnected_cb(void) {

	const char *TAG = "CB WIFI odpojeno";

	// Behem SmartConfig flow ignoruj standardni disconnect obsluhu.
	if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_smartconfig_on)) {
		return;
	}

	ESP_LOGE(TAG, "STA Disconnect %d\n", wifi_error_counter);

	display_pixel(31, 7, 1);
	display_render();

	if (wifi_error_counter++ >= wifi_error_test) {
		uxFlagStatus.Status_flags = xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_wifi_on) | uxSetFlag(flag_sntp_ok) | uxSetFlag(flag_time_on));
		display_text_scroll(1, "wifi not connect!", 1, 100, 3);
		wifi_error_counter = wifi_error_test;
	}

	if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_2_5s)) {
		// Prechod do SmartConfig rezimu: zastav bezny beh hodin.
		xEventGroupClearBits(xEventStatusHandle,
		    uxSetFlag(flag_wifi_on) | uxSetFlag(flag_sntp_ok) | uxSetFlag(flag_time_on) | uxSetFlag(flag_switch_2_5s));
		if (!(xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_smartconfig_on))) {
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_smartconfig_on));
			xTaskCreate(vTaskScLine, "SC line", 2000, NULL, 1, &sc_line_task);					 // spusti vykreslovani carky
			xTaskCreate(smartconfig_task, "smartconfig_task", 4096, NULL, 3, NULL);				 // spusti smartconfig
		}
	}
}

/*
 * kontroluje cas a co sekundu posila novy cas na displej
 * pokud je povoleno ukazat cas tak pracuje jinak ceka
 * take se tady posila na displej datum svatky a teplota a vlhkost
 */

void vTaskTime_print(void *arg) {
	const char *TAG = "Time print";
	const display_layout_t *layout = display_layout_get();
	time_t now;
	uint8_t last_second = 0, last_day = 0;
	int last_chime_hour = -1;
	int last_chime_yday = -1;
	char buffer[MAX_RESPONS_BUFFER + 32];
	struct tm timeinfo;

	while (1) {
		xEventGroupWaitBits(xEventStatusHandle, uxSetFlag(flag_time_on), pdFALSE, pdFALSE, portMAX_DELAY); // cekani na povoleni ukazovat cas

		time(&now); // nacte novy cas

		localtime_r(&now, &timeinfo);

		/* odesli na displej pouze pri zmene sekundy  */
		if (last_second != timeinfo.tm_sec) {
			last_second = timeinfo.tm_sec;
			bool night_quiet = is_night_quiet_active_now();

				if (registry.hourly_chime_enable && !night_quiet && !alarm_is_ringing() && timeinfo.tm_min == 0 && timeinfo.tm_sec == 0) {
					if (!(last_chime_hour == timeinfo.tm_hour && last_chime_yday == timeinfo.tm_yday)) {
						piezo_sound_envelope(2200, 0, 70, 0, alarm_get_volume_duty_max());
						last_chime_hour = timeinfo.tm_hour;
						last_chime_yday = timeinfo.tm_yday;
					}
				}
			uint8_t display_hour = display_get_hour(&timeinfo);
			//			max_7219_time_show(timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);  // ukaz hodiny
			if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_time_first)) {
#if CONFIG_DISPLAY_BACKEND_HUB75
					display_clock_and_inverter(display_hour, timeinfo.tm_min, timeinfo.tm_sec);
#else
					if (night_quiet) {
						display_time_anim_vertical(display_hour, timeinfo.tm_min, timeinfo.tm_sec);
					} else {
						display_time_t my_timenow = {.hh = display_hour, .mm = timeinfo.tm_min, .ss = timeinfo.tm_sec};
						display_full_time_show_anim(&my_timenow);
					}
#endif
				xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_first));
				} else {
#if CONFIG_DISPLAY_BACKEND_HUB75
					display_clock_and_inverter(display_hour, timeinfo.tm_min, timeinfo.tm_sec);
#else
					display_time_anim_vertical(display_hour, timeinfo.tm_min, timeinfo.tm_sec); // ukaz hodiny
#endif
				}

			if ((timeinfo.tm_sec == 0) && (timeinfo.tm_min % 30 == 0)) { // nacitani SNTP co 30 minut
				mk_sntp_init(NULL);
			}

			/*
			 * zobrazeni v 1 minute
			 * */
			if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
				ESP_LOGW(TAG, "synchro smtp OK %d:%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
			}

			/* poslani datumu na displej v 10 sekunde   */
			if (!night_quiet && timeinfo.tm_sec == 10 && (timeinfo.tm_min % 5 == 0)) { // ukaz datum kazdych 5 minut
				//				if (timeinfo.tm_hour >= 6 && timeinfo.tm_hour < 22) {}						//v noci neukazovat

					events_refresh_today();
					char event_txt[MAX_RESPONS_BUFFER];
					bool has_svatek = svatek_text_valid(svatek);
					bool show_event = has_svatek && (timeinfo.tm_min % 2) && events_get_next_text(event_txt, sizeof(event_txt));
					if (show_event) {
						snprintf(buffer, sizeof(buffer), "%02i.%02i. %s", timeinfo.tm_mday, timeinfo.tm_mon + 1, event_txt);
					} else {
						const char *svatek_txt = has_svatek ? svatek : "svatek N/A";
						snprintf(buffer, sizeof(buffer), "%02i.%02i. %s", timeinfo.tm_mday, timeinfo.tm_mon + 1, svatek_txt);
					}
				//				ESP_LOGI(TAG, "datum: %s\n", buffer);
				xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first)); // nastaveni informace, ze se ma ukazat cely cas napoprve
												    //				max7219_str_roll_date(1, buffer);
					uint16_t stay = registry.scroll_speed;
					if (stay < 50) stay = 50;
					if (stay > 300) stay = 300;
					display_prepare_frame();
					display_text_utf8_scroll_overlay(layout->date_scroll_y, buffer, 2, stay, 3, display_clock_overlay_frame, NULL);
					display_render();
#if CONFIG_DISPLAY_BACKEND_HUB75
					// Po scrollu hned vrat aktualni cas + bridge data a vynut dalsi refresh.
					time(&now);
					localtime_r(&now, &timeinfo);
					display_hour = display_get_hour(&timeinfo);
					display_clock_and_inverter(display_hour, timeinfo.tm_min, timeinfo.tm_sec);
					last_second = 255; // vynuti prekresleni hned v dalsim cyklu
#endif
					vTaskDelay(10);
			}

			/* spusteni nacteni svatku  kazdy novy den*/
			if (timeinfo.tm_mday != last_day) {
				last_day = timeinfo.tm_mday;
				xTaskCreate(vTaskReadNameDay, "nacteni svatku", 8192, NULL, 1, NULL);
				events_refresh_today();
			}

			if (timeinfo.tm_sec % 10 == 0) {
			}
			
			/* poslani teploty a vlhkosti na displej v 30 sekunde   */
			if (!night_quiet && timeinfo.tm_sec == 30 && (timeinfo.tm_min % 5 == 0)) { // ukaz teplotu a vlhkost kazdych 5 minut
				float temp = 0, hum = 0;
				float static last_hum = 0;

				// kdyz senzor neni pritomen, zkus ho znovu najit a nakonfigurovat
				if (!(xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_hdc1080))) {
					hdc1080_init();
				}
				esp_err_t res = hdc1080_read_both(&temp, &hum);
				if (res != ESP_OK) {
					// flag uz se ma shodit uvnitr driveru, tady jen preskoc
					continue;
				}
				
				if (hum >= 99.9) {
					hum = last_hum;
				} else
					last_hum = hum;

				// misto & %26  misto =  %3D pridat timestamp
				if (temp < 125.00) {
					send_data.send_data_hum = hum;
					send_data.send_data_temp = temp;		
//					xTaskCreate(vTaskSendDataToServer, "SEND TO SERVER", 8000, NULL, 1, NULL);	
							snprintf(buffer, sizeof(buffer), "Tem:%0.1fC", temp);
							display_text_utf8_scroll_overlay(layout->temp_scroll_y, buffer, 1, registry.scroll_speed, 4, display_clock_overlay_frame, NULL);
					//					ESP_LOGI(TAG, "teplota = %s\n", buffer);
							snprintf(buffer, sizeof(buffer), "Hum:%0.f%c", hum, '%');
						//					ESP_LOGI(TAG, "vlhkost = %s\n", buffer);
							display_text_utf8_scroll_overlay(layout->hum_scroll_y, buffer, 1, registry.scroll_speed, 4, display_clock_overlay_frame, NULL);
					xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first)); // nastaveni informace, ze se ma ukazat cely cas napoprve
#if CONFIG_DISPLAY_BACKEND_HUB75
					// Po scrollu hned vrat aktualni cas + bridge data a vynut refresh.
					time(&now);
					localtime_r(&now, &timeinfo);
					display_hour = display_get_hour(&timeinfo);
					display_clock_and_inverter(display_hour, timeinfo.tm_min, timeinfo.tm_sec);
					last_second = 255;
#endif
				}
			}
		}
		vTaskDelay(10);
	}
}

void print_my_ip_on_display(void) {
	char buf[80];
	char ssid[33];
	char mdns_host[MDNS_HOST_MAX_LEN + 1] = {0};
	const char *local_host = "display";
	bool sta_shown = false;
	if (mk_wifi_get_connected_ssid(ssid, sizeof(ssid)) == ESP_OK && ssid[0] != '\0') {
		snprintf(buf, sizeof(buf), "WiFi: %s", ssid);
		display_text_scroll(1, buf, 3, 3, 3);
		sta_shown = true;
	}

	if (registry.mdns_host[0] != '\0') {
		size_t in_len = strnlen(registry.mdns_host, sizeof(registry.mdns_host));
		size_t pos = 0;
		bool valid = true;
		for (size_t i = 0; i < in_len && pos + 1 < sizeof(mdns_host); ++i) {
			unsigned char c = (unsigned char)registry.mdns_host[i];
			if (isalnum(c) || c == '-') {
				mdns_host[pos++] = (char)tolower(c);
			} else {
				valid = false;
				break;
			}
		}
		mdns_host[pos] = '\0';
		if (valid && pos > 0 && mdns_host[0] != '-' && mdns_host[pos - 1] != '-') {
			local_host = mdns_host;
		}
	}

	esp_netif_ip_info_t ip_info;
	if (sta_shown && mk_netif_sta && esp_netif_get_ip_info(mk_netif_sta, &ip_info) == ESP_OK && ip_info.ip.addr != 0) {
		snprintf(buf, sizeof(buf), "Web: http://%s.local", local_host);
		display_text_scroll(1, buf, 3, 3, 3);
		snprintf(buf, sizeof(buf), "IP: " IPSTR, IP2STR(&ip_info.ip));
		display_text_scroll(1, buf, 3, 3, 3);
	}

	if (mk_wifi_is_setup_ap_active() && mk_netif_ap && esp_netif_get_ip_info(mk_netif_ap, &ip_info) == ESP_OK) {
		snprintf(buf, sizeof(buf), "SETUP WiFi: %s", mk_wifi_get_setup_ap_ssid());
		display_text_scroll(1, buf, 3, 3, 3);
		snprintf(buf, sizeof(buf), "PASS: %s", mk_wifi_get_setup_ap_pass());
		display_text_scroll(1, buf, 3, 3, 3);
		snprintf(buf, sizeof(buf), "WEB: http://" IPSTR, IP2STR(&ip_info.ip));
		display_text_scroll(1, buf, 3, 3, 3);
	}
}

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

#ifndef GIT_BRANCH
#define GIT_BRANCH "unknown" // fallback kdyz git neni k dispozici
#endif

void print_version(void) { printf("FW version: %s\n", APP_VERSION); }

static void vTaskDisplayBringup(void *arg) {
	(void)arg;
	const char *TAG = "display_bringup";
	ESP_LOGI(TAG, "bring-up loop started");

	display_clear();

#if defined(CONFIG_DISPLAY_BRINGUP_PATTERN_RGB_SQUARES_4X4) && CONFIG_DISPLAY_BRINGUP_PATTERN_RGB_SQUARES_4X4
	// RGB ctverce 4x4 po cele plose - kontrola zarovnani.
	for (int y = 0; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
		for (int x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
			int bx = x / 4;
			int by = y / 4;
			int sel = (bx + by) % 3;
			// 2=R, 4=G, 3=B (u HUB75 S3 backendu)
			uint8_t c = (sel == 0) ? 2U : (sel == 1) ? 4U : 3U;
			display_pixel(x, y, c);
		}
	}
	display_render();
	ESP_LOGI(TAG, "bring-up pattern: RGB squares 4x4");
#else
	for (int x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
		display_pixel(x, 0, 1);
		display_pixel(x, DISPLAY_VIEW_HEIGHT_PX - 1, 1);
	}

	for (int y = 0; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
		display_pixel(0, y, 1);
		display_pixel(DISPLAY_VIEW_WIDTH_PX - 1, y, 1);
	}

	for (int x = 0; x < DISPLAY_VIEW_WIDTH_PX; x += 2) {
		display_pixel(x, DISPLAY_VIEW_HEIGHT_PX / 2, 1);
	}

	display_time_anim_vertical(12, 34, 56);
	display_render();
	ESP_LOGI(TAG, "bring-up pattern: time frame 12:34:56");
#endif

	while (1) {
		vTaskDelay(pdMS_TO_TICKS(1000));
	}
}
/****************************************************************************************
 ************************  hlavni program    ********************************************
*************************************************************************************** */
void app_main(void) {
	const char *TAG = "main";
	strcpy(device_config.device_ver, fw_version_get());

#if CONFIG_DISPLAY_BRINGUP_MODE
	ESP_LOGW(TAG, "DISPLAY_BRINGUP_MODE active: display-only boot");
	display_init();
	ESP_LOGI(TAG, "build %s: %s | %s : %s", buildate, builtime,  fw_version_get(), GIT_BRANCH);
	vTaskDisplayBringup(NULL);
	while (1) {
		vTaskDelay(pdMS_TO_TICKS(1000));
	}
#endif
	
	/*vytvoreni status handle  */
	xEventStatusHandle = xEventGroupCreate();
	if (xEventStatusHandle == NULL)
		ESP_LOGE(TAG, "status handler nebyl vytvoren");
	else
		ESP_LOGI(TAG, "status handler byl vytvoren");

#if !CONFIG_DISPLAY_BRINGUP_MODE
	// spusteni kontroly stisku tlacitek
	xTaskCreate(vTaskSwitchControl, "READ SWITCH", 4000, NULL, 1, &read_switch);
#endif

	xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_end));

	/* inicializace display init */
	display_init();

	// vypsani verze do logu
	ESP_LOGI(TAG, "build %s: %s | %s : %s", buildate, builtime,  fw_version_get(), GIT_BRANCH);

	//	max7219_str_roll(1, (char*) builtime );
	display_clear();
	display_text(1, 1, (char *)device_config.device_ver);
	display_render();

	vTaskDelay(100);

	/* funkce stopek */
	//func_stopky();
	
	
	display_clear();
	display_text(0, 1, "wifi?");
	display_render();
	vTaskDelay(100);

	//	max7219_display_clear();
	//	max7219_send_display_buf();
	//	vTaskDelay(100);

	/* wifi conect  */
	// inicializace nvs
	my_nvs_init();

	// inicializace nvs flash
	nvs_flash_init();

	bool skip_sta = mk_wifi_should_skip_sta_after_crash();
	if (!skip_sta) {
		// spustei wifi init - nastaveni wifi
		mk_wifi_mark_sta_try_pending(true);
		mk_wifi_init(WIFI_MODE_STA, mk_got_ip_cb, mk_sta_disconnected_cb, NULL, NULL);
	}

	// Kdyz se STA nepripoji, prepneme se do cisteho setup AP rezimu.
	EventBits_t wifi_bits = xEventGroupWaitBits(xEventStatusHandle, uxSetFlag(flag_wifi_on), pdFALSE, pdFALSE, pdMS_TO_TICKS(1000));
	if (!(wifi_bits & uxSetFlag(flag_wifi_on))) {
		ESP_LOGW(TAG, "%s, starting setup AP", skip_sta ? "STA skipped after crash" : "STA WiFi timeout");
		if (mk_wifi_start_setup_ap() == ESP_OK) {
			s_setup_ap_mode = true;
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_wifi_on));
		} else {
			ESP_LOGE(TAG, "setup AP start failed");
		}
	} else {
		mk_wifi_mark_sta_try_pending(false);
	}

	/**********************************************	*
	 *	spiffs inicializace souborovy  oddil. 		*
	 *	webove stranky 								*
	 *	config.ini      							*
	 ***********************************************	*/
	spiffs_init();

	/* konfigurace - kontrola config.ini, vytvoreni/nacteni */
	config_init();
	mk_mdns_apply_hostname_from_registry();
	mk_apply_timezone_from_registry();
	events_refresh_today();
	alarm_init();

	// >>> FS OTA: zpracuj flag nastaveny po FW OTA
	uint8_t need = check_fs_ota_flag();

	if (need) {
			display_text_scroll(1, "update web site", 2, 30, 4);
		xTaskCreatePinnedToCore(vTaskFsUpdate, "FS_OTA", 12288, NULL, 5, NULL, tskNO_AFFINITY);

		// a tady uz nic nepoustej (web server apod.), cekej na restart
		vTaskDelay(portMAX_DELAY);
	}

	/**************************************************	*
	 *	start web serveru								*
	 *	nastaveni ruznych routovani odkazu z frontendu	*
	 ***************************************************	*/
	web_server_start();

	/* inicializace teplotniho a tlakoveho sensoru	*/
	hdc1080_init();

	display_clear();

	//	max7219_str_utf8_roll(1, "příliš žluťoučký kůň úpěl ďábelské ódy", 1, 100, 4);
	//	vTaskDelay(200);

	/* Ambient read je pro HUB75 variantu zatim vypnute.
	 * Puvodni ADC pin kolidoval s adresovou linkou panelu a novy ADC pin jeste neni zvoleny.
	 */
	// adc_cont_init();
	// xTaskCreate(vTaskLightReadContinual, "read ambient", 5000, NULL, 2, &light_read);
	xTaskCreate(vTasklightReadOneShot, "read ambient", 3000, NULL, 2, &light_read);

	// ukaze na displeji sitove udaje (STA nebo setup AP)
	print_my_ip_on_display();

	/* spousti task na vypisovani casu a datumu  */
	xTaskCreate(vTaskTime_print, "tisk casu", 8096, NULL, 2, &time_print);
	// cJSON a sitove volani potrebuji vic stacku, aby task nepadal pri cisteni stromu.
	xTaskCreate(vTaskInverterPoll, "INVERTER_POLL", 8192, NULL, 1, NULL);

	uint32_t starystatus = uxFlagStatus.Status_flags;
	// Zvysujeme buffer kvuli delsim labelum budiku s UTF-8 diakritikou.
	char buffer[ALARM_LABEL_MAX + 32], buffer_out[33];
	const display_layout_t *layout = display_layout_get();
	bool alarm_ui_active = false;
	int64_t alarm_banner_last_us = 0;

	if (!s_setup_ap_mode) {
		xEventGroupWaitBits(xEventStatusHandle, uxSetFlag(flag_wifi_on), pdFALSE, pdFALSE, portMAX_DELAY);
	}

	// Zakazano: neodesilat data ani se neprihlasovat na panel.esphodiny.eu.
	// Pokud to bude nekdy potreba vratit, staci znovu povolit tyto tasky.
//	xTaskCreate(vTaskCommunicationInit,
//	    "COM_INIT_TASK",
//	    10240, // 10 kB stack (většinou stačí i pro mbedtls)
//	    NULL,
//	    5,	   // priorita – vyšší než idle, ale nižší než logger
//	    NULL); // jádro 1 (nebo -1 pro libovolné)
	    
//	xTaskCreate(vTaskSendDataToServer, "SEND TO SERVER", 8000, NULL, 1, NULL);
	
	ESP_LOGI("OTA", "fw name: %s", OTA_FW_NAME);

	while (true) {
		if (alarm_is_ringing() || alarm_is_test_playing()) {
			int64_t now_us = esp_timer_get_time();
			bool alarm_test_active = alarm_is_test_playing() && !alarm_is_ringing();
			if (!alarm_ui_active) {
				alarm_ui_active = true;
				alarm_banner_last_us = 0;
				xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_time_on));
			}
			if ((now_us - alarm_banner_last_us) > 3000000) {
				uint8_t ah = 0, am = 0;
				char alarm_label[ALARM_LABEL_MAX] = {0};
				if (alarm_test_active) {
					snprintf(buffer, sizeof(buffer), "BUDIK TEST");
				} else {
					alarm_get_active_label(alarm_label, sizeof(alarm_label));
					if (alarm_get_active_time(&ah, &am) == ESP_OK) {
						if (alarm_label[0] != '\0') {
							snprintf(buffer, sizeof(buffer), "BUDIK %02u:%02u %s", (unsigned)ah, (unsigned)am, alarm_label);
						} else {
							snprintf(buffer, sizeof(buffer), "BUDIK %02u:%02u", (unsigned)ah, (unsigned)am);
						}
					} else {
						if (alarm_label[0] != '\0') {
							snprintf(buffer, sizeof(buffer), "BUDIK %s", alarm_label);
						} else {
							snprintf(buffer, sizeof(buffer), "BUDIK");
						}
					}
				}
					display_text_utf8_scroll(layout->alarm_banner_y, buffer, 1, 50, 3);
				alarm_banner_last_us = now_us;
			}

			EventBits_t bits = xEventGroupGetBits(xEventStatusHandle);
			if (bits & (uxSetFlag(flag_switch_1_1s) | uxSetFlag(flag_switch_2_1s) | uxSetFlag(flag_switch_1_5s) | uxSetFlag(flag_switch_2_5s))) {
				alarm_request_stop();
				alarm_request_test_stop();
				xEventGroupClearBits(xEventStatusHandle,
				    uxSetFlag(flag_switch_1_1s) | uxSetFlag(flag_switch_2_1s) | uxSetFlag(flag_switch_1_5s) | uxSetFlag(flag_switch_2_5s));
			}
		} else if (alarm_ui_active) {
			alarm_ui_active = false;
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_on) | uxSetFlag(flag_time_first));
		}

		/*
		 * cekani na stisk tglacitek
		 */
		if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_1_5s)) {
			ESP_LOGE(TAG, "********  SW1_ON  *********");
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_1_5s) | uxSetFlag(flag_time_on));
			xTaskCreate(vTaskRunOta, "run ota", 20000, NULL, 5, &ota_handle);
		}

		/* zjisteni OTP a poslani na displej   */
		if (xEventGroupGetBits(xEventStatusHandle) & uxSetFlag(flag_switch_2_5s)) {
			ESP_LOGE(TAG, "********  SW2_ON  *********");
			xEventGroupClearBits(xEventStatusHandle, uxSetFlag(flag_switch_2_5s) | uxSetFlag(flag_time_on));
			struct timeval tv_now;
			gettimeofday(&tv_now, NULL); // Získání aktuálního času
			sprintf(buffer, "&timestamp=%lli", tv_now.tv_sec);
			printf("buffer otp in = %s\n", buffer);
			memset(buffer_out, 0, sizeof(buffer_out));
			http_post(ESP_VIPRO_OTP, device_config.device_key, device_config.device_name, buffer, buffer_out);
			display_clear();
			uint32_t num = (uint32_t)strtoul(buffer_out, NULL, 10);
			uint8_t sub_x = DISPLAY_VIEW_WIDTH_PX;
			for (uint8_t pozice = 1; pozice < 7; pozice++) {
				uint8_t posic_num = num % 10;
				if (pozice == 4) sub_x--;
				display_char4x8(sub_x - (pozice * 5), 0, posic_num);
				num /= 10;
			}
			display_render();
			vTaskDelay(1000);
			display_clear();
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_on));
			xEventGroupSetBits(xEventStatusHandle, uxSetFlag(flag_time_first));
		}

		if (starystatus != uxFlagStatus.Status_flags) {
			starystatus = uxFlagStatus.Status_flags;
			itoa(uxFlagStatus.Status_flags, buffer, 2);
			ESP_LOGI(TAG, "uxFlagStatus = %s\n", buffer);
		}

		//		if (xEventGroupGetBits(xEventStatusHandle) & (uxSetFlag(flag_wifi_on) | uxSetFlag(flag_sntp_ok))){
		//			const uint8_t counter = 0;
		//
		//			http_post(HTTPS_DATA_SERVER, "toto je prvni zakodovana zprava");
		//			vTaskDelay(1000);
		//		}
		//		float hum, temp;
		//		hdc1080_read_both(&temp, &hum);
		//		printf("teplota = %0.2f vlhkost = %0.2f\n", temp, hum);
		vTaskDelay(100);
	}
}
