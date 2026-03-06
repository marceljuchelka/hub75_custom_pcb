# Changelog

Vsechny dulezite zmeny projektu jsou uvedene v tomto souboru.

## [v1.58.6-esp32] - 2026-03-06

### Pridano
- Preneseny alarm funkce z `alarm-v2` do vetve `alarm-v1` (ESP32): backend komponenta `ALARM`, web stranky alarmu a skladacek melodii.
- Pridane API a web obsluha pro alarm (`alarm_web`) a navazani do hlavni web vrstvy.

### Zmeneno
- Vychozi mDNS jmeno pro ESP32 verzi 1 sjednoceno na `hodiny1` (`hodiny1.local`) v backendu i webovem UI.
- Rozsirene komponentni zavislosti pro IDF 5.3.4 (`esp_driver_ledc`) kvuli buzzer/tonu.

### Opraveno
- Opraven build fail `driver/ledc.h: No such file or directory` pridanim spravne komponenty do `REQUIRES`.
- Upraveny neplatne/nezname polozky v `sdkconfig.defaults`, ktere delaly Kconfig warningy.
- Obnoveno bezpecne nastaveni vstupnich pinu tlacitek na ESP32 (bez internich pull-up na input-only pinech).

## [v1.58.5-esp32s3] - 2026-02-27

### Pridano
- Nastaveni vlastniho mDNS jmena (`*.local`) ve WiFi nastaveni na webu.
- Zobrazeni aktualni lokalni adresy (`mdns_host.local`) ve webovem rozhrani.
- Po startu hodin se ve vypisu zobrazuje navod pro pristup (SSID / `.local` / IP).

### Zmeneno
- mDNS konfigurace byla presunuta do `sdkconfig.defaults` (soubor `sdkconfig` se necommituje).

### Opraveno
- Pri chybejicim `config.ini` se soubor automaticky vytvori s defaultnimi hodnotami.
- Pri chybejicich klicich v `config.ini` se chybejici hodnoty automaticky doplni.
- Opraveno aplikovani `mdns_host` z konfigurace po startu.

