# Panele domowników (v0.32)

Menu → Domownicy → osoba → 4 cyfry → panel 3x3. Imiona, PIN-y i przyciski są tylko w pamięci modułu
(każdy moduł ma własne), nigdy w tym repozytorium.

## Raz na moduł
Home Assistant → Ustawienia → Urządzenia i usługi → ESPHome → Konfiguruj przy module →
„Zezwól urządzeniu na wykonywanie akcji Home Assistanta”. Bez tego przyciski nic nie robią.

## Osoby
Akcja `esphome.<moduł>_domownik`: `nr` 1-6, `imie`, `serwis` (tak = menu serwisowe). Puste imię usuwa osobę.
Można też na ekranie: Domownicy → Osoby i serwis; pierwsza dodana osoba zostaje serwisem.
PIN ustawia sobie sama osoba przy pierwszym wejściu, dwa razy ten sam. **Osoba z serwisem powinna zrobić to pierwsza.**
Zapomniany PIN kasuje serwis (przytrzymanie „Skasuj PIN”) albo akcja `esphome.<moduł>_domownik_kasuj_pin`.

## Przyciski
Akcja `esphome.<moduł>_panel_przycisk`: `osoba` 1-6, `nr` 1-9, `napis`, `encja`. Po zmianach zrestartować moduł,
żeby kolory pokazywały stan urządzeń. Nazwę można zmienić na ekranie, przytrzymując przycisk.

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
Wyniki leżą w pamięci modułu. Od v0.35 moduły z tym samym kluczem synchronizacji mają wspólny ranking (do 5 modułów):
**osoba musi mieć na każdym z nich to samo imię** (wielkość liter bez znaczenia). Usunięcie osoby kasuje jej wyniki z tego modułu.

Od v0.37 punkty w rankingu to **suma najlepszych wyników z każdej gry i każdego poziomu** (3 gry × 4 poziomy). Liczba
rozegranych partii nic nie dodaje, a poziom bez żadnej partii to 0.

| Gra | Punkty |
|---|---|
| Bomba | wygrana 100 / 200 / 300 / 500 (poziom) i do drugie tyle za zapas czasu |
| Potworki | (trafione − błędy) w przeliczeniu na 30 s, razy 3 / 5 / 8 / 13; poziom zależy od tego, jak szybko znikają |
| Saper | wygrana 100 / 200 / 300 / 500 i do drugie tyle, gdy krócej niż 3 minuty |
