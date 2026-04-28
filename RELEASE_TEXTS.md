# Texty pro Facebook a GitHub

## HUB75 layout 1: automaticke rozprostreni hodnot

### Kratky interni souhrn
- Graficky layout `Layout 1` si pocita sirku sloupcu podle poctu aktivnich hodnot a sirky displeje.
- Aktivni hodnoty se rozlozi rovnomerne pres dostupnou sirku, misto pevne sirky 8 px na slot.

### Co je ted dulezite
- Layout 1 pusobi vyrovnaneji i kdyz je aktivnich mene nebo vic hodnot.
## HUB75 layout 2: automaticke rozprostreni do sirky

### Kratky interni souhrn
- Spodni textovy layout si pocita sirku sloupcu podle velikosti displeje.
- Na 64 px sirky se bloky rozlozi na zhruba 60 px s malym okrajem po stranach.

### Co je ted dulezite
- Rozestup je stejnomerny i pri jinych velikostech displeje bez rucniho ladeni.
## Centralni layout profily

### Kratky interni souhrn
- Pozice hodin, spodnich hodnot i scroll textu jsou soustredene do `display_layout`.
- `Layout 1` a `Layout 2` maji vlastni profil s layoutovymi souradnicemi.

### Co je ted dulezite
- Vsechny pozice jsou na jednom miste a dalsi layouty pujdou pridat cisteji.

## HUB75 layout 2: posun bloku nahoru

### Kratky interni souhrn
- Cely textovy blok `Layout 2` na HUB75 se posunul o 2 px nahoru.

### Co je ted dulezite
- Blok je bliz k hornimu obsahu a nepada tak nizko k okraji panelu.

## HUB75 layout 2: max 3 vedle sebe

### Kratky interni souhrn
- Textovy layout na HUB75 je nove rozlozeny do max. 3 sloupcu vedle sebe.

### Co je ted dulezite
- Bloky maji vic mista do sirky a jsou na panelu citelnejsi.

## HUB75 layout 2: zmenseni vertikalni mezery

### Kratky interni souhrn
- V textovem layoutu na HUB75 se zmensila svisla mezera mezi zkratkou a hodnotou.
- Layout je zase kompaktnejsi a nezere tolik vysky.

### Co je ted dulezite
- Layout 2 pusobi usporneji a lepe se vejde do panelu.

## HUB75 layout 2: vetsi mezera mezi nazvem a hodnotou

### Kratky interni souhrn
- V textovem layoutu na HUB75 je vetsi svisly rozestup mezi zkratkou a hodnotou.
- Sloty jsou lehce vys na vysku, aby se radky neprekrikly.

### Co je ted dulezite
- Nazvy a hodnoty jsou citelnejsi a maji mezi sebou vic mista.
- Layout zustava kompaktny, ale nelepďż˝ text do jednoho bloku.

## HUB75 layout 2: oddeleni nazvu a hodnoty

### Kratky interni souhrn
- V textovem layoutu na HUB75 je vetsi svisly odstup mezi zkratkou a hodnotou.

### Co je ted dulezite
- Nazvy a hodnoty jsou na panelu prehledneji oddelene a citelnejsi.

## HUB75 layout 2: zkratka niz

### Kratky interni souhrn
- V textovem layoutu na HUB75 je zkratka posunuta o 1 px niz, aby byla lip oddelena od hodnoty.

### Co je ted dulezite
- Zkratka a hodnota jsou na panelu prehledneji rozlisene.

## HUB75 layout 1: puvodni velky fixedisk clock

### Kratky interni souhrn
- `Layout 1` na HUB75 zase pouziva puvodni velke hodiny s fixedisk fontem a sekundami.
- `Layout 2` zustava maly textovy rezim v `tiny3x5`.

### Co je ted dulezite
- Layout 1 je zase jasne dominantni hodinovy rezim.
- Layout 2 slouzi pro kompaktnejsi textovy prehled.

## HUB75 layout 1: velke hodiny se sekundami

### Kratky interni souhrn
- `Layout 1` na HUB75 zase zobrazuje velke hodiny se sekundami.
- `Layout 2` zustava v malem kompaktnim rezimu bez sekund.

### Co je ted dulezite
- Layout 1 pusobi jako hlavni hodinovy rezim.
- Layout 2 je vhodny pro hustsi prehled hodnot v dolni casti displeje.

## HUB75 layout 2: posun hodnoty niz

### Kratky interni souhrn
- V textovem layoutu na HUB75 je hodnota posunuta o 1 px niz, aby byla lip oddelena od zkratky.

### Co je ted dulezite
- Layout je citelnejsi a label s hodnotou se mene slivaji dohromady.

## INVERTER_POLL: vyssi stack pro JSON

### Kratky interni souhrn
- Task `INVERTER_POLL` ma vyssi stack, aby bezpecne zvladl `cJSON_Delete` pri nacitani `inverter_display.json`.

### Co je ted dulezite
- Odstranuje se pďż˝d pri delsim behu, ktery vypadal jako problem s bridge, ale byl ve skutecnosti overflow tasku.

