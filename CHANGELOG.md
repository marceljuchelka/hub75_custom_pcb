# Changelog

Vsechny vyznamne zmeny projektu.

## 2026-04-23 - `hub75_custom_pcb` (HUB75 layout 1: automaticke rozprostreni hodnot)

### Zmeneno / pridano
- Graficky layout `Layout 1` si nově pocita sirku sloupcu podle poctu aktivnich hodnot a sirky displeje.
- Aktivni hodnoty se rozlozi rovnomerne pres dostupnou sirku, misto pevne sirky 8 px na slot.

### Proc se to menilo
- Na 64x32 panelu ma byt layout citelny i pri ruznem poctu aktivnich slotu a nema zustat nacpany na pevných pixelech.

## 2026-04-23 - `hub75_custom_pcb` (HUB75 layout 2: automaticke rozprostreni do sirky)

### Zmeneno / pridano
- Spodni textovy layout na HUB75 si pocita sirku sloupcu podle velikosti displeje.
- Pro 64 px sirky se bloky rozlozi na zhruba 60 px s malym okrajem po stranach.

### Proc se to menilo
- Na mensim i vetsim panelu ma byt rozestup stejnomerny bez rucniho doladovani pevne sirky.

## 2026-04-23 - `hub75_custom_pcb` (centralni layout profily)

### Zmeneno / pridano
- Pozice hodin, spodniho bloku i scroll textu jsou nově soustredene do `display_layout`.
- `Layout 1` a `Layout 2` maji vlastni profil s layoutovymi souradnicemi.

### Proc se to menilo
- Aby bylo mozne pridavat dalsi layouty bez rozptylovani souradnic po `main.c` a rendereru.
- Vsechny pozicni hodnoty jsou ted na jednom miste a daji se prepnout podle `layout_mode`.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 2: posun bloku nahoru)

### Zmeneno / pridano
- Cely textovy blok `Layout 2` na HUB75 se posunul o 2 px nahoru.

### Proc se to menilo
- Blok byl na panelu zbytecne nizko a vizualne padal k dolnimu okraji.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 2: max 3 vedle sebe)

### Zmeneno / pridano
- Textovy layout na HUB75 ma novy rozmisteny do max. 3 sloupcu vedle sebe.

### Proc se to menilo
- Puvodni 4 sloupce byly na panelu moc natlacene a text se hur cetl.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 2: zmenseni vertikalni mezery)

### Zmeneno / pridano
- V textovem layoutu na HUB75 se zmensila svisla mezera mezi zkratkou a hodnotou.

### Proc se to menilo
- Predchozi zvetseni vytvarelo na panelu moc velke mezery mezi radky.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 2: vetsi mezera mezi nazvem a hodnotou)

### Zmeneno / pridano
- V textovem layoutu na HUB75 se zvetsil svisly rozestup mezi zkratkou a hodnotou.
- Soucasne se lehce zvetsila vyska slotu, aby se textove radky navzajem neprekrikly.

### Proc se to menilo
- Puvodni rozestup byl na panelu stale moc natesno.
- Bez zvetseni slotu by se pri dalsim posunu zacaly prekrivat sousedni radky.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 2: oddeleni nazvu a hodnoty)

### Zmeneno / pridano
- V textovem layoutu na HUB75 se zvetsil svisly odstup mezi zkratkou a hodnotou.

### Proc se to menilo
- Nazvy a hodnoty byly moc blizko u sebe a na panelu se hure cetly.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 2: zkratka niz)

### Zmeneno / pridano
- V textovem layoutu na HUB75 se zkratka posunula o 1 px niz, aby byla lip oddelena od hodnoty.

### Proc se to menilo
- Predchozi rozestup byl na panelu moc tesny a zkratka s hodnotou se vizualne slivaly.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 1: puvodni velky fixedisk clock)

### Zmeneno / pridano
- `Layout 1` na HUB75 se vratil na puvodni velke hodiny s fontem fixedisk a sekundami.
- `Layout 2` zustava maly textovy rezim s `tiny3x5`.

### Proc se to menilo
- Predchozi verze `Layout 1` pusobila stale male, protoze nebyla dostatecne odlisena od textoveho rezimu.
- Puvodni fixedisk clock je prehlednejsi jako dominantni hodinovy layout.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 1: velke hodiny se sekundami)

### Zmeneno / pridano
- `Layout 1` na HUB75 zase pouziva velke hodiny s sekundami.
- `Layout 2` zustava maly a kompaktny, bez sekund.

### Proc se to menilo
- Layout 1 ma slouzit jako prehlednejsi a dominantnejsi rezim hodin.
- Layout 2 je naopak urceny pro kompaktni textovy prehled hodnot dole.

## 2026-04-22 - `hub75_custom_pcb` (HUB75 layout 2: posun hodnoty dolu)

### Zmeneno / pridano
- V textovem layoutu na HUB75 se hodnota posunula o 1 px niz, aby byla zretelneji oddelena od zkratky.

### Proc se to menilo
- Label a hodnota byly moc blizko u sebe a na panelu se slivaly do jedne vizualni linie.

## 2026-04-22 - `hub75_custom_pcb` (INVERTER_POLL: vyssi stack kvuli cJSON)

### Zmeneno / pridano
- Zvysil se stack tasku `INVERTER_POLL`, protoze pri nacitani a ukladani `inverter_display.json` padal na `cJSON_Delete`.

### Proc se to menilo
- Stack 4096 byl pro tento task na ESP32-S3 prilis maly.
- Prekroceni stacku se projevovalo az pri delsim behu a bylo snadno zamnenitelne za chybu site nebo bridge.

## 2026-04-22 - `hub75_custom_pcb` (HUB75: layout 1 / layout 2 prepina)

### Zmeneno / pridano
- Do weboveho nastaveni inverteru pribyl prepina `Layout 1` / `Layout 2`.
- Volba se uklada do `inverter_display.json` jako `layout_mode`.
- `Layout 1` zachovava puvodni graficky rezim, `Layout 2` pouziva text `zkratka + hodnota`.
- HUB75 hodiny jsou nove v levem hornim rohu, bez sekund a ve stejnem malem fontu jako spodni hodnoty.

### Proc se to menilo
- Potrebovali jsme rychle prepnout mezi dvema variantami zobrazeni na HUB75 bez dalsich zasahu do firmware.
- Layout 2 je vhodny pro kompaktnejsi a citelnejsi textovy pohled, layout 1 zustava jako puvodni graf.
- Hodiny nahore vlevo udrzuji spodni cast displeje volnejsi a stejny maly font sjednocuje top a bottom cast.

## 2026-04-15 - `hub75_custom_pcb` (Vyber bridge pro menic)

