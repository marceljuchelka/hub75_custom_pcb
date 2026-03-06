#include "ALARM.h"

#include "COMMAND.h"
#include "alarm_types.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "CONFIG.h"
#include "esp_timer.h"

#include <cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ALARMS_FILE_PATH SPIFFS_BASE_PATH "/alarms.json"
#define MELODIES_FILE_PATH SPIFFS_BASE_PATH "/melodies.json"
#define ALARM_RING_MAX_MS 120000U
#define SAME_TONE_GAP_MS 10U
#define MELODY_BPM_DEFAULT 120U
#define MELODY_BPM_MIN 30U
#define MELODY_BPM_MAX 600U

static const char *TAG = "ALARM";
extern const uint8_t _binary_melodies_def_json_start[] asm("_binary_melodies_def_json_start");
extern const uint8_t _binary_melodies_def_json_end[] asm("_binary_melodies_def_json_end");
extern REGISTRY_T registry;

static void *alarm_alloc_pref_psram(size_t size) {
    void *p = NULL;
#if defined(CONFIG_SPIRAM) && CONFIG_SPIRAM
    p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
    if (!p) p = malloc(size);
    return p;
}

static alarm_item_t s_alarms[ALARM_MAX_ITEMS];
static melody_item_t s_melodies[MELODY_MAX_ITEMS];
static uint8_t s_alarm_count;
static uint8_t s_melody_count;
static uint8_t s_alarm_volume_pct = 50;
static uint32_t s_last_fired_minute[ALARM_MAX_ITEMS];
static SemaphoreHandle_t s_alarm_mutex;
static TaskHandle_t s_play_task;
static volatile bool s_play_stop_request;
static volatile bool s_alarm_ringing;
static volatile bool s_alarm_stop_request;
static volatile uint8_t s_alarm_active_hh;
static volatile uint8_t s_alarm_active_mm;
static char s_alarm_active_label[ALARM_LABEL_MAX];

static uint16_t alarm_volume_to_duty(uint8_t volume_pct) {
    // Piezo je subjektivne nelinearni; pouzijeme kvadratickou krivku
    // a strop na 50 % PWM, aby zvuk nebyl "ricici".
    const uint16_t duty_cap = 512; // ~50 % z 10-bit (0..1023)
    uint32_t x = (uint32_t)volume_pct;
    uint32_t duty = (duty_cap * x * x) / (100U * 100U);
    if (duty > duty_cap) duty = duty_cap;
    return (uint16_t)duty;
}

static int find_alarm_idx_by_id(int id) {
    for (uint8_t i = 0; i < s_alarm_count; ++i) {
        if (s_alarms[i].id == id) return (int)i;
    }
    return -1;
}

static int find_melody_idx_by_id(int id) {
    for (uint8_t i = 0; i < s_melody_count; ++i) {
        if (s_melodies[i].id == id) return (int)i;
    }
    return -1;
}

static int next_alarm_id(void) {
    int max_id = 0;
    for (uint8_t i = 0; i < s_alarm_count; ++i) {
        if (s_alarms[i].id > max_id) max_id = s_alarms[i].id;
    }
    return max_id + 1;
}

static int next_melody_id(void) {
    int max_id = 0;
    for (uint8_t i = 0; i < s_melody_count; ++i) {
        if (s_melodies[i].id > max_id) max_id = s_melodies[i].id;
    }
    return max_id + 1;
}

static uint8_t apply_ramp_scale(uint8_t volume_pct, bool ramp_enabled, uint32_t elapsed_ms) {
    if (!ramp_enabled) return volume_pct;
    if (elapsed_ms >= 30000U) return volume_pct;
    return (uint8_t)(((uint32_t)volume_pct * elapsed_ms) / 30000U);
}

static uint16_t clamp_melody_bpm(int bpm) {
    if (bpm < (int)MELODY_BPM_MIN) return MELODY_BPM_MIN;
    if (bpm > (int)MELODY_BPM_MAX) return MELODY_BPM_MAX;
    return (uint16_t)bpm;
}

static int scale_duration_by_bpm(int dur_ms, uint16_t bpm) {
    if (dur_ms <= 0) return 0;
    // Pattern je uz ulozen v absolutnich ms (composer i API),
    // proto tu nedelame dalsi prepocet podle BPM.
    (void)bpm;
    int scaled = dur_ms;
    if (scaled < 10) scaled = 10;
    return scaled;
}

