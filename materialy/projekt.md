# Bociek – ściąga projektu

Stan na 24.12.2026. Zbiór najważniejszych rzeczy dla następnych sesji. Szczegóły i pełne opisy pinów są w nagłówkach plików `.yaml`.

## 1. Programy

| Program | Katalog | Wersja | Na czym |
|---|---|---|---|
| Wspólny program modułów z ekranem | `firmware/moduly` | 0.33 stabilna na CYD 2,8", na innych ekranach testowa | CYD 2,8", 3,5" (dwie płytki), 4,3", 7" |
| Czujniki i małe płytki | `firmware/czujniki` | 0.3.0 (S2 Mini 0.3.1, T-Display 0.4.1) | ESP8266, ESP32, S2 Mini, C3 OLED, T-Display |
| Sterownik kota: laser na trzech serwach | `firmware/kot` | 0.1.0, na płytce niesprawdzony | ESP32 DevKit |
| Rekuperator bez ekranu | `firmware/czujniki` | 0.2.3, z serwami 0.3.1 | ESP32 DevKit, KC868-A6 (serwa tylko PCA9685) |
| KinCony A16: rekuperator, kocioł, akwarium albo czujniki | `firmware/czujniki` | 0.6.1 na nr 2: radio 433 MHz odbiera piloty; zapamiętywanie na LCD do sprawdzenia | KC868-A16 |
| Miernik Wi-Fi z baterią | `firmware/esphome-miernik` | | T-Display |
| Starsze, osobne | `firmware/esphome-*` | | zastępuje je wspólny program |

- `pogodynka.yaml` to baza, `kociol.yaml` nakładka z rolami: Kocioł, Odbiór, Akwarium, Rekuperacja. Plik modułu (np. `pogpraca.yaml`; przy kotle `kociol28.yaml`)
  zawiera tylko nazwę, rolę i ustawienia pierwszego startu.
- Większe ekrany składa skrypt `plytki/<35|35r|43|7>/przygotuj*.py` z tych samych plików. Po zmianie w `moduly` sprawdzić, czy skrypty nadal pasują.
- `firmware/czujniki/role.h` używa plików z `../moduly` z flagą `BEZ_EKRANU`. Zmiana w `moduly/*.h` może więc zepsuć A16: kompilować oba.

## 2. Moduły w domu

| Moduł | Adres 192.168.1.x | Płytka | Rola, uwagi |
|---|---|---|---|
| TestTel (TT) | zmienny | CYD 2,8", …42664c | dawny domowy Bociek; testuje drogę zwykłego użytkownika: instalacja ze strony i aktualizacje z sieci (wersja przenośna, kanał testowy). Nie wgrywać po kablu ani przez OTA |
| Kocioł | .193 | CYD 2,8" | licznik podajnika, zasobnik, temperatury; od 30.12 0.84 z programem awaryjnym 1.7 i własnym podziałem |
| PogPraca | .106 | CYD 2,8" | **testowy**, bateria INA219 |
| Mobilna1 | .81 | CYD 2,8" | **testowy**, przenośny, bateria INA3221 |
| PogPiwnica / Webasto / Samochod | .187 / .194 / .83 | CYD 2,8" | odbiór i własne czujniki |
| pog-st7789 | .195 | CYD 2,8" | rekuperacja z ekspanderem PCF8575 |
| Rybki | .216 | CYD 2,8" | akwarium |
| Pogodynka 7 | .4 | 7" | odbiór, wgrywać przez sieć |
| Turkus | .111 | CYD 2,8" | **testowy** od 24.12, odbiór; zasilany z powerbanku, który odcina prąd przy małym poborze (ciemny ekran, sen), wtedy znika z sieci i dotknięcie go nie budzi; bateria bez miernika (`bateria_jest: "1"`), więc zasypia też na ładowarce; własny klucz API (`esphome-turkus` na stacjonarce) |
| Rekuperator ESP32 | .55 | ESP32 DevKit | **steruje domem, nie używać do prób** |
| C3 OLED / S2 Mini / ESP8266 | .65 / .66 / .103 | małe płytki | czujniki, w sieci modułów; ESP8266 od 24.12 (wcześniej własny program rekuperatora) |
| Wemos D1 R1 (duże) | .74 | ESP8266, 4 MB | czujniki 0.3.0 od 24.12, w sieci modułów; bez podłączonych czujników |
| Wemos D1 mini z OLED | .101 | ESP8266, OLED 64x48 | czujniki, od 24.12 wspólny program (wcześniej własny `rekuperacja_wemos_oled`) |
| rekuTEST / KC868-A6 / KC868-A16 nr 2 | .108 / .113 / .117 | bez ekranu dotykowego | tylko testy |

Adresy z DHCP mogą się zmienić. Moduły o nazwach `ESP32mini…` to stary program. Wpisy w Home Assistancie usuwa sam właściciel.

## 3. Płytki i piny

**Sterownik kota:** serwa GPIO33, 32 i 25, laser GPIO26, serwa z osobnego zasilacza 5 V ze wspólną masą. GPIO34–39 w ESP32 to tylko wejścia.
Test logiki: `narzedzia/test_kot.cpp`.

**Ekrany (czujnik 1 / czujnik 2 to DHT22 albo do 4 DS18B20, wykrywane same)**

| Płytka | Czujnik 1 / 2 | I2C (SDA / SCL) | Uwagi |
|---|---|---|---|
| CYD 2,8" ESP32-2432S028 | 22 / 27 | 16 / 17 (PCF8575) | bateria: SDA 23, SCL 22 albo 19 (wspólne z kartą SD); głośnik 26; dioda tylko czerwona |
| 3,5" JC3248W535C (S3, pojemnościowy) | 17 / 18 | 4 / 8 | bateria na 5 (tylko napięcie), dźwięk 42 / 2 / 41, podświetlenie 1 |
| 3,5" ESP32-3248S035R (rezystancyjny) | 22 / 21 | – | głośnik 26, podświetlenie 27, ST7796 |
| 4,3" JC4880P443C (P4 + C6) | 32 / 33 | 7 / 8 | najmocniejsza; ES8311, bateria SDA 33, SCL 32, podświetlenie 23 |
| 7" ESP32-8048S070C (S3) | 17 / 18 (z radiem: brak) | 19 / 20 | zasilacz min. 2 A, mało wolnej pamięci RAM; głośnik na P6 "Speak" (I2S: BCLK 0, LRCLK 18, DOUT 17, sprawdzone 25.12); od 7.04 na stałe |

**Kocioł, ekspander PCF8575:** termopara spalin MAX6675 na P15 = SCK, P16 = CS, P17 = SO, VCC z 3,3 V (od 0.71, test
`narzedzia/test_max6675.cpp`, sprawdzone na kotle 27.12). Tych linii nie przypisywać do podajnika, pompy ani zasilania.
Ekrany kotła (od 0.72): Wegiel, Spalanie, Porcja, Popiol; numery 51 i 52 zajęte (`E_POPIOL`, `E_DODAJ`), następny wolny 53. Test zasypu: `narzedzia/test_zasyp.cpp`.

Nazwa modułu i sieć przed instalacją (od 0.73): `strona/nvs.js` buduje w przeglądarce całą partycję NVS z przestrzenią `kolaj_start` (klucze `nazwa`, `ssid`, `haslo`), a `strona/instalator.js` dokłada ją do manifestu jako drugi plik. Program przy starcie przenosi dane do zwykłych ustawień i kasuje `kolaj_start` (`uklad.h`). Pola widać tylko dla programów z `"bociek_start": true` w manifeście (`manifest.py`). Hasło nie opuszcza przeglądarki inaczej niż kablem do modułu. Wpisanie danych nadpisuje całe NVS. Testy: `narzedzia/test_instalacja.cpp`, `narzedzia/test_sieci.cpp`. W panelu WWW i w HA nazwę zmienia pole „Nazwa modułu” (nazwa w sieci i w HA zostaje).

**Małe płytki**

| Płytka | DHT22 | DS18B20 | I2C (SDA / SCL) | Wejścia | Przekaźniki |
|---|---|---|---|---|---|
| ESP8266 | 14, 12 | 13 | – (wariant I2C: 4 / 5) | 4 | 5 (wariant I2C: 15) |
| ESP8266 z OLED Shield 64x48 | 14, 12 | 13 | 4 / 5 (z ekranem) | – | 15 |
| ESP8266 4x DHT | 14, 12, 13, 0 | – | 4 / 5 | – | 15 |
| ESP32 DevKit | 4, 27 | 18 | 21 / 22 | 32, 33 | 25, 26 |
| S2 Mini | 16, 18 | 33 | 8 / 9 | 35, 37 | 39, 40 |
| C3 OLED 0,42" | 3, 4 | 10 | 5 / 6 (z ekranem) | 2, 1 | 7, 0 |
| T-Display | 27, 26 | 25 | 17 / 13 | 33, 32 | 21, 22 |

**Rekuperator**

| | ESP32 DevKit | KC868-A6 | KC868-A16 (rev. 1.6) |
|---|---|---|---|
| Biegi 1 / 2 / 3 | 25 / 26 / 14 | przekaźniki 1 / 2 / 3 | wyjścia 1 / 2 / 3 |
| Zasilanie (styk NC) | 13 | przekaźnik 6 | wyjście 6 |
| DHT22 | 4, 27, 33, 23 | 5, 18, 23, 19 (gniazdo nRF) | 33, 14 |
| DS18B20 | 18 | 32 | 32 |
| I2C (SDA / SCL) | 16 / 17 | 4 / 15 | 4 / 5 (złącze P19) |
| Ekran | – | OLED 128x64 | LCD 20x4 (0x27), klawisze na 39 |