### Zmeneno / pridano
- Wi-Fi: pri neuspesnem pripojeni do STA se firmware prepne do cisteho setup AP rezimu `display` / `12345678` (ne APSTA).
- Wi-Fi: scan siti ze setup AP docasne zapne APSTA jen po dobu skenu a potom se vrati zpet do cisteho AP.
- Wi-Fi: chybejici ulozene SSID uz nezapise compile-time default a nerestartuje, ale necha zarizeni spustit setup AP.
- Wi-Fi: vychozi lokalni jmeno je `display.local`; stary default `hub75` se pri startu migruje na `display`.
- Displej: `print_my_ip_on_display()` znovu vypisuje sitove udaje a umi ukazat STA i setup AP (`SETUP WiFi`, heslo, `192.168.4.1`).
- Web UI: stranka Menic ma novy blok `Bridge zdroj` pro rucni zadani IP nebo hostu bridge.
- Web API: pridano `/inverter/bridge`, `/inverter/bridge/test` pro nacteni, overeni a ulozeni bridge.
- Web API/UI: pridano mDNS vyhledani `/inverter/bridge/discover` pro sluzbu `_bridge-inverter._tcp`.
- FW: hodnoty menice se uz nectou napevno z `bridge.local`, ale z ulozeneho targetu ve SPIFFS.
- FW: ulozeni bridge se povoli az po uspesnem overeni `/api/info` s typem `bridge_esp_modbus_canbus`.
- README: doplneno rozliseni mezi prvnim pripojenim displaye pres setup AP a hledanim displaye az po pripojeni do domaci site.

### Proc se to menilo
- `bridge.local` se na siti nekdy ztrati, ale prime IP funguje; display proto potrebuje rucne zvolitelny zdroj.
- Setup AP je oddeleny rezim: kdyz display neni v domaci siti, musi nabidnout vlastni AP a stejne Wi-Fi nastaveni jako v beznem webu.
- Wi-Fi scan potrebuje STA cast radia; proto se zapina jen kratce pro nacteni seznamu siti, aby zarizeni jinak zustalo v setup AP.
- Nazev `display` je srozumitelnejsi pro uzivatele nez technicky nazev panelu `hub75`.
- Bridge nově poskytuje identitu pres `/api/info`, takze display umi poznat spravne zarizeni pred ulozenim.
- Vyhledani je pres mDNS service discovery; pokud router/mDNS zlobi, zustava zalozni rucni zadani IP.
- Display samotny musi byt pred discovery nejdriv pripojen do site; prvni kontakt ma resit setup AP na `192.168.4.1`.

## 2026-03-30 - `hub75_custom_pcb_zobrazeni` (UI Menic + intervaly scrollu)

### Zmeneno / pridano
- UI: v hlavicce je nove tlacitko `MÄ›niÄŤ` (odkaz na stranku nastaveni).
- UI: pridana stranka `inverter_settings.html` (placeholder pro budoucni nastaveni).
- UI: navigace ma 6 sloupcu na desktopu, aby tlacitko `MÄ›niÄŤ` zustalo v prvnim radku.
- UI: pridana navigace `inverter_settings()` v `script.js`.
- Display: svatek a teplota/vlhkost se zobrazji jen kazdych 5 minut.

### Proc se to menilo
- Potreba mit rychly vstup do budoucich nastaveni menice.
- Snizeni frekvence scrollu, aby neprehlusoval zobrazeni hodnot.

### Zmeneno / pridano (Menic graf + nastaveni)
- Web UI: stranka Menic ma tabulku se sloty (8), limitem aktivnich (8) a sloupcem "Aktualni".
- Web: API `/inverter/display` uklada nastaveni slotu do SPIFFS a validuje limit.
- Web: API `/inverter/current` vraci aktualni snapshot hodnot pro UI.
- Displej: spodni radek renderuje grafy s 10px vyskou a 3px sirou sloupku.
- Displej: mezi grafem a pismeny je 1px mezera.
- Display font: tiny 3x5 doplnen o pismena A-Z.

### Proc se to menilo (Menic graf + nastaveni)
- Uzivatel chce mit volbu, ktere hodnoty se zobrazuji a jaky maji rozsah.
- Grafy a pismena musi byt citelne pri 8 sloupcich na sirku 64px.

### Zmeneno / pridano (Menic barvy + UI)
- Web UI: odstranen sloupec Slot, pridany sloupce Barva od/do (%).
- Web: nastaveni slotu uklada color_from/color_to (0-100, -1 = bez prechodu).
- Displej: barva sloupku muze prechazet podle procent (zelena<->cervena).

### Proc se to menilo (Menic barvy + UI)
- Uzivatel chce jen zapinat sloty bez volby pozice.
- Snazsi nastaveni prahu barvy podle procent z min/max.

### Zmeneno / pridano (Menic help + minimum pixel)
- Web UI: Menic ma vyskakovaci help s popisem hodnot.
- Displej: pro nenulove hodnoty se vzdy zobrazi aspon 1px graf.

### Proc se to menilo (Menic help + minimum pixel)
- Uzivatel potrebuje rychly popis vyznamu veličin.
- Nizke hodnoty nemaji vypadat jako nula.

## 2026-03-29 - `hub75_custom_pcb_zobrazeni` (Bridge data na displeji)

### Zmeneno / pridano
- Displej: spodni 2 radky zobrazuji PV/AC/GRID/BAT z bridge (`bridge.local/api/inverter`).
- Displej: barevne odliseni hodnot (PV zelena, AC amber, GRID modra/cervena, BAT bila; stale = seda).
- Displej: hodiny + spodni info se renderuji v jednom framu (bez blikani).
- FW: periodicky HTTP GET na bridge + JSON parse pro zisk hodnot.
- DISPLAY: pridane API pro absolutni vykresleni MAX fontu.
- Build: main komponenta doplnena o `esp_http_client` a `json` zavislosti.
- VS Code: odstranena volba `OPENOCD_USB_ADAPTER_LOCATION`.
- AGENTS: upresnena komunikace (nejdriv popsat krok a duvod).
- DISPLAY: pridany tiny fonty 4x6 a 3x5 pro kompaktni zobrazeni hodnot.
- Displej: spodni info prepnuto na tiny 3x5 + mezera mezi hodnotami.
- Displej: po scrollu svatku/teploty/vlhkosti se hned vrati aktualni cas + bridge data.

### Proc se to menilo
- Potreba zobrazit data menice z bridge na HUB75 a zvysit citelnost.
- Jednorazovy render odstranuje blikani pri sekundovem prekresleni.

## 2026-03-26 - `hub75_custom_pcb` (AGENTS propojeni projektu)

