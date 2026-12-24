# Problemy i rozwiązania: noc i dzień 24.12 (wersje 0.33–0.47)

Zapis z wgrywania i prób na żywych płytkach. Krótkie wnioski są też w `projekt.md`, rozdział 7.

## 1. Panel 4,3" (ESP32-P4) zawieszał się co 1–3 godziny

- **Objawy:** restart od strażnika (`task_wdt`), pętla główna stała. 43.05 zawiesiła się 4 razy między 05:00 a 10:26 (w tym oknie płytka działała na USB).
- **Jak znalezione:** ciągły zapis z portu USB do pliku z godziną, „czarna skrzynka” w programie (linie `SKRZYNKA` ze stosami zadań),
  dekodowanie adresów `riscv32-esp-elf-addr2line` plikiem `firmware.elf` **z tej samej kompilacji**.
- **Przyczyna:** `loopTask` czekał bez końca w `ppa_do_operation` (sprzętowy obrót obrazu PPA w LVGL). Ślad taki sam we wszystkich czterech przypadkach.
- **Rozwiązanie:** 43.06 obraca obraz procesorem (w logu „PPA client registration failed, using software rotation” jest zamierzone).
  Od 10:27 do 18:00 zero restartów i zawieszeń, `lvgl took a long time` tylko 2 razy (56 i 63 ms).
- **Co nie pomogło:** aktualizacja układu Wi-Fi ESP32-C6 (2.3.2 → 3.1.0). Usunęła komunikat `major version mismatch`, zawieszeń nie.
- **Na przyszłość:** przed nową kompilacją odłożyć `firmware.elf` wersji, która jest na płytce, inaczej starych śladów nie da się odczytać.

## 2. Aktualizacja układu C6 w panelu 4,3"

- Chwilowo dodany do programu `update: platform: esp32_hosted` z plikiem wbudowanym (`type: embedded`, suma SHA256 z manifestu ESPHome), potem usunięty.
- Po udanym zapisie pojawia się `Failed to activate OTA: ESP_FAIL`, a mimo to C6 po restarcie zgłasza nową wersję.
- W czasie zapisu pętla stoi kilka sekund i „czarna skrzynka” to zapisuje. To nie jest awaria.

## 3. CYD 2,8": aktualizacja przez Wi-Fi zrywała się (0.41)

- **Objawy:** `Unknown error from ESP`, potem `port 3232 failed: timed out`; moduł zostawał na starej wersji. Restart przed próbą nie pomagał, sygnał Wi-Fi dobry.
- **Prawdopodobna przyczyna:** 0.41 zmniejszyła bufory odbiorcze Wi-Fi z 12 do 8, a w czasie OTA zapychały je pakiety innych modułów (UDP).
- **Rozwiązanie (0.43):** 12 buforów i zamknięte gniazdo modułów na czas OTA. Po poprawce wgrywanie trwa ok. 10 s.
- **Ratunek:** wgranie po USB bez kasowania, po porównaniu tablicy partycji z modułu z tablicą z kompilacji (ustawienia i historia zostają).

## 4. Inne

| Problem | Rozwiązanie |
|---|---|
| T-Display 0.4.0 restartował się w kółko (`StoreProhibited`) | rysowanie dopiero, gdy ekran gotowy: `id(ekran).is_ready()`; poprawione w 0.4.1 |
| Kompilacja czujników: brak `wyniki.h`, `osoby.h` | od v0.44 obok folderu `czujniki` musi leżeć `moduly` |
| 0.44 nie wymieniała rankingu gier (odrzucała pakiety) | poprawione w 0.45 |
| Kompilacja: `Secret 'pogoda_…' not defined` | nowe klucze dopisać do `secrets.yaml` w każdym katalogu kompilacji |
| Dwie płytki CYD na USB | przed zapisem rozpoznać płytkę po adresie MAC (`esptool read-mac`), nie po numerze COM |
| `przygotuj35.py` przywraca nazwę `panel35` | przy drugiej płytce po każdym składaniu zmienić `device_name` i `friendly_name` |
| Moduł 0.46 znika z sieci po godzinie | to usypianie na baterii, budzi dotknięcie; dotknięcie liczy godzinę od nowa |

## Otwarte

- Błąd zapisu na karcie SD po starcie (errno 5), przyczyna nieznana.
- Flash na CYD 2,8" w 0.47: 93,4%, mało zapasu.
- 3,5" rezystancyjny z 0.46 i angielski ekran z 0.47: wygląd do sprawdzenia na oko.