- Biegi wybiera się zwarciem przewodu wspólnego z jednym z trzech, bez 230 V. Gdy nic nie jest zwarte, rekuperator chodzi na biegu 1,
  dlatego wyłącza go osobny przekaźnik zasilania.
- **Dotychczasowy sterownik ścienny IB-Tron 3100 FAN 12V ver.3** (zdjęcia 25.12, opis z instrukcji Insbud): RJ-12 od lewej SI, HI, MED, LO, COM, +.
  COM = minus zasilania, + = plus 12 V, SI = sygnał zabrudzonego filtra (wejście sterownika). Zworka J3: GND = bieg przez zwarcie linii do COM,
  Vcc = bieg przez podanie + na linię. Od tego zależy, czy przewodem wspólnym przekaźników jest COM, czy +. Położenie J3 do sprawdzenia.
  Właściciel wybrał 25.12 zamianę na KC868-A6 (przekaźniki 1/2/3 = LO/MED/HI). Zasilania 230 V na razie nie przełączać.
- **OLED i testy KC868-A6 (od 0.2.4, `oled_a6.h`):** przycisk DOWNLOAD krótko = następna strona, 1,5 s na stronie Przekaźniki/Serwa = test, naciśnięcie = stop.
  Test klika 4 i 5; biegi 1-3 tylko po włączeniu „Test przekaźników - także biegi 1-3” i w trybie Auto (wyłącza się po 10 min), 6 nigdy. Test logiki: `narzedzia/test_oled_a6.cpp`.
- **Złącza KC868-A6 (ze schematu producenta, 2022; na V1.4SP porównać z napisami):** IIC (P4) = 3V, GND, SCL, SDA. IO-1 = GPIO32, IO-2 = GPIO33
  (obie linie mają już 4,7 kΩ do 3 V i 100 Ω w szeregu). Serial (P17) = GND, 3V, IO12, IO13. IO12 = pin startowy (na płytce 10 kΩ do masy):
  przy starcie musi być nisko, więc wolno tam dać tylko żółty z adaptera OpenTherm (0.3.0, `kc868a6_opentherm.yaml`: żółty IO12, pomarańczowy IO13). Pomarańczowy podaje 3,3 V i na IO12 zablokowałby start. Na płytce niesprawdzone.
  nRF24L01 (P2): 1 GND, 2 3V, 3 CE, 4 CS (5), 5 CLK (18), 6 MOSI (23), 7 MISO (19), 8 wolny.
- **A16 daje na wyjściach +12 V, to nie są styki.** Biegi tylko przez osobne przekaźniki z cewką 12 V.
- Serwa: PCA9685 na I2C, osobne zasilanie 5 V, wspólna masa.
- A16 potrzebuje 12 V także do pracy przez USB.

## 4. Sieć i Home Assistant

- Moduły rozmawiają po UDP 45028 (`synchro.h`, `siec.h`): do 20 modułów, wspólny `klucz_synchro` w `secrets.yaml`.
  Ekrany obsługują jeden kocioł i jeden rekuperator, dlatego płytki testowe mają „Widoczny dla modułów z ekranem” wyłączone.
- „Rozumiem” i odpowiedź na wiadomość zamykają okno na wszystkich modułach. Akcja HA: `esphome.<moduł>_wiadomosc`.
- Panele domowników za PIN-em i menu serwisowe (v0.32), od v0.41 wspólne na wszystkich modułach (`osoby.h`, test `narzedzia/test_osoby.cpp`): `materialy/domownicy.md`.
- Klucz szyfrowania do HA: `api_encryption_key` w `secrets.yaml` w katalogu kompilacji danego modułu. Każdy moduł ma swój. Nie przepisywać do czatu.

## 5. Kompilacja i wgrywanie

- Stacjonarka: ekrany, `%USERPROFILE%\dev\esphome-<moduł>`, pliki kopiuje `firmware/moduly/przygotuj.ps1 -Cel <katalog>`.
- SERV: małe płytki na USB, `%USERPROFILE%\dev`.
- Chmura (bez dostępu do modułów): skopiować pliki z `moduly` do katalogu z próbnym `secrets.yaml` (wzór: `secrets.przyklad.yaml`)
  i `esphome compile pogpraca.yaml`. ESPHome 2026.11.3. Program 2,8" zajmuje ok. 89% partycji.
- Testy logiki na komputerze: `narzedzia/test_*.cpp`. Kopia ustawień płytek bez ekranu: `narzedzia/kopia_ustawien.py`.
- Zdalne sprawdzanie ekranu: akcje `ekran`, `dotyk`, `zrzut`.

## 6. Zasady

- Testy tylko na PogPraca, Mobilna1 i Turkus, potem zbiorczo na resztę. Ekrany i dotyk sprawdza właściciel.
- Przed wgraniem zapisać ustawienia, po wgraniu porównać i sprawdzić kilka minut bez restartu.
- Wrócić do pytania o zgodę, gdy płytka zacznie naprawdę sterować rekuperatorem, Webasto albo kotłem.
- Pierwsze wgranie na obcą płytkę: kopia pamięci, chyba że właściciel powie inaczej.
- Sterowania kotłem i rekuperatorem nie zatwierdzać przez wiadomości na ekranie.

## 7. Pułapki

Pułapki przydatne innym dopisywać też do `strona/wiedza.json` (gałąź `main`, PL i EN, z oznaczeniem pewności); robi się z nich podstrona „Wiedza”.

- **Biały ekran CYD 2,8":** zły sterownik ekranu. Przytrzymać BOOT 8–20 s (następny sterownik i restart), w razie potrzeby zmniejszyć `ekran_spi`.
- **A16, wgrywanie po USB:** przed DOWNLOAD wyjąć oba moduły 433 MHz (P2, P7), bo zmieniają stany pinów startowych.
- **A16, klawisze nie działają:** kalibracja, DOWNLOAD przez 3 s. Każda płytka ma trochę inne napięcia. Dwa klawisze naraz są nie do odróżnienia.
- **A16 nr 1 nie startuje (23.12):** stanęła 3 minuty po wgraniu 0.4.0, z pamięci flash czyta same 0xFF. Najpewniej uszkodzona pamięć,
  przyczyna nieznana. Właściciel zdecydował 23.12, żeby na nr 2 wgrać 0.5.0 z obsługą 433 MHz.
- **A16 ze starym programem EspPiec:** wgranie przez sieć wymaga hasła OTA z pliku, z którego płytka była kompilowana.
- **Port szeregowy:** `dtr` i `rts` ustawić na False przed otwarciem, inaczej można trzymać ESP32 w resecie.
- **Płytki KinCony bez podłączonego ekranu:** działają, ale `id(ekran).update()` bez wykrytego ekranu zawiesza płytkę - zawsze najpierw `id(ekran).is_ready()`
  (A16 od 0.6.3). Czas mają z internetu (NTP); KC868-A6 ma też zegar DS1307, bez baterii po zaniku prądu czeka na Wi-Fi.
- **ESP8266 z I2C** ledwo mieści się w IRAM. **GPIO12** na ESP32 w stanie wysokim przy starcie blokuje uruchomienie.
- **Przycisk panelu nic nie robi w HA:** w opcjach modułu (integracja ESPHome) włączyć zezwolenie na wykonywanie akcji Home Assistanta.
  Wtyczki Tuya oznaczone w HA jako „unsupported” mogą nie mieć encji; do wypróbowania sceny z aplikacji Tuya.
- **Język ekranu (v0.47, `jezyk.h`):** napisy w programie piszemy po polsku, angielskie są w `firmware/moduly/jezyki/en.tsv` (polski, tabulator, angielski).
  Po każdej zmianie napisu: `python3 narzedzia/jezyk.py` (sprawdza `%d` / `%s`, znaki i skróty, robi `jezyk_en.h`); `--brak` pokazuje napisy bez tłumaczenia.
  Cały napis dla `lv_label_set_text` i wzór `str_sprintf` tłumaczą się same, kawałki sklejane przez `+` trzeba objąć `TL("...")`. Nie tłumaczyć porównań,
  kluczy zapisu, plików CSV ani nazw dla Home Assistanta. `jezyk.h` musi być pierwszy w `includes`. Napis z podstawieniem `${...}` nie zostanie znaleziony w tabeli.
  A16 i panel WWW modułu są nadal po polsku. Skrypty płytek pomijają `TL()` przy szukaniu (`plytki/zamiana.py`).
- **Części do włączenia przy kompilacji (v0.49):** trzy podstawienia w pliku modułu: `kociol_plik` (`piec.yaml` = sterownik kotła, `piec_brak.yaml` = tylko odbiór),
  `jezyki_plik` (`jezyk_pl.yaml` / `jezyk_en.yaml`), `zdalny_plik` (`zdalny.yaml` / `zdalny_brak.yaml`). Dyrektywy `#ifdef` w lambdzie YAML muszą być wcięte razem z kodem.
  Nowy sterujący kod kotła dopisywać do `piec.yaml`, a pusty odpowiednik skryptu do `piec_brak.yaml`.
