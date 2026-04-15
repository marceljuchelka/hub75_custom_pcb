/*********************************************
* prace s config.ini (jednoduchy INI key=value)
* generovane z deskriptoru poli
***********************************************/

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_spiffs.h"
#include "CONFIG.h"

extern REGISTRY_T registry;  // global z main.c

static const char *TAG = "CONFIG";
static const char *CONFIG_FILE = SPIFFS_BASE_PATH "/config.ini";
static bool s_cfg_missing_keys = false;

/* default hodnoty – pouzijeme, kdyz INI chybi nebo je rozbite */
static const REGISTRY_T default_registry = {
    .ambient_sensor_light = 5,
    .ambient_offset       = 5,
    .time_24h             = 1,
    .show_ambient_bar     = 1,
    .hourly_chime_enable  = 1,
    .piezo_idle_high      = 1,
    .scroll_speed         = 100,
    .night_mode_enable    = 0,
    .night_start_hh       = 22,
    .night_start_mm       = 0,
    .night_end_hh         = 6,
    .night_end_mm         = 0,
    .night_intensity      = 1,
    .display_theme        = 4,
    .display_bg_r         = 0,
    .display_bg_g         = 0,
    .display_bg_b         = 0,
    .display_clock_r      = 255,
    .display_clock_g      = 192,
    .display_clock_b      = 0,
    .dst_mode             = DST_MODE_EU,
    .tz_rule              = TZ_RULE_EU,
    .mdns_host            = "display",
};

/* === TRIM pomocne funkce === */
static void trim(char *s) {
    char *p = s;
    size_t l = strlen(p);
    while (l && isspace((unsigned char)p[l - 1])) p[--l] = '\0';
    while (*p && isspace((unsigned char)*p)) ++p, --l;
    if (p != s) memmove(s, p, l + 1);
}

/* === DESKRIPTORY – co se ma mapovat do INI ===
   ZATIM jen ambient_offset. Kdyz pridavas novou polozku:
   1) dopln do REGISTRY_T
   2) pridej sem novy radek s key, typem a offsetof
*/
const cfg_desc_t g_cfg_descs[] = {
    /* key,                type,    offset,                                 min,  max, strlen_max */
    { "ambient_offset",    CFG_I16, offsetof(REGISTRY_T, ambient_offset),   -255,  255, 5 },
    { "time_24h",          CFG_BOOL,offsetof(REGISTRY_T, time_24h),          0,     1,  0 },
    { "show_ambient_bar",  CFG_BOOL,offsetof(REGISTRY_T, show_ambient_bar),  0,     1,  0 },
    { "hourly_chime_enable", CFG_BOOL,offsetof(REGISTRY_T, hourly_chime_enable), 0, 1,  0 },
    { "piezo_idle_high",   CFG_BOOL,offsetof(REGISTRY_T, piezo_idle_high),   0,     1,  0 },
    { "scroll_speed",      CFG_U16, offsetof(REGISTRY_T, scroll_speed),      50,    300,0 },
    { "night_mode_enable", CFG_BOOL,offsetof(REGISTRY_T, night_mode_enable), 0,     1,  0 },
    { "night_start_hh",    CFG_U8,  offsetof(REGISTRY_T, night_start_hh),    0,     23, 0 },
    { "night_start_mm",    CFG_U8,  offsetof(REGISTRY_T, night_start_mm),    0,     59, 0 },
    { "night_end_hh",      CFG_U8,  offsetof(REGISTRY_T, night_end_hh),      0,     23, 0 },
    { "night_end_mm",      CFG_U8,  offsetof(REGISTRY_T, night_end_mm),      0,     59, 0 },
    { "night_intensity",   CFG_U8,  offsetof(REGISTRY_T, night_intensity),   0,     255, 0 },
    { "display_theme",     CFG_U8,  offsetof(REGISTRY_T, display_theme),     0,     DISPLAY_THEME_MAX, 0 },
    { "display_bg_r",      CFG_U8,  offsetof(REGISTRY_T, display_bg_r),      0,     255, 0 },
    { "display_bg_g",      CFG_U8,  offsetof(REGISTRY_T, display_bg_g),      0,     255, 0 },
    { "display_bg_b",      CFG_U8,  offsetof(REGISTRY_T, display_bg_b),      0,     255, 0 },
    { "display_clock_r",   CFG_U8,  offsetof(REGISTRY_T, display_clock_r),   0,     255, 0 },
    { "display_clock_g",   CFG_U8,  offsetof(REGISTRY_T, display_clock_g),   0,     255, 0 },
    { "display_clock_b",   CFG_U8,  offsetof(REGISTRY_T, display_clock_b),   0,     255, 0 },
    { "dst_mode",          CFG_U8,  offsetof(REGISTRY_T, dst_mode),           DST_MODE_OFF, DST_MODE_SUMMER, 0 },
    { "tz_rule",           CFG_STR, offsetof(REGISTRY_T, tz_rule),            0,     0,  TZ_RULE_MAX_LEN },
    { "mdns_host",         CFG_STR, offsetof(REGISTRY_T, mdns_host),          0,     0,  MDNS_HOST_MAX_LEN },
    /* priklad do budoucna:
       { "display_brightness", CFG_U8, offsetof(REGISTRY_T, display_brightness), 0, 15, 0 },
       { "device_name",        CFG_STR, offsetof(REGISTRY_T, device_name),  0, 0,  8 },  // pro char[9]
    */
};
const size_t g_cfg_descs_count = sizeof(g_cfg_descs) / sizeof(g_cfg_descs[0]);

