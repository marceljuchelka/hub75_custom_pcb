#pragma once

#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

esp_err_t alarm_init(void);
esp_err_t alarm_get_alarms_json(char *out, size_t out_len);
esp_err_t alarm_get_melodies_json(char *out, size_t out_len);
esp_err_t alarm_upsert_alarm_from_json(const char *json);
esp_err_t alarm_delete_alarm(int id);
esp_err_t alarm_upsert_melody_from_json(const char *json);
esp_err_t alarm_delete_melody(int id);
esp_err_t alarm_reload_melodies(void);
esp_err_t alarm_test_melody(int melody_id);
esp_err_t alarm_test_melody_async(int melody_id);
esp_err_t alarm_test_pattern(const char *pattern);
esp_err_t alarm_test_pattern_async(const char *pattern);
bool alarm_is_test_playing(void);
void alarm_request_test_stop(void);
uint8_t alarm_get_volume_percent(void);
uint16_t alarm_get_volume_duty_max(void);
esp_err_t alarm_set_volume_percent(uint8_t volume_pct);
esp_err_t alarm_set_volume_percent_runtime(uint8_t volume_pct);
uint8_t alarm_get_piezo_idle_high(void);
esp_err_t alarm_set_piezo_idle_high(uint8_t piezo_idle_high);
esp_err_t alarm_set_piezo_idle_high_runtime(uint8_t piezo_idle_high);
bool alarm_is_ringing(void);
void alarm_request_stop(void);
esp_err_t alarm_get_active_time(uint8_t *hh, uint8_t *mm);
esp_err_t alarm_get_active_label(char *out, size_t out_len);