static esp_err_t save_alarms_file(void) {
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_CreateArray();
    if (!root || !arr) {
        if (root) cJSON_Delete(root);
        if (arr) cJSON_Delete(arr);
        return ESP_ERR_NO_MEM;
    }

    cJSON_AddItemToObject(root, "alarms", arr);
    cJSON_AddNumberToObject(root, "volume_pct", s_alarm_volume_pct);
    for (uint8_t i = 0; i < s_alarm_count; ++i) {
        cJSON *it = cJSON_CreateObject();
        if (!it) continue;
        cJSON_AddNumberToObject(it, "id", s_alarms[i].id);
        cJSON_AddBoolToObject(it, "enabled", s_alarms[i].enabled);
        cJSON_AddNumberToObject(it, "hh", s_alarms[i].hh);
        cJSON_AddNumberToObject(it, "mm", s_alarms[i].mm);
        cJSON_AddNumberToObject(it, "repeat_mask", s_alarms[i].repeat_mask);
        cJSON_AddNumberToObject(it, "melody_id", s_alarms[i].melody_id);
        cJSON_AddBoolToObject(it, "ramp_20s", s_alarms[i].ramp_enabled);
        cJSON_AddStringToObject(it, "label", s_alarms[i].label);
        cJSON_AddItemToArray(arr, it);
    }

    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return ESP_ERR_NO_MEM;

    FILE *f = fopen(ALARMS_FILE_PATH, "w");
    if (!f) {
        free(json);
        return ESP_FAIL;
    }
    fwrite(json, 1, strlen(json), f);
    fclose(f);
    free(json);
    return ESP_OK;
}

static esp_err_t save_melodies_file(void) {
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_CreateArray();
    if (!root || !arr) {
        if (root) cJSON_Delete(root);
        if (arr) cJSON_Delete(arr);
        return ESP_ERR_NO_MEM;
    }

    cJSON_AddItemToObject(root, "melodies", arr);
    for (uint8_t i = 0; i < s_melody_count; ++i) {
        cJSON *it = cJSON_CreateObject();
        if (!it) continue;
        cJSON_AddNumberToObject(it, "id", s_melodies[i].id);
        cJSON_AddStringToObject(it, "name", s_melodies[i].name);
        cJSON_AddNumberToObject(it, "bpm", s_melodies[i].bpm);
        cJSON_AddStringToObject(it, "pattern", s_melodies[i].pattern);
        cJSON_AddItemToArray(arr, it);
    }

    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return ESP_ERR_NO_MEM;

    FILE *f = fopen(MELODIES_FILE_PATH, "w");
    if (!f) {
        free(json);
        return ESP_FAIL;
    }
    fwrite(json, 1, strlen(json), f);
    fclose(f);
    free(json);
    return ESP_OK;
}

static void ensure_default_melody(void) {
    if (s_melody_count > 0) return;
    s_melody_count = 1;
    s_melodies[0].id = 1;
    snprintf(s_melodies[0].name, sizeof(s_melodies[0].name), "Default");
    s_melodies[0].bpm = MELODY_BPM_DEFAULT;
    snprintf(s_melodies[0].pattern, sizeof(s_melodies[0].pattern), "2200:250,0:120,2200:250,0:120,2200:350");
}

static void load_alarms_from_fs(void) {
    s_alarm_count = 0;
    s_alarm_volume_pct = 50;
    FILE *f = fopen(ALARMS_FILE_PATH, "r");
    if (!f) {
        ESP_LOGI(TAG, "alarms.json not found, creating default");
        save_alarms_file();
        return;
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len <= 0 || len > 8192) {
        fclose(f);
        return;
    }

    char *buf = (char *)alarm_alloc_pref_psram((size_t)len + 1);
    if (!buf) {
        fclose(f);
        return;
    }
    fread(buf, 1, (size_t)len, f);
    fclose(f);
    buf[len] = '\0';

    cJSON *root = cJSON_Parse(buf);
    free(buf);
    if (!root) return;
    cJSON *arr = cJSON_GetObjectItem(root, "alarms");
    cJSON *vol = cJSON_GetObjectItem(root, "volume_pct");
    if (cJSON_IsNumber(vol)) {
        int v = vol->valueint;
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        s_alarm_volume_pct = (uint8_t)v;
    }
    piezo_set_idle_level(registry.piezo_idle_high != 0);
    if (!cJSON_IsArray(arr)) {
        cJSON_Delete(root);
        return;
    }

    cJSON *it = NULL;
    cJSON_ArrayForEach(it, arr) {
        if (s_alarm_count >= ALARM_MAX_ITEMS) break;
        cJSON *id = cJSON_GetObjectItem(it, "id");
        cJSON *enabled = cJSON_GetObjectItem(it, "enabled");
        cJSON *hh = cJSON_GetObjectItem(it, "hh");
        cJSON *mm = cJSON_GetObjectItem(it, "mm");
        cJSON *repeat = cJSON_GetObjectItem(it, "repeat_mask");
        cJSON *melody = cJSON_GetObjectItem(it, "melody_id");
        cJSON *ramp = cJSON_GetObjectItem(it, "ramp_20s");
        cJSON *label = cJSON_GetObjectItem(it, "label");
        if (!cJSON_IsNumber(id) || !cJSON_IsBool(enabled) || !cJSON_IsNumber(hh) || !cJSON_IsNumber(mm) ||
            !cJSON_IsNumber(repeat) || !cJSON_IsNumber(melody)) {
            continue;
        }
        alarm_item_t *a = &s_alarms[s_alarm_count++];
        a->id = id->valueint;
        a->enabled = cJSON_IsTrue(enabled);
        a->hh = (uint8_t)hh->valueint;
        a->mm = (uint8_t)mm->valueint;
        a->repeat_mask = (uint8_t)repeat->valueint;
        a->melody_id = melody->valueint;
        a->ramp_enabled = cJSON_IsBool(ramp) ? cJSON_IsTrue(ramp) : false;
        snprintf(a->label, sizeof(a->label), "%s", cJSON_IsString(label) && label->valuestring ? label->valuestring : "");
    }
    cJSON_Delete(root);
}

