# Hodiny LED Matrix (ESP32)

## Pinout projektu (aktualni)

### HUB75 (GPIO z sdkconfig.defaults)

| Signal | GPIO |
|---|---|
| R1 | 5 |
| G1 | 6 |
| B1 | 7 |
| R2 | 15 |
| G2 | 16 |
| B2 | 17 |
| A | 8 |
| B | 9 |
| C | 10 |
| D | 11 |
| E | -1 (64x32 / 1-16 scan) |
| CLK | 12 |
| LAT | 13 |
| OE | 14 |

Poznamka: Pro 1/32 scan (napr. 64x64) se pouziva `E=GPIO18`.

### Ostatni periferie (board.h)

| Funkce | GPIO |
|---|---|
| I2C_SCL | 2 |
| I2C_SDA | 1 |
| SW_1 | 38 |
| SW_2 | 39 |
| PIEZO | 40 |
| LED_SENSOR | 4 (ADC_CHANNEL_3) |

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

## Eventy (narozeniny, vyroci, poznamky)

Firmware umi pracovat s uzivatelskymi eventy, ktere se ukladaji do SPIFFS a zobrazuji na LED displeji.

## Discovery a prvni pripojeni displaye

Display ma dva ruzne stavy a kazdy se musi resit jinak.

### 1. Display jeste neni v domaci siti

Dokud display neni pripojeny k domaci Wi-Fi, nejde ho najit pres `.local`, mDNS ani IP scan v domaci siti. Zarizeni v te siti fyzicky neni, proto prohlizec nema co hledat.

Spravny prvni kontakt je setup AP rezim:

- display po startu zkusi ulozenou Wi-Fi,
- pokud Wi-Fi neni ulozena nebo se dlouho nedari pripojit, spusti vlastni AP,
- SSID ma byt jednoznacne, napr. `HODINY-SETUP-xxxxxx`,
- web setup bezi na `http://192.168.4.1`,
- na HUB75 panelu se ma ukazat kratka informace typu:
  - `SETUP WIFI`
  - `HODINY-SETUP-xxxxxx`
  - `192.168.4.1`

Na setup strance uzivatel vybere domaci Wi-Fi, zada heslo a pripadne pojmenuje display. Po ulozeni se display restartuje a pripoji do domaci site.

### 2. Display uz je v domaci siti

Po pripojeni do domaci Wi-Fi uz lze display hledat v lokalni siti:

- pres hostname, napr. `hodiny-garaz.local`,
- pres mDNS service discovery,
- pres prime IP, pokud `.local` v siti zlobi.

Doporuceny kontrakt pro budouci hledani displayu:

- `GET /api/info`
- mDNS service: `_hub75-display._tcp`
- typ zarizeni v JSON: `hub75_display`

Priklad odpovedi `/api/info`:

```json
{
  "type": "hub75_display",
  "id": "aabbccddeeff",
  "name": "hodiny-garaz",
  "host": "hodiny-garaz",
  "host_local": "hodiny-garaz.local",
  "model": "ESP32-S3-HUB75",
  "fw": "S1.59",
  "api": {
    "info": "/api/info",
    "settings": "/watch_setting.html",
    "inverter": "/inverter_settings.html"
  }
}
```

Fallback pro pripad, ze mDNS nefunguje:

- zarizeni nebo aplikace projde lokalni subnet,
- vola `GET http://<ip>/api/info`,
- prijme jen odpovedi s `type == "hub75_display"`.

IP scan je vhodny jen jako zaloha. Pro prvni pripojeni zustava hlavni reseni setup AP, protoze display jeste nema IP v domaci siti.

### Co umi webova sprava eventu

- Pridat event: datum + text (napr. `Narozeniny mamka`).
- Smazat event podle indexu (ve webu tlacitkem "Smazat").
- Vypsat seznam eventu z ulozeneho souboru.

### API endpointy

- `GET /events.json` vrati JSON pole eventu.
- `POST /events` prida event ve formatu:
  - `{"date":"YYYY-MM-DD","text":"..."}`
- `DELETE /events` maze event:
  - podle `index`, nebo
  - podle kombinace `date + text`.

### Ukladani dat

- Eventy jsou ulozeny v souboru:
  - `/spiffs/events.json`
- Pokud soubor chybi, API vraci prazdne pole a soubor se vytvori pri prvnim ulozeni eventu.

### Limity a validace

- `text` je trimovany (odstrani se mezery na zacatku/konci).
- Prazdny text je zakazan.
- Limit textu je 50 znaku.
- Datum musi byt ve formatu `YYYY-MM-DD`.

### Jak se eventy zobrazuji na displeji

- V tasku zobrazeni casu (`vTaskTime_print`) se v case `:10` zobrazuje datum + svatek nebo event.
- Zobrazeni se strida:
  - suda minuta: svatek
  - licha minuta: event (pokud pro dnes existuje)
- Pri vice eventech ve stejnem dni se eventy rotuji postupne.
- Pro porovnani "dnesniho" eventu se pouziva mesic+den (MM-DD), rok se ignoruje.
- Maximalne se do cache nacita 8 dnesnich eventu (`EVENTS_MAX_TODAY`).

## Nastaveni layoutu a barev

### Layout (Y pozice textu)
- Centralni Y hodnoty jsou v `components/DISPLAY/display_layout.c`.
- Hodiny: `clock_y_offset` je offset od spodu viewportu k dolni hrane hodin (HUB75).
- Scrolly: `*_scroll_y` jsou offsety od spodu (HUB75), na MAX7219 odshora.
- Alarm banner: `alarm_banner_y`.

### Default barvy
- Defaulty jsou v `components/CONFIG/CONFIG.c`:
  - `display_theme` (0..4)
  - `display_bg_*` (pozadi)
  - `display_clock_*` (barva hodin)
- Paleta a logika tema jsou v `components/DISPLAY/display_palette.c`.
- Custom barvy se pouziji jen kdyz `display_theme = 4 (CUSTOM)`.
- Pokud existuje `config.ini` ve SPIFFS, jeho hodnoty prepisou defaulty z firmware.