- **Program awaryjny (v0.50, `firmware/awaryjny`, opis w `README.md`):** `podzial_plik: podzial_awaryjny.yaml` = program główny 2560 kB w `ota_0` (0x110000) i program awaryjny 1024 kB w `factory` (0x10000), NVS bez zmian. **Pułapka:** „bez zmian” tylko wtedy, gdy moduł miał już NVS 448 kB pod 0x390000; dwa domowe moduły po zmianie podziału przez Wi-Fi wstały z pustymi ustawieniami (licznik startów 1), więc przed zmianą sprawdzić Info → EEPROM (ok. 450 kB). Nota o startach w NVS `kolaj_awar` (`awaryjny_wspolny.h`). Do wgrania głównego moduł musi najpierw przejść w tryb awaryjny (akcja `tryb_awaryjny`). ESPHome liczy procent flash względem pierwszej partycji (1 MB), więc pokazuje ponad 100 %: patrzeć na bajty, limit 2 621 440. `allow_partition_access` tylko w programie awaryjnym, bo w głównym wyłączyłby samoczynne przejście po 5 nieudanych startach. Nigdy na module kotła. `printf` nano (jeszcze ok. 36 kB) odrzucony: nie zna `%zu`, a ESPHome używa go w komunikatach. Od 1.1: ekran Sieć i bateria (INA, `moduly/miekkie_i2c.h` wspólne z programem głównym), a samego awaryjnego aktualizuje się przez Wi-Fi w trybie awaryjnym (przepisuje się z `ota_0` na swoje miejsce, potem trzeba wgrać program główny). Od 1.2 dwie odmiany: `awaryjny_dom.yaml` (hasła z secrets.yaml) i `awaryjny_publiczny.yaml` (bez haseł, sam pobiera program główny ze strony). Wersja publiczna przenośna: `generuj_moduly.py 28p` + `zloz_przenosny.py` (build `modul28p-cyd28`); każda aktualizacja, także z HA, zaczyna się od `on_begin`, które przechodzi w tryb awaryjny.
- **„dangerous relocation: l32r: literal target out of range” przy łączeniu (24.12):** `main.cpp` jest już tak duży, że funkcje z szablonów (np. `std::stable_sort` na napisach)
  leżą za daleko od swoich stałych. Unikać ciężkich szablonów w plikach .h; gdy wróci przy zwykłym kodzie, spróbować flagi `-mtext-section-literals` (niesprawdzona).
- **Pakiet diagnostyczny (v0.51, `pakiet.h`):** plik `pakiet.txt` na SD. Każdy wiersz z tekstem użytkownika przechodzi przez `zamaz.h` (nazwy, adresy, cudzysłowy).
  Nowe pole z nazwą własną dopisać do `pakiet_nazwy()`; haseł, kluczy i adresu webhooka nie czytać tam wcale. Test: `narzedzia/test_zamaz.cpp`.
- **Dom z daleka (v0.49, `zdalny.h`):** moduł sam pyta Home Assistanta przez https (własny webhook na moduł, integracja `narzedzia/ha/custom_components/bociek_dom`).
  Adres jest jak hasło: nie logować go. Nie łączyć razem z pogodą (RAM). Testy: `narzedzia/test_zdalny.cpp` i `narzedzia/ha/test_bociek_dom.py`.
  v0.51: sesja TLS jest wznawiana (`client_session`); po błędzie albo zmianie serwera zapominana.
- **Oszczędzanie baterii (v0.46, `oszczedzanie.h`):** po godzinie bez dotykania moduł na baterii śpi i nie ma go w sieci. Przed wgrywaniem przez Wi-Fi
  dotknąć ekranu albo podłączyć ładowarkę. Logikę sprawdza `narzedzia/test_oszczedzanie.cpp`.
- **Pilot do radia (v0.54, `pilot.h`, `pilot.yaml`):** tylko moduły z pakietem `pilot.yaml`. Steruje `media_player` innego modułu akcjami Home Assistanta (moduł musi mieć w HA zgodę na akcje).
  Zatrzymuje przez `media_pause`, bo po `media_stop` radio samo wznawia po 20 s. Stacje wspólne z radiem: `radio_stacje.h`.
  Od v0.62 radio wybiera się w Menu -> Wybierz modul; `uklad.zrodlo` = `@` + nazwa (np. `@7 cali`), ekran główny `V_RADIO`. Nazwy encji w `pilot.yaml` (`pilot_radia`).
- **Blokada dotyku (v0.62, `blokada.h`):** przezroczysta zasłona na `lv_layer_top()`, `tick` trzyma ją nad oknami, przy budziku znika. Zębatka zasłony musi leżeć dokładnie na `u_zebatka`.
- **Szybka publikacja testowa (od 0.65, życzenie użytkownika 26.12):** dopisek `[tylko 28p]` w opisie commita na `main` kompiluje na GitHubie tylko ten moduł, resztę `strona/dociagnij.py` bierze z obecnej strony. Płytki: 28, 28p, 7, 43, 35, 35r (kilka po spacji); `[tylko strona]` bez kompilacji. Przed wydaniem stabilnym jeden pełny bieg bez dopisku.
- **Ustawienia w działach (v0.62):** `DZIALY` w `ekrany.h` dobiera grupy po krótkiej nazwie; nowa grupa bez wpisu trafia do działu Moduł. Generatory 4,3"/3,5"/7" dopisują Radio po `{"Wygas ekran", A_EKRAN_WYLACZ, 0}};`.
- **Pełny test poboru (v0.54, `pobor.h`, `pobor_praca.h`):** etapy po 9 s, potem lekki sen i 20 s głębokiego. Prąd ze snu pamięta średnia INA3221 (ok. 7 s); INA219 ma za krótką, więc bez głębokiego snu.
- **Monitor sieci (v0.61, od 0.63 zapisane pliki na ekranie 49 = `E_MONPLIKI`, klasa `MonPlik`; Wi-Fi włącza dopiero 1,5 s po zatrzymaniu radia, żeby ESPHome nie wzięło cudzych zdarzeń skanowania; `monitor_sieci.h`, ekran 48, `narzedzia/test_monitor.cpp`):** wyłącza Wi-Fi ESPHome jak WPS i skanuje kanały 1–13 sam; rodzaj zabezpieczeń daje tylko własny handler `SCAN_DONE` (ESPHome go nie podaje, a rekordy można odebrać raz, dlatego ostrzeżenia `wifi_esp32` są wtedy wyciszone). Tylko nasłuch, bez łączenia. Lista do 120 nadajników, najdawniejsze zostają w pliku `/sd/pogodynka/monitor/sieci-*.csv`. W tym czasie nie ma HA, OTA ani sieci modułów.
- **Zapis wykresu (v0.61, `wykres_sd.h`):** dyskietka w `duzy.h` → `/sd/pogodynka/wykresy/*.csv`; nowy rodzaj wykresu dopisać w `wykres_na_karte()`.
  Karta SD i INA mają wspólny IO23, dlatego zapis i pomiar idą po kolei w pętli programu.
- **Pułapka `l32r: literal target out of range`:** `main.cpp` jest za duży, stałe leżą za daleko od kodu. Na Mobilna1 rozwiązuje to `duzy_program.yaml` (składnik `skladniki/duzy_program`, flaga tylko dla C++). Od 0.58 także w wersjach publicznych 2,8" i 3,5" rezyst. (dodaje go `generuj_moduly.py`); domowe wersje na zwykłym ESP32 mogą go potrzebować przy następnym wzroście.
  Nie dawać `-Wa,--text-section-literals` w `build_flags`: zmienia też asembler ESP-IDF.
- **Piny miernika (v0.85, `szukaj_` w `bateria.h`):** IO23 z IO19 / IO22, potem całe złącze CN1 (IO27, IO22), zawsze w obu kolejnościach, tylko gdy na pinie nie ma DHT22, GPS ani licznika. BMP280 może być na tej samej parze.
  Do 0.84 na CN1 znajdowało go tylko ręczne Szukaj, a po zgubieniu już nie wracał. Test: `narzedzia/test_miernik_piny.cpp`.
- **Test poboru z miernikiem w innym module (v0.86, 35r i moduły z licznikiem, `POBOR_ZEWN`):** badany moduł zasilany przez INA innego modułu, akcja API `test_poboru(sekundy)`: 13 etapów z `pobor.h` po tyle sekund (po dotknięciu koniec),
  potem 12 s lekkiego snu i 16 s głębokiego: razem poniżej ok. 32 s, bo 35r z baterii sam odcina zasilanie przy małym poborze i nie wstaje (30.12, przy 4 × 16 s + 90 s; właściciel potwierdził przełącznik baterii). Do snu odczyt co sekundę, czyli Test miernikiem. Wartości czyta się z logu `bateria` modułu z miernikiem (co 10 s), etapy po czasie, bo od „bez Wi-Fi” badany moduł jest poza siecią.
- **Licznik i Samochód jako funkcja modułu (v0.87):** `uklad.u.fun` (`F_LICZNIK`, `F_SAMOCHOD`), a rola w sieci zostaje `Odbior`, bo starsze wersje nie znają nowych ról. Ekrany główne `V_LICZNIK` i `V_SAMOCHOD` są w `licznik_ekran.h`;
  własny ekran = `widok_glowny()` przy `G_WLASNY`. Zmiana Brak / Licznik / Samochód nie wymaga restartu. Pełny sterownik kotła jest wśród funkcji tylko w programach z `piec.yaml`; samo liczenie węgla to profil Kocioł w liczniku.
