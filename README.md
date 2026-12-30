# Bociek – otwarte sterowniki dla domu na ESP32 i ESP8266

**[Strona projektu](https://morock.github.io/sterowniki/)** ·
[Zainstaluj z przeglądarki](https://morock.github.io/sterowniki/instalacja.html) ·
[Demo ekranu](https://morock.github.io/sterowniki/demo.html) ·
[English](https://morock.github.io/sterowniki/en/)

![Moduł 2,8" pokazuje stan kotła z piwnicy](strona/img/moduly28-kociol.webp)

*Bociek is a set of open-source home controllers for ESP32 and ESP8266 (ESPHome, Home Assistant): weather, coal boiler
monitoring, ventilation, aquarium and internet radio. Install from the browser; the interface is in Polish.*

Darmowe, otwarte oprogramowanie (ESPHome) na tanie moduły ESP32 i ESP8266 z ekranem
i bez: pogodynki, monitoring kotła na ekogroszek, rekuperacja, akwarium, radio
internetowe, miernik Wi-Fi. Większość można wgrać prosto z przeglądarki na stronie projektu.

## Co w nim lubimy
- **Działa w domu, nie w chmurze.** Moduły rozmawiają prosto przez domowe Wi-Fi, bez serwera, abonamentu i konta.
- **Płytka z szuflady wystarczy.** Kilkanaście obsługiwanych płytek, z ekranem i bez.
- **Jeden program, wiele ról:** zegar z pogodą, kocioł, akwarium albo rekuperacja. Rolę zmienia się na ekranie.
- **Home Assistant**, jeśli go masz. Bez niego też wszystko działa.
- **Instrukcje, schematy pinów i obudowy do druku 3D** są [na stronie](https://morock.github.io/sterowniki/).
- **Tryb awaryjny (w testach):** gdy program nie wstanie, moduł pisze, co się stało, i pozwala wgrać go jeszcze raz przez Wi-Fi.

<img src="strona/img/awaryjny-powod.webp" width="320" alt="Tryb awaryjny: powód i plan"> <img src="strona/img/awaryjny-stan.webp" width="320" alt="Tryb awaryjny: stan modułu">

Na początek najlepszy jest moduł 2,8" (CYD) i kabel USB, bez żadnych czujników:
[instrukcje krok po kroku](https://morock.github.io/sterowniki/instrukcje.html).

## Moduły domowe – wspólny program
Jeden program na wszystkie ekrany. Rolę (Kocioł, Akwarium, Rekuperacja albo Odbiór, czyli sam podgląd) wybiera się na ekranie,
a moduły w jednej sieci widzą się nawzajem bez serwera.

| Ekran | Płytka | Katalog | Stan |
|---|---|---|---|
| **2,8"** | ESP32-2432S028 „CYD” | `firmware/moduly` | w testach (z programem awaryjnym) |
| 3,5" pojemnościowy | Guition JC3248W535 (ESP32-S3) | `firmware/moduly/plytki/35` | w testach |
| 3,5" rezystancyjny | ESP32-3248S035R (napis ESP32-035) | `firmware/moduly/plytki/35r` | w testach |
| 4,3" z głośnikiem, radiem i MP3 z karty | Guition JC4880P443C-I-W (ESP32-P4 + C6) | `firmware/moduly/plytki/43` | w testach |
| 7" | ESP32-8048S070C (ESP32-S3) | `firmware/moduly/plytki/7` | w testach |

## Płytki bez ekranu i małe ekraniki
| Do czego | Płytka | Katalog | Stan |
|---|---|---|---|
| Pogodynka i czujniki | ESP32, ESP8266, S2 Mini, C3 OLED, T-Display | `firmware/czujniki` | w testach |
| Rekuperator, wejścia i wyjścia | KinCony KC868-A6, KC868-A16, ESP32 DevKit | `firmware/czujniki` | w testach |

## Starsze, osobne programy
Nadal są w instalatorze. Nowe funkcje trafiają do wspólnego programu.

| Aplikacja | Płytka | Katalog |
|---|---|---|
| Kocioł i rekuperacja | JC3248W535 (3,5") | `firmware/esphome-kociol` |
| Pogodynka 2,8" (sama baza wspólnego programu) | ESP32-2432S028 „CYD” | `firmware/moduly/pogodynka.yaml` |
| Pogodynka 3,5" | ESP32-3248S035R | `firmware/esphome-pogodynka35` |
| Pogodynka 7" | ESP32-8048S070C | `firmware/esphome-pogodynka7` |
| Radio internetowe | JC3248W535 (3,5") | `firmware/esphome-radio` |
| Miernik Wi-Fi | LilyGO T-Display | `firmware/esphome-miernik` |

Każdy katalog ma `changelog.txt` z historią zmian. Wersje osobiste (z `secrets.yaml`)
buduje się lokalnie; `firmware/moduly/przygotuj.ps1` (2,8")
oraz skrypty `przygotuj*.py` w `firmware/moduly/plytki/` (3,5", 4,3" i 7") składają pliki do folderu kompilacji.

## Struktura
- `strona/` – strona WWW (PL + EN): `szablon.html` (nagłówek, menu, stopka),
  `strony/pl/*.html` i `strony/en/*.html` (treść podstron), `style.css`, `img/`,
  `katalog.json` (płytki, aplikacje i gotowe wersje do kreatora instalacji),
  `build.py` (składa strony; menu, tytuły i nazwy plików w słownikach na górze;
  strona „Co nowego” powstaje sama z historii gita).
  Podgląd lokalny: `python3 strona/build.py _site` i otwórz `_site/index.html`
- `firmware/publiczny/` – skrypty tworzące publiczne wersje firmware (bez haseł,
  Wi-Fi przez Improv) i manifesty dla instalatora na stronie
- `vendor/esp-web-tools/` – instalator z przeglądarki (ESP Web Tools, Apache-2.0)
- `narzedzia/` – pomocnicze programy (np. panel modułów)
- `materialy/` – opisy, szkice, schematy; **ściąga projektu: `materialy/projekt.md`** (płytki, piny, zasady, pułapki)
- `obrazy/` – zrzuty ekranów i zdjęcia robocze
- `.github/workflows/pages.yml` – kompilacja firmware i publikacja strony na GitHub Pages
- `.github/ISSUE_TEMPLATE/` – formularze zgłoszeń: błąd, nowa płytka, pomysł

## Wersje: testowa i stabilna
- **Testowa:** każdy push do `main` buduje firmware w `beta/firmware/` na stronie.
  Instaluje się ją z zaznaczonym polem „Wersja testowa”, a moduły z nią
  aktualizują się tylko do kolejnych wersji testowych.
- **Stabilna:** to, co dostają wszyscy (`firmware/` na stronie). Budowana z
  najnowszego tagu `v…`. Gdy wersja testowa sprawdzi się u Ciebie przez kilka dni:

      git tag v2026.12.20
      git push origin v2026.12.20

  GitHub zbuduje ją jako stabilną, utworzy wydanie (Releases) z plikami `.bin`
  i uruchomi publikację strony z `main`. Moduły z auto-aktualizacją dostaną ją w ciągu 6 godzin.
- Dopóki nie ma żadnego tagu `v…`, wersja stabilna jest budowana z `main` (jak dotąd).
- Nowa wersja, która wywróci się w ciągu minuty od startu, jest automatycznie
  wycofywana do poprzedniej (ESPHome `safe_mode` + rollback ESP-IDF).
- Licznik odwiedzin: wpisz nazwę konta GoatCounter w `LICZNIK` w `strona/build.py`.

> Uwaga: repozytorium jest publiczne. Nie wrzucaj tu `secrets.yaml`
> (hasła Wi-Fi, klucze API, hasła OTA).

## Licencja
Kod projektu jest udostępniany na licencji **GNU GPL-3.0** (plik `LICENSE`):
możesz go używać, zmieniać i rozpowszechniać, także komercyjnie, pod warunkiem
że zmienione wersje udostępniasz na tej samej licencji.
Projekt jest dostarczany **bez żadnej gwarancji**. Podłączanie urządzeń do instalacji
230 V, kotłów i wentylacji wykonujesz na własną odpowiedzialność.
`vendor/esp-web-tools/` ma własną licencję Apache-2.0 (zgodną z GPL-3.0).
