# DoBi AI04-C3 • offline hardwaretest 0.3.1

Zelfstandig ESP-IDF-project. Bouw vanuit DoBi-sovereign/hardware-test.
De meegeleverde AudioCodec en Es8311AudioCodec komen uit rleusden/xiaozhi-sovereign,
ESP32-Freenove-Firmware/main/audio en audio/codecs (zie LICENSE).
Board- en Settings-afhankelijkheden verwijderd, geen NVS-volume, lees- en schrijffouten stoppen de test.
De pinnen in main/config.h zijn hypothesen, ook waar het originele commentaar OK zegt.

## Eerst veiligstellen

Gebruik het experimentele exemplaar. Laat het referentie-exemplaar intact.
De test vervangt bootloader, partitietabel en applicatie. Ook instellingen kunnen verloren gaan.
Gebruik een ESP-IDF 6.1 terminal met esptool 5. Vervang COM14 door je poort.
Gebruik uitsluitend native USB Serial/JTAG. GPIO20 en GPIO21 zijn voor de voeding.
De build weigert andere primaire consoles. Pak de volledige zip in een nieuwe map uit.
Gebruik de submap dobi met CMakeLists.txt en bootloader_components.
Op Xandria vanuit die submap:

    sudo docker run --rm -v "$PWD:/project" -w /project espressif/idf:v6.1 sh build-verified.sh

Alleen doorgaan na OK en SHA256. Het script controleert beide hooks in de ELF,
zoekt directe aanroepen en controleert de bootloader op offset 0. Bij afwijkende
disassembleruitvoer kan handmatige controle nodig zijn. De firmware stuurt
GPIO21 hoog vóór en na bootloader_init en opnieuw in app_main. De ROM start
eerder. Het tijdstip van USB-verlies zegt niets definitiefs over de spanning.
Vergelijk een koude start met ingedrukte knop met een reset via de monitor.
Meet zo mogelijk GPIO21 en de 3,3V-rail gelijktijdig tijdens de eerste 500 ms.
De melding DoBi 0.3.1 na reset of het menu via ? bevestigt dat de app draait.
Bij een oude UART-configuratie: kies in idf.py menuconfig de primaire USB Serial/JTAG-console.
Kopieer na succesvolle build build/merged-binary.bin naar Windows. Gebruik daar
na de onderstaande back-upcontroles esptool met het actuele COM-nummer.

    esptool --chip esp32c3 -p COM14 flash-id
    esptool --chip esp32c3 -p COM14 get-security-info

Stop bij afwijkend type, andere flashgrootte dan 8 MB, secure boot, flash-encryptie,
beperkte downloadmodus of onduidelijke herstelmogelijkheid. Controleer dat je
handmatig in downloadmodus kunt komen vóór je schrijft. Maak een eigen back-up
van dit exemplaar terwijl de originele app tussen de metingen niet opstart.

    esptool --chip esp32c3 -p COM14 --after no-reset read-flash 0 0x800000 dobi-original.bin
    esptool --chip esp32c3 -p COM14 verify-flash 0 dobi-original.bin

Bewaar de geverifieerde dump privé buiten de repo. Deze kan sleutels bevatten.
Alleen na geslaagde controles en controle van de print op conflicten met de testpinnen:

    esptool --chip esp32c3 -p COM14 -b 115200 write-flash 0x0 merged-binary.bin

Geen erase-flash nodig. Bij herstel op hetzelfde onbeveiligde exemplaar vanuit downloadmodus:

    esptool --chip esp32c3 -p COM14 --after no-reset write-flash 0 dobi-original.bin
    esptool --chip esp32c3 -p COM14 verify-flash 0 dobi-original.bin

## Meetvolgorde

Houd de knop bij starten aanvankelijk vast. app_main stuurt GPIO21 hoog en maakt
GPIO20 ingang zonder interne pulls. De bootloader draait eerder. Test eerst zonder
USB op accu of de voeding na loslaten aanblijft. Controleer bij twijfel GPIO21
en de voedingsrail met een meter. Sluit USB aan voor de seriële monitor (115200).
USB kan uitschakelen maskeren. Test x pas als je weet hoe je opnieuw kunt starten.
Er is nog geen automatische uitschakeling bij lang indrukken. Typ ? voor het menu.
Elk commando wordt afzonderlijk uitgevoerd. Druk zo nodig op Enter.

| Toets | Meting en beoordelingscriterium |
|---|---|
| w | Observeer 10 s de ruwe GPIO20-overgangen. Start los, druk kort in, laat los. Herhaal. Instabiel in rust kan op een zwevende ingang wijzen. |
| x | Bevestig binnen 5 s met hoofdletter Y. GPIO21 wordt laag, de applicatie wacht op reset als USB voeding blijft leveren. Brownout-beveiliging blijft ongewijzigd. |
| i | SDA0/SCL1. Verwacht ACK op 0x18 en registers FD/FE samen 8311. 0x19 en 0x40–43 worden ook gepeild. NOT_FOUND op ongebruikte adressen is normaal. Bij timeout eerst voeding, pull-ups en bedrading controleren. Een tweede ACK bewijst geen ES7210. |
| l | GPIO2. Noteer per stap 1–4 welke positie rood, groen en blauw wordt. Vier leds visueel bevestigd op AI04-RGB-5050-V1.2. |
| b | GPIO3, ADC1 kanaal 3. Tien ruwe waarden. Vergelijk met een onafhankelijke meting op het meetpunt bij twee accuniveaus. Spanningsdeler onbekend. |
| k | GPIO9 vijf seconden uitlezen, eenmaal kort indrukken en loslaten. Vrijlaten bij reset. Dit test alleen de mogelijke BOOT-knop. |
| m | Eerst stilte, dan opnieuw met spraak vanaf REC. Vergelijk AC RMS, DC en piek. Een duidelijke stijging zonder aanhoudende clipping is een aanwijzing voor werkende opname. |
| p | Pas na controle van GPIO10 als actief hoge PA-enable. Spreek tijdens REC. Controleer of je eigen seconde spraak herkenbaar terugkomt. Begin op afstand van je oor. De opname blijft in RAM. |

Bij m en p wordt GPIO10 laag gestuurd, uitsluitend tijdens afspelen hoog.
Gebruik beide pas wanneer dit elektrisch verantwoord is. ID-controle blokkeert
codecinitialisatie bij afwijking. Bij mislukte ID-uitlezing ook de klokbehoefte
controleren, de test start MCLK pas na identificatie. Bij een reset de eerste
ESP-fout bewaren. De codec gebruikt de foutafhandeling van XiaoZhi.
Meet tijdens opname WS5 = 24 kHz en MCLK8 = 6,144 MHz. Bij twee slots van 16 bits
verwacht je BCLK7 = 768 kHz. Controleer DIN6 tijdens spreken en DOUT4 tijdens replay.
Een geslaagde replay bewijst de audioketen als geheel. Voor afzonderlijke bevestiging
van de PA-pin en de klokken is een meting nodig.

GPIO12 en GPIO13 worden niet geconfigureerd. Eerst chipvariant en flashverbindingen
verifiëren. PCB-versie, hoofdknop en vijf seconden lang indrukken blijven open.
GPIO2/8/9 zijn strapping-pinnen. Verander hun niveaus niet extern tijdens reset.
https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html

## Vervolg naar XiaoZhi

Zie [voortgang en meetresultaten](../README.md).