## HUB75: layout 1 / layout 2 prepina

### Kratky interni souhrn
- Do nastaveni inverteru na webu pribyl prepina `Layout 1` / `Layout 2`.
- Volba se uklada do `inverter_display.json` jako `layout_mode`.
- `Layout 1` pouziva puvodni graf, `Layout 2` zobrazuje `zkratka + hodnota`.
- Hodiny na HUB75 jsou nove vlevo nahore, bez sekund a ve stejnem malem fontu jako spodni hodnoty.

### Co je ted dulezite
- Layout jde menit primo z webu bez zasahu do firmware.
- Textovy layout je vhodny pro kompaktnejsi a citelnejsi prehled hodnot.
- Stejny font nahore i dole pomaha, aby display pusobil sjednocene a prehledne.

## Vyber bridge pro menic

### Kratky interni souhrn
- Kdyz se display nepripoji do Wi-Fi, spusti setup AP `display` s heslem `12345678`.
- AP rezim je cisty AP, ne APSTA soubezne s domaci siti.
- Nacteni siti v setup AP docasne zapne STA jen na scan a po dokonceni se vrati zpet do AP.
- Vychozi lokalni adresa je `display.local`; stary default `hub75` se automaticky prejmenuje.
- Display znovu scrolluje sitove udaje: domaci Wi-Fi/IP nebo setup AP/heslo/web.
- Menic ma novy blok pro zadani IP nebo hostu bridge.
- Pridane vyhledani bridge pres mDNS sluzbu `_bridge-inverter._tcp`.
- Display bridge otestuje pres `/api/info` a ulozi ho do SPIFFS.
- Cteni hodnot menice pouziva ulozeny target misto pevneho `bridge.local`.
- README popisuje, ze nepripojeny display nejde hledat v domaci siti a prvni kontakt ma jit pres setup AP.

### Co je ted dulezite
- Prvni pripojeni jde pres AP `display` a web `http://192.168.4.1`.
- Kdyz se `.local` ztraci, jde pouzit primo IP adresa bridge.
- Kdyz mDNS funguje, display nabidne nalezene bridge v seznamu; kdyz ne, zustava rucni IP.
- Pro hledani samotnych displayu je potreba nejdriv setup AP, potom az `/api/info` a mDNS `_display._tcp`.

## UI Menic + intervaly scrollu

### Kratky interni souhrn
- V hlavicce je nove tlacitko `MÄ›niÄŤ` + placeholder stranka `inverter_settings.html`.
- Navigace ma 6 sloupcu na desktopu, aby se tlacitka veĹˇla do jednoho radku.
- Svatky a teplota/vlhkost se zobrazuji jen kazdych 5 minut.

### Co je ted dulezite
- Menu je pripravene pro budouci nastaveni menice.
- Scrolly neotravujĂ­ prilis casto.

## Menic graf + nastaveni

### Kratky interni souhrn
- Menic ma stranku s konfiguraci 8 slotu a limitem 8 aktivnich.
- Web API: `/inverter/display` (ulozeni nastaveni) + `/inverter/current` (aktualni hodnoty).
- Displej vykresluje 3px siroke grafy s vyskou 10px a mezerou 1px nad pismeny.
- Tiny 3x5 font je doplnen o pismena A-Z.

### Co je ted dulezite
- Uzivatel si nastavi, co se ma ukazovat a v jakem rozsahu.
- 8 sloupcu se vejde na sirku 64px a zustava citelnost.

## Menic barvy + UI

### Kratky interni souhrn
- Menic UI: odstraneny sloupec Slot, pridane Barva od/do (%).
- Nastaveni podporuje prechod barvy zelena<->cervena podle procent z rozsahu.

### Co je ted dulezite
- Uzivatel jen zapina sloty, poradi je pevne.
- Prahy barvy jdou nastavovat primo v procentech.

## Menic help + minimum pixel

### Kratky interni souhrn
- Menic UI: tlacitko ? otevre help s popisem hodnot.
- Graf: i mala nenulova hodnota sviti aspon 1px.

### Co je ted dulezite
- Uzivatel vidi rychle vyznam veliďż˝in.
- Male hodnoty uz nevypadaji jako nula.

## Menic 2 znaky + defaulty + ASCII + 30 kroku

### Kratky interni souhrn
- Popisky u slotu umi 2 znaky (vhodne pro B%/BW/AC/PW).
- Defaultni nastaveni menice odpovida nejcastejsim hodnotam.
- Tiny 3x5 font doplnen o ASCII znaky (vcetne %).
- Graf ma 30 kroku (3 kroky na kazdy radek).

### Co je ted dulezite
- Snazsi orientace v hodnotach baterie.
- Jemnejsi krokovani grafu je citelnejsi.

## Bridge data na displeji

### Kratky interni souhrn
- Spodni 2 radky HUB75 zobrazuji PV/AC/GRID/BAT z bridge (`bridge.local/api/inverter`).
- Hodnoty jsou barevne odlisene (PV/AC/GRID/BAT).
- Hodiny + spodni info se renderuji v jednom framu (bez blikani).
- Pridany tiny fonty 4x6 a 3x5 pro kompaktni zobrazeni.
- Spodni info pouziva tiny 3x5 a mezeru mezi hodnotami.
- Po scrollu svatku/teploty/vlhkosti se cas ihned vrati.

