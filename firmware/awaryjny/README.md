# Program awaryjny

Mały osobny program (ok. 0,87 MB z 1 MB), który siedzi w pamięci obok głównego. Uruchamia się sam, gdy główny
nie działa, albo na życzenie: *Ustawienia → Tryb awaryjny*, przycisk lub akcja `tryb_awaryjny` w HA.

Na ekranie: **Powód** (dlaczego i co będzie dalej), **Naprawa** (jak wgrać program), **Stan** (diagnostyka,
bateria), **Sieć** (zasięg na żywo i z 24 h / 7 / 30 dni, sieci w okolicy, test routera i internetu)
i **Testy** (kolory, dotyk, dźwięk, dioda, RAM, pamięć flash, jasność). Przycisk BOOT = uruchom program główny.

## Podział pamięci (4 MB)

| | dwa jednakowe miejsca | z programem awaryjnym |
|---|---|---|
| program główny | 1792 kB | **2560 kB** |
| zapas | druga kopia, 1792 kB | program awaryjny, 1024 kB |
| ustawienia i historia (NVS) | 448 kB | 448 kB, to samo miejsce |
| nieudana wersja | cofa się do poprzedniej | staje w trybie awaryjnym, trzeba wgrać dobrą |

Moduł kotła też go dostaje (decyzja właściciela 29.12.2026): traci samoczynny powrót do poprzedniej wersji, zyskuje miejsce na wszystkie dodatki.

## Kiedy sam wraca do programu głównego

| powód | wraca po |
|---|---|
| na prośbę, czeka na wgranie | 15 min |
| zabrakło prądu w pierwszej minucie nowej wersji | 30 s |
| nowa wersja padła albo pętla restartów | 2, 10, 30 min; po trzech próbach czeka na człowieka |
| program uszkodzony (przerwane wgrywanie) | nie wraca, trzeba wgrać |

## Pierwsze wgranie przez Wi-Fi

Moduł musi mieć podział „dwa jednakowe miejsca" z `nvs` pod 0x390000. **Sprawdzić to przed krokiem 1:** wgrywanie przez Wi-Fi
nie zmienia podziału, więc moduł zainstalowany kiedyś innym programem może mieć go nadal po staremu. W programie głównym
Info → EEPROM musi pokazywać ok. 450 kB; wyraźnie mniej = pamięć ustawień leży gdzie indziej i po kroku 3 będzie pusta.
Wtedy najpierw kopia ustawień na kartę SD albo spisanie ich (dwa moduły straciły tak ustawienia i historię 27.12.2026).
Prawdziwy podział pokazuje strona programu awaryjnego (od 1.7, `http://ADRES`, na dole „Pamięć”) po kroku 1, zanim cokolwiek zostanie zmienione.
Jeżeli `nvs` leży gdzie indziej, moduł potrzebuje własnego pliku podziału z danymi na dotychczasowych adresach.
 Plik `<moduł>.yaml` w tym katalogu
ma tę samą nazwę urządzenia co w `../moduly`. Potrzebny jest pewny zasilacz albo bateria: brak prądu
w chwili zapisu nowego podziału (krok 3, ułamek sekundy) oznacza naprawę kablem USB.

1. `esphome run <moduł>.yaml --device ADRES` – program awaryjny wchodzi w wolne miejsce i się uruchamia.
2. Log mówi `NA MIEJSCU` albo `NIE NA MIEJSCU`. W tym drugim razie wgrać ten sam plik jeszcze raz: trafi
   na swoje stałe miejsce 0x10000. (ESPHome umie go tam przepisać sam przy kroku 3, ale robi to po 32 bajty
   i strażnik mógłby to przerwać.)
3. `esphome upload <moduł>.yaml --device ADRES --partition-table` – nowy podział, restart.
4. W `../moduly/<moduł>.yaml` dopisać `podzial_plik: podzial_awaryjny.yaml` i wgrać program główny.

## Pierwsze wgranie kablem (jeden plik)

Skompilować oba programy na komputerze z `secrets.yaml`, potem
`python firmware/publiczny/zloz_przenosny.py KOMPILACJA_GŁÓWNEGO wynik.bin KOMPILACJA_AWARYJNEGO` i zapisać `wynik.bin`
pod 0x0 **bez kasowania pamięci** (plik kończy się przed NVS, ustawienia zostają). Plik zawiera hasła sieci.

