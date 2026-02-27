# Changelog

Vsechny dulezite zmeny projektu jsou uvedene v tomto souboru.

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