### Co je ted dulezite
- Display ted umi zobrazit hlavni hodnoty menice bez scrollu.
- Barevne odliseni zlepsuje citelnost na 64x32.

## AGENTS propojeni projektu

### Kratky interni souhrn
- AGENTS: doplneno nacteni instrukci i z partnerskeho projektu bridge.

### Co je ted dulezite
- Pri praci na kteremkoli z projektu jsou videt instrukce obou stran.

## Layout Y + default barvy

### Kratky interni souhrn
- Y pozice textu jsou centralne v `display_layout.*` (hodiny/scrolly/alarm banner).
- Hodiny pouzivaji Y offset od spodu, stejne jako scroll texty.
- Defaultni tema je CUSTOM (4) a pozadi RGB je 0/0/0.

### Co je ted dulezite
- Y ladeni je na jednom miste.
- Pozadi uz neskace na cervenou, kdyz jsou RGB nuly.

## MAX font diakritika + overlay API

### Kratky interni souhrn
- MAX 5x5 sada je nahrazena a zarovnana na spodni hranu 8px boxu.
- MAX diakritika je ulozena ve fontu (`display_font_max_diac_rows`).
- Pridane MAX overlay scroll API + barevne varianty textu/scrollu.

### Co je ted dulezite
- MAX diakritika je konzistentni a editovatelna ve fontu.
- MAX scroll muze bezet soubezne s hodinami (overlay).

## HUB75 - scroll bez pauzy sekund

### Kratky interni souhrn
- Denni rezim HUB75 je bez animace, animace zustava jen v noci.
- Pri scrollu se hodiny prekresluji i behem cekani, sekundy se nezastavuji.

### Co je ted dulezite
- Scroll uz nezpusobuje "zamrznuti" sekund pri zastaveni textu.

## HUB75 - cas + scroll svatek/teplota

### Kratky interni souhrn
- Scroll svatku/eventu a teploty/vlhkosti bezi dole, hodiny zustavaji nahoĹ™e.
- Pridan overlay scroll s callbackem pro hodiny a staticky layer renderer.
- Y svatku je definice `DISPLAY_SVATEK_Y_OFFSET`.

### Co je ted dulezite
- Cely displej se uz neprepisuje pri scrollech, cas je porad videt.

## HUB75 - posun hodin + ambient offset

### Kratky interni souhrn
- Hodiny na HUB75 jsou posunute o 2 px vyse.
- Defaultni `ambient_offset` je 5.

### Co je ted dulezite
- LepĹˇĂ­ pozice hodin a viditelnost pri nizkem okolnim svetle bez rucniho nastavovani.

## HUB75 - blend animace + blikani dvojtecek

### Kratky interni souhrn
- Denni rezim HUB75 pouziva blend animaci (stejnou jako nocni), ne vertikalni preklop.
- Ve dne blikaji obe dvojtecky, v noci jsou stale svitici.

### Co je ted dulezite
- Animace je klidnejsi a dvojtecky se chovaji konzistentne s den/noc rezimem.

## HUB75 - 64x32 defaulty + README

### Kratky interni souhrn
- `sdkconfig.defaults` prepnuto na 64x32 (1/16 scan) a `E=-1`.
- README upraven pro 64x32: E pin je vypnuty a je dopsana poznamka pro 1/32 scan.

### Co je ted dulezite
- Defaulty a dokumentace odpovidaji realnemu 64x32 nastaveni bez E pinu.

## HUB75 - E pred A + testovaci duha

### Kratky interni souhrn
- Adresy HUB75 premapovane tak, aby `E` bylo pred `A` (E=GPIO18, A=8, B=9, C=10, D=11).
- Ridici piny zustavaji `CLK=12`, `LAT=13`, `OE=14`.
- Piezo presunute na GPIO40.
- Aktualizovany pinout v README a v `HUB75_PCB_pinout.svg`.
- Do SPIFFS pridany `rainbow_64x32.svg` a `rainbow_64x64.svg` + doplneny `files.txt`.

### Co je ted dulezite
- Kabelaz jde poporadku bez krizeni a E je pripraveno pro 1/32 scan.
- Rychly vizualni test pro 64x32/64x64 panel.

## Kconfig - 64x64 1/32 scan

### Kratky interni souhrn
- Pridana volba pro HUB75 64x64 1/32 scan v menuconfigu.
- `sdkconfig.defaults` nastaveno na 64x64 panel a viewport.

### Co je ted dulezite
- 64x64 lze nastavit standardne pres Kconfig, bez rucnich editaci.

## Piezo - prepinac klidoveho stavu (HIGH/LOW)

### Kratky interni souhrn
- Pridany `piezo_idle_high` do `config.ini` (aktivni HIGH/LOW).
- Piezo PWM respektuje klidovy stav (invertuje duty pri idle HIGH).
- Web API `/alarm/volume` vraci i uklada `piezo_idle_high`.
- V Nastaveni hodin je novy prepinac klidoveho stavu piezo.