### Zmeneno / pridano
- AGENTS: doplneno nacteni instrukci i z partnerskeho projektu bridge.

### Proc se to menilo
- Aby bylo pri praci jasne, ze se maji nacitat instrukce z obou projektu.

## 2026-03-24 - `hub75_custom_pcb` (HUB75 scroll bez pauzy sekund)

### Zmeneno / pridano
- Denni rezim HUB75 je bez animace (skokove prechody), animace zustava jen v noci.
- Scroll overlay behem "stani" textu pravidelne prekresluje hodiny, aby se nezastavovaly sekundy.

### Proc se to menilo
- Pri dlouhem cekani na konci scrollu se sekundy zastavovaly a pak preskocily.

## 2026-03-25 - `hub75_custom_pcb` (Layout Y + default barvy)

### Zmeneno / pridano
- Y pozice textu jsou centralne v `display_layout.*` (hodiny/scrolly/alarm banner).
- Hodiny berou Y offset jako "od spodu" stejny styl jako scroll texty.
- Defaultni tema je CUSTOM (4) a pozadi RGB je defaultne 0/0/0.

### Proc se to menilo
- Potreba ladit Y pozice na jednom miste a sjednotit smer offsetu.
- Pozadi nemelo svitit cervene pri nulovych RGB hodnotach.

## 2026-03-25 - `hub75_custom_pcb` (MAX font diakritika + overlay API)

### Zmeneno / pridano
- MAX 5x5 sada nahrazena a zarovnana na spodni hranu 8px boxu.
- MAX diakritika je ulozena ve fontu (`display_font_max_diac_rows`) a vykresluje se z font dat.
- Pridane MAX API pro overlay scroll a barevne varianty textu/scrollu.
- Testovaci MAX text byl odstranen (navrat k normalnimu chodu hodin).

### Proc se to menilo
- Potreba sjednotit diakritiku MAX s fixedisk a mit ciste data ve fontu.
- Scroll s MAX fontem ma bezet soubezne s hodinami (overlay).

## 2026-03-24 - `hub75_custom_pcb` (HUB75 cas + scroll svatek/teplota)

### Zmeneno / pridano
- Scroll svatku/eventu, teploty a vlhkosti bezi v dolni casti a hodiny zustavaji vykreslene nahore.
- Pridan overlay scroll pro UTF-8 text s callbackem pro kresleni hodin.
- Pridan staticky layer renderer hodin pro overlay.
- Y svatku vytazen jako definice `DISPLAY_SVATEK_Y_OFFSET`.

### Proc se to menilo
- Pozadavek na soubezne zobrazeni casu a scrollu dole bez prepisovani celeho displeje.

## 2026-03-24 - `hub75_custom_pcb` (HUB75 posun hodin + ambient offset)

### Zmeneno / pridano
- HUB75 hodiny posunuty o 2 px vyse (Y offset).
- Defaultni `ambient_offset` nastaven na 5.

### Proc se to menilo
- LepĹˇĂ­ vertikalni pozice hodin a viditelnost v noci bez rucniho nastavovani.

## 2026-03-24 - `hub75_custom_pcb` (HUB75 blend animace + blikani dvojtecek)

### Zmeneno / pridano
- Denni rezim HUB75 pouziva blend animaci (stejnou jako nocni), ne vertikalni preklop.
- V dennim rezimu blikaji obe dvojtecky (hodinova i minutova).
- V nocnim rezimu dvojtecky zustavaji stale svitit.

### Proc se to menilo
- Vertikalni animace presahovala a nebyla chtena; blend je klidnejsi a konzistentni.
- Pozadavek na blikani obou dvojtecek jen ve dne.

## 2026-03-24 - `hub75_custom_pcb` (HUB75 64x32 defaulty + README)

### Zmeneno / pridano
- `sdkconfig.defaults` prepnuto na 64x32 (1/16 scan): panel/viewport 64x32 a `E=-1`.
- README upraven pro 64x32: E pin je vypnuty a je dopsana poznamka pro 1/32 scan.

### Proc se to menilo
- Po prepnuti na 64x32 se musely srovnat defaulty a dokumentace, aby odpovidaly realnemu nastaveni.

## 2026-03-23 - `hub75_custom_pcb` (HUB75 E pred A + testovaci duha)

### Zmeneno / pridano
- HUB75 adresy premapovane tak, aby `E` bylo pred `A` (E=GPIO18, A=8, B=9, C=10, D=11).
- Ridici piny ponechany jako `CLK=12`, `LAT=13`, `OE=14`.
- Piezo presunute na GPIO40 (uvolneno z GPIO21).
- Aktualizovany pinout v README a v `HUB75_PCB_pinout.svg`.
- Do SPIFFS pridany testovaci SVG obrazky `rainbow_64x32.svg` a `rainbow_64x64.svg` + zapsani do `files.txt`.

### Proc se to menilo
- Kabelaz ma jit poporadku bez krizeni a E musi byt pred A.
- Rychly vizualni test pro 64x32/64x64 panel.

## 2026-03-23 - `hub75_custom_pcb` (Kconfig: 64x64 1/32 scan)

### Zmeneno / pridano
- Pridana volba `HUB75 64x64 1/32 scan` v `main/Kconfig.projbuild`.
- `sdkconfig.defaults` nastaveno na 64x64 panel a viewport.

### Proc se to menilo
- Aby slo 64x64/1-32 pohodlne nastavit pres menuconfig.

## 2026-03-22 - `hub75_custom_pcb` (Piezo idle HIGH/LOW prepinac)

### Zmeneno / pridano
- Pridana volba `piezo_idle_high` do `config.ini` (aktivni HIGH/LOW).
- Piezo PWM bere v uvahu klidovy stav a umi invertovat duty.
- Web API `/alarm/volume` vraci/uklada `piezo_idle_high`.
- Ve webu (Nastaveni hodin) je novy prepinac klidoveho stavu piezo.

### Proc se to menilo
- Potreba prepinani aktivni LOW/HIGH podle zapojeni piezo.

## 2026-03-22 - `hub75_custom_pcb` (Ambient + mdns hub75)

### Zmeneno / pridano
- Ambient oneshot cteni zapnute a zrychlene vyhlazeni (EMA + hystereze).
- Kalibrace ADC pro LED senzor (ADC_MIN/ADC_MAX).
- Zrychleny refresh ambient hodnoty ve webu.
- Default mDNS host je `hub75` (hub75.local).

### Proc se to menilo
- Stabilnejsi regulace jasu a jednodussi pristup pres mDNS.

## 2026-03-22 - `hub75_custom_pcb` (OTA nazvy + cleanup)

