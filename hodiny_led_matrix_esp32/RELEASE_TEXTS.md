# Release Texts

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