### Co je ted dulezite
- Lze snadno prepnout aktivni LOW/HIGH bez preflashovani.

## Ambient + mdns hub75

### Kratky interni souhrn
- Ambient oneshot cteni zapnute, vyhlazeni zrychlene (EMA + hystereze).
- Kalibrace ADC pro LED senzor doladena.
- Web refresh ambient hodnoty je rychlejsi.
- Default mDNS host je `hub75` (hub75.local).

### Co je ted dulezite
- Jas reaguje rychleji a mDNS je jednodussi pro HUB75.

## OTA nazvy + cleanup

### Kratky interni souhrn
- OTA firmware name je `display_hub75_<env>` v `OTA_PATHS.h`.
- V `MY_OTA.h` odstranen stary FOTA blok (nepouzivany), zustal jen `OTA_NVS_KEY`.

### Co je ted dulezite
- OTA bere spravne pojmenovane binarky a konfigurace je prehlednejsi.

## SW ISR + ambient ladeni

### Kratky interni souhrn
- SW1/SW2 obsluha je zpet na ISR jako v `hodiny_v2`, log jen kazdy 10. stisk.
- Ambient senzor ma EMA filtr + hysterezi a rychlejsi web refresh.
- Kalibrace ADC pro LED senzor je doladena (ADC_MIN/ADC_MAX).

### Co je ted dulezite
- Tlacitka reaguji spolehlive a jas neblika.

## HUB75 - pinout od GPIO5, bez USB pinu

### Kratky interni souhrn
- HUB75 GPIO mapovani je premapovane na sekvenci od GPIO5 po pouzdre, s preskocenim GPIO3, GPIO46 a USB pinu 19/20.
- RIDICI piny jsou `CLK=11`, `LAT=12`, `OE=13`, `E=-1`.
- `sdkconfig` i `sdkconfig.defaults` jsou srovnane s timto pinoutem.
- README ma aktualizovany HUB75 pinout.
- SW1/SW2 jsou presunute na GPIO38/39 kvuli octal PSRAM.
- PIEZO je presunute na GPIO21 kvuli strap pinu.

### Co je ted dulezite
- GPIO4 je volne pro ambient LED a USB piny 19/20 zustavaji volne.

## HUB75 - custom PCB pinout bez strap

### Kratky interni souhrn
- HUB75 pinout presunut na pravou/spodni stranu ESP32-S3 (serazeno "seshora dolu").
- Aktivovan pin E pro 1/32 scan (GPIO12).
- HUB75 pinout upraven tak, aby nepouzival GPIO33-37.
- Tlacitka presunuta na GPIO15/16, piezo na GPIO3.
- Aktualizovany pinout v README.
 - Ambient LED senzor nastaven na GPIO4 (ADC_CHANNEL_3).

### Nove HUB75 piny (SDK)
- R1=GPIO42, G1=GPIO41, B1=GPIO40
- R2=GPIO39, G2=GPIO38, B2=GPIO48
- A=GPIO47, B=GPIO21, C=GPIO14, D=GPIO13, E=GPIO12
- CLK=GPIO11, LAT=GPIO10, OE=GPIO9

### Co je ted dulezite
- Pinout je bez strap pinu a lepe navazuje na nove rozlozeni PCB.
- GPIO33-37 zustavaji volne kvuli podezreni na kolizi s PSRAM.

## AGENTS - Live Server kontrola UI (instrukce)

### Kratky interni souhrn
- Do `AGENTS.md` byla pridana instrukce, ze po upravach `spiffs/` se ma otevrit a zkontrolovat
  Live Server stranka na `http://127.0.0.1:5500/spiffs/index.html`.

### Co je ted dulezite
- Kontrola weboveho UI je konzistentni a nezapomina se po upravach.

## HUB75 - animace hodin + scroll clamp

### Kratky interni souhrn
- Hodiny na HUB75 maji vertikalni preklapeci animaci s kaskadou jako odometr (vcetne sekund).
- Dvojtecky jsou o 1 px niz, aby opticky sedely k fixedisk cislicim.
- Scroll text na HUB75 je osetren proti zapornemu Y (uz nevyleza nahore jen spodni cast).

### Co je ted dulezite
- Animace casu je plynula a prirozena i pri prechodu 9->0.
- Zmizely artefakty zbytku cifry dole a posun dvojtecek je korektni.

## HUB75 - nocni rezim bez animace

### Kratky interni souhrn
- V nocnim rezimu HUB75 hodiny prepne na staticky time render bez animaci.

### Co je ted dulezite
- Nocni rezim ma jednodussi, klidnejsi zobrazeni bez preklapeni cifer.

## HUB75 - nocni prolnuti + pevna dvojtecka

### Kratky interni souhrn
- V nocnim rezimu HUB75 je jemne prolnuti (12 kroku) pres celou cifru (sachovnice).
- Posledni dvojtecka v noci neblika a sviti trvale.
- Prolnuti je dodelane tak, aby nezustaval zbytek stare cifry.