### Zmeneno / pridano
- OTA firmware name prepnuto na `display_hub75_<env>` v `OTA_PATHS.h`.
- Odstraneny nepouzivane FOTA makra z `MY_OTA.h` (zustal jen `OTA_NVS_KEY`).

### Proc se to menilo
- Sjednoceni nazvu binarek a odstraneni mrtve konfigurace.

## 2026-03-22 - `hub75_custom_pcb` (SW ISR + ambient ladeni)

### Zmeneno / pridano
- SW1/SW2 vracene na ISR obsluhu jako v `hodiny_v2`, log pouze kazdy 10. stisk.
- Funkce stopek je bezpecne zakomentovana (testovano bez kolizi pinu).
- Ambient senzor: EMA filtr + hystereze pro klidnejsi jas.
- Kalibrace ADC pro LED senzor (ADC_MIN/ADC_MAX).
- Rychlejsi refresh ambient hodnoty ve webu.

### Proc se to menilo
- Stabilni tlacitka a klidnejsi automaticka regulace jasu.

## 2026-03-21 - `hub75_custom_pcb` (HUB75 pinout od GPIO5, bez USB pinu)

### Zmeneno / pridano
- HUB75 GPIO mapovani upraveno na sekvenci od GPIO5 po pouzdre, s preskocenim GPIO3, GPIO46 a USB pinu 19/20.
- RIDICI piny jsou `CLK=11`, `LAT=12`, `OE=13`, `E=-1`.
- GPIO4 je uvolnene pro ambient LED.
- SW1/SW2 presunute na GPIO38/39 kvuli octal PSRAM (vyhnuti se 33-37).
- PIEZO presunute na GPIO21 (vyhnuti se strap pinu 3).
- Aktualizovany pinout v README.
- `sdkconfig` a `sdkconfig.defaults` srovnane na stejne HUB75 piny.

### Proc se to menilo
- Pozadavek na "za sebou" pinout od GPIO5, bez strap pinu 3, input-only 46 a USB GPIO19/20.

## 2026-03-20 - `hub75_custom_pcb` (HUB75 novy pinout bez strap)

### Zmeneno / pridano
- HUB75 GPIO mapovani presunuto na novu "pravou/spodni" stranu podle custom PCB.
- Aktivovan pin E pro 1/32 scan (GPIO12).
- HUB75 pinout prepracovan, aby nepouzival GPIO33-37 (vyhnuti se kolizim s PSRAM).
- Tlacitka presunuta na GPIO15/16, piezo na GPIO3.
- Aktualizovany pinout v README.
 - Ambient LED senzor presunut na GPIO4 (ADC_CHANNEL_3).

### Nove HUB75 piny (SDK)
- R1=GPIO42
- G1=GPIO41
- B1=GPIO40
- R2=GPIO39
- G2=GPIO38
- B2=GPIO48
- A=GPIO47
- B=GPIO21
- C=GPIO14
- D=GPIO13
- E=GPIO12
- CLK=GPIO11
- LAT=GPIO10
- OE=GPIO9

### Proc se to menilo
- Pozadavek na serazeni pinu "seshora dolu" a vyhnuti se strap pinum.
- Cilem bylo neobsadit GPIO33-37 kvuli podezreni na kolizi s PSRAM.

## 2026-03-13 - `hodiny_hub75_matrix_dma_eval` (HUB75 text + hodiny fixedisk, kotveni na spodek)

### Zmeneno / pridano
- HUB75 hodiny pouzivaji stejny font `fixedisk 9x12` jako scroll (sjednoceny vzhled).
- U HUB75 se text kresli bez vertikalniho otaceni radku (spravne kotveni v 16px viewportu).
- Hodiny na HUB75 jsou kotvene ke spodku viewportu s jemnym posunem `-2 px`.
- Pri blikani dvojtecky se do "off" stavu kresli barva pozadi, aby nevznikala dira.
- Do scene vrstvy pribyla funkce `display_scene_background()` pro sdilenou barvu pozadi.
- `sdkconfig.defaults` je aktualizovan podle aktualniho menuconfig nastaveni.

### Dalsi upravy
- Hodiny na HUB75 pouzivaji rucni X pozice (H1, H2, DH, M1, M2, DM, S1, S2) a globalni X/Y offset pro rychle ladeni rozmisteni.
- IP adresa se na startu uz automaticky nevypisuje (zakomentovano v `main.c`).
- HUB75 pozadi je vratene na cerveny debug odstin.
- Dvojtecky u hodin pouzivaji stejnou barvu jako text (amber).
- Rozsah jasu byl rozsireny na 0-255 (denni i nocni), kalibracni offset ma rozsah -255..255.
- `sdkconfig.defaults` je aktualizovan podle aktualniho menuconfig.

### Proc se to menilo
- Text i hodiny se na 64x32 panelu kresli jen do horni poloviny (16px) a bylo potreba
  spravne kotvit baseline ke spodni hrane a sjednotit font.
- Blikajici dvojtecka mela delat diry v pozadi, takze se sjednotila s barvou scene.

## 2026-03-17 - `hodiny_hub75_matrix_dma_eval` (AGENTS: Live Server kontrola UI)

### Zmeneno / pridano
- Do `AGENTS.md` pridana instrukce pro kontrolu Web UI po upravach `spiffs/` pres Live Server URL.

### Proc se to menilo
- Aby byla automaticka kontrola UI po zmenach v `spiffs/` konzistentni a nezapadala.

## 2026-03-17 - `hodiny_hub75_matrix_dma_eval` (HUB75 animace hodin + scroll clamp)

### Zmeneno / pridano
- HUB75 hodiny maji vertikalni preklapeci animaci s kaskadou jako odometr (pri prechodu 9->0 se preklopi i vyssi cifra).
- Dvojtecky u HUB75 jsou posunute o 1 px dolu, aby sedely s fixedisk cislicemi.
- U HUB75 scrollu je osetrene zaporne Y (clamp), aby se neukazoval zbytek textu na horni hrane.

### Proc se to menilo
- Pozadavek na animaci celeho casu (vcetne sekund) s prirozenym kaskadovym chovanim.
- Na panelu zustaval jeden radek zbytku cifry a dvojtecky byly o pixel vys.
- Scroll text mel obcas zaporne Y a zobrazoval jen spodni cast na horni lince.

## 2026-03-17 - `hodiny_hub75_matrix_dma_eval` (HUB75 nocni rezim bez animace)

### Zmeneno / pridano
- V nocnim rezimu HUB75 hodiny prepnou na staticky vykresleni bez animaci.

### Proc se to menilo
- Pozadavek na jednoduche zobrazeni v nocnim rezimu (bez preklapeni cifer).