/* helper: ukazatel na cilove pole ve strukture */
static inline void *field_ptr(REGISTRY_T *r, size_t off) {
    return (void *)((uint8_t *)r + off);
}

/* helper: clamp integer na <min,max> */
static inline int32_t iclamp(int32_t v, int32_t mn, int32_t mx) {
    if (v < mn) return mn;
    if (v > mx) return mx;
    return v;
}

/* === ULOZENI DO INI – projdi deskriptory a zapis hodnoty === */
esp_err_t config_save(void) {
    FILE *f = fopen(CONFIG_FILE, "w");
    if (!f) {
        ESP_LOGE(TAG, "nelze otevrit %s pro zapis (errno=%d)", CONFIG_FILE, errno);
        return ESP_FAIL;
    }

    for (size_t i = 0; i < g_cfg_descs_count; ++i) {
        const cfg_desc_t *d = &g_cfg_descs[i];
        const void *p = field_ptr(&registry, d->offset);

        switch (d->type) {
        case CFG_I8:   fprintf(f, "%s=%d\n", d->key, (int)*((int8_t *)p)); break;
        case CFG_U8:   fprintf(f, "%s=%u\n", d->key, (unsigned)*((uint8_t *)p)); break;
        case CFG_I16:  fprintf(f, "%s=%d\n", d->key, (int)*((int16_t *)p)); break;
        case CFG_U16:  fprintf(f, "%s=%u\n", d->key, (unsigned)*((uint16_t *)p)); break;
        case CFG_I32:  fprintf(f, "%s=%ld\n", d->key, (long)*((int32_t *)p)); break;
        case CFG_BOOL: fprintf(f, "%s=%d\n", d->key, *((uint8_t *)p) ? 1 : 0); break;
        case CFG_STR:  fprintf(f, "%s=%s\n", d->key, (const char *)p); break;
        default: break;
        }
    }

    fflush(f);
    fclose(f);
    ESP_LOGI(TAG, "config.ini ulozen");
    return ESP_OK;
}

/* najdi deskriptor podle key (vrati index, nebo -1) */
static int find_desc(const char *key) {
    for (size_t i = 0; i < g_cfg_descs_count; ++i) {
        if (strcmp(key, g_cfg_descs[i].key) == 0) return (int)i;
    }
    return -1;
}

