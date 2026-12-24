# Panele domowników (v0.32)

Menu → Domownicy → osoba → 4 cyfry → panel 3x3. Imiona, PIN-y i przyciski są tylko w pamięci modułów,
nigdy w tym repozytorium.

## Wspólne na wszystkich modułach (v0.41)
Osobę dodaje się na jednym module. Po kilku sekundach jest na liście pozostałych, z tym samym PIN-em i tymi samymi
przyciskami; każda późniejsza zmiana i usunięcie też się rozchodzi, a wyłączony moduł nadrabia po włączeniu.
- Wszystkie moduły muszą mieć ten sam `klucz_synchro` i wersję co najmniej 0.41. Osób jest najwyżej 6 na cały dom.
- Osoby dodane dawniej na kilku modułach pod tym samym imieniem łączą się w jedną; zostaje ta z PIN-em i większą liczbą przycisków.
- Osobno dla każdego modułu zostają: blokada ustawień, tryb dla dzieci i zalogowany gracz.
- Serwis → „Osoby wspolne z innymi modulami: NIE” odłącza moduł od wymiany (np. moduł w pracy).
- Moduł, który ma już komplet 6 innych osób, pokazuje w Serwisie „Lista pelna”.

## Raz na moduł
Home Assistant → Ustawienia → Urządzenia i usługi → ESPHome → Konfiguruj przy module →
„Zezwól urządzeniu na wykonywanie akcji Home Assistanta”. Bez tego przyciski nic nie robią.

## Osoby
Akcja `esphome.<moduł>_domownik`: `nr` 1-6, `imie`, `serwis` (tak = menu serwisowe). Puste imię usuwa osobę.
Można też na ekranie: Domownicy → Osoby i serwis; pierwsza dodana osoba zostaje serwisem.
PIN ustawia sobie sama osoba przy pierwszym wejściu, dwa razy ten sam. **Osoba z serwisem powinna zrobić to pierwsza.**
Zapomniany PIN kasuje serwis (przytrzymanie „Skasuj PIN”) albo akcja `esphome.<moduł>_domownik_kasuj_pin`.

## Przyciski
Akcja `esphome.<moduł>_panel_przycisk`: `osoba` 1-6, `nr` 1-9, `napis`, `encja`. Wystarczy na jednym module.
Przycisk działa od razu; po restarcie modułu jego kolor pokazuje też stan urządzenia. Nazwę można zmienić na ekranie, przytrzymując przycisk.

| Encja | Co robi przycisk |
|---|---|
| `switch.…`, `light.…`, `input_boolean.…`, `cover.…` | przełącza |
| `automation.…` | włącza i wyłącza automatyzację |
| `script.…`, `scene.…`, `button.…` | uruchamia |
| `ekran:harmonogram`, `ekran:budziki`, `ekran:webasto`, `ekran:gry` | otwiera ekran modułu |
| pusta | wysyła tylko zdarzenie `esphome.domownik` |

Każde naciśnięcie (oprócz `ekran:`) wysyła zdarzenie `esphome.domownik` z polami osoba, nr, napis, encja, modul:

```yaml
triggers:
  - trigger: event
    event_type: esphome.domownik
    event_data: { nr: "1" }
```

## Gry i rankingi (v0.34)
Menu → Gry → Zaloguj: ta sama osoba i PIN co w panelu. Gracz zostaje zalogowany do gier, aż naciśnie „Wyloguj”.
Wyniki leżą w pamięci modułu. Od v0.35 moduły z tym samym kluczem synchronizacji mają wspólny ranking (od v0.45 do 9 modułów, wcześniej 5):
**osoba musi mieć na każdym z nich to samo imię** (wielkość liter bez znaczenia). Usunięcie osoby kasuje jej wyniki z tego modułu.

Od v0.37 punkty w rankingu to **suma najlepszych wyników z każdej gry i każdego poziomu** (od v0.45: 4 gry po 5 poziomów, razem 20). Liczba
rozegranych partii nic nie dodaje, a poziom bez żadnej partii to 0.

| Gra | Punkty |
|---|---|
| Bomba | wygrana 100 / 200 / 300 / 500 / 800 (poziom) i do drugie tyle za zapas czasu |
| Potworki | (trafione − błędy) w przeliczeniu na 30 s, razy 3 / 5 / 8 / 13 / 20; na wyższym poziomie szybciej znikają (1,2 / 0,7 / 0,5 / 0,35 / 0,25 s) |
| Saper | wygrana 100 / 200 / 300 / 500 / 800 (5 / 8 / 10 / 13 / 15 bomb) i do drugie tyle, gdy krócej niż 3 minuty |
| Memory | po 5 / 7 / 10 / 12 / 15 kolorach 250 / 600 / 1250 / 1800 / 2500, za każdy następny 25 / 60 / 125 / 150 / 200 (do 30 kolorów); pomyłka = 0 |