## 2026-03-17 - `hodiny_hub75_matrix_dma_eval` (HUB75 nocni prolnuti + pevna dvojtecka)

### Zmeneno / pridano
- V nocnim rezimu HUB75 ma cas jemne prolnuti (12 kroku) pres celou cifru (sachovnice).
- Posledni dvojtecka v noci sviti trvale (neblika).
 - Opraveno prolnuti: po poslednim kroku nezustava zbytek stare cifry.

### Proc se to menilo
- Pozadavek na klidnejsi nocni zobrazeni s jemnym prechodem a bez blikani.
 - V nocnim prolnuti zustaval zbytek stare cifry, bylo potreba prolnuti dodelat.

## 2026-03-17 - `hodiny_hub75_matrix_dma_eval` (HUB75 barevne sety + web prepinac)

### Zmeneno / pridano
- Pridane barevne sety pro HUB75 (kontrastni kombinace pro 3 bity).
- Web umoznuje prepnout barevny set z Nastaveni hodin.
- Barevny set se uklada do `config.ini` (registry `display_theme`).

### Proc se to menilo
- Pri 3bit hloubce byly barvy hur citelne, bylo potreba nastavitelne kontrastni sety.

## 2026-03-17 - `hodiny_hub75_matrix_dma_eval` (HUB75 manual RGB + web slidery)

### Zmeneno / pridano
- Pridan manualni RGB set pro HUB75 (barva pozadi a barva hodin).
- Web "Nastaveni hodin" ma RGB slidery pro pozadi i hodiny a prepinac "Manual RGB".
- Slidery maji barevne gradienty a nahled mixovane barvy (male policko u nazvu).
- RGB hodnoty se ukladaji do `config.ini` (registry `display_bg_*`, `display_clock_*`).
- Pro manualni RGB se nenulove hodnoty zvedaji na min 8, aby barvy nezhasinaly pri male intenzite.

### Proc se to menilo
- Pri 3bit hloubce je potreba presne doladit barvy rucne a prepinat je bez rekompilace.

## 2026-03-15 - `hodiny_hub75_matrix_dma_eval` (diakritika + delka budiku)

### Zmeneno / pridano
- Diakritika ve scroll textu ma nastavitelne Y kotveni pro fixedisk a experimentalni rotaci 90 stupnu v rendereru.
- Fixnuto sestaveni: fixedisk diakritika ma spravny include pro enumy (DIAC_*).
- Rozsireny limit nazvu budiku v FW a upraven banner buffer pro delsi UTF-8 texty.
- Budiky v UI ukazuji pocitadlo znaku jako u eventu (50 znaku), aby to nebylo zmatecne.

### Proc se to menilo
- Potrebujeme jednoduse ladit diakritiku per font a zabranit useknuti nazvu budiku pri UTF-8 texte.
- UI ma mit stejne chovani jako eventy (pocitadlo znaku), ne bajtu.

## 2026-03-15 - `hodiny_hub75_matrix_dma_eval` (DISPLAY headery a cleanup)

### Zmeneno / pridano
- DISPLAY headery jsou presunute do `components/DISPLAY/include/` kvuli jednotnemu include path.
- Odstranene duplicity starych headeru v koreni `components/DISPLAY/`.
- Upravene include vazby a build seznamy pro nove umisteni headeru.

### Proc se to menilo
- Cilem je jednotne a jednodussi includovani DISPLAY hlavicek bez lokalnich cest.

## 2026-03-15 - `hodiny_hub75_matrix_dma_eval` (MAX font + emoji + scroll Y)

### Zmeneno / pridano
- MAX font data (5x8 diak a stopky 4x8) presunuta do DISPLAY jako samostatny modul.
- Pridany emoji moduly 5x5 a 9x12 (kreslici funkce, zatim bez parsovani v textu).
- U scroll textu na HUB75 je mozne pouzit Y offset (posun od spodu).
- Pridany nove API funkce pro MAX font a emoji do `display.h`.

### Proc se to menilo
- Chceme postupne odstranit zavislost na MAX a mit font data v DISPLAY.
- Emoji chceme mit jako samostatne kresleni a dodelat parsovani pozdeji.

## 2026-03-15 - `hodiny_hub75_matrix_dma_eval` (HUB75: dvojtecka o 1px vyse v hodinach)

### Zmeneno / pridano
- Dvojtecka v HUB75 hodinach je v rendereru posunuta o 1 px vyse, bez zasahu do fontu.

### Proc se to menilo
- V hodinach byla dvojtecka opticky moc dole, ale textovy font ma byt beze zmeny.

## 2026-03-12 - `hodiny_hub75_matrix_dma_eval` (render vrstva, framebuffer, novy scroll font)

### Zmeneno / pridano
- `DISPLAY` vrstva uz nepripravuje frame primo do fyzickeho backendu, ale pres novy logicky framebuffer:
  - `display_framebuffer.c/.h`
  - `display_palette.c/.h`
  - `display_scene.c/.h`
  - `display_renderer_clock.c/.h`
- `display.c` bylo upraveno tak, aby HUB75 hodiny bezely pres framebuffer + scene + clock renderer.
- `display_hub75_matrix_dma.cpp` uz nebarvi body natvrdo v adapteru, ale pouziva sdilenou paletu.
- Scroll uz neni kreslen stylem "prekreslit cely text v kazdem frame", ale nad pomocnym bitmap bufferem v `display_text.c`.
- Do `DISPLAY` vrstvy byl napojen novy scroll font `fixedisk 9x12`:
  - zdrojovy AVR export je ulozeny jako `scroll_font_fixedisk_9x12.c`
  - pro build je vytvorena cista ESP-IDF kopie `scroll_font_fixedisk_9x12_idf.c`
  - hlavicka `scroll_font_fixedisk_9x12.h` zavadĂ­ explicitni pojmenovani `FIXEDISK`
- Budikovy banner byl prepojen na UTF-8 scroll (`display_text_utf8_scroll()`), aby slo realne testovat novy font i CZ text v rezimu budiku.
- Pri webovem testu melodie se na panelu zobrazi `BUDIK TEST`, aby slo render budiku ladit i bez cekani na realne zazvoneni.

### Proc se to menilo
- Matrix DMA backend se ukazal jako dostatecne stabilni low-level vrstva, takze dalsi prace se presunula do vykreslovaci vrstvy.
- Puvodni textovy renderer byl porad svazany s `MAX7219` stylem a blokujicim prekreslovanim po framech.
- Pro `64x16` viewport bylo potreba oddelit:
  - driver / refresh
  - render pipeline
  - font a scroll logiku