/* === NACITANI Z INI – radek po radku, mapovat podle tabulky === */
esp_err_t config_load(void) {
    FILE *f = fopen(CONFIG_FILE, "r");
    if (!f) {
        ESP_LOGW(TAG, "config.ini nenalezen");
        return ESP_FAIL;
    }

    char line[256];
    int loaded_keys = 0;
    s_cfg_missing_keys = false;
    bool *seen = (bool *)calloc(g_cfg_descs_count, sizeof(bool));
    while (fgets(line, sizeof(line), f)) {
        trim(line);
        if (line[0] == '\0' || line[0] == ';' || line[0] == '#') continue;

        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = line;
        char *val = eq + 1;
        trim(key);
        trim(val);

        int idx = find_desc(key);
        if (idx < 0) {
            ESP_LOGW(TAG, "neznamy klic v INI: %s", key);
            continue;
        }

        const cfg_desc_t *d = &g_cfg_descs[idx];
        void *p = field_ptr(&registry, d->offset);
        if (seen) seen[idx] = true;

        switch (d->type) {
        case CFG_I8: {
            int32_t v = iclamp(atoi(val), d->min_i, d->max_i);
            *((int8_t *)p) = (int8_t)v;
            break;
        }
        case CFG_U8: {
            int32_t v = iclamp(atoi(val), d->min_i, d->max_i);
            if (v < 0) v = 0;
            *((uint8_t *)p) = (uint8_t)v;
            break;
        }
        case CFG_I16: {
            int32_t v = iclamp(atoi(val), d->min_i, d->max_i);
            *((int16_t *)p) = (int16_t)v;
            break;
        }
        case CFG_U16: {
            int32_t v = iclamp(atoi(val), d->min_i, d->max_i);
            if (v < 0) v = 0;
            *((uint16_t *)p) = (uint16_t)v;
            break;
        }
        case CFG_I32: {
            long v = iclamp(strtol(val, NULL, 10), d->min_i, d->max_i);
            *((int32_t *)p) = (int32_t)v;
            break;
        }
        case CFG_BOOL: {
            int v = atoi(val);
            *((uint8_t *)p) = (v != 0);
            break;
        }
        case CFG_STR: {
            /* zapis do fixniho pole; zajisti ukonceni \0 */
            size_t n = d->strlen_max;
            strncpy((char *)p, val, n);
            ((char *)p)[n] = '\0';
            break;
        }
        default:
            break;
        }
        loaded_keys++;
    }

    fclose(f);

    if (seen) {
        size_t missing = 0;
        for (size_t i = 0; i < g_cfg_descs_count; ++i) {
            if (!seen[i]) missing++;
        }
        s_cfg_missing_keys = (missing > 0);
        if (s_cfg_missing_keys) {
            ESP_LOGW(TAG, "config.ini chybi %u klicu, bude doplnen defaulty", (unsigned)missing);
        }
        free(seen);
    }

    if (loaded_keys == 0) {
        ESP_LOGW(TAG, "config.ini je prazdny nebo bez znamych klicu");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "config.ini nacten");
    return ESP_OK;
}

/* inicializace – kdyz failne load, vytvor default + uloz jen definovane klice */
void config_init(void) {
    // Vzdy zacni defaulty; load je pripadne prepise hodnotami z INI.
    registry = default_registry;

    if (config_load() != ESP_OK) {
        /* uloz jen polozky, ktere jsou v deskriptorech (tj. dnes jen ambient_offset) */
        if (config_save() == ESP_OK) {
            ESP_LOGW(TAG, "config.ini vytvoren s default hodnotami");
        } else {
            ESP_LOGE(TAG, "chyba pri tvorbe default config.ini");
        }
    } else if (s_cfg_missing_keys) {
        if (config_save() == ESP_OK) {
            ESP_LOGW(TAG, "config.ini doplnen o chybejici klice");
        } else {
            ESP_LOGE(TAG, "chyba pri doplneni chybejicich klicu");
        }
    }

    if (strcmp(registry.mdns_host, "hub75") == 0) {
        // Stary vychozi nazev migrujeme, vlastni uzivatelske nazvy nechavame.
        strncpy(registry.mdns_host, "display", sizeof(registry.mdns_host) - 1);
        registry.mdns_host[sizeof(registry.mdns_host) - 1] = '\0';
        if (config_save() == ESP_OK) {
            ESP_LOGW(TAG, "mdns_host migrovan z hub75 na display");
        } else {
            ESP_LOGE(TAG, "chyba pri migraci mdns_host");
        }
    }
}