### Co je ted dulezite
- Nocni zobrazeni je klidnejsi a nerusi blikani sekundove dvojtecky.

## HUB75 - barevne sety + web prepinac

### Kratky interni souhrn
- Pridane barevne sety pro HUB75 (kontrastni kombinace vhodne pro 3 bity).
- Ve webovem Nastaveni hodin je novy prepinac barevneho setu.
- Volba se uklada do `config.ini` jako `display_theme`.

### Co je ted dulezite
- Lze rychle prepinat kontrastni kombinace bez rekompilace.

## HUB75 - manual RGB + web slidery

### Kratky interni souhrn
- Pridan manualni RGB set pro HUB75 (pozadi + hodiny).
- Ve webovem Nastaveni hodin jsou RGB slidery pro pozadi i hodiny.
- Slidery maji barevny gradient a nahled mixovane barvy v jednom policku u nazvu.
- RGB hodnoty se ukladaji do `config.ini` jako `display_bg_*` a `display_clock_*`.
- Pro manualni RGB se nenulove hodnoty zvedaji na minimum, aby barvy nezhasinaly.

### Co je ted dulezite
- Barvy se daji doladit rucne primo z webu bez rekompilace.

## HUB75 / ESP32-S3 - fixedisk hodiny + kotveni na spodek viewportu

### Kratky interni souhrn
- HUB75 hodiny ted pouzivaji font `fixedisk 9x12` (stejny jako scroll).
- Text i hodiny jsou kotvene ke spodku 16px viewportu bez vertikalniho prevraceni radku.
- Blikani dvojtecky pouziva barvu pozadi, takze nevznika "dira".
- `sdkconfig.defaults` je srovnany s aktualnim menuconfig.
- Hodiny maji rucni X pozice a globalni X/Y offset pro rychle ladeni rozmisteni.
- Pozadi je vratene na cerveny debug odstin a dvojtecky jsou ve stejne barve jako text.
- Rozsah jasu na webu i v backendu je rozsiren na 0-255 (offset -255..255) pro ladeni.

### Co je ted dulezite
- Vzhled hodin a scroll textu je sjednoceny a sedi v 16px oblasti.
- Lze ladit pozadi a barvy centralne pres scene vrstvu.

## HUB75 / ESP32-S3 - diakritika a delsi nazvy budiku

### Kratky interni souhrn
- Diakritika ve scroll textu ma nastavitelne Y kotveni pro fixedisk a experimentalni rotaci v rendereru.
- Opravena kompilace fixedisk diakritiky (enumy DIAC_* jsou dostupne).
- Nazev budiku v FW i banneru unese delsi UTF-8 text.
- Budiky na webu ukazuji pocitadlo znaku jako u eventu (50 znaku).

### Co je ted dulezite
- Lze ladit diakritiku bez zmeny fontu v tabulce a UX v budicich je konzistentni s eventy.

## HUB75 / ESP32-S3 - DISPLAY headery sjednocene

### Kratky interni souhrn
- DISPLAY headery jsou presunute do `components/DISPLAY/include/`.
- Odstranene duplicity starych headeru a upravene include vazby.

### Co je ted dulezite
- Include path pro DISPLAY je jednotny a jednodussi.

## HUB75 / ESP32-S3 - MAX font data + emoji API

### Kratky interni souhrn
- MAX font data (5x8 diak + stopky 4x8) jsou vytazene do DISPLAY modulu.
- Pridane emoji kreslici funkce pro 5x5 a 9x12 (zatim bez parsovani v textu).
- Scroll text na HUB75 umi pouzit Y offset od spodu.

### Co je ted dulezite
- DISPLAY uz ma vlastni font data, zavislost na MAX se da pozdeji odstranit.

## HUB75 / ESP32-S3 - dvojtecka v hodinach o 1 px vyse

### Kratky interni souhrn
- Dvojtecka v HUB75 hodinach je v rendereru posunuta o 1 px vyse.
- Font `fixedisk 9x12` zustava beze zmeny (posun jen v hodinach).

### Co je ted dulezite
- Vzhled hodin je opticky lepe vycentrovany, textovy font zustava konzistentni.

## HUB75 / ESP32-S3 - render checkpoint s novym scroll fontem

### Kratky interni souhrn
- HUB75 render pipeline uz bezi pres novy framebuffer a scene vrstvu, ne jen primym kreslenim do backendu
- scroll text byl predelan na bitmap buffer misto puvodniho prekreslovani frame po frame
- pro scroll je novy font `fixedisk 9x12`
- budik uz pouziva UTF-8 scroll, takze je mozne realne testovat CZ texty pri zvoneni
- webovy test melodie umi zobrazit `BUDIK TEST`, aby se dal ladit alarm banner i bez cekani na realny alarm

### Co je ted dulezite
- low-level Matrix DMA backend zustava funkcni zaklad; zmeny se soustredily na vrstvu vykreslovani
- novy `fixedisk` font vypada na panelu lepe nez puvodni drobny text a je vhodny jako smer pro dalsi ladeni
- UTF-8 parser zustal zachovany
- pro `fixedisk` vznikla nova jednoducha lokalni diakritika pro mala pismena
- diakritika uz jde na panelu vyvolat, ale finalni anchor `9x16` textoveho boxu a definitivni poloha diakritiky jeste nejsou dodelane