### Aktualni stav / omezeni
- Hodiny i scroll bezi pres novou framebufferovou pipeline a na HW se overilo, ze render vrstva opravdu bezi nad Matrix DMA backendem.
- `fixedisk` font je na panelu citelnejsi nez puvodni drobny font a je pouzitelny jako novy smer pro scroll.
- UTF-8 dekoder a skladani diakritiky v `display_text.c` zustava zachovane, ale diakritika na HUB75 panelu zatim neni finalne doladena:
  - stare `MAX7219` diakritiky se pro `fixedisk` nehodily, proto byla pridana lokalni jednodussi sada overlay bitmap pro mala pismena
  - diakritika uz jde na panelu vyvolat, ale finalni pozice/tvar jeste neni hotovy
  - pri pokusu prejit na cisty model `9x16` (4 radky diakritika + 12 radku glyph) se ukazalo, ze textovy box je pri aktualnim kotveni porad vnimany jako "prilepeny nahore"
  - aktualni commit je checkpoint funkcniho fontu a rendereru, ne finalni typograficke reseni
- `sdkconfig` nebyl zamerne zahrnut do tohoto checkpointu, aby se nedotkla konfigurace bez explicitniho zadani.

### Na co navazat
- Dodelat finalni geometrii diakritiky pro HUB75 scroll:
  - nejdriv srovnat finalni anchor celeho `9x16` textoveho boxu proti realnemu viewportu
  - potom doladit lokalni `fixedisk` diakritiky
- Postupne prevest dalsi scroll call sites v aplikaci z ASCII varianty na UTF-8 tam, kde se ma zobrazovat text s diakritikou.
- Po stabilizaci scrollu navrhnout samostatny velky font pro hodiny.

## 2026-03-12 - `hodiny_hub75_matrix_dma_eval` (eval externi HUB75 DMA knihovny)

### Zmeneno / pridano
- Zalozena experiment vetva `hodiny_hub75_matrix_dma_eval` pro oddelene otestovani externi HUB75 DMA knihovny bez dalsiho rozkopavani puvodniho S3 backendu.
- Do projektu je pridana vendor komponenta `ESP32-HUB75-MatrixPanel-DMA`.
- Vendor komponenta je upravena pro cisty `ESP-IDF` build bez `arduino` a `Adafruit-GFX` (`NO_GFX` rezim).
- V `DISPLAY` vrstve je pridany novy adapter `display_hub75_matrix_dma.cpp/.h`, ktery obaluje `MatrixPanel_I2S_DMA` a napojuje ho na existujici API:
  - `init`
  - `clear`
  - `pixel`
  - `render`
  - `set_brightness`
  - `set_percent`
- Pri `CONFIG_HUB75_IMPL_S3_PARALLEL` je HUB75 routovan do noveho `MATRIX_DMA` adapteru misto puvodniho `display_hub75_s3_parallel`.
- Vratilo se cervene ladici pozadi pod cas a rolovany text pres sdilenou pripravu framu (`display_prepare_frame()`).
- `menuconfig` je uklizeny pro tuto vetvu:
  - nova explicitni volba `HUB75_IMPL_MATRIX_DMA`
  - puvodni `ESP32-S3 parallel` je oznaceny jako `legacy`
  - Matrix DMA ma vlastni blok voleb pro `clock`, `latch blanking`, `clkphase`, `double buffer`, `color depth` a `min refresh`
- `sdkconfig.defaults` je prepsany podle aktualne funkcni Matrix DMA konfigurace, aby slo projekt obnovit bez commitovani `sdkconfig`.
- Matrix DMA adapter dostal korekci mapovani v ose X s wrap-around pres sirku panelu.
  Duvod: bring-up obrazec byl systematicky posunuty o 1 sloupec a bez wrapu se ztracel posledni sloupec vpravo.

### Proc se to menilo
- Puvodni `FULLSTREAM` backend pres `LCD_CAM i80+DMA` zustaval panel-specificky problemovy:
  - horni cervena linka
  - artefakty na radcich
  - horsi chovani pri ladeni timing edge-case
- Externi DMA knihovna se ukazala jako rychly zpusob, jak overit, jestli je problem v nasem low-level driveru nebo v panelu / pristupu.
- Prakticky vysledek prvniho testu: s Matrix DMA backendem zmizelo problikavani pri `WiFi` zatezi.

### Aktualni stav / omezeni
- Obraz bezi pres externi DMA backend, ne pres puvodni `display_hub75_s3_parallel.c`.
- Orientace je ted resena pres stejne `DISPLAY_VIEW_FLIP_X/Y` mapovani jako v puvodni `DISPLAY` vrstve.
- Pri rolovani se zatim objevuji tecky pred textem; to bude potreba doladit parametry knihovny (`latch blanking`, `clkphase`, `double buffer`, barevna hloubka).
- V `menuconfig` zustava vendor volba `Adafruit GFX`, ale pro tenhle projekt je zatim zamerne vypnuta, protoze render bezi pres vlastni `DISPLAY` vrstvu.
- Tato vetev je eval / experiment a zatim neslouzi jako definitivni nahrada puvodniho backendu.

### Zaver aktualniho testu / dalsi ukoly
- Matrix DMA backend se osvedcil jako funkcni low-level zaklad:
  - bring-up obrazec sedi
  - nezhasina ani neproblikava pri `WiFi`
  - problem uz neni primarne v DMA driveru
- Dalsi prace se ma presunout z low-level driveru na vyssi vrstvu vykreslovani:
  - navrhnout novy font pro hodiny primo pro `64x16` viewport
  - prepracovat scroll tak, aby jel nad bitmap bufferem a ne jen stylem puvodniho `MAX7219` rendereru
  - oddelit ladici cervene pozadi od bezneho provozniho rezimu
  - doladit barvy/kontrast pro lepsi citelnost na HUB75 panelu

## 2026-03-11 - `hodiny_hub75_esp32s3` (HUB75 S3 LCD_CAM DMA + bring-up zlepseni)

### Zmeneno / opraveno
- HUB75 GPIO backend: opraveno mapovani hornich/spodnich radku (spravne prirazeni `R1/G1/B1` vs `R2/G2/B2`).
- Pridany volby pro otoceni viewportu:
  - `CONFIG_DISPLAY_VIEW_FLIP_X`
  - `CONFIG_DISPLAY_VIEW_FLIP_Y`
- Pridany debug markery (4x4 LED) do fyzickych rohu panelu pro kontrolu posunu/orientace:
  - `CONFIG_DISPLAY_DEBUG_CORNER_MARKER`
