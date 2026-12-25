# Wydanie 0.55 (zgoda użytkownika: 25.12.2026)

**Stan 25.12:** wydane jako `v2026.12.25` (commit `1a3dee8`, gałąź `stabilne-055`): 2,8", 4,3" i 7" 0.55. Czujniki i rekuperatory jak w `v2026.12.23`, oba 3,5" w kanale testowym.
9 z 10 modułów przeszło noc (ok. 4 h) bez samoczynnego restartu; 3,5" (ESP32-S3, jeden z dwóch) zniknął z sieci po 2:21, przyczyna nieznana.
**Krok 2 nie był zrobiony przed wydaniem:** aktualizacji publicznej 0.33 do 0.55 nikt nie sprawdził na płytce. Podział pamięci jest ten sam, a program się mieści (zostaje 44 656 B).
Program domowy przeszedł z 0.33 na 0.55 przez Wi-Fi bez utraty ustawień. Emulator nic nie rozstrzygnął: obie wersje stają w nim na braku radia Wi-Fi.

**Krok 2 zrobiony po wydaniu (25.12 rano), dwie płytki 2,8" ze strony, obie z 0.33:**
- kanał stabilny: instalacja uruchomiona z panelu WWW, 28 s, wstała na 0.55, po ok. 7 min dalej działa (sama wcześniej się nie zaktualizowała, przyczyna nieznana);
- kanał testowy: po restarcie sama pobrała i uruchomiła 0.55 (22 s, log z USB). W pamięci był ślad przerwanej wcześniej próby.

Gałąź `wydanie-055` = `awaryjny` + `main`. Kolejność:

1. **Kanał testowy:** `wydanie-055` → `main`. GitHub zbuduje wszystkie płytki, strona zacznie je proponować jako wersję testową. Dopisać w `changelog.txt` datę zamiast „w budowie”.
2. **Sprawdzenie:** wgrać ze strony (kanał testowy) na jedną płytkę 2,8" i zaktualizować drugą, która ma stabilne 0.33: czy zostały ustawienia i historia.
3. **Kanał stabilny:** osobny commit tylko z płytkami oznaczonymi niżej „tak”, tag `v2026.12.DD` ze stacjonarki (wzór: opis `v2026.12.23`). Reszta zostaje w wersji testowej.
4. **Potem:** `materialy/instrukcje/nowosci-0.51.md` na stronę, statusy na stronie, wpis w dzienniku, informacja dla wątku promocji.

## Co jest nowe od 0.33 (tekst do opisu wydania)

- Bateria: pojemność mierzona sama, historia cykli, test baterii i ładowarki, wykresy do 30 dni.
- Zasięg Wi-Fi pod antenką: wykres i wnioski.
- Historia czujników z 30 dni, dziennik ze 128 wpisami; wykresy zostają po restarcie.
- Domownicy z PIN-em, własne przyciski, przypomnienia, raport dnia, wiadomości z odpowiedzią dotykiem.
- Gry: Memory, pięć poziomów trudności, wspólny ranking modułów.
- „Dom z daleka”: wybrane odczyty z Home Assistanta przez internet z telefonu (potrzebne https).
- Wykres ciśnienia z rekuperatora; rekuperator pamięta 7 dni wykresów po braku prądu.

Tryb awaryjny **nie wchodzi** do wersji z instalatora: wymaga innego podziału pamięci i na razie ma go tylko moduł testowy.

## Co sprawdzone

| Płytka | Program | Na module | Do stabilnej |
|---|---|---|---|
| CYD 2,8" | 0.55 | Mobilna1, PogPiwnica i 4 kolejne moduły: 5 min bez błędów i restartów | po kroku 2 |
| CYD 3,5" rezyst. | 0.55 | czeka na wgranie | |
| ESP32-S3 3,5" | 0.55 | 2 moduły, 5 min bez błędów, najmniej RAM 62 kB | |
| ESP32-P4 4,3" | 0.55 | 5 min bez błędów, najmniej RAM 247 kB | |
| ESP32-S3 7" | 0.55 | ok. 1 h bez błędów i restartów, wolny RAM 62 kB (14 kB tylko przy starcie); użytkownik obejrzał ekran: bez pasków | |
| Rekuperator ESP32 | 0.2.3 | wgrany, w obserwacji; jeden restart ze spadku napięcia | |
| KC868-A6 / A16 | 0.2.2 / 0.6.4 | czeka na wgranie | |

Kompilacja wersji publicznych (25.12) przeszła dla wszystkich pięciu ekranów:

| Wersja | Flash | RAM |
|---|---|---|
| CYD 2,8" | 97,3 % (zostaje 49 kB) | 46,2 % |
| CYD 3,5" rezyst. | 97,3 % (zostaje 49 kB) | 43,9 % |
| 7" | 25,6 % | 43,4 % |
| 4,3" | 27,7 % | 20,1 % |
| ESP32-S3 3,5" | 26,7 % | 45,2 % |

To próba bez `improv_serial`, bo jego biblioteki nie da się pobrać w chmurze; pełną zrobi GitHub w kroku 1.