### Na co navazat
1. Srovnat finalni kotveni `9x16` scroll boxu proti viewportu a az potom doladit diakritiku.
2. Prevest dalsi textove call sites na UTF-8 tam, kde ma byt podporena cestina.
3. Navrhnout samostatny velky clock font pro `64x16`.

## HUB75 / ESP32-S3 - Matrix DMA eval

### Kratky interni souhrn
- zalozena experiment vetva `hodiny_hub75_matrix_dma_eval`
- do projektu je pridana knihovna `ESP32-HUB75-MatrixPanel-DMA`
- je vytvoren adapter pod stavajici `DISPLAY` vrstvu, aby aplikace nemusela menit API
- build vendor knihovny je upraven pro cisty `ESP-IDF` bez `arduino` / `Adafruit-GFX`
- test na realnem panelu ukazuje, ze pri tomto backendu uz neblika obraz pri `WiFi`
- `menuconfig` je uklizeny tak, aby Matrix DMA byla hlavni volba teto vetve a legacy S3 driver byl jasne oddeleny
- `sdkconfig.defaults` uz odpovida aktualne funkcni Matrix DMA konfiguraci
- mapovani dostalo korekci X s wrap-around, ktera opravila bring-up obrazec bez ztraty posledniho sloupce

### Co je ted dulezite
- aktualni vykreslovani HUB75 bezi pres externi `MatrixPanel_I2S_DMA`, ne pres puvodni `display_hub75_s3_parallel`
- orientace se porad ridi pres `DISPLAY_VIEW_FLIP_X/FLIP_Y`
- cervene ladici pozadi bylo vratene pod cas i rolovany text
- pri rolovani jsou zatim videt tecky pred textem, takze bude potreba doladit parametry knihovny
- vendor volba `Adafruit GFX` zustava vypnuta, protoze projekt aktualne kresli pres vlastni `DISPLAY` vrstvu

### Na co navazat
1. Overit, ze stabilita pri `WiFi` plati i pri delsim provozu.
2. Doladit artefakty pred rolovanym textem:
   - `latch blanking`
   - `clkphase`
   - `double buffer`
   - barevna hloubka
3. Rozhodnout, jestli z toho bude novy hlavni HUB75 backend, nebo jen dalsi experiment v samostatne vetvi.

### Aktualni technicky zaver
- Driver uz nevypada jako hlavni problem. Matrix DMA backend je pro tenhle panel pouzitelny a stabilnejsi nez puvodni lokalni S3 backend.
- Dalsi etapa uz neni "opravit DMA", ale "prepsat vykreslovaci vrstvu pro HUB75":
  - novy font pro hodiny
  - novy scroll renderer
  - lepsi barevna strategie a kontrast
  - oddeleni ladiciho pozadi od normalniho provozu

## HUB75 / ESP32-S3 - technicky checkpoint

### Kratky interni souhrn
- nova vetev `hodiny_hub75_esp32s3`
- prvni funkcni port hodin na `HUB75 64x32`
- nova `DISPLAY` vrstva misto prime vazby na `MAX7219`
- overene zobrazeni textu a casu na realnem panelu
- pinout a zakladni mapovani pro `ESP32-S3` potvrzeny na HW
- aktualni HUB75 backend pro S3 jede pres `LCD_CAM` (i80) + DMA (`ESP32-S3 parallel engine`)
- doporuceny rezim pro stabilitu panelu: `ROWSCAN_DMA` (DMA shift, ale `LAT/OE/A..E` jako GPIO)

### Update (2026-03-11) - orientace a kalibrace
- oprava prohozeni hornich/spodnich radku HUB75 (spravne `R1/R2` mapovani)
- pridane `FLIP_X/FLIP_Y` pro rychle otoceni viewportu podle montaze panelu
- debug markery 4x4 v rozich pro kontrolu posunu a orientace (`DISPLAY_DEBUG_CORNER_MARKER`)
- oprava watchdog resetu u refresh tasku (IDLE0 dostane cas)

### Update (2026-03-11) - LCD_CAM DMA + stabilita
- pridan HUB75 backend pro ESP32-S3 pres `LCD_CAM i80+DMA` (ne `PARLIO`)
- v `menuconfig` pribyly volby pro ladeni `CLK` (2/5/10 MHz) a `PCLK` hrany/idle
- pridan `ROWSCAN_DMA` rezim, ktery resi posun o sloupec a cervene linky na nekterych panelech
- v bring-up rezimu pribyl obrazec `RGB squares 4x4` pro kontrolu zarovnani
- pridan double buffer (swap v `display_render()`), aby se zmensilo tearing pri rolovani

### Kratky post
Prvni HUB75 checkpoint je hotovy.