- HUB75 refresh task: oprava `task_wdt` (zajisteni minimalne 1 tick delay i pri nizkem `configTICK_RATE_HZ`).
- `DISPLAY` konfigurace: fallbacky pro pripad, ze nove `CONFIG_*` nejsou vygenerovane (stabilnejsi build po zmenach Kconfigu).
- HUB75 na ESP32-S3: pridany backend pres `LCD_CAM` (i80) + DMA (`ESP32-S3 parallel engine`).
- Kconfig: pridane ladici volby pro S3 parallel engine:
   - frekvence `CLK` (2/5/10 MHz)
   - `PCLK` hrana a idle uroven
   - `Hold row address until LAT` (pro panely citlive na A/B/C/D/E behem shiftovani)
- Bring-up: pridana volba obrazce pro `DISPLAY_BRINGUP_MODE` (napr. `RGB squares 4x4`) pro rychlou kontrolu zarovnani.
- HUB75 S3 parallel: pridan `ROWSCAN_DMA` rezim (DMA shift dat po radcich, ale `LAT/OE/A..E` jako GPIO) pro stabilni latch/blank timing.
- HUB75 S3 parallel: pridany double buffer (swap v `display_render()`), aby se zmensilo tearing pri animacich/rolovani.

### Poznamka ke konfiguraci
- Aktualni `sdkconfig.defaults` pro tuto vetev pocita s otocenim o 180Â° (`FLIP_X=y` + `FLIP_Y=y`), protoze panel je fyzicky otoceny.
- Debug marker je urceny jen pro kalibraci; pred releasem ho doporucuju vypnout.
- Default pro HUB75 S3 je ted `ROWSCAN_DMA` + `ROW_HOLD_US=80`. Duvod: `FULLSTREAM` (LAT/OE v datovem streamu) muze na nekterych panelech delat cervene linky (typicky radek 1 a 17) kvuli tomu, ze behem OE=0 stale bezi CLK pulzy.

### Znamy stav / na co navazat (HUB75 S3)
- `FULLSTREAM` rezim je rychly a CPU-friendly, ale panel-specificky citlivy na LAT/OE timing; pri problemu testuj `Hold row address until LAT` a nizsi `CLK`.
- `ROWSCAN_DMA` resi posun o sloupec a cervene linky tim, ze LAT pulz jde jako GPIO az po dokonceni DMA shiftu bez dalsich CLK pulzu.
- Obcasne "bliknuti celeho obrazu" v `ROWSCAN_DMA` bylo vyvolane `vTaskDelay(1)` na konci framu (blank pri OE=1); nahradeno `taskYIELD()` po radku.
- Pokud se objevi "row sparkle" (kratke artefakty), typicky pomuze nizsi `CLK` a kratke prodlevy kolem LAT/OE (v kodu uz jsou).

## 2026-03-10 - `hodiny_hub75_esp32s3` (prvni HUB75 bring-up na ESP32-S3)

### Co je hotove
- Zalozena nova vetev projektu pro `ESP32-S3` + `HUB75 64x32`.
- Zavedena nova komponenta `DISPLAY` jako mezivrstva mezi aplikaci a fyzickym displejem.
- Aplikacni cast uz nepouziva vsechna hlavni volani `max7219_*` napric projektu primo.
- Pridana konfigurace fyzickeho panelu, viewportu a HUB75 pinoutu pres `Kconfig` a `sdkconfig.defaults`.
- Pro `HUB75` funguje prvni provizorni backend:
  - zobrazeni textu,
  - zobrazeni jednoducheho casu,
  - overene mapovani na realnem `64x32` panelu.

### Aktualni omezeni
- Aktualni `HUB75` backend je jen bring-up implementace pres GPIO scan.
- Obraz muze problikavat a neni to jeste finalni render backend.
- Finalni krok bude nahradit tento backend rychlejsi variantou pres `I2S/parlio/DMA`.

### HW / pinout
- Vychozi HUB75 pinout pro `ESP32-S3`:
  - `R1=4`, `G1=5`, `B1=6`
  - `R2=7`, `G2=15`, `B2=16`
  - `A=17`, `B=18`, `C=8`, `D=3`
  - `CLK=9`, `LAT=10`, `OE=11`
- Tlacitka byla presunuta mimo konflikty s HUB75:
  - `SW_1=12`
  - `SW_2=13`

### Dotcene soubory
- `components/DISPLAY/*`
- `main/Kconfig.projbuild`
- `sdkconfig.defaults`
- `main/board.h`
- `main/main.c`
- `components/MK_WIFI/MK_WIFI.c`
- `components/COMMAND/COMMAND.c`
- `components/MY_OTA/MY_OTA.c`
- `components/MY_OTA/COPY_WEB2SPIFFS.c`
- `components/ESP_WEB_MY/watch_setting.c`

## 2026-03-06 - Souhrn verze `1.58 -> 1.59` (ESP32-S3 / `hodiny_v2`)

- Pokracuje Alarm + Composer + webove ovladani, doplnene UX a stabilitou.
- Globalni hlasitost piezo je jednotna i pro hodinove pipnuti a test tonu.
- Pridany OTA upload endpoint (`/ota_upload`) a bezpecne fallbacky melodii.
- Ochrana uzivatelskych dat pri FS OTA: uzivatelske soubory (`config.ini`, `melodies.json`, `alarms.json`) se neprepisuji.
- `spiffs/alarms.json` byl odstraneny z release obsahu, aby data budiku uzivateli nezmizela po update.

## 2026-03-06 - `alarm-v2` (sjednoceni globalni hlasitosti piezo)

### Zmeneno
- Hodinove pipnuti v celou uz pouziva stejnou globalni hlasitost piezo jako budik (`volume_pct`).
- Test tonu v Nastaveni hodin byl sjednocen na stejnou globalni hlasitost.
- Pridana helper funkce `alarm_get_volume_duty_max()` pro jednotny prevod hlasitosti na PWM duty.

### Dotcene soubory
- `components/ALARM/ALARM.c`
- `components/ALARM/include/ALARM.h`
- `components/ESP_WEB_MY/watch_setting.c`
- `main/main.c`

## 2026-03-03 - `alarm-v2` (zvuk/UX vyladeni: rampa, composer klavesy, test hlasitosti)

### Co je nove
- Nastaveni hodin ma nove tlacitko `Test hlasitosti`, ktere prehraje default melodii.
- Pri pohybu slideru hlasitosti v Nastaveni hodin se posila live preview na backend (`/alarm/volume_preview`).
- Composer podporuje klavesy `Space` (prehrat/stop), `P` (pauza) a sipky vlevo/vpravo pro pohyb po krocich s preview.