static void load_melodies_from_fs(void) {
    s_melody_count = 0;
    bool needs_save = false;

    // 1) preferuj uzivatelsky soubor
    FILE *f = fopen(MELODIES_FILE_PATH, "r");
    if (f) {
        fseek(f, 0, SEEK_END);
        long len = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (len > 0 && len <= 131072) {
            char *buf = (char *)alarm_alloc_pref_psram((size_t)len + 1);
            if (buf) {
                fread(buf, 1, (size_t)len, f);
                buf[len] = '\0';
                cJSON *root = cJSON_Parse(buf);
                free(buf);
                if (root) {
                    cJSON *arr = cJSON_GetObjectItem(root, "melodies");
                    if (cJSON_IsArray(arr)) {
                        cJSON *it = NULL;
                        cJSON_ArrayForEach(it, arr) {
                            if (s_melody_count >= MELODY_MAX_ITEMS) break;
                            cJSON *id = cJSON_GetObjectItem(it, "id");
                            cJSON *name = cJSON_GetObjectItem(it, "name");
                            cJSON *bpm = cJSON_GetObjectItem(it, "bpm");
                            cJSON *pattern = cJSON_GetObjectItem(it, "pattern");
                            if (!cJSON_IsNumber(id) || !cJSON_IsString(name) || !cJSON_IsString(pattern)) continue;
                            melody_item_t *m = &s_melodies[s_melody_count++];
                            m->id = id->valueint;
                            snprintf(m->name, sizeof(m->name), "%s", name->valuestring);
                            m->bpm = cJSON_IsNumber(bpm) ? clamp_melody_bpm(bpm->valueint) : MELODY_BPM_DEFAULT;
                            snprintf(m->pattern, sizeof(m->pattern), "%s", pattern->valuestring);
                        }
                    }
                    cJSON_Delete(root);
                }
            }
        }
        fclose(f);
    }

    if (s_melody_count > 0) return;

    // 2) fallback na default melodie vestavene do komponenty ALARM
    ESP_LOGW(TAG, "melodies.json missing/invalid, trying embedded melodies_def.json");
    size_t def_len = (size_t)(_binary_melodies_def_json_end - _binary_melodies_def_json_start);
    if (def_len > 0 && def_len <= 131072) {
        char *buf = (char *)alarm_alloc_pref_psram(def_len + 1);
        if (buf) {
            memcpy(buf, _binary_melodies_def_json_start, def_len);
            buf[def_len] = '\0';
            cJSON *root = cJSON_Parse(buf);
            free(buf);
            if (root) {
                cJSON *arr = cJSON_GetObjectItem(root, "melodies");
                if (cJSON_IsArray(arr)) {
                    cJSON *it = NULL;
                    cJSON_ArrayForEach(it, arr) {
                        if (s_melody_count >= MELODY_MAX_ITEMS) break;
                        cJSON *id = cJSON_GetObjectItem(it, "id");
                        cJSON *name = cJSON_GetObjectItem(it, "name");
                        cJSON *bpm = cJSON_GetObjectItem(it, "bpm");
                        cJSON *pattern = cJSON_GetObjectItem(it, "pattern");
                        if (!cJSON_IsNumber(id) || !cJSON_IsString(name) || !cJSON_IsString(pattern)) continue;
                        melody_item_t *m = &s_melodies[s_melody_count++];
                        m->id = id->valueint;
                        snprintf(m->name, sizeof(m->name), "%s", name->valuestring);
                        m->bpm = cJSON_IsNumber(bpm) ? clamp_melody_bpm(bpm->valueint) : MELODY_BPM_DEFAULT;
                        snprintf(m->pattern, sizeof(m->pattern), "%s", pattern->valuestring);
                    }
                }
                cJSON_Delete(root);
            }
        }
    }

    if (s_melody_count == 0) {
        // 3) posledni fallback natvrdo
        ensure_default_melody();
    }
    needs_save = true;

    if (needs_save && save_melodies_file() != ESP_OK) {
        ESP_LOGE(TAG, "failed to write melodies.json from defaults");
    }
}