## Płytki

`sprzet_h` wybiera ekran i dotyk: `sprzet_cyd.h` (2,8", domyślnie) albo `sprzet_35r.h` (3,5" ESP32-3248S035R, przykład
w `panel35r.yaml`). Na 3,5" ten sam obraz 320x240 jest powiększany do 480x320 (`powieksz.h`).

## Późniejsze aktualizacje

Program główny nie nadpisze sam siebie. Najpierw akcja HA `esphome.<moduł>_tryb_awaryjny`, po ok. 15 s
zwykłe `esphome upload` na ten sam adres. Można też wgrać plik `firmware.ota.bin` przez stronę
`http://ADRES` (login `admin`, hasło strony modułu).

Przez USB zapisuje się `firmware.ota.bin` głównego pod adres **0x110000**. Nie używać
`firmware.factory.bin` programu głównego: trafiłby w miejsce awaryjnego.

## Aktualizacja samego programu awaryjnego (od wersji 1.1, przez Wi-Fi)

W trybie awaryjnym `esphome upload <moduł>.yaml` z **tego** katalogu. Nowa wersja trafia w miejsce programu
głównego, po 5 s sama przepisuje się na swoje stałe miejsce i startuje stamtąd z napisem „Czeka na program
główny". Potem wgrać zwykły program główny. Brak prądu w trakcie nie szkodzi: przepisywanie zaczyna się od nowa.
Potrzebny jest podział z programem awaryjnym; wersja, która już jest na module, może być stara (1.0).

## Wersja ze strony (od 1.2): moduł przenośny

`python3 firmware/publiczny/generuj_moduly.py 28p KATALOG` składa oba programy bez haseł (`awaryjny_publiczny.yaml`
zamiast `awaryjny_dom.yaml`), a `zloz_przenosny.py` łączy je w jeden plik do instalacji przez USB. W odróżnieniu od
zwykłego `firmware.factory.bin` ten plik ma program awaryjny na jego miejscu i nie rusza ustawień (NVS).

Aktualizacja: program główny znajduje nową wersję i przechodzi w tryb awaryjny, a ten czyta `manifest.json`
z kanału, z którego moduł był instalowany, pobiera plik i sprawdza sumę. Tak samo naprawia uszkodzony program.
Sieci Wi-Fi bierze z pamięci modułu. Na słabej baterii czeka na ładowarkę. Samego programu awaryjnego strona
nie aktualizuje: plik wgrywa się ręcznie na ekranie Naprawa albo przez USB.

## Bateria i sieć

Miernik INA219 / INA3221 na tych samych pinach co w programie głównym (SDA IO23, SCL IO22 albo IO19) i na złączu CN1 (IO27, IO22), z zamienionymi SDA / SCL włącznie; kalibracja
i pojemność z jego ustawień, tylko do odczytu. Procent liczony z samego napięcia. Wykresy 24 h, 7 i 30 dni to
zapis programu głównego (0.52 lub nowszy) i kończą się na jego ostatnim wpisie, a „5 minut" jest z tej chwili.
Test połączenia pyta router i 1.1.1.1 oraz sprawdza DNS na `example.com`.

Łączenie z Wi-Fi (od 1.3, `awaryjny_wifi.h`): Powód albo Sieć -> Połącz z Wi-Fi. Na czas szukania obsługa Wi-Fi
z ESPHome jest wyłączona, wraca po wyjściu z listy. Nowa sieć trafia na początek listy programu głównego (NVS
`kolaj_wifi`) i moduł uruchamia się ponownie. „Własna sieć” wyłącza szukanie, więc telefon nie traci połączenia;
na stronie http://192.168.4.1 można wpisać sieć albo wysłać plik.

Aktualizacja (od programu głównego 0.65, moduł przenośny ze strony): `../moduly/awaryjny_nowy.h` porównuje numer wersji z
`program-awaryjny.json` na stronie i sam zapisuje nowszy program awaryjny. Starsze: plik na ekranie Naprawa albo USB ze strony.

## Sprawdzanie

`narzedzia/test_awaryjny.cpp` (logika i wygląd ekranów). Czcionki: `narzedzia/czcionka_awaryjna.py`.
