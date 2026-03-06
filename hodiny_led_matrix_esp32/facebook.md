# Facebook texty - verze 1.59 vs 1.58 (hodiny_v1 / ESP32)

## Kratka verze (pro bezny post)
Nova verze hodin 1.59 pro ESP32 (verze 1) je venku.

Co je nove:
- plny budik s pohodlnym webovym nastavenim,
- composer vlastnich melodii,
- plynulejsi a lepe vyladeny zvuk,
- hodinove pipnuti i test tonu maji stejnou globalni hlasitost jako budik.

## Delsi verze (pro podrobnejsi post)
Ve verzi 1.59 jsme oproti 1.58 doplnili do verze 1 cely budik a zjednodusili ovladani.

Nejvetsi zmeny:
- Nova stranka Budik + moznost nastaveni pres web.
- Composer pro vlastni melodie.
- Jedna globalni hlasitost piezo ridi budik, hodinove pipnuti i test tonu.
- Volba klidoveho stavu piezo (`HIGH/LOW`) je ulozena v `config.ini`.
- Lepsi stabilita konfigurace a build opravy pro ESP-IDF 5.3.4.

Celkem: jednodussi ovladani, lepsi zvuk a pripravenejsi system pro bezne denni pouziti.

## Ultra kratka verze (do 1-2 vet)
Verze 1.59 pro ESP32 (verze 1) prinasi plny budik, vlastni melodie a jednotne nastaveni hlasitosti zvuku.
Hodiny jsou stabilnejsi a ovladani je jednodussi.