- **35r: czuwanie zamiast snu (v0.87, `oszczedzanie.h` `czuwa()`):** przy zgaszonym ekranie na baterii usypia sterownik ekranu i oszczędza Wi-Fi (w teście 30.12 ok. 99 mA), bo zasilanie baterii tej płytki odcina prąd przy małym poborze. Uśpienie przy bardzo słabej baterii zostaje.
- **Nauka baterii (v0.48, `ogniwo.h`):** pojemność, opór, krzywa napięcia, cykle i testy, tylko z INA219 / INA3221. Zapis w NVS `kolaj_bat`/`nauka`; zmiana rozmiaru `BatNauka`
  zeruje naukę, więc nowe pola dodawać rozważnie. Miernik widzi prąd baterii, nie ładowarki: część prądu ładowarki bierze sam moduł. Logikę sprawdza `narzedzia/test_ogniwo.cpp` (symulowane ogniwo).
- **Aktualizacja ze strony** (`nowosci.h`, tylko wersja publiczna): ESPHome uruchamia `on_update_available` tylko przy przejściu w stan "jest aktualizacja", po błędzie już nie,
  dlatego instalację zleca `nowosci.h`, a nie automatyka w YAML. Encję podłącza `generuj_moduly.py`. Test: `narzedzia/test_nowosci.cpp`.
- **Wykresy z 30 dni (v0.52, `trwaly.h`):** bateria i zasięg Wi-Fi w NVS `kolaj_wyk`, każdy dzień UTC osobno (`bateria0`..`bateria30`, `wifi0`..`wifi30`), zapis co godzinę i przed restartem albo snem. W RAM tylko dzisiejszy dzień; ekran czyta przez `wyk_widok`, zwalniany w `usun_podrzedna`. Zapis z v0.48–0.51 (7 dni razem) przenosi się sam; po powrocie do starszej wersji wykres zaczyna od zera. Na module z NVS 20 kB bez drugiej partycji zostaje tylko bieżący dzień (kopii na SD już nie ma). Bajt zasięgu: 7 bitów = −dBm, 127 = bez sieci, najstarszy bit = rozłączenie, 0 = brak danych. Test: `narzedzia/test_trwaly.cpp`.
- **Rekuperator przez OpenTherm:** `opentherm_brink.h` (łącze i odczyty), `opentherm_siec.h` (moduł „Rekuperacja” w sieci, ESP8266), `rek_protokol.h` (pakiety wspólne z `rek_siec.h`). Wemos: GPIO14 nadaje, GPIO12 odbiera; ESP32: GPIO22 i GPIO21.
  Pułapka: potwierdzenie polecenia (WRITE-ACK) nie znaczy, że rekuperator zmienił bieg, prawdę mówi przepływ. ID 72 podaje też komunikaty C3 i C6, nie tylko usterki. Szczegóły: `materialy/opentherm-adapter/README.md`.
- **Historia rekuperatora bez ekranu (`rek_siec.h`):** 5 wierszy po 168 godzin (4 temperatury x100, ciśnienie hPa x10 jako punkt 4), każdy w osobnym zapisie `HIST_KLUCZ + i`, raz na godzinę i w `on_shutdown`. Test: `narzedzia/test_rek_historia.cpp`.
- **Historia 30 dni i dziennik 128 wpisów (v0.52):** `historia.h` zwija zamknięte 6 godzin do NVS `T0`..`W5` (1,2 kB na wielkość), tylko przy historii we flashu (Ustawienia -> RAM); dokładne godziny zostają z 7 dni. `strony.h` ma 16 stron; strony spod starych numerów są przenoszone przy starcie.
- **Wykres na cały ekran (`duzy.h`):** przenosi ten sam obiekt LVGL; przed skasowaniem strony wołać `duzy.zamknij()`. Obiekt z `flex_grow` przed przeniesieniem wymaga `lv_obj_update_layout`, inaczej zostaje mu stara wysokość.
- **ESP32-P4 a rejestry GPIO:** `GPIO.out_w1ts` i podobne są strukturami (`.val`), a piny od IO32 mają osobne rejestry (`out1_w1ts`, `in1`). `1UL << 32` trafia w IO0, więc na 4,3" `miekkie_i2c.h` idzie przez `p4_*()` z `przygotuj43.py`. Po zmianie w tym pliku kompilować też 35 i 43.
- **`l32r: literal target out of range` przy linkowaniu (Xtensa):** program w jednym pliku `main.cpp` przerósł zasięg stałych. Pomaga `-Wa,--text-section-literals` w `build_flags` (ESPHome przepuszcza tylko `-D` i `-W`, więc `-m…` ginie bez słowa) (jest na 7" i 3,5" pojemn.; na P4 tej opcji nie ma, na 2,8" i 3,5" rezyst. na razie niepotrzebna).
- **Nowe numery ekranów:** `E_RADIO = 43` jest zajęte przez generator 4,3" i 3,5"; wolne od 45. Koniec listy `E_…` jest wzorcem w `przygotuj43.py`.
- **Bateria bez BMS:** usypianie przy niskim napięciu (`bat_sen`) działa na CYD 2,8"; na 3,5" JC3248W535 napisane, niesprawdzone. Na 3,5" JC3248W535 układ ładowania ma na schemacie
  wyprowadzenia jak IP5306 (wg opisu tego układu: ładuje do 4,2 V, odcina ok. 3,0 V), niesprawdzone pomiarem. Na 4,3" nieznane: nie rozładowywać do końca.
- **KC868:** PCF8574 najwyżej 100 kHz.
- **LVGL:** ekranu nie przebudowywać w obsłudze kliknięcia, tylko przez `lv_async_call`. Menu na 2,8" zostawia chwilowo tylko 12–13 kB RAM.
- **Flash (24.12):** co ile zajmuje i skąd wziąć miejsce: `materialy/pamiec-flash.md`.
- **Oszczędzanie RAM (v0.42):** `oszcz.h` (wspólne bity, zapis w module), grupa Ustawienia → RAM, początkowe wartości w `ram_wyl`. Nowe rzeczy, które
  zajmują ponad ok. 1 kB i nie są potrzebne cały czas, przydzielać na żądanie. `koc.s/g/d` to wskaźniki: bez `koc.przydziel()` wskazują zera we flashu,
  a zapis tam zawiesza moduł. Historia 7 dni ma dwie postacie (`historia.h`, test `narzedzia/test_historia.cpp`); 0.41 i starsze nie czytają zwartej.
  v0.43: zwarta historia i dziennik (`strony.h`, przestrzeń NVS `pogoda_dz`, test `narzedzia/test_dziennik.cpp`) są we flashu, w RAM tylko bieżąca godzina
  i 8 wpisów. `historia.dzis()` można wołać często, `zapytaj()` o starsze godziny wczytuje 1,7 kB na czujnik na 3 s. Zapis do flasha nie częściej niż raz na godzinę.
  Strona WWW gaśnie na 2,8" sama (`panel_www.h`), więc brak odpowiedzi na porcie 80 to nie awaria.
- **OTA „Unknown error from ESP” (24.12, PogPraca 0.41 → 0.42, 4 próby, także przy 35 kB wolnego RAM i −45 dBm):** błąd 0xFF w ESPHome to m.in. zerwane
  przesyłanie, nie odrzucony plik. Najpewniejsza przyczyna (niepotwierdzona na płytce): 0.41 zmniejszyła bufory odbiorcze Wi-Fi z 12 do 8, a w czasie OTA nikt
  nie czyta portu 45028 i jego kolejka trzyma 6 z nich. Od 0.43 jest ich 12, a gniazdo zamyka się na czas OTA. Nie schodzić poniżej 12.
  Sprawdzone 24.12 na dwóch płytkach: 3 z 3 aktualizacji Wi-Fi z 0.43 udane, najmniej wolnego RAM 47–50 kB (0.41: 19 kB).
  Nowy typ pakietu w `synchro.h` dopisywać przed `S_KONIEC` (0.44 odrzucała własny `S_WYNIK2`, rankingi się rozjechały); po zmianie rankingu uruchomić `narzedzia/test_ranking.cpp`.
  Moduł z 0.41 / 0.42 wgrać po USB. Przyczyna nieudanej aktualizacji jest od 0.43 w dzienniku modułu.
- **Skoki RAM po starcie:** najmniej wolnego jest w pierwszej minucie (Wi-Fi, prognoza, Home Assistant naraz). Log „Dolek RAM” podaje ile i kiedy;
  na resztę modułów 2,8" wersja idzie, gdy na PogPraca zostaje co najmniej 18 kB.
- **RAM na płytkach bez PSRAM (od v0.38):** ukryte napisy starej Pogodynki są kasowane po starcie, a ich nazwy wskazują na `lbl_n1`
  (kociol.yaml, `on_boot` -105): nowy taki napis dopisz do tej listy. Bufory Wi-Fi: odbiorcze 12, nadawcze 8; na S3 i P4 skrypty `przygotuj` usuwają ten limit.
- **Lista ustawień (`dodaj_poz`)** ma limit 128 pozycji i pisze błąd w logu, gdy go przekroczy. Do v0.38 było 88 i na kotle znikały ostatnie grupy.
- **Ekrany 7" obraca** `id(lcd).set_rotation` (nie LVGL), bo LVGL potrzebowałby drugiego bufora w pamięci wewnętrznej.
- **Płytka 3,5" rezystancyjna** ma z tyłu napis `ESP32-035` (zdjęcia właściciela z 15.12.2026): moduł ESP32-WROOM-32, złącza CN1 = 3.3V, IO21, IO22, GND
  i P3 = IO21, IO22, IO35, GND, więc to rodzina Sunton 3248S035, a nie LCDWiki E32R35T (tam I2C na IO25/IO32 i bateria na IO34). Napięcia baterii
  nie mierzy. Przy gnieździe BAT jest układ SO-8 z cewką 2,2 uH i przyciskiem SW1, FM5324GA (układ do powerbanków: ładowanie + 5 V; w spisie JLCPCB 2,9 V, 2 A, 4,2 V bez opisu, karty katalogowej nie sprawdzono). Najprostszy pomiar:
  dzielnik 2 x 100 k z BAT+ na wolny IO35 (tryb `ina219: "2"`), do zrobienia i sprawdzenia.