- novy smer projektu pro `ESP32-S3 + HUB75 64x32`
- text i hodiny se uz zobrazuji na realnem panelu
- aplikace dostala novou `DISPLAY` vrstvu misto prime vazby na `MAX7219`
- bezi S3 parallel backend pres `LCD_CAM i80+DMA`
- doporuceny rezim pro stabilitu: `ROWSCAN_DMA` (DMA shift, ale `LAT/OE/A..E` jako GPIO)

### Delsi post
Na vetvi `hodiny_hub75_esp32s3` je hotovy prvni realny bring-up HUB75 panelu.

Co se podarilo:
1. Vznikla nova obecna `DISPLAY` vrstva, aby logika hodin nebyla natvrdo svazana s `MAX7219`.
2. Pro `ESP32-S3` je pridany HUB75 pinout a konfigurace fyzickeho panelu i logickeho viewportu.
3. Na realnem `64x32` panelu uz funguje zobrazeni textu i jednoducheho casu.
4. Byly odstraneny prvni HW konflikty v pinoutu, hlavne mezi HUB75 adresami a tlacitky.

Co jeste neni finalni:
1. `FULLSTREAM` rezim (LAT/OE v datovem streamu) je panel-specificky a na nekterych panelech dela cervene linky (typicky radek 1 a 17).
2. V `ROWSCAN_DMA` muze nastaveni `ROW_HOLD_US` ovlivnit stabilitu/refresh (prilis vysoka hodnota -> nizky refresh, kamera vidi blikani).
3. Dalsi krok je doladit `FULLSTREAM`, aby byl stabilni i bez `ROWSCAN_DMA`.

## Souhrn release 1.58 -> 1.59

### Verze 2 (ESP32-S3 / `hodiny_v2`) - co komunikovat
- Alarm + Composer jsou dale vyladeny (UX, prehravani, test hlasitosti, klavesove zkratky).
- Globalni hlasitost piezo je sjednocena i pro hodinove pipnuti a test tonu.
- OTA upload pres web funguje (`/ota_upload`) a melodie maji robustni fallbacky.
- Uzivatelska data zustavaji po FS OTA zachovana (`config.ini`, `melodies.json`, `alarms.json`).
- `spiffs/alarms.json` neni soucasti release obsahu, aby se pri update neprepisovala uzivatelska data.

## Social release - sjednocena hlasitost pipnuti (kratky)
Maly update `alarm-v2`:

- hodinove pipnuti v celou ted pouziva stejnou globalni hlasitost jako budik
- test tonu v Nastaveni hodin je na stejne hlasitosti
- hlasitost se tedy ridi jednim nastavenim `volume_pct`

## Social release - sjednocena hlasitost pipnuti (delsi)
Zvukovy update pro konzistentni chovani piezo:

1. Hodinove pipnuti v celou uz nejede na pevne duty, ale bere globalni hlasitost budiku (`volume_pct`).
2. Test tonu v Nastaveni hodin byl sjednocen na stejnou hlasitost.
3. V backendu ALARM je pridana helper funkce `alarm_get_volume_duty_max()`, aby se prevod hlasitosti na PWM pouzival jednotne.

## Social release - zvuk + composer UX (kratky)
Dnesni update `alarm-v2`:

- budik ma plynulejsi zvoneni (rampa je 30s, bez rampy hraje ton souvisle)
- v Nastaveni hodin je nove `Test hlasitosti` + live preview pri posunu slideru
- Composer umi `Space` (play/stop), `P` (pauza) a sipky vlevo/vpravo pro vyber kroku s preview
- v Budicich je default predvolba dni nove `Kazdy den`

## Social release - zvuk + composer UX (delsi)
Technicky update zamereny na pouzitelnost zvuku a rychlejsi editaci melodii:

1. V ALARM backendu je upravena logika prehravani:
   - rampa hlasitosti je prodlouzena z 20s na 30s,
   - pri vypnute rampe se ton prehrava souvisle (bez rusivych useku),
   - mezera mezi opakovanim patternu je zkracena z 120 ms na 10 ms.
2. V Nastaveni hodin je pridano:
   - tlacitko `Test hlasitosti`,
   - live preview hlasitosti pri pohybu slideru pres `/alarm/volume_preview`.
3. Composer dostal nove klavesove ovladani:
   - `Space` = prehrat/stop,
   - `P` = vlozit pauzu,
   - sipky vlevo/vpravo = pohyb po krocich + zvukovy preview.
4. V Budicich je pri prvnim otevreni predvolena maska `Kazdy den`.

## Social release - OTA + ochrana dat (kratky)
Dalsi update `alarm-v2`:

- opraven web OTA upload (`/ota_upload`) - uz nevraci 404
- uzivatelska data se pri FS OTA neprepisuji (`config.ini`, `melodies.json`, `alarms.json`)
- default melodie jsou nove ve firmware (embedded `melodies_def.json` v komponente ALARM)
- kdyz `melodies.json` chybi/je rozbita, hodiny ji samy obnovi z defaultu

Commit: `87b7283`

## Social release - OTA + ochrana dat (delsi)
Technicky update zamereny na OTA stabilitu a ochranu uzivatelskych dat:

