# Hodiny LED Matrix (ESP32)

## Start programu od bootu po zobrazení času

Níže je stručný průchod tím, co se děje po startu zařízení (podle `app_main` v `main/main.c`):

1. **Bootloader + start aplikace**
   - ESP32 nabootuje a předá řízení funkci `app_main`.
   - Načte se verze FW (`fw_version_get`) a vytvoří se `EventGroup` pro stavové bity.

2. **Inicializace HW a základního UI na displeji**
   - Spustí se task čtení tlačítek (`vTaskSwitchControl`).
   - Inicializuje se MAX7219 (`max7219_init`).
   - Na displej se krátce vypíše verze FW.
   - Zavolá se `func_stopky()` (interní inicializace/sekvence stopek).

3. **Příprava Wi-Fi**
   - Inicializuje se NVS (`my_nvs_init`, `nvs_flash_init`).
   - Spustí se Wi-Fi stack `mk_wifi_init(...)` s callbacky:
     - `mk_got_ip_cb` po připojení,
     - `mk_sta_disconnected_cb` při odpojení.
   - `app_main` čeká na bit `flag_wifi_on` (tj. až zařízení dostane IP).

4. **Co se stane po získání IP (`mk_got_ip_cb`)**
   - Vypíšou se síťové informace STA/AP.
   - Rozsvítí se indikace Wi-Fi na LED matici.
   - Čeká se na dokončení SNTP synchronizace času.
   - Po synchronizaci se nastaví bity `flag_sntp_ok`, `flag_time_on`, `flag_time_first`.
   - Spustí se task na načtení jmenin (`vTaskReadNameDay`).

5. **Souborový systém a web část**
   - Inicializuje se SPIFFS (`spiffs_init`).
   - Proběhne kontrola/načtení konfigurace (`config_init`).
   - Pokud je potřeba FS OTA, spustí se `vTaskFsUpdate` a čeká se na restart.
   - Jinak se spustí web server (`web_server_start`).

6. **Senzory a pomocné tasky**
   - Inicializuje se čidlo HDC1080 (`hdc1080_init`).
   - Spustí se měření okolního světla (`vTasklightReadOneShot`) pro regulaci jasu.
   - Na displeji se zobrazí IP adresa (`print_my_ip_on_display`).

7. **Spuštění zobrazení času**
   - Spustí se task `vTaskTime_print`.
   - Ten čeká na `flag_time_on` (nastavený po SNTP sync), pak každou sekundu aktualizuje hodiny.
   - Poprvé použije plnou animaci času (`max_7219_ful_time_show_anim`), pak běžnou sekundovou animaci.
   - V časech `:10` zobrazuje datum/jmeniny, v `:30` teplotu a vlhkost.

Výsledkem je, že **čas se začne stabilně zobrazovat až po připojení k Wi-Fi a úspěšné SNTP synchronizaci**.