- **4,3" zawiesza się czasem wkrótce po starcie** (task_wdt, 0.32 i 0.39): główna pętla czeka bez końca, ekran wykluczony. Od 43.05 `skrzynka43.h`
  wypisuje na USB stosy zadań ("SKRZYNKA"). C6 zaktualizowany do 3.1.0 nie pomógł
  (24.12 znów restart z przyczyną „watchdog”), więc nie w nim był powód. Zapis "SKRZYNKA" z 24.12 (5:00 i 6:19, ten sam ślad): `loopTask` stoi w `ppa_do_operation`,
  czyli obrót ekranu 90° przez PPA w sterowniku LVGL nie dostaje końca pracy. Od 43.06 obraca procesor (`--wrap=ppa_register_client`), do sprawdzenia na płytce.
- **Pamięć flash / PSRAM odczytana z płytek:** T-Display 16 MB / brak (2 szt.; programy ustawiają na razie 4 MB), JC3248W535C 16 / 8 MB (2 szt.),
  7" 16 / 8 MB, 4,3" 16 MB (PSRAM 32 MB z oznaczenia modułu), C3 OLED 4 MB, S2 Mini 4 / 2 MB (PSRAM z oznaczenia), CYD 2,8", 3,5" rezystancyjny,
  DevKit, KC868-A6, ESP8266 i Wemos D1 mini 4 MB / brak. Bez odczytu (na stronie z gwiazdką): KC868-A16, esptool pokazał „Unknown”.
- **`on_boot` w plikach płytek musi być listą** (`- priority:`). Jako słownik kasuje `on_boot` z pakietów (S2 Mini 0.3.0 nie wchodziła do sieci modułów).
- **`przygotuj35.py` korzysta z `przygotuj43.py`:** dodatki tylko dla 4,3" trzeba w nim usunąć; po zmianie w 4,3" kompilować też 3,5".
- **GPS NEO-6M (od 0.74, `moduly/gps.yaml`, `gps.h`, `gps_ekran.h`):** tylko moduły 2,8" z podziałem awaryjnym. CN1: 3.3V, GND, TX modułu -> IO27 albo IO22 (Samochód: IO27 albo IO26), tylko odbiór.
  Od 0.89 także IO4 (czerwona dioda LED, trzeba ją wylutować; tylko wybór ręczny w GPS, Ustaw): CN1 zostaje dla czujników I2C, a IO35 dla CAN. Od 0.90 także IO35 (P3, bez lutowania, wybór ręczny), na zmianę z CAN i licznikiem: kto pierwszy, ten trzyma pin (`pogoda::io35_gps`). SDA/SCL na płytkach GPS z anteną to kompas (HMC5883L), nie GPS.
  Domyślnie Auto: po starcie i potem co minutę słucha przez 1,3 s pinu bez czujnika; są bajty = GPS, cisza = dalej szuka DHT22 / DS18B20. Na jednym pinie działa jedno z nich.
  Ok. 28 kB flash; bufor odbioru 2 kB tylko przy podłączonym GPS. Trasa: `trasy/RRRR-MM-DD_GG-MM.gpx` na SD, po każdym zapisie kompletna. Pozycji nie logować.
  Od 0.75 (`gps_wysylka.h`, `gps_siec.h`): miejsce auta w NVS `kolaj_gps`/`auto` (pierwszy postój 5 s po jeździe) oraz wysyłka tras na własny komputer, domyślnie wyłączona.
  Odbiornik: `python narzedzia/trasy_odbior.py [katalog]` (port 45029 UDP+TCP, tylko sieć lokalna); pokazuje kod, który wpisuje się w GPS -> Ustaw. Obie strony potwierdzają kod podpisem HMAC, trasa idzie nieszyfrowana. Wysłane pliki: `trasy/wyslane` na karcie.
- **Lista urządzeń (od 0.78, `lista_urz.h`, `urzadzenia.h`):** NVS `kolaj_urz`/`lista` (numerów rodzajów nie zmieniać), z niej wynika dawny zapis `ust` używany przy starcie. Szukanie porównuje; „nie odpowiada” usuwa tylko użytkownik.
  W emulatorze (`POKAZ_WWW`) szukanie zwraca zmyślone urządzenia.
- **Sprawdzanie aktualizacji (od 0.78):** robi je `nowosci.h` (90 s po starcie, potem co 6 h, w spokojnej chwili), a encja ma `update_interval: never`. Lokalna budowa 28p do wgrania na płytkę musi mieć adres `beta/firmware`, bo w kanale stabilnym tej płytki nie ma.
- **BMP280 / BME280 (od 0.77, `moduly/bme.yaml`, `czujnik_bme.h`, `bme280.h`):** tylko moduły 2,8" z podziałem awaryjnym, publiczna 2,8" nie ma na to flasha. Szuka co 30 s na IO23/IO19, na IO27/IO22 (gdy nie ma tam DHT, DS ani GPS)
  i na parze miernika baterii, w obu kolejnościach przewodów, adresy 0x76 i 0x77. Miejsce pamięta w NVS `kolaj_urz`/`bme`. Zajmuje piny przez `czujniki.zajmij(p)`, po 5 min bez odpowiedzi oddaje.
  Temperatura i wilgotność wchodzą na czujnik 0 albo 1 (tam, gdzie nie ma DHT22), więc `CZUJNIKI` się nie zmienia; ciśnienie: encja `bme_cisnienie`, `bme.w` (`WykDni`, hPa x 10), ekran `E_CISWYK` = 55 (54 zostaje dla Kota). Ciśnienie jest bezwzględne, nie na poziomie morza.
