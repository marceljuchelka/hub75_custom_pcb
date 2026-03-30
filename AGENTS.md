# Pokyny pro AI agenty (ESP-IDF firmware)

Tento projekt je firmware pro  hodiny s diplejeme **ESP32-S3** s **8MB PSRAM** **16MB FLASH**.
projekt spolupracuje s projektem bridge C:\esp32\workspace\Bridge_esp_modbus_canbus

## Na zacatku si nacti tyto soubory a CHANGELOG.md a RELEASE_TEXTS
- vzdy by v nich melo byt na cem jsme pracovali a ukoly
- nacti i `AGENTS.md`, `CHANGELOG.md`, `RELEASE_TEXTS.md` v partnerskem projektu:
  `C:\esp32\workspace\Bridge_esp_modbus_canbus\bridge_esp_modbus_canbus`

## komunikace: informuj uzivatele
- pred kazdym krokem strucne popis co budes delat a proc, az pak proved zmeny

## Git: interaktivnes  uzivatelem 
- vzdy se dotazat zda comitnout, nebo na pozadani uzivatelem
- pred comitnutim vzdy pripsat zmeny i do CHANGELOG.md  Dulezite je popsat do changelog informace pro tebe aby jsi na ne mohl navazat takze co  a proc se zmenilo
- a RELEASE_TEXTS.md aby slo videt co se zmenilo pro mne

## Priorita: jednoduchost a spolehlivost
- Preferuj jednoduche a spolehlive C reseni pred slozitymi abstrakcemi.
- Vyhybej se velkym refaktoringum; opravuj jen to, co je nutne.
- Zmeny drz minimalni, lokalizovane a snadno kontrolovatelne v diffu.

## Pamet (PSRAM vs interni RAM)
- Velke buffery (napr. obraz, logy, HTTP payloady, velke JSON, frame buffer) alokuj do **PSRAM**.
- Casove kriticka data a struktury pouzivane v ISR / tight loop (napr. DMA deskriptory, small ring buffery, hot-path stav) drz v **interne RAM**.
- Pokud si nejsi jisty dopadem na vykon/latenci, uprednostni interni RAM pro hot-path a PSRAM pro bulk data.

## Konfigurace a partice
- **Nemodifikuj `sdkconfig`, `sdkconfig.defaults` ani partition table** (napr. `partitions*.csv`) pokud to uzivatel vyslovne nezada.
- Pokud zmena konfigurace vypada nutna, nejdriv navrhni alternativu v kodu nebo se zeptej na schvaleni.

## Komentare
- Komentare v kodu pis **cesky bez diakritiky**.
- Komentuj hlavne "proc" (duvody a omezeni), ne jen "co" (to je casto zrejme z kodu).

## Web UI kontrola po upravach
- Po upravach souboru ve `spiffs/` otevri a zkontroluj stranku pres Live Server na:
  `http://127.0.0.1:5500/spiffs/index.html`