static void alarm_scheduler_task(void *arg) {
    (void)arg;
    while (1) {
        time_t now = 0;
        struct tm tm_now = {0};
        time(&now);
        localtime_r(&now, &tm_now);

        if (tm_now.tm_year >= (2024 - 1900)) {
            uint32_t minute_key = (uint32_t)(now / 60);
            uint8_t wday_bit = (uint8_t)(1U << (tm_now.tm_wday & 0x07));

            xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
            for (uint8_t i = 0; i < s_alarm_count; ++i) {
                alarm_item_t *a = &s_alarms[i];
                if (!a->enabled) continue;
                if ((a->repeat_mask & wday_bit) == 0) continue;
                if (a->hh != (uint8_t)tm_now.tm_hour || a->mm != (uint8_t)tm_now.tm_min) continue;
                if (s_last_fired_minute[i] == minute_key) continue;

                s_last_fired_minute[i] = minute_key;
                int alarm_id = a->id;
                int melody_id = a->melody_id;
                bool ramp_enabled = a->ramp_enabled;
                uint8_t ring_hh = a->hh;
                uint8_t ring_mm = a->mm;
                char ring_label[ALARM_LABEL_MAX];
                char pattern[MELODY_PATTERN_MAX];
                uint16_t melody_bpm = MELODY_BPM_DEFAULT;
                snprintf(ring_label, sizeof(ring_label), "%s", a->label);
                pattern[0] = '\0';
                int midx = find_melody_idx_by_id(melody_id);
                if (midx < 0 && s_melody_count > 0) midx = 0;
                if (midx >= 0) {
                    snprintf(pattern, sizeof(pattern), "%s", s_melodies[midx].pattern);
                    melody_bpm = clamp_melody_bpm(s_melodies[midx].bpm);
                }
                xSemaphoreGive(s_alarm_mutex);

                ESP_LOGI(TAG, "Alarm triggered: id=%d melody=%d", alarm_id, melody_id);
                s_alarm_active_hh = ring_hh;
                s_alarm_active_mm = ring_mm;
                snprintf(s_alarm_active_label, sizeof(s_alarm_active_label), "%s", ring_label);
                s_alarm_stop_request = false;
                s_alarm_ringing = true;
                if (pattern[0] != '\0') {
                    // Opakuj melodii do vypnuti nebo max 2 minuty.
                    const int64_t ring_start_us = esp_timer_get_time();
                    while (!s_alarm_stop_request) {
                        uint32_t elapsed_ms = (uint32_t)((esp_timer_get_time() - ring_start_us) / 1000ULL);
                        if (elapsed_ms >= ALARM_RING_MAX_MS) break;
                        char playbuf[MELODY_PATTERN_MAX];
                        snprintf(playbuf, sizeof(playbuf), "%s", pattern);
                        char *saveptr = NULL;
                        char *tok = strtok_r(playbuf, ",", &saveptr);
                        int prev_freq = -1;
                        while (tok) {
                            elapsed_ms = (uint32_t)((esp_timer_get_time() - ring_start_us) / 1000ULL);
                            if (s_alarm_stop_request || elapsed_ms >= ALARM_RING_MAX_MS) break;
                            int freq = 0;
                            int dur = 0;
                            if (sscanf(tok, "%d:%d", &freq, &dur) == 2 && dur > 0) {
                                int play_dur = scale_duration_by_bpm(dur, melody_bpm);
                                if (freq > 0) {
                                    if (prev_freq == freq && play_dur > (int)SAME_TONE_GAP_MS) {
                                        vTaskDelay(pdMS_TO_TICKS(SAME_TONE_GAP_MS));
                                        play_dur -= (int)SAME_TONE_GAP_MS;
                                    }
                                    if (!ramp_enabled) {
                                        // Bez rampy hraj ton souvisle; opakovane kratke rezy
                                        // delaji slysitelne rusive prerusovani.
                                        uint8_t volume_pct = alarm_get_volume_percent();
                                        uint16_t duty_max = alarm_volume_to_duty(volume_pct);
                                        piezo_sound_envelope((uint32_t)freq, 0, (uint32_t)play_dur, 0, duty_max);
                                    } else {
                                        int remaining = play_dur;
                                        while (remaining > 0) {
                                            elapsed_ms = (uint32_t)((esp_timer_get_time() - ring_start_us) / 1000ULL);
                                            if (s_alarm_stop_request || elapsed_ms >= ALARM_RING_MAX_MS) break;
                                            int slice = (remaining > 80) ? 80 : remaining;
                                            uint8_t volume_pct = alarm_get_volume_percent();
                                            uint8_t scaled = apply_ramp_scale(volume_pct, ramp_enabled, elapsed_ms);
                                            uint16_t duty_max = alarm_volume_to_duty(scaled);
                                            piezo_sound_envelope((uint32_t)freq, 0, (uint32_t)slice, 0, duty_max);
                                            remaining -= slice;
                                        }
                                    }
                                    prev_freq = freq;
                                } else {
                                    vTaskDelay(pdMS_TO_TICKS((uint32_t)play_dur));
                                    prev_freq = -1;
                                }
                            }
                            tok = strtok_r(NULL, ",", &saveptr);
                        }
                        elapsed_ms = (uint32_t)((esp_timer_get_time() - ring_start_us) / 1000ULL);
                        if (!s_alarm_stop_request && elapsed_ms < ALARM_RING_MAX_MS) {
                            // Kratka mezera mezi opakovanim patternu:
                            // 120 ms bylo u dlouhych tonu slysitelne rusive.
                            vTaskDelay(pdMS_TO_TICKS(10));
                        }
                    }
                }
                s_alarm_ringing = false;
                s_alarm_stop_request = false;
                s_alarm_active_label[0] = '\0';

                xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
            }
            xSemaphoreGive(s_alarm_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

esp_err_t alarm_init(void) {
    if (!s_alarm_mutex) {
        s_alarm_mutex = xSemaphoreCreateMutex();
        if (!s_alarm_mutex) return ESP_ERR_NO_MEM;
    }
    memset(s_last_fired_minute, 0, sizeof(s_last_fired_minute));
    s_alarm_active_label[0] = '\0';
    s_play_stop_request = false;
    piezo_sound_init();

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    load_melodies_from_fs();
    load_alarms_from_fs();
    xSemaphoreGive(s_alarm_mutex);

    static bool scheduler_started = false;
    if (!scheduler_started) {
        xTaskCreate(alarm_scheduler_task, "alarm_sched", 6144, NULL, 2, NULL);
        scheduler_started = true;
    }
    return ESP_OK;
}

esp_err_t alarm_get_alarms_json(char *out, size_t out_len) {
    if (!out || out_len == 0) return ESP_ERR_INVALID_ARG;
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_CreateArray();
    if (!root || !arr) {
        if (root) cJSON_Delete(root);
        if (arr) cJSON_Delete(arr);
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(root, "ok", true);
    cJSON_AddItemToObject(root, "alarms", arr);

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    for (uint8_t i = 0; i < s_alarm_count; ++i) {
        cJSON *it = cJSON_CreateObject();
        if (!it) continue;
        cJSON_AddNumberToObject(it, "id", s_alarms[i].id);
        cJSON_AddBoolToObject(it, "enabled", s_alarms[i].enabled);
        cJSON_AddNumberToObject(it, "hh", s_alarms[i].hh);
        cJSON_AddNumberToObject(it, "mm", s_alarms[i].mm);
        cJSON_AddNumberToObject(it, "repeat_mask", s_alarms[i].repeat_mask);
        cJSON_AddNumberToObject(it, "melody_id", s_alarms[i].melody_id);
        cJSON_AddBoolToObject(it, "ramp_20s", s_alarms[i].ramp_enabled);
        cJSON_AddStringToObject(it, "label", s_alarms[i].label);
        cJSON_AddItemToArray(arr, it);
    }
    xSemaphoreGive(s_alarm_mutex);

    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return ESP_ERR_NO_MEM;
    snprintf(out, out_len, "%s", json);
    free(json);
    return ESP_OK;
}

esp_err_t alarm_get_melodies_json(char *out, size_t out_len) {
    if (!out || out_len == 0) return ESP_ERR_INVALID_ARG;
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_CreateArray();
    if (!root || !arr) {
        if (root) cJSON_Delete(root);
        if (arr) cJSON_Delete(arr);
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(root, "ok", true);
    cJSON_AddItemToObject(root, "melodies", arr);

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    for (uint8_t i = 0; i < s_melody_count; ++i) {
        cJSON *it = cJSON_CreateObject();
        if (!it) continue;
        cJSON_AddNumberToObject(it, "id", s_melodies[i].id);
        cJSON_AddStringToObject(it, "name", s_melodies[i].name);
        cJSON_AddNumberToObject(it, "bpm", s_melodies[i].bpm);
        cJSON_AddStringToObject(it, "pattern", s_melodies[i].pattern);
        cJSON_AddItemToArray(arr, it);
    }
    xSemaphoreGive(s_alarm_mutex);

    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return ESP_ERR_NO_MEM;
    snprintf(out, out_len, "%s", json);
    free(json);
    return ESP_OK;
}

esp_err_t alarm_upsert_alarm_from_json(const char *json) {
    if (!json) return ESP_ERR_INVALID_ARG;
    cJSON *root = cJSON_Parse(json);
    if (!root) return ESP_ERR_INVALID_ARG;
    cJSON *id = cJSON_GetObjectItem(root, "id");
    cJSON *enabled = cJSON_GetObjectItem(root, "enabled");
    cJSON *hh = cJSON_GetObjectItem(root, "hh");
    cJSON *mm = cJSON_GetObjectItem(root, "mm");
    cJSON *repeat = cJSON_GetObjectItem(root, "repeat_mask");
    cJSON *melody = cJSON_GetObjectItem(root, "melody_id");
    cJSON *ramp = cJSON_GetObjectItem(root, "ramp_20s");
    cJSON *label = cJSON_GetObjectItem(root, "label");
    if (!cJSON_IsBool(enabled) || !cJSON_IsNumber(hh) || !cJSON_IsNumber(mm) || !cJSON_IsNumber(repeat) ||
        !cJSON_IsNumber(melody)) {
        cJSON_Delete(root);
        return ESP_ERR_INVALID_ARG;
    }

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    int idx = -1;
    if (cJSON_IsNumber(id)) idx = find_alarm_idx_by_id(id->valueint);
    if (idx < 0) {
        if (s_alarm_count >= ALARM_MAX_ITEMS) {
            xSemaphoreGive(s_alarm_mutex);
            cJSON_Delete(root);
            return ESP_ERR_NO_MEM;
        }
        idx = s_alarm_count++;
        memset(&s_alarms[idx], 0, sizeof(s_alarms[idx]));
        s_alarms[idx].id = next_alarm_id();
    }

    s_alarms[idx].enabled = cJSON_IsTrue(enabled);
    s_alarms[idx].hh = (uint8_t)hh->valueint;
    s_alarms[idx].mm = (uint8_t)mm->valueint;
    s_alarms[idx].repeat_mask = (uint8_t)repeat->valueint;
    s_alarms[idx].melody_id = melody->valueint;
    s_alarms[idx].ramp_enabled = cJSON_IsBool(ramp) ? cJSON_IsTrue(ramp) : false;
    snprintf(s_alarms[idx].label, sizeof(s_alarms[idx].label), "%s",
             cJSON_IsString(label) && label->valuestring ? label->valuestring : "");

    esp_err_t rc = save_alarms_file();
    xSemaphoreGive(s_alarm_mutex);
    cJSON_Delete(root);
    return rc;
}

esp_err_t alarm_delete_alarm(int id) {
    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    int idx = find_alarm_idx_by_id(id);
    if (idx < 0) {
        xSemaphoreGive(s_alarm_mutex);
        return ESP_ERR_NOT_FOUND;
    }
    for (uint8_t i = (uint8_t)idx; i + 1 < s_alarm_count; ++i) {
        s_alarms[i] = s_alarms[i + 1];
        s_last_fired_minute[i] = s_last_fired_minute[i + 1];
    }
    s_alarm_count--;
    esp_err_t rc = save_alarms_file();
    xSemaphoreGive(s_alarm_mutex);
    return rc;
}

esp_err_t alarm_upsert_melody_from_json(const char *json) {
    if (!json) return ESP_ERR_INVALID_ARG;
    cJSON *root = cJSON_Parse(json);
    if (!root) return ESP_ERR_INVALID_ARG;
    cJSON *id = cJSON_GetObjectItem(root, "id");
    cJSON *name = cJSON_GetObjectItem(root, "name");
    cJSON *bpm = cJSON_GetObjectItem(root, "bpm");
    cJSON *pattern = cJSON_GetObjectItem(root, "pattern");
    if (!cJSON_IsString(name) || !cJSON_IsString(pattern)) {
        cJSON_Delete(root);
        return ESP_ERR_INVALID_ARG;
    }

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    int idx = -1;
    if (cJSON_IsNumber(id)) idx = find_melody_idx_by_id(id->valueint);
    bool existed = (idx >= 0);
    if (idx < 0) {
        if (s_melody_count >= MELODY_MAX_ITEMS) {
            xSemaphoreGive(s_alarm_mutex);
            cJSON_Delete(root);
            return ESP_ERR_NO_MEM;
        }
        idx = s_melody_count++;
        memset(&s_melodies[idx], 0, sizeof(s_melodies[idx]));
        s_melodies[idx].id = next_melody_id();
        s_melodies[idx].bpm = MELODY_BPM_DEFAULT;
    }
    snprintf(s_melodies[idx].name, sizeof(s_melodies[idx].name), "%s", name->valuestring);
    if (cJSON_IsNumber(bpm)) {
        s_melodies[idx].bpm = clamp_melody_bpm(bpm->valueint);
    } else if (!existed || s_melodies[idx].bpm == 0) {
        s_melodies[idx].bpm = MELODY_BPM_DEFAULT;
    }
    snprintf(s_melodies[idx].pattern, sizeof(s_melodies[idx].pattern), "%s", pattern->valuestring);
    esp_err_t rc = save_melodies_file();
    xSemaphoreGive(s_alarm_mutex);
    cJSON_Delete(root);
    return rc;
}

esp_err_t alarm_delete_melody(int id) {
    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    int idx = find_melody_idx_by_id(id);
    if (idx < 0) {
        xSemaphoreGive(s_alarm_mutex);
        return ESP_ERR_NOT_FOUND;
    }
    for (uint8_t i = (uint8_t)idx; i + 1 < s_melody_count; ++i) {
        s_melodies[i] = s_melodies[i + 1];
    }
    s_melody_count--;
    if (s_melody_count == 0) ensure_default_melody();
    esp_err_t rc = save_melodies_file();
    xSemaphoreGive(s_alarm_mutex);
    return rc;
}

esp_err_t alarm_reload_melodies(void) {
    if (!s_alarm_mutex) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    load_melodies_from_fs();
    xSemaphoreGive(s_alarm_mutex);
    return ESP_OK;
}

static bool delay_with_optional_stop(uint32_t delay_ms, bool allow_stop) {
    uint32_t remaining = delay_ms;
    while (remaining > 0) {
        if (allow_stop && s_play_stop_request) return true;
        uint32_t chunk = (remaining > 80U) ? 80U : remaining;
        vTaskDelay(pdMS_TO_TICKS(chunk));
        remaining -= chunk;
    }
    return allow_stop && s_play_stop_request;
}

static esp_err_t alarm_play_pattern_blocking(const char *pattern_in, uint16_t bpm, bool allow_stop) {
    if (!pattern_in || pattern_in[0] == '\0') return ESP_ERR_INVALID_ARG;
    char pattern[MELODY_PATTERN_MAX];

    snprintf(pattern, sizeof(pattern), "%s", pattern_in);

    char *saveptr = NULL;
    char *tok = strtok_r(pattern, ",", &saveptr);
    int prev_freq = -1;
    while (tok) {
        if (allow_stop && s_play_stop_request) break;
        int freq = 0;
        int dur = 0;
        if (sscanf(tok, "%d:%d", &freq, &dur) == 2 && dur > 0) {
            int play_dur = scale_duration_by_bpm(dur, bpm);
            if (freq > 0) {
                if (prev_freq == freq && play_dur > (int)SAME_TONE_GAP_MS) {
                    if (delay_with_optional_stop(SAME_TONE_GAP_MS, allow_stop)) break;
                    play_dur -= (int)SAME_TONE_GAP_MS;
                }
                uint8_t volume_pct = alarm_get_volume_percent();
                uint16_t duty_max = alarm_volume_to_duty(volume_pct);
                // Pro test/composer prehrani hraj ton souvisle, bez 80ms restartu.
                // Jinak je ton slyset jako vicekrat opakovany a zkresluje delku noty.
                piezo_sound_envelope((uint32_t)freq, 0, (uint32_t)play_dur, 0, duty_max);
                prev_freq = freq;
            } else {
                if (delay_with_optional_stop((uint32_t)play_dur, allow_stop)) break;
                prev_freq = -1;
            }
        }
        tok = strtok_r(NULL, ",", &saveptr);
    }
    return ESP_OK;
}

esp_err_t alarm_test_melody(int melody_id) {
    char pattern[MELODY_PATTERN_MAX];
    uint16_t bpm = MELODY_BPM_DEFAULT;
    pattern[0] = '\0';

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    int idx = find_melody_idx_by_id(melody_id);
    if (idx < 0 && s_melody_count > 0) idx = 0;
    if (idx >= 0) {
        snprintf(pattern, sizeof(pattern), "%s", s_melodies[idx].pattern);
        bpm = clamp_melody_bpm(s_melodies[idx].bpm);
    }
    xSemaphoreGive(s_alarm_mutex);

    if (pattern[0] == '\0') return ESP_ERR_NOT_FOUND;
    return alarm_play_pattern_blocking(pattern, bpm, false);
}

esp_err_t alarm_test_pattern(const char *pattern) {
    return alarm_play_pattern_blocking(pattern, MELODY_BPM_DEFAULT, false);
}

typedef struct {
    char pattern[MELODY_PATTERN_MAX];
    uint16_t bpm;
} alarm_play_req_t;

static void alarm_play_task(void *arg) {
    alarm_play_req_t *req = (alarm_play_req_t *)arg;
    if (req) {
        s_play_stop_request = false;
        alarm_play_pattern_blocking(req->pattern, req->bpm, true);
        free(req);
    }
    s_play_stop_request = false;
    s_play_task = NULL;
    vTaskDelete(NULL);
}

esp_err_t alarm_test_pattern_async(const char *pattern) {
    if (!pattern || pattern[0] == '\0') return ESP_ERR_INVALID_ARG;
    if (s_play_task) {
        s_play_stop_request = true;
        return ESP_OK;
    }

    alarm_play_req_t *req = (alarm_play_req_t *)malloc(sizeof(alarm_play_req_t));
    if (!req) return ESP_ERR_NO_MEM;
    req->bpm = MELODY_BPM_DEFAULT;
    snprintf(req->pattern, sizeof(req->pattern), "%s", pattern);

    BaseType_t ok = xTaskCreate(alarm_play_task, "alarm_play", 4096, req, 3, &s_play_task);
    if (ok != pdPASS) {
        free(req);
        s_play_task = NULL;
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t alarm_test_melody_async(int melody_id) {
    char pattern[MELODY_PATTERN_MAX];
    uint16_t bpm = MELODY_BPM_DEFAULT;
    pattern[0] = '\0';

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    int idx = find_melody_idx_by_id(melody_id);
    if (idx < 0 && s_melody_count > 0) idx = 0;
    if (idx >= 0) {
        snprintf(pattern, sizeof(pattern), "%s", s_melodies[idx].pattern);
        bpm = clamp_melody_bpm(s_melodies[idx].bpm);
    }
    xSemaphoreGive(s_alarm_mutex);

    if (pattern[0] == '\0') return ESP_ERR_NOT_FOUND;
    if (s_play_task) {
        s_play_stop_request = true;
        return ESP_OK;
    }

    alarm_play_req_t *req = (alarm_play_req_t *)malloc(sizeof(alarm_play_req_t));
    if (!req) return ESP_ERR_NO_MEM;
    req->bpm = bpm;
    snprintf(req->pattern, sizeof(req->pattern), "%s", pattern);

    BaseType_t ok = xTaskCreate(alarm_play_task, "alarm_play", 4096, req, 3, &s_play_task);
    if (ok != pdPASS) {
        free(req);
        s_play_task = NULL;
        return ESP_FAIL;
    }
    return ESP_OK;
}

bool alarm_is_ringing(void) { return s_alarm_ringing; }

void alarm_request_stop(void) { s_alarm_stop_request = true; }

bool alarm_is_test_playing(void) { return s_play_task != NULL; }

void alarm_request_test_stop(void) { s_play_stop_request = true; }

esp_err_t alarm_get_active_time(uint8_t *hh, uint8_t *mm) {
    if (!hh || !mm) return ESP_ERR_INVALID_ARG;
    *hh = s_alarm_active_hh;
    *mm = s_alarm_active_mm;
    return ESP_OK;
}

esp_err_t alarm_get_active_label(char *out, size_t out_len) {
    if (!out || out_len == 0) return ESP_ERR_INVALID_ARG;
    snprintf(out, out_len, "%s", s_alarm_active_label);
    return ESP_OK;
}

uint8_t alarm_get_volume_percent(void) {
    uint8_t v = 50;
    if (!s_alarm_mutex) return v;
    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    v = s_alarm_volume_pct;
    xSemaphoreGive(s_alarm_mutex);
    return v;
}

uint16_t alarm_get_volume_duty_max(void) {
    return alarm_volume_to_duty(alarm_get_volume_percent());
}

uint8_t alarm_get_piezo_idle_high(void) {
    return registry.piezo_idle_high ? 1 : 0;
}

esp_err_t alarm_set_volume_percent(uint8_t volume_pct) {
    if (volume_pct > 100) return ESP_ERR_INVALID_ARG;
    if (!s_alarm_mutex) return ESP_ERR_INVALID_STATE;

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    s_alarm_volume_pct = volume_pct;
    esp_err_t rc = save_alarms_file();
    xSemaphoreGive(s_alarm_mutex);
    return rc;
}

esp_err_t alarm_set_volume_percent_runtime(uint8_t volume_pct) {
    if (volume_pct > 100) return ESP_ERR_INVALID_ARG;
    if (!s_alarm_mutex) return ESP_ERR_INVALID_STATE;

    xSemaphoreTake(s_alarm_mutex, portMAX_DELAY);
    s_alarm_volume_pct = volume_pct;
    xSemaphoreGive(s_alarm_mutex);
    return ESP_OK;
}

esp_err_t alarm_set_piezo_idle_high(uint8_t piezo_idle_high) {
    if (piezo_idle_high > 1) return ESP_ERR_INVALID_ARG;
    registry.piezo_idle_high = piezo_idle_high ? 1 : 0;
    piezo_set_idle_level(registry.piezo_idle_high != 0);
    return config_save();
}

esp_err_t alarm_set_piezo_idle_high_runtime(uint8_t piezo_idle_high) {
    if (piezo_idle_high > 1) return ESP_ERR_INVALID_ARG;
    registry.piezo_idle_high = piezo_idle_high ? 1 : 0;
    piezo_set_idle_level(registry.piezo_idle_high != 0);
    return ESP_OK;
}