- **BMP180, dwa czujniki ciśnienia, kompas i żyroskop (od 0.88, `ruch_czip.h`, `ruch.h`, `ruch_ekran.h`, ekran `E_RUCH` = 70):** ta sama para przewodów I2C co BMP280. Ciśnienie: BMP180 zawsze 0x77, BMP280/BME280 obok niego musi mieć 0x76 (SDO do GND, CSB do 3,3 V); główny wybiera się w Czujnikach, drugi zastępuje go, gdy ten zamilknie. Kompas GY-271 to HMC5883L 0x1E albo QMC5883L 0x0D (nowsze QMC5883P 0x2C); mierzy tylko kierunek. Przechył i przeciążenia: MPU6050 0x68 (pod tym adresem bywa też DS3231, dlatego najpierw sam odczyt numeru).
- **Dwa kompasy (od 0.90):** GY-271 (zwykle QMC5883L, 0x0D) i kompas płytki GPS (zwykle HMC5883L, 0x1E) mogą być razem, gdy mają różne adresy; wybór na ekranie „Kompas i przechył”, kalibracja osobna dla typu (NVS `kompasy`). W 0.88 i 0.89 dwa kompasy naraz przełączały się same i traciły kalibrację. Dwa o tym samym adresie nie zadziałają. Test: `narzedzia/test_kompasy.cpp`.
- **Szczegóły urządzenia i LCD 2004/1602 (od 0.92, tylko `Z_BME`; LCD 20x4 z płytką HW-61 rozpoznany i działa na Mobilna1 przy 3,3 V):** dotknięcie wiersza na „Podłączone” otwiera `urz_ekran.h` (odczyty na żywo). LCD na PCF8574 (0x20–0x27, 0x38–0x3F) włącza tylko użytkownik, bo zapis przestawia wyjścia i ruszyłby przekaźniki; bez zgody wyłącznie odczyt. Obiekt nazywa się `lcd_zn` (`lcd` to ekran główny w ESPHome). Płytka LCD przy 5 V podciąga SDA/SCL do 5 V: potrzebny konwerter poziomów albo zdjęte jej rezystory 4,7 kΩ.
- **Wejścia z nazwami (0.93, tylko `Z_BME`; na płytce jeszcze niesprawdzone):** `we_lista.h` (logika, test `narzedzia/test_wejscia_i2c.cpp`), `we_i2c.h` (odczyt co 100 ms), `we_ekran.h`. Do 8 wejść na dwóch ekspanderach i IO35 (czujnik ruchu na złączu P3, gdy nie zajmuje go GPS, licznik ani CAN). Układ rozpoznawany samym odczytem 46 bajtów: PCF8574 powtarza bajt, PCF8575 dwa, MCP23017 swoje 22 rejestry; zapis numeru rejestru do PCF przestawiłby wyjścia, dlatego przy 0x20–0x27 i 0x38–0x3F nic nie wysyłamy. PCF8575 z wszystkimi nogami w tym samym stanie wygląda jak PCF8574. W MCP ustawiane są tylko wybrane nogi (wejście, podciąganie), A7 i B7 pominięte (według producenta tylko wyjścia). NVS `kolaj_urz`/`wejscia`. W HA „Wejście 1–8” i „Wejścia”; nieużywane są ukryte, nowe pojawia się po restarcie. Obiekt `wejscia` to nadal PCF8575 kotła, nowy nazywa się `wej`.
- **Wyjścia i przekaźniki (0.94, tylko `Z_BME`; 4 przekaźniki na porcie B MCP23017 działają na M1, PCF8574/8575 niesprawdzone):** `wy_lista.h` (logika, test `narzedzia/test_wyjscia.cpp`), `wy_i2c.h`, `wy_ekran.h`. Do 8 wyjść na trzech ekspanderach (PCF8574, PCF8575, MCP23017). Noga zostaje nietknięta, dopóki użytkownik nie wybierze stanu włączającego. Po starcie, przed restartem i po zaniku zasilania ekspandera wszystko wyłączone; można ustawić, że wyjście samo gaśnie. HA: `wyj1`–`wyj8`, nowe po restarcie. Zawieszony moduł zostawia ekspander w ostatnim stanie, więc nie do grzałek i bram.
- **Blokada ekspanderów (0.94):** nowy ekspander tylko czytamy. Próba LCD i wyjścia dopiero po przytrzymaniu „Nic niebezpiecznego, odblokuj” na jego ekranie (NVS `kolaj_urz`/`zgody`). Działający LCD i wejścia liczą się jako potwierdzone.
- **Obsługiwane (0.94):** `obslugiwane.h` ma opis i piny każdego modułu. Nowy moduł albo inny pin w programie = poprawić też tam.
- **8 × DHT22 na MCP23017 (0.95, tylko `Z_BME`; działa na M1 z zielonym QYF-881, próba 0.94.5):** `dht8_lista.h` (odczyt i rozpoznanie bitów), `dht8_i2c.h`, `dht8_ekran.h`; testy `test_dht8.cpp` i `test_dht8_i2c.cpp` (prawdziwa magistrala na udawanych pinach). Nogi A0–A6 i B0–B6, port w całości co ok. 18 µs przez ok. 5,5 ms z zatrzymanymi przerwaniami na jednym rdzeniu, co 30 s. Zegar jest wtedy zwykłym wyjściem (ok. 500 kHz). Na czas odczytu IOCON.BANK = 1 i SEQOP = 1, potem i po restarcie wraca do 0. Powyżej 23 µs na próbkę odczyt odrzucamy. PCF8574 i PCF8575 się nie nadają (100 kHz / 400 kHz bez ciągłego odczytu jednego portu). HA: `dht1_t`–`dht8_h`. SDA potrzebuje podciągania na płytce (4,7–10 kΩ): samo wewnętrzne jest za wolne; program mierzy narastanie i dobiera tempo. DHT11 też działa (start 19 ms). Wynik szukania jest na ekranie i w dzienniku. Na QYF-881 (słabe podciąganie SDA) próbki idą co ok. 23 µs, a nasłuch zaczyna się po odpowiedzi czujnika: dekoder przyjmuje 38-41 stanów (brakujące pierwsze bity to zawsze zera) i przy dwóch próbkach stanu 1 patrzy na długość całego bitu (0.94.4).
- **Aktualizacje (0.94, tylko 28p):** lista zmian jedzie w `summary` manifestu (`zmiany.py`, funkcja `streszczenie`; angielski z `moduly/changelog_en.txt`, bez wpisu zostaje polski). Moduł pokazuje wersje od swojej do nowej (`zmiany_od` w `nowosci.h`), bez dodatkowego połączenia.
- **Ekran „Podłączone” (od 0.91, dawniej „Szukaj urządzeń”):** Ustawienia → Czujniki, bateria. Gdy na IO27/IO22 nic nie odpowiada, `MiekkieI2C::podciaga` sprawdza, czy linie mają napięcie z modułu, i podpowiada przyczynę. BMP280 z CSB na masie przechodzi w SPI i milczy aż do odłączenia zasilania.
- **BMP280 niewidoczny (od 0.89):** przyjmowane też wczesne BMP280 (id 0x56, 0x57), reset nie musi być potwierdzony, kalibracja czytana do 4 razy. Gdy pod 0x76/0x77 coś odpowiada, a nie zostaje przyjęte, dziennik podaje numer id i powód.
- **Nasłuch CAN (od 0.89, `moduly/can.yaml`, `can_dane.h`, `can_sluch.h`, `can_ekran.h`, `can_strona.h`, ekran `E_CAN` = 71):** tylko 2,8" z programem awaryjnym. SN65HVD230 / VP230: 3V3 i GND z CN1, CRX do IO35 (P3), **CTX do 3,3 V, nie do ESP**; rezystor 120 Ω na module wylutować.
  Moduł **nigdy nie nadaje**: sterownik TWAI w trybie samego słuchania (bez potwierdzeń ramek), bez pinu nadawania. Tego nie zmieniać bez decyzji właściciela.
  Prędkość znajduje sam (500, 100, 125, 250, 62,5, 83,3, 50, 1000, 33,3 kbit/s, po 0,9 s; wystarczy 5 poprawnych ramek), pamięta ostatnią. IO35 dzielone z licznikiem impulsów i wejściem kotła: jedno albo drugie.
  Ramki z przerwania trafiają do kolejki 1024 (20 kB, tylko gdy nasłuch włączony; mniej, gdy brakuje RAM), tabela 64 numerów. Zapis: `/sd/pomiary/can-0001.log` (format candump, do SavvyCAN) i `.txt` ze znacznikami; nowy plik co 40 MB. Podgląd też na stronie `/can`. Test: `narzedzia/test_can.cpp`.
- **Spis ustawień (od 0.76):** `kui.poz` istnieje tylko przy otwartych ustawieniach. Przed czytaniem `kui.poz` wołać `kui.spis()`; nowe pozycje dopisywać w `kui.buduj_spis` (`kociol.yaml`) albo `piec_lista_ustawien`.
- **Wskaźniki do elementów ekranu:** ekrany podrzędne są kasowane przy wyjściu. Kod, który odświeża je z zegara albo z zadania, musi zerować wskaźniki (`lv_obj_null_on_delete`).
- **Próbny start w emulatorze (od 0.75):** `narzedzia/emulator.py` uruchamia w QEMU gotowy plik 28p ze znacznikiem NVS `kolaj_start`/`proba` (bez Wi-Fi i ADC, których emulator nie ma) i czeka, aż Pokaz przejdzie wszystkie ekrany. Robi to też GitHub przed publikacją 28p.
- **Ekrany do klikania na stronie:** `narzedzia/pokaz_www/` – dodatek kompilowany tylko do emulatora (nigdy na moduł) i `zbierz.py`, który przechodzi klawisze i zapisuje obrazy oraz `ekrany.json` do `strona/klikany/{pl,en}`; odtwarza je `strona/klikany.js`. Dane zmyślone.
- **Logo:** `narzedzia/logo.py LOGO.png` robi `strona/bociek.png` i `firmware/moduly/logo.h`; bocian w Pokazie: `narzedzia/pokaz_obrazy.py`.
  Program próbny `firmware/gps` korzysta z tego samego `gps.h`. Test: `narzedzia/test_gps.cpp`.
- **RAM na 2,8" (pomiar z pliku programu 0.74, bez zmian w kodzie):** na stałe 81-82 kB z ok. 180 kB (biblioteki ESP-IDF i Wi-Fi ok. 31, stos pętli 8, encje ESPHome ok. 11, dane stałe w RAM ok. 19); reszta to sterta:
  Wi-Fi i jego bufory, ekran LVGL, połączenia z HA, https (jednorazowo ponad 16 kB w jednym kawałku). **Pułapka:** ESPHome zna tylko bufor LVGL 1/8 ekranu i większy, `buffer_size: 5%` daje po cichu 1/8; mniejszy (1/20) ustawia lambda w `on_boot` w `kociol.yaml` (0.94.7, płytki bez PSRAM). Automat sprawdza stronę dopiero przy zapasie RAM-u (`ram_na_strone()` w `nowosci.h`, 0.94.6); 28p ma 4 stałe bufory Wi-Fi (`generuj_moduly.py`). Osobno leży ok. 46 kB niewykorzystanej pamięci kodu (IRAM), dostępnej tylko całymi słowami; pomysły w `pomysly.md`, do uzgodnienia.
- **Bateria na 4,3":** płytka nie ma znanego pinu pomiaru. Od 43.07 INA219 / INA3221 na złączu nr 9: IO26 = SDA, IO27 = SCL, GND; VCC z 3,3 V, nie z 5 V na tym złączu (podciągnięcia SDA/SCL). IO26/IO27 to na ESP32-P4 domyślnie drugie USB: przed użyciem `gpio_func_sel(..., PIN_FUNC_GPIO)`.
- **Karta SD:** pierwszy zapis po starcie bywa błędny (errno 5), program ponawia. Przyczyna nieznana.
- **Polskie litery:** ekrany pokazują tekst bez ogonków (`bez_ogonkow`).
- **Nazwy w YAML:** id w YAML nie może być taka sama jak zmienna w przestrzeni `kolaj` (np. `wejscia`).
- **4,3" (ESP32-P4), obrót ekranu przez PPA wiesza pętlę** (`ppa_do_operation`, restart od strażnika co 1–3 godz.). Od 43.06 obraca procesorem; PPA nie przywracać bez wielogodzinnej próby.
- **OTA na 2,8":** bufory odbiorcze Wi-Fi zostawić na 12 i zamykać gniazdo modułów na czas aktualizacji (przy 8 wgrywanie się zrywało).
- **Więcej o problemach z 24.12:** `materialy/problemy-i-rozwiazania.md`.

## 8. Stan i co dalej
- **Program awaryjny aktualizuje się sam (v0.65, `moduly/awaryjny_nowy.h`, tylko 28p):** `zloz_przenosny.py` publikuje obok manifestu `program-awaryjny.json`
  (plik, MD5, początek `app_elf_sha256`). Numeru wersji nie da się odczytać z nagłówka programu: ESPHome wpisuje tam własny. Pierwszy sektor zapisywany na końcu.
  Sprawdzone w QEMU: wymiana, zerwane pobieranie, zła suma, odcięty prąd, brak pliku.
