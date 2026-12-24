# Program awaryjny

Mały osobny program (ok. 0,8 MB), który siedzi w pamięci obok głównego. Uruchamia się sam, gdy główny
nie działa, albo na życzenie: *Ustawienia → Tryb awaryjny*, przycisk lub akcja `tryb_awaryjny` w HA.

Na ekranie: **Powód** (dlaczego i co będzie dalej), **Naprawa** (jak wgrać program), **Stan** (diagnostyka)
i **Testy** (kolory, dotyk, dźwięk, dioda, RAM, pamięć flash, jasność). Przycisk BOOT = uruchom program główny.

## Podział pamięci (4 MB)

| | dwa jednakowe miejsca | z programem awaryjnym |
|---|---|---|
| program główny | 1792 kB | **2560 kB** |
| zapas | druga kopia, 1792 kB | program awaryjny, 1024 kB |
| ustawienia i historia (NVS) | 448 kB | 448 kB, to samo miejsce |
| nieudana wersja | cofa się do poprzedniej | staje w trybie awaryjnym, trzeba wgrać dobrą |

**Nie dla modułu kotła:** tam samoczynny powrót do poprzedniej wersji jest ważniejszy niż miejsce.

## Kiedy sam wraca do programu głównego

| powód | wraca po |
|---|---|
| na prośbę, czeka na wgranie | 15 min |
| zabrakło prądu w pierwszej minucie nowej wersji | 30 s |
| nowa wersja padła albo pętla restartów | 2, 10, 30 min; po trzech próbach czeka na człowieka |
| program uszkodzony (przerwane wgrywanie) | nie wraca, trzeba wgrać |

## Pierwsze wgranie przez Wi-Fi

Moduł musi mieć podział „dwa jednakowe miejsca" z `nvs` pod 0x390000. Plik `<moduł>.yaml` w tym katalogu
ma tę samą nazwę urządzenia co w `../moduly`. Potrzebny jest pewny zasilacz albo bateria: brak prądu
w chwili zapisu nowego podziału (krok 3, ułamek sekundy) oznacza naprawę kablem USB.

1. `esphome run <moduł>.yaml --device ADRES` – program awaryjny wchodzi w wolne miejsce i się uruchamia.
2. Log mówi `NA MIEJSCU` albo `NIE NA MIEJSCU`. W tym drugim razie wgrać ten sam plik jeszcze raz: trafi
   na swoje stałe miejsce 0x10000. (ESPHome umie go tam przepisać sam przy kroku 3, ale robi to po 32 bajty
   i strażnik mógłby to przerwać.)
3. `esphome upload <moduł>.yaml --device ADRES --partition-table` – nowy podział, restart.
4. W `../moduly/<moduł>.yaml` dopisać `podzial_plik: podzial_awaryjny.yaml` i wgrać program główny.

## Późniejsze aktualizacje

Program główny nie nadpisze sam siebie. Najpierw akcja HA `esphome.<moduł>_tryb_awaryjny`, po ok. 15 s
zwykłe `esphome upload` na ten sam adres. Można też wgrać plik `firmware.ota.bin` przez stronę
`http://ADRES` (login `admin`, hasło strony modułu).

Przez USB zapisuje się `firmware.ota.bin` głównego pod adres **0x110000**. Nie używać
`firmware.factory.bin` programu głównego: trafiłby w miejsce awaryjnego.

## Sprawdzanie

`narzedzia/test_awaryjny.cpp` (logika i wygląd ekranów). Czcionki: `narzedzia/czcionka_awaryjna.py`.
