# EspTool – sterowniki do kotła i rekuperacji

Strona projektu: https://morock.github.io/sterowniki/

Otwarte sterowniki na ESP32-S3 (płytka JC3248W535, ekran 3,5") z ESPHome:
monitoring kotła na ekogroszek i sterowanie rekuperatorem.

## Struktura
- `strona/` – strona WWW: `szablon.html` (nagłówek, menu, stopka), `strony/*.html`
  (treść podstron), `style.css`, `build.py` (składa strony; kolejność menu w liście STRONY).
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