- **Program awaryjny ze strony (v0.68):** każde budowanie daje inną sumę tego samego programu, dlatego moduł porównuje numer `wersja_awaryjna`. Każda zmiana programu awaryjnego = nowy numer, inaczej
  moduły jej nie pobiorą. Plik na stronie ma początek sumy w nazwie, a stary program jest kasowany dopiero, gdy płyną dane nowego. Powód nieudanej próby jest w Dzienniku.
- **28p bez sterownika kotła (v0.70):** generator wstawia `kociol_plik: piec_brak.yaml`. W roli Odbior nic się nie zmienia, bo dane kotła i tak przychodzą z jego modułu; rola Kocioł zmienia się w Odbior.
- **Bateria a aktualizacja (v0.70):** próg 3,4 V na ogniwo (`nowosci.h`), z przycisku drugie dotknięcie wymusza. Program awaryjny przy zleconej aktualizacji zatrzymuje się dopiero poniżej 3,2 V.
- **Moduł domowy na programie ze strony (v0.69, tylko 2,8"):** najpierw jednorazowo program domowy z pakietem `przeniesienie.yaml`
  (z podziałem awaryjnym, kablem). Przy starcie przepisuje sieci, klucz synchronizacji, klucz API, hasło panelu i nazwę w sieci modułów do NVS
  i pisze w Dzienniku „Gotowy na program ze strony”. Potem plik 28p kablem pod 0x0 bez kasowania; dalej aktualizacje z sieci.
  Lista ma 3 sieci: gdy jest pełna, sieć domowa się nie dopisze (komunikat „Nieprzeniesione”). Urządzenie nazywa się potem `bociek-modul28p-xxxxxx`,
  więc akcje w HA mają inny początek nazwy. W sieci modułów zostaje dawna nazwa (NVS `kolaj_ekr`/`siec`).
- **Co nowego (v0.67, `moduly/co_nowego.h`):** po każdej zmianie `changelog.txt` uruchomić `python3 narzedzia/zmiany.py` (bez tego `generuj_moduly.py` kończy się błędem). Nagłówek wersji zawsze
  `v0.67 - RRRR-MM-DD`, bo wersja bez daty nie trafia na ekran. Cała historia (24 kB) na modułach z podziałem awaryjnym i z 16 MB, na pozostałych 6 ostatnich wersji (od 0.78, z braku flasha w publicznej 2,8"). Numer ekranu 50 zajęty.
- **Pokaz (v0.66, `moduly/pokaz.h`):** w czasie pokazu `pogoda::pokaz` = true i ekrany same podstawiają przykładowe osoby, ranking i wykresy; dziennik, historia i ustawienia bez zmian.
  Nowy ekran z danymi domowników, siecią albo adresem: sprawdzić, czy nie wejdzie do pokazu. Obrazki trybu awaryjnego robi `narzedzia/pokaz_obrazy.py`
  z ekranów testu (`pokaz_obrazy.h`, ok. 96 kB w programie); mają je tylko moduły z podziałem awaryjnym (`pokaz_obrazy.yaml`).
- **Parametry rekuperatora (v0.79):** pakiet `S_REKOT` = 39 (`RekOt`, 36 B, ta sama struktura w `moduly/rekuperacja.h` i `czujniki/rek_protokol.h`; numeru pilnuje `static_assert`), wysyłany po S_REKX przez Wemosa i ESP32 z OpenTherm. Ekran `E_REK_OT` = 56 tylko z `Z_REK_OT` (2,8" z awaryjnym, 3,5", 4,3", 7"); na zwykłej 2,8" brak miejsca (441 B wolnego po 0.79). Wykresy: punkty `REK_OT0`..+2 (ciśnienie nawiewu, wywiewu, przepływ nawiewu) idą tym samym S_HIST co temperatury, wartości x10; historię trzyma ESP32 (flash) albo Wemos (tylko RAM), więc CYD nie zużywa na nią nic. Nastawy U1-U3 (TSP 0-5) czytane po jednym bajcie na obieg kolejki, pełne po ok. 100 s.
- **Nowości między modułami (v0.66, `nowosci.h` / `synchro.h` `S_NOWOSC`):** wiadomość bez podpisu, bo znaczy tylko „sprawdź stronę”: najwyżej jedno sprawdzenie na 30 min, plik dalej tylko ze strony z sumą kontrolną.
- **Kolory klawiszy:** 0 (motyw) = zwykły, 0x1E88E5 = wybrane, 0x2E7D32 = główna akcja, czerwony = kasuje albo przerywa. Gry zostają kolorowe.
- **Numer programu awaryjnego:** `wersja_awaryjna` w `awaryjny/awaryjny.yaml`; w NVS `kolaj_awar`/`wersja` razem z początkiem sumy programu, więc nieaktualny wpis się nie pokaże.
- **Przejście 2,8" na podział awaryjny (użytkownik, 26.12: wszędzie, gdzie go brakuje; od 29.12 także kocioł):** pliki `moduly/<moduł>.yaml` i `awaryjny/<moduł>.yaml` gotowe dla PogPraca, Turkus,
  PogPiwnica, Webasto, Samochod, pog-st7789, Rybki, Czarny i MiniW. Każdy moduł raz kablem jednym plikiem (`awaryjny/README.md`). Kolejność: PogPraca, sprawdzenie, dopiero potem reszta.
  Do tego czasu nie wgrywać na nie programu z tego pliku przez Wi-Fi: zwykły podział go nie pomieści.
- **Tryb awaryjny, dokąd (ustalone 25.12):** moduły z ekranem i 4 MB, gdzie program ledwo się mieści: 2,8" (PogPraca, Turkus i kolejne) i 3,5" rezyst.
  (`plytki/35r/panel35r_awaryjny.yaml` + `awaryjny/panel35r.yaml`, od 0.60, z kotłem, angielskim i pilotem radia). Nie: płytki z 16 MB, małe płytki bez ekranu
  (program jest mały, dwie kopie się mieszczą). Zmiana podziału na istniejącym module wymaga osobnego kroku, zwykła aktualizacja jej nie zrobi.

- v0.31 na wszystkich dostępnych modułach 2,8" i 7". Do zrobienia: tag stabilny, potem v0.32 zbiorczo na resztę.
- v0.32: strażnik modułów, praca awaryjna rekuperatora, panele domowników, menu serwisowe. Panele, PIN i przycisk sterujący
  przełącznikiem w HA (`switch`) sprawdzone na PogPraca (23.12); sceny jeszcze nie.
- Niesprawdzone: serwa na KC868, praca awaryjna w działaniu, A16 0.6.0 (piloty 433 MHz), T-Display 0.4.1 (bateria, pilot),
  raport dnia, ochrona baterii na 3,5" JC3248W535 (budzenie dotykiem IO3).
- Kreator obudowy jest na stronie od 24.12.2026: dane `strona/obudowy.json`, pliki `strona/stl/` na `main`. Po przymiarce ustawić `sprawdzona: true`.
- Zigbee odrzucone. Reszta: `pomysly.md`.

## Rekuperator: 5 biegów (0.80 / czujniki 0.6.0)
- Tryby w sieci: 0 Auto, 1-3 biegi, 4 OFF (tak znają to wszystkie moduły), 5 i 6 = biegi 4 i 5. ESP32 wysyła przy nich `tryb = 3` i prawdziwy numer w `ost_bieg`, żeby starsze moduły nie pokazały OFF.
- Przepływy biegów 1-3 w `RekUst.przeplyw`, 4 i 5 w osobnym zapisie "REKB" i w `RekOt.rez2` / `m3h45`; 0 = rekuperator z trzema biegami. `biegow = 5` ustawia `opentherm-esp32.yaml` przed `rek.init`.
- CO2 pokoju: `RekDod.co2` (2 bajty, młodszy pierwszy), 0 = brak.
- Publiczna 2,8" nie zna biegów 4 i 5 (brak miejsca): pokazuje bieg 3.

## Klucz synchronizacji w przeglądarce (0.81)
- `klucz_www.h`: strona `http://<adres>/klucz` pokazuje klucz tylko przez 2 minuty po dotknięciu przycisku na ekranie modułu (Ustawienia -> Sieć i pogoda). Hasło strony WWW nadal obowiązuje. Klucza nie dawać jako encji (trafiłby do historii w HA) ani do logu.
- Wklejanie: pole „Klucz synchronizacji” na stronie drugiego modułu (wersje publiczne i ESP32 rekuperatora), działa od razu.
- Moduł bez klucza zgłasza `W_BRAK_KLUCZA` zamiast milczeć. Publiczna 2,8" tego nie ma (brak miejsca).
- Numer `A_KLUCZ` jest większy niż `A_MODUL0`, więc obsługuje się go przed zakresem wyboru modułu.

## Wklejanie klucza synchronizacji (0.84)
- Moduł ze strony bez klucza ma na `/klucz` formularz (`klucz_www.h`, `klucz_strona.h`): POST za hasłem strony, 32-128 znaków, zapis w pętli głównej i od razu do NVS. Pole „Klucz synchronizacji” na zwykłej stronie zostaje, ale zapisuje się dopiero po Enter i nic nie potwierdza.
- „Adres domu” otwiera wyjaśnienie: adres wysyła Home Assistant (`bociek_dom`), musi być `https://`.

## Uniwersalny licznik (0.84, pakiet `moduly/licznik.yaml`, `Z_LICZNIK`)
- Tylko 2,8" z programem awaryjnym. Na 7" IO35 jest zajęte przez PSRAM, na 3,5" rezyst. przez dzielnik baterii, zwykła 2,8" nie ma miejsca.
- `licznik.h` = logika (test `narzedzia/test_licznik.cpp`), `licznik_we.h` = piny, ekspander, NVS `kolaj_lic` (u0/s0, u1/s1), `licznik_ekran.h` = ekrany 61-68. Angielski w osobnej tabeli z `jezyki/en_licznik.tsv`.
- Jednostki bazowe: ml, g, l, m, Wh, szt, s. `przel` = na impuls albo na sekundę, dlatego każda kalibracja to `przel * prawdziwa / policzona`.
- Przerwania idą przez `ESP32InternalGPIOPin` z ESPHome. Nie wołać własnego `gpio_install_isr_service`: dotyk używa tej samej usługi.
- IO27 / IO22 licznik bierze tylko, gdy nie ma tam czujnika, miernika baterii ani GPS (`czujniki.zajmij`); GPS ustawiony ręcznie ma pierwszeństwo. IO35 ustępuje podajnikowi, pompie i zasilaniu pieca.
- Ponad 5000 zboczy na sekundę = wejście odłączane na 10 s i napis o zakłóceniach (IO35 bez rezystora 10 k do 3,3 V łapie zakłócenia).
- Ekspander: próbka co ok. 13 ms z zadania `wejscia.h` (`po_odczycie`); licznik sam uruchamia to zadanie, gdy moduł nie jest kotłem ani rekuperatorem.
- Zapis stanu: co 5 min pracy, do minuty po jej zakończeniu i przy restarcie. Nagły zanik zasilania może zabrać do 5 min liczenia.
- Układ kafelków ma od 0.84 14 pozycji (`Kafle::Zapis` wersja 2); zapis z 0.83 jest przenoszony.
- **Miernik INA (0.86):** profil `LP_MIERNIK`, źródła `LZ_INA1..3`. `droga` w stanie licznika trzyma wtedy drugą jednostkę (Wh przy Ah), `zbiornik` = pojemność baterii w mAh, `cena` = zł/kWh. Co sekundę `bateria.odczyt(kanał)`.
- Kanały INA: `bateria.kan` (NVS `kolaj_bat`/`kan`): „inne urządzenie” i bocznik w mΩ. `bateria.miernik()` = INA odpowiada, `bateria.jest()` = mierzy baterię modułu; do sprawdzania zajętych pinów używać `miernik()`. Bez `Z_LICZNIK` to stałe, bo zwykła 2,8" nie ma miejsca (0.86: wolne 141 B, historia zmian skrócona do 4 wersji).
- Test miernikiem: `miernik.h` (logika, test `narzedzia/test_miernik.cpp`), ekran 69. Pamięć (ok. 4 kB) dopiero na czas testu, 240 punktów łączonych po dwa. Skok = 3 kolejne odczyty. Pliki `pomiary/miernik-DATA.csv` i `-etapy.csv`.
- Nazwy etapów z badanego modułu: pakiet `S_ETAP` (39 + 1, bez podpisu, tylko opis); po zniknięciu z sieci plan czasowy w `PlanEtapow`.
- **Kocioł (decyzja właściciela 28.12.2026):** gdy 0.84 przejdzie testy, kocioł dostaje najnowszą wersję razem z programem awaryjnym.
  29.12.2026 właściciel zdecydował: od razu, z tymi samymi dodatkami co Mobilna1 (jeden program, włączany w ustawieniach). Na kotle Info → EEPROM
  pokazuje 322560 B zamiast 451584 B. Odczyt ze strony awaryjnego 1.7 (30.12): `nvs` 0x9000/20 kB (ustawienia), `spiffs` 0x3B0000/320 kB (historia, licznik kotła
  i reszta przez `pamiec.h`). Dlatego kocioł ma własny `podzial_kociol.csv` (`podzial_csv` w obu plikach `kociol28.yaml`); zwykły `podzial_awaryjny.csv` skasowałby jedno i drugie.

## Układ kafelków i praca czujników (0.83, tam, gdzie jest `Z_REK_OT`)
- **Kompozycje (v0.99):** `kompozycje.h`, tylko z `Z_REK_OT`. `kui.komp` = rodzaj ekranu (0 = główny), `kui.co` = skąd dane (Piec `V_KOCIOL`, Wentylacja `V_REKUPERACJA`, reszta `V_ZEGAR`), więc zapytania do modułów i wykresy działają bez zmian. Nowy ekran: pozycja w `Komp`, warunek w `komp_jest`, budowa i odświeżanie. Zmiana ekranu zawsze przez `lv_async_call` i z `lv_indev_wait_release`, inaczej puszczenie palca klika kafel z nowego ekranu. Emulator: `B` (zmyślone moduły), `M x ile` (przesunięcie palcem).
- **Edycja kompozycji (v1.00):** `kompozycje_dane.h` = sama logika: uporządkowana lista kafelków (rodzaj, rozmiar, nazwa), bez zapisanych miejsc, układa się sama na siatce 4 x 3 (test `narzedzia/test_kompozycje.cpp`). Każdy ekran jest automatyczny, ukryty albo własny; automatyczny układ robi `komp_samo`, a rysuje wszystkie jeden `utworz_kompozycje`. `kompozycje_edycja.h` = edycja po przytrzymaniu, lista „Dodaj kafelek”, lista ekranów i propozycja po wykryciu. NVS `kolaj_ekr`: `ekrany` (tryby) i `ekran1`...`ekran5` (układy). Numery `KompTyp` są w pamięci modułów: nowe tylko na końcu. Moduł z sieci zapisany jest skrótem nazwy, bo miejsce na liście się zmienia. Emulator: `Y x y` (przytrzymanie), `Q` (propozycja; w Pokazie sama nie wychodzi).
- **Wygląd klawiszy i kafelków (v0.96, 0.97):** `klawisze.h`. Kształt rysuje klasa obiektu (`kl_przycisk`, `kl_kafel`, `kl_karta`), nie style: `lv_obj_check_type(o, &lv_button_class)` na przycisku zwraca więc fałsz, używać `lv_obj_has_class`. Nowy klikany kafelek bez `u_kafel`: dopisać `pogoda::klawisz(o)`. Emulator: `V klawisze motyw`, `T kafelki`, `I x y` (wciśnięty).
- **Zegar z dużymi kaflami (v0.95):** `zegar_ekran.h`, dołączany w środku `ekrany.h`; włącza go `zegar_duzy()`. Max i min od resetu: `Rekordy` w `historia.h`, NVS `pogoda_hist`/`rekordy` (192 B), zapis raz na godzinę i po skasowaniu. W emulatorze polecenie `P budzik/czujniki zasieg`.
- `kafelki.h` (logika), `praca_czujnikow.h` (logika), `kafelki_ekran.h` (ekrany 57-60, dołączany w środku `ekrany.h`). Test: `narzedzia/test_kafelki.cpp`. Zwykła 2,8" ze strony ich nie ma: zostało tam ok. 200 B.
- Układ: NVS `kolaj_ekr`/`kafle`. Brak zapisu = ekran układa się sam, jak dawniej. Pierwsza zmiana zaczyna od tego, co widać (`kafle_teraz` powtarza zasady z `dane_zegar`; zmiana jednego wymaga zmiany drugiego). Własny układ działa przy ustawieniu „Obok: auto”; każda zmiana układu je przywraca.
- Kafelki „Bieg rek.” i „CO2” obok zegara włączają odbiór danych rekuperatora (`chce_rola`), tylko przy świecącym ekranie.
- Praca czujników dostaje **tylko udane odczyty** (`praca.dobry` w filtrach `pogodynka.yaml` i w `bme.yaml`), a braki liczy z czasu: DHT22 i DS18B20 co 10 s, ciśnienie co 30 s. Zmiana częstotliwości odczytu wymaga zmiany w `wynik()`. Sen i długie wgrywanie (> 20 s bez obiegu) nie liczą się jako przerwa.
- Progi: przerwa od 60 s, „milczy” od 150 s, skok ponad 3° (2 hPa) między odczytami, „stoi” po 6 h bez żadnej zmiany (także wilgotności). Do sprawdzenia: poniżej 90 % odczytów, 2 przerwy albo jedna od 5 min, 2 skoki, stoi.
- RAM: 576 B na działający czujnik. Raport ginie przy restarcie, zostaje lista znanych czujników (`kolaj_ekr`/`praca`); po dobie ciszy czujnik z niej znika.

## Pytanie przed aktualizacją (0.82) i pasek w programie awaryjnym (1.6)
- `nowosci.h`, `PytanieAkt`: gdy stronę sprawdził człowiek, automat czeka na odpowiedź. „Później” = 6 godzin, bez odpowiedzi 10 minut bez dotykania ekranu. Sprawdzenie z automatu działa jak dawniej. Zwykła 2,8" ma tylko czekanie, bez klawisza „Później”.
- `awaryjny_wspolny.h`, `AwMinuty`: 60 średnich minutowych zasięgu i napięcia. Program główny zbiera je w RAM i zapisuje (`kolaj_awar`/`godzina`) tylko przy przejściu do awaryjnego. Awaryjny czyta raz i kasuje, więc po awarii wykres zaczyna się od zera, a nie od starych danych.
- `awaryjny.h`: pasek w `pasek_`; treść stron jest rysowana 12 punktów niżej (`AwNizej`, `dol_` dla przycisków), dolne przyciski y=213, h=26. Podczas wgrywania pasek pokazuje bieżące wartości, ale wykres stoi, bo stoi pętla programu.
