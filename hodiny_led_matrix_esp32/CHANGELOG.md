# Changelog

Vsechny dulezite zmeny projektu jsou uvedene v tomto souboru.

## [v1.59-esp32] - 2026-03-06

### Zmeny mezi 1.58 a 1.59

### Verze 1 (ESP32)
- Nova funkcionalita budiku vcetne weboveho nastaveni budiku a composeru melodii.
- Vychozi lokalni adresa v siti je `hodiny1.local`.
- Opraven build pro ESP-IDF 5.3.4 (`driver/ledc.h` / zavislost `esp_driver_ledc`).
- Opravene nastaveni vstupnich pinu na ESP32 (bez internich pull-up tam, kde nejsou podporovane).
- Stabilnejsi konfigurace: pri chybejicim `config.ini` se soubor vytvori a chybejici polozky se doplni.
- Ve webovem nastaveni zvuku je nova volba klidoveho stavu piezo (`HIGH`/`LOW`).
- Klidovy stav piezo se uklada do `config.ini` (`piezo_idle_high`), ne do `alarms.json`.
- Pro low-level trigger zapojeni je upravene invertovane PWM pri `idle=HIGH`, aby byl cistsi zvuk i na nizke hlasitosti.
- Hodinove pipnuti (v celou) pouziva stejnou globalni hlasitost jako budik.
- Test tonu v Nastaveni hodin pouziva stejnou globalni hlasitost jako budik.

### Verze 2 (ESP32-S3)
- Moznost nastavit vlastni lokalni adresu `nazev.local` ve WiFi nastaveni.
- Zobrazeni aktualni lokalni adresy primo ve webovem rozhrani.
- Lepsi napoveda po startu (SSID / `.local` / IP).
- Opravy kolem konfigurace (`config.ini`) a aplikace mDNS po startu.

