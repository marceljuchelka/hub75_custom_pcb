# Release Texts

## v1.59-esp32

### GitHub release (CZ)
Souhrn zmen mezi verzemi **1.58 -> 1.59** pro ESP32 (`alarm-v1`).

#### Verze 1 (ESP32) - co je nove
- Hodiny ve verzi 1 nove umi budik vcetne weboveho nastaveni.
- Pridane stranky pro budik a composer melodii.
- Vychozi lokalni adresa je `hodiny1.local`.
- V nastaveni zvuku je nova volba klidoveho stavu piezo (`HIGH`/`LOW`).
- Hodinove pipnuti v celou a test tonu v Nastaveni hodin se nove ridi stejnou globalni hlasitosti jako budik.

#### Verze 1 (ESP32) - opravy
- Opraven build na ESP-IDF 5.3.4 (`driver/ledc.h` / `esp_driver_ledc`).
- Opravene nastaveni vstupnich GPIO na ESP32.
- Stabilnejsi konfigurace (`config.ini` se pri potrebe doplni/vytvori).
- Ukladani klidoveho stavu piezo presunuto do `config.ini` (`piezo_idle_high`), aby se nepremazavalo pri praci s budikem.
- U low-level trigger zapojeni piezo upravene invertovane PWM (mene lupani na nizke hlasitosti).

#### Verze 2 (ESP32-S3) - souhrn zmen v rade 1.58
- Vlastni `nazev.local` ve WiFi nastaveni.
- Zobrazeni aktualni lokalni adresy ve webu.
- Lepsi napoveda po startu (SSID / `.local` / IP).
- Opravy konfigurace a aplikace mDNS po startu.

---

### Facebook post (kratky)
Nova verze **v1.59 (ESP32 / alarm-v1)** je pripravena.

Co je nove oproti 1.58 ve verzi 1:
- budik je nove i ve verzi 1,
- web pro budik a skladani melodii,
- opraveny build na IDF 5.3.4,
- stabilnejsi konfigurace,
- vychozi sitove jmeno **hodiny1.local**,
- nova volba klidoveho stavu piezo (HIGH/LOW),
- klidovy stav piezo ulozeny v `config.ini`,
- upravene PWM pro low-level trigger modul,
- hodinove pipnuti i test tonu respektuji stejnou globalni hlasitost budiku.

Pokud pouzivate ESP32 verzi 1, tato verze je cilena primo na vas setup.


