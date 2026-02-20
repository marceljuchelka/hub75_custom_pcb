/*****************************************************
**  nacteni a ukladani do config.ini (jednoduchy INI) *
******************************************************/
#pragma once
#include <esp_types.h>
#include <stdint.h>
#include <stddef.h>  // offsetof
#include "esp_err.h"

#define SPIFFS_BASE_PATH "/spiffs"

/* tvuj registry
   runtime + perzistence dle g_cfg_descs */
typedef struct {
    uint8_t ambient_sensor_light;  // runtime hodnota (nebudeme ji ted perzistovat)
    int8_t  ambient_offset;
    uint8_t time_24h;
    uint8_t show_ambient_bar;
    uint16_t scroll_speed;
    uint8_t night_mode_enable;
    uint8_t night_start_hh;
    uint8_t night_start_mm;
    uint8_t night_end_hh;
    uint8_t night_end_mm;
    uint8_t night_intensity;
} REGISTRY_T;

/* typy podporovane v INI (pro dalsi promenny do budoucna) */
typedef enum {
    CFG_I8,
    CFG_U8,
    CFG_I16,
    CFG_U16,
    CFG_I32,
    CFG_BOOL,
    CFG_STR    // pro fixni char pole
} cfg_type_t;

/* popisovac jedne INI polozky mapovane na pole ve strukture */
typedef struct {
    const char *key;       // jmeno v INI
    cfg_type_t  type;      // typ
    size_t      offset;    // offsetof(REGISTRY_T, field)
    /* integer limity; pro string nepouzito, ale nechavame kvuli jednotnosti */
    int32_t     min_i;
    int32_t     max_i;
    /* pro CFG_STR maximalni delka zapisovana do pole (bez '\0') */
    size_t      strlen_max;
} cfg_desc_t;

/* tabulka popisovacu a jeji velikost – definovane v CONFIG.c */
extern const cfg_desc_t g_cfg_descs[];
extern const size_t     g_cfg_descs_count;

/* verejne API */
void     config_init(void);          // kontrola existence, create default, load
esp_err_t config_load(void);         // nacteni z INI
esp_err_t config_save(void);         // ulozeni do INI
