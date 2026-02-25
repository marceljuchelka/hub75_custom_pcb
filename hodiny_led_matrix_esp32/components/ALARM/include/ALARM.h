#pragma once

#include "esp_err.h"
#include <stddef.h>

esp_err_t alarm_init(void);
esp_err_t alarm_get_alarms_json(char *out, size_t out_len);
esp_err_t alarm_get_melodies_json(char *out, size_t out_len);
esp_err_t alarm_upsert_alarm_from_json(const char *json);
esp_err_t alarm_delete_alarm(int id);
esp_err_t alarm_upsert_melody_from_json(const char *json);
esp_err_t alarm_delete_melody(int id);
esp_err_t alarm_test_melody(int melody_id);
esp_err_t alarm_test_pattern(const char *pattern);
uint8_t alarm_get_volume_percent(void);
esp_err_t alarm_set_volume_percent(uint8_t volume_pct);
