# Release Texts

## v1.58.6-esp32

### GitHub release (CZ)
Vydani pro vetev `alarm-v1` prinasi port alarm funkci z `alarm-v2` na ESP32 a sjednoceni sitove identity verze 1.

#### Co je nove
- Alarm modul je plne prenesen do `alarm-v1` (backend + web UI).
- Pridane stranky a skripty pro alarm a composer melodii ve SPIFFS.
- Web a firmware jsou propojene pres nove `alarm_web` endpointy.

#### Opravy a stabilita
- Opraven build na IDF 5.3.4 (`driver/ledc.h`) pridanim `esp_driver_ledc` do komponentnich zavislosti.
- Uklizeny neplatne symboly v `sdkconfig.defaults` (mene warningu pri konfiguraci).
- Opraveno nastaveni tlacitek na ESP32: odstranene interni pull-up na GPIO, kde neni podporovany.

#### Sit a lokalni pristup
- Vychozi mDNS jmeno pro tuto verzi je `hodiny1`.
- Vychozi lokalni adresa po startu: `hodiny1.local`.

---

### Facebook post (kratky)
Nova verze **v1.58.6 (ESP32 / alarm-v1)** je pripravena.

Co prinasi:
- alarm funkce prenesene z v2 do v1,
- web pro alarm a skladani melodii,
- opraveny build na IDF 5.3.4,
- vychozi sitove jmeno **hodiny1.local**.

Pokud pouzivate ESP32 verzi 1, tato verze je cilena primo na vas setup.

---

## v1.58.5-esp32s3

### GitHub release (CZ)
Mikro aktualizace zamerena na mDNS a odolnost konfigurace.

#### Co je nove
- Moznost nastavit vlastni lokalni adresu hodin ve tvaru `nazev.local`.
- Aktualni lokalni adresa se zobrazuje primo ve WiFi nastaveni.
- Po startu se zobrazuje napoveda, jak se na hodiny dostat (SSID, `.local`, IP).

#### Opravy a stabilita
- Pri chybejicim `config.ini` se soubor automaticky vytvori.
- Pri chybejicich klicich v `config.ini` se chybejici hodnoty automaticky doplni.
- mDNS konfigurace je prenesena do `sdkconfig.defaults` pro konzistentni build.

#### Poznamka
- Po zmene lokalniho jmena je potreba restart, aby se nove `*.local` plne projevilo.

---

### Facebook post (kratky)
Nova mikro verze **v1.58.5 (ESP32-S3)** je venku.

Co prinasi:
- vlastni adresa hodin `nazev.local` v nastaveni WiFi,
- lepsi napoveda po startu (SSID / `.local` / IP),
- odolnejsi konfigurace (`config.ini` se umi sama obnovit a doplnit).

Cil verze: jednodussi pristup k hodinám v siti a mene problemu po restartu/aktualizaci.