### Zmeneno
- Rampa hlasitosti budiku je prodlouzena z 20s na 30s (`ramp_enabled` interni pole, JSON kompatibilita pres `ramp_20s` zachovana).
- Bez rampy se tony prehravaji souvisle bez rusivych useku.
- Zkracena mezera mezi opakovanim patternu (120 ms -> 10 ms) pro plynulejsi zvoneni.
- Pri otevreni Budiku je defaultne zvoleno `Kazdy den` misto `Pracovni dny`.
- Composer ma jasnejsi rezim prepisu kroku (armed replace) a lepsi reset vyberu.

### UI/obsah
- `composer.html` ma doplneny help text pro nove klavesove zkratky.
- `watch_setting.html` ma novy radek tlacitek `Ulozit hlasitost` + `Test hlasitosti`.
- `style.css` doplneno o layout `.ws-btn-row` (1 sloupec mobil, 2 sloupce desktop).

### Dotcene soubory
- `components/ALARM/ALARM.c`
- `components/ALARM/include/alarm_types.h`
- `spiffs/alarm.js`
- `spiffs/composer.html`
- `spiffs/composer.js`
- `spiffs/script.js`
- `spiffs/style.css`
- `spiffs/watch_setting.html`

## 2026-02-27 - `alarm-v2` (OTA upload + ochrana uzivatelskych dat)

### Co je nove
- Pridany backend endpoint `POST /ota_upload` pro OTA upload firmware primo z webu.
- Default melodie presunuty do komponenty `ALARM` jako embedded soubor `components/ALARM/melodies_def.json`.

### Zmeneno
- Nacitani melodii ma nove poradi fallbacku:
  1. `melodies.json` (uzivatelska data),
  2. embedded `melodies_def.json`,
  3. hardcoded posledni fallback.
- Kdyz `melodies.json` chybi nebo je nevalidni, automaticky se znovu vytvori z defaultu.

### Ochrana dat pri FS OTA
- `spiffs/files.txt` je serazeny a neobsahuje uzivatelske soubory:
  - `config.ini`
  - `melodies.json`
  - `alarms.json`
- Tim se pri FS OTA neprepisuje uzivatelska konfigurace, melodie ani budiky.

### Commit
- `87b7283` - OTA web upload fix and move default melodies into ALARM component

## 2026-02-27 - `alarm-v2` (UI oddeleni globalni hlasitosti + opravy UX)

### Co je nove
- Budiky: globalni hlasitost piezo je oddelena do vlastniho ramecku `Globalni nastaveni zvuku` (uz nepusobi jako nastaveni jednoho budiku).
- Nastaveni hodin: stejny samostatny ramecek `Globalni nastaveni zvuku` je pridan pod `Kalibrace podsviceni` (bez tlacitka Composer).
- Nastaveni hodin: nova obsluha nacteni/ulozeni hlasitosti alarma primo z teto stranky (`/alarm/volume`).
- Budiky: po dohrani testovane melodie se tlacitko vraci ze stavu `Stop prehravani` zpet na `Test vybrane melodie`.
- Budiky: poradi dni je sjednoceno od pondeli (Po, Ut, St, Ct, Pa, So, Ne) i ve vypisu.

### Commit
- `3be4b04` - UI: oddeleni globalni hlasitosti + fix test tlacitka melodie

## 2026-02-26 - `alarm-v2` (Budiky + Composer, souhrn od zacatku vetve)

### 1) Budiky (alarmy)
- Pridane webove API a uloziste pro budiky a melodie (`alarms.json`, `melodies.json`).
- Stranka Budiky rozsirena o:
  - editaci vice budiku pod sebou
  - zap/vyp budiku primo v seznamu
  - mazani a rychle upravy
  - dny v tydnu + predvolby (pracovni dny, vikend, kazdy den)
  - test vybrane melodie
  - nastaveni hlasitosti piezo z webu
- Pridany nazev budiku (label) a zobrazeni na LED pri zvoneni.
- Pridane potvrzene chovani zvoneni:
  - opakovane prehravani s timeoutem
  - moznost zastaveni tlacitkem
  - plynuly nabeh hlasitosti (ramp 20s) na budik.
- Opravy UI/UX:
  - lepsi rozlozeni editoru budiku desktop/mobil
  - tlacitko `+` pro novy budik
  - odstraneni matoucich stavu pri ukladani/editaci.

### 2) Composer melodii
- Vytvorena samostatna stranka Composeru.
- Pridana klaviatura s notami, pauzou, delkami not (1/8, 1/4, 1/2, 1/1), tempem a testem prehrani.
- Rozsirene ovladani:
  - klavesnice PC
  - dlouhy stisk / prave tlacitko (kontextove menu)
  - insert pred, duplikace, mazani, zmena delky kroku
  - drag&drop presun kroku
  - transpozice +1 oktava
  - prehrani od oznacene noty
  - vizualni highlight prehravane noty.
- Opravy logiky ukladani:
  - po nacteni sablony: stejny nazev prepise puvodni melodii
  - zmeneny nazev ulozi novou melodii.

### 3) Tempo, prehravani, stabilita
- Opraven dvojity prepocet delky not (BPM se chova realne).
- Zvyseny maximalni BPM limit na `600`.
- Pridana kratka mezera mezi stejnymi po sobe jdoucimi tony (lepsi citelnost piezo).
- Rozsirene limity pro delsi skladby:
  - delka patternu
  - vetsi buffery pro list/upsert/test endpointy.
- Opraveno nacitani seznamu melodii fallbackem bufferu (64k -> 32k -> 16k -> ...).

### 4) Reload bez restartu ESP
- Pridan endpoint `POST /melody/reload`.
- Pri otevreni `composer.html` i `alarm.html` se melodie automaticky znovu nacitaji ze SPIFFS.
- Po zmene `melodies.json` uz neni nutny restart ESP.

### Hlavni commity teto vetve
- `101a1f6` - alarm v2: web piano composer, volume control and alarm API
- `51dd569` - Alarm UI polish + composer page + alarm timeout fix
- `7d581ae` - Alarm labels, UTF-8 display text, and alarm page layout fixes
- `5cecaa2` - Alarm UX polish: test toggle stop, label layout, bpm-ready melody playback
- `c468a4c` - WIP: composer UI/UX and playback editing groundwork
- `752ea66` - Composer a alarm: reload melodii bez restartu, opravy BPM a UX

### Dotcene soubory
- `components/ALARM/ALARM.c`
- `components/ALARM/include/ALARM.h`
- `components/ALARM/include/alarm_types.h`
- `components/ESP_WEB_MY/alarm_web.c`
- `sdkconfig.defaults`
- `spiffs/alarm.html`
- `spiffs/alarm.js`
- `spiffs/composer.html`
- `spiffs/composer.js`
- `spiffs/melodies.json`
- `spiffs/style.css`