1. Doplnen backend endpoint `POST /ota_upload`, aby web OTA upload fungoval primo z prohlizece.
2. Default melodie jsme presunuli ze SPIFFS do komponenty `ALARM` (`EMBED_TXTFILES`), takze jsou soucasti firmware.
3. Pri startu plati bezpecny fallback melodii:
   - nejdriv `melodies.json` (uzivatel),
   - pak embedded `melodies_def.json`,
   - nakonec hardcoded fallback.
4. Kdyz `melodies.json` chybi nebo je nevalidni, automaticky se znovu vytvori.
5. `spiffs/files.txt` je vycisteny od uzivatelskych JSON/INI souboru, takze FS OTA neprepisuje osobni nastaveni.

Commit: `87b7283`

## Social release - dnesni update (kratky)
Dnesni update `alarm-v2`:

- hlasitost piezo je nove oddelena do samostatneho globalniho ramecku na strance Budiky
- stejny globalni ramecek hlasitosti je i v Nastaveni hodin (pod Kalibraci podsviceni)
- oprava tlacitka testu melodie: po dohrani se vrati zpet na `Test vybrane melodie`
- dny v budiku jsou sjednocene od pondeli

Commit: `3be4b04`

## Social release - dnesni update (delsi)
Vyladen UX po release Budiku a Composeru:

1. Globalni hlasitost piezo jsme oddelili od editoru budiku do vlastniho ramecku, aby bylo jasne, ze nejde o nastaveni jednoho konkretniho budiku.
2. Stejne globalni nastaveni hlasitosti je nove i na strance Nastaveni hodin, hned pod Kalibraci podsviceni.
3. Opravili jsme test melodie na strance Budiky: po dohrani se tlacitko korektne prepne zpet na `Test vybrane melodie`.
4. Poradi dni je vsude sjednoceno od pondeli, aby to odpovidalo beznemu CZ pouziti.

Technicky je to commit `3be4b04` na vetvi `alarm-v2`.

## Facebook - kratky post
Na vetvi `alarm-v2` je hotovy velky update Budiku + Composeru.

- nove Budiky (vice alarmu, dny v tydnu, test melodie, hlasitost, nabeh 20s)
- samostatny Composer melodii (klaviatura, tempo, editace kroku)
- opravene tempo (BPM) + max tempo az 600 BPM
- nacitani melodii bez restartu ESP (`/melody/reload`)
- prehravani od oznacene noty a lepsi UX ukladani

Po zmene `melodies.json` uz neni potreba restart. Staci znovu otevrit Budiky nebo Composer.

## Facebook - delsi post
Dokoncili jsme celou vetev `alarm-v2` - od prvni verze Budiku az po plny Composer.

Co je nove v Budicich:
- pohodlna editace vice budiku pod sebou
- vyber dni v tydnu + rychle predvolby
- test vybrane melodie
- nastaveni hlasitosti piezo a volitelny nabeh 20s
- nazev budiku a lepsi zobrazeni pri zvoneni

Co je nove v Composeru:
- klaviatura + delky not + pauza + tempo
- kontextove menu kroku (insert pred, duplikace, smazani, zmena delky)
- drag&drop presuny kroku
- transpozice +1 oktava
- prehravani od oznacene noty
- chytre ukladani:
  - stejny nazev = prepis puvodni melodie
  - zmeneny nazev = ulozeni jako nova melodie

Technicky:
- opravene BPM prepocitavani (tempo sedi)
- max tempo navyseno na 600 BPM
- pridany endpoint `/melody/reload` pro nacitani melodii bez restartu
- stabilnejsi endpointy a buffery pro delsi skladby

## GitHub - release notes
### Scope
Full `alarm-v2` branch summary (Alarm page + Composer page + backend APIs).

### Highlights (Alarm)
- Multi-alarm management UI.
- Day-of-week scheduling with presets.
- Melody test from alarm page.
- Piezo volume control and optional 20s ramp-up.
- Alarm label support and display-related UX fixes.
- Improved ring lifecycle and stop behavior.

### Highlights (Composer)
- Dedicated melody composer page.
- Piano keyboard input, note lengths, rest, BPM control.
- Context actions: edit/insert/duplicate/delete step.
- Drag & drop step reorder.
- Octave transpose (+1 octave).
- Playback from selected step.
- Improved save semantics after template load:
  - same name -> overwrite source melody
  - changed name -> create new melody

### Timing and stability
- Fixed BPM timing (removed double scaling issue).
- Increased supported BPM range to `600`.
- Added tiny gap for same consecutive notes to improve piezo articulation.
- Increased limits/buffers for longer melody patterns.
- More robust `/melody/list` memory allocation fallback.

### Hot reload of melodies (no reboot)
- Added `POST /melody/reload`.
- `composer.html` and `alarm.html` reload melodies from SPIFFS on page open.
- Editing `melodies.json` no longer requires ESP reboot.

### Changed files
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

### Reference
- Branch: `alarm-v2`
- Key commits:
  - `101a1f6`
  - `51dd569`
  - `7d581ae`
  - `5cecaa2`
  - `c468a4c`
  - `752ea66`
