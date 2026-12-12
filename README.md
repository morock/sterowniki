# Bociek – otwarte sterowniki dla domu na ESP32 i ESP8266

Strona projektu: https://morock.github.io/sterowniki/

Otwarte sterowniki na ESP32-S3 (płytka JC3248W535, ekran 3,5") z ESPHome:
monitoring kotła na ekogroszek i sterowanie rekuperatorem.

## Struktura
- `strona/` – strona WWW (PL + EN): `szablon.html` (nagłówek, menu, stopka),
  `strony/pl/*.html` i `strony/en/*.html` (treść podstron), `style.css`,
  `katalog.json` (płytki, aplikacje i gotowe wersje do kreatora instalacji),
  `build.py` (składa strony; menu, tytuły i nazwy plików w słownikach na górze).
  Podgląd lokalny: `python3 strona/build.py _site` i otwórz `_site/index.html`
- `img/` – zdjęcia i schematy używane na stronie
- `firmware/esphome/` – rekuperator (wersja osobista, z `secrets.yaml`)
- `firmware/esphome-kociol/` – sterownik rekuperacja + kocioł (wersja osobista)
- `firmware/publiczny/` – skrypty tworzące publiczną wersję firmware (bez haseł,
  Wi-Fi przez Improv) i manifest dla instalatora na stronie
- `vendor/esp-web-tools/` – instalator z przeglądarki (ESP Web Tools, Apache-2.0)
- `materialy/` – opisy, szkice, schematy
- `.github/workflows/pages.yml` – kompilacja firmware i publikacja strony na GitHub Pages

> Uwaga: repozytorium jest publiczne. Nie wrzucaj tu `secrets.yaml`
> (hasła Wi-Fi, klucze API, hasła OTA).

## Licencja
Kod projektu jest udostępniany na licencji **GNU GPL-3.0** (plik `LICENSE`):
możesz go używać, zmieniać i rozpowszechniać, także komercyjnie, pod warunkiem
że zmienione wersje udostępniasz na tej samej licencji.
Projekt jest dostarczany **bez żadnej gwarancji**. Podłączanie urządzeń do instalacji
230 V, kotłów i wentylacji wykonujesz na własną odpowiedzialność.
`vendor/esp-web-tools/` ma własną licencję Apache-2.0 (zgodną z GPL-3.0).
