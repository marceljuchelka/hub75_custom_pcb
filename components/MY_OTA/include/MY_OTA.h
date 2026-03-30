
#include "esp_err.h"
#include "stdbool.h"

// Klic v NVS pro signal, ze po FW OTA ma bezet FS OTA.
#define OTA_NVS_KEY  "need_fs"  // bool flag potrebuji stahnout spiffs.bin





extern void vTaskRunOta(void *params);

extern void schedule_fs_ota_after_fw(uint8_t flag); // nastavi NVS flag
extern uint8_t check_fs_ota_flag(void);       // precte a smaze NVS flag

extern void vTaskFsUpdate(void *arg);


// helper, ktery stahne soubor z webu a ulozi ho do spiffs
// url ....... plna adresa souboru (http/https)
// dst_path .. cilova cesta ve spiffs (vcetne /spiffs/...)
extern esp_err_t download_to_spiffs(const char *url, const char *dst_path);

// helper, ktery projde seznam souboru a kazdy stahne do spiffs
// list_url  ... url na textovy seznam (1 soubor na radek, # = komentar)
// base_url  ... prefix, ktery se prida pred relativni polozky
// dest_root ... koren spiffs (typicky "/spiffs")
extern esp_err_t copy_files_from_list(const char *list_url, const char *base_url, const char *dest_root);



