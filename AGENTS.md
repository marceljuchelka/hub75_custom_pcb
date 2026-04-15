# Pokyny pro AI agenty (ESP-IDF firmware)

Projekt: firmware pro hodiny s ESP32-S3, 8MB PSRAM, 16MB FLASH.

## Kontext
- Na zacatku nacti `AGENTS.md`, `CHANGELOG.md`, `RELEASE_TEXTS.md`.
- Partnersky projekt `C:\esp32\workspace\Bridge_esp_modbus_canbus\bridge_esp_modbus_canbus` nacitej jen pokud se ukol tyka bridge/modbus/canbus nebo vazby mezi projekty.

## Komunikace
- Pred zmenami strucne napis co budes delat a proc.
- Nejdriv navrhni plan, pak delej zmeny.

## Zmeny v kodu
- Preferuj jednoduche a spolehlive C reseni.
- Vyhybej se velkym refaktoringum.
- Zmeny drz minimalni, lokalni a snadno kontrolovatelne v diffu.

## Pamet
- Velke buffery a bulk data alokuj do PSRAM.
- Casove kriticka data, ISR a hot-path struktury drz v interni RAM.

## Konfigurace
- Nemen `sdkconfig`, `sdkconfig.defaults` ani `partitions*.csv`, pokud to neni vyslovne pozadovano.

## Komentare
- Komentare pis cesky bez diakritiky.
- Komentuj hlavne proc, ne jen co.

## Evidence zmen
- Pred commitem se vzdy zeptej uzivatele.
- Pri zmenach aktualizuj `CHANGELOG.md` a `RELEASE_TEXTS.md`.
- Do `CHANGELOG.md` zapis i duvod zmeny, aby slo na praci navazat.

## Web UI
- Pokud upravis soubory ve `spiffs/`, zkontroluj stranku pres Live Server:
  `http://127.0.0.1:5500/spiffs/index.html`
