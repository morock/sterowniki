#!/usr/bin/env python3
"""Tworzy publiczną wersję firmware EspTool z firmware/esphome-kociol/sterownik.yaml.

Wersja publiczna nie zawiera żadnych haseł ani zapisanych sieci Wi-Fi:
- Wi-Fi ustawia się po wgraniu przez przeglądarkę (Improv Serial) albo przez
  sieć awaryjną "EspTool-xxxxxx" i portal konfiguracyjny,
- nazwa modułu dostaje końcówkę adresu MAC (kilka modułów w jednej sieci),
- API Home Assistant, OTA i panel WWW działają bez haseł (tylko sieć lokalna).

Oryginalny plik nie jest zmieniany. Wynik trafia do katalogu podanego
w argumencie (domyślnie build/), razem z plikami .h.

Użycie: python3 firmware/publiczny/generuj.py [katalog_wyjściowy]
"""
import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC_DIR = ROOT / "esphome-kociol"
OUT_DIR = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ROOT.parent / "build").resolve()


def zamien(tekst: str, stare: str, nowe: str) -> str:
    """Zamienia dokładnie jedno wystąpienie; przerywa, gdy źródło się zmieniło."""
    n = tekst.count(stare)
    if n != 1:
        sys.exit(f"generuj.py: oczekiwano 1 wystąpienia, jest {n}:\n{stare}")
    return tekst.replace(stare, nowe)


src = (SRC_DIR / "sterownik.yaml").read_text(encoding="utf-8")

# nazwa i projekt
src = zamien(src, "  device_name: rekuperator\n  friendly_name: Rekuperator\n",
             "  device_name: esptool\n  friendly_name: EspTool\n")
src = zamien(src, "  friendly_name: ${friendly_name}\n  project:\n    name: kolajtool.rekuperator\n",
             "  friendly_name: ${friendly_name}\n  name_add_mac_suffix: true\n"
             "  project:\n    name: esptool.sterownik\n")

# Wi-Fi: bez zapisanych sieci, sieć awaryjna bez hasła, Improv przez USB
src = zamien(src, """  networks:
    - ssid: !secret wifi_ssid_1
      password: !secret wifi_password_1
    - ssid: !secret wifi_ssid_2
      password: !secret wifi_password_2
  ap:
    ssid: !secret ap_ssid
    password: !secret ap_password
""", """  ap:
    ssid: EspTool
""")
src = zamien(src, "\ncaptive_portal:\n", "\ncaptive_portal:\n\n# Ustawienie Wi-Fi z przeglądarki zaraz po wgraniu (ESP Web Tools)\nimprov_serial:\n")

# panel WWW bez hasła
src = zamien(src, """  auth:
    type: digest
    username: admin
    password: !secret web_password
""", "")

# API i OTA bez kluczy
src = zamien(src, "  encryption:\n    key: !secret api_encryption_key\n", "")
src = zamien(src, "  - platform: esphome\n    password: !secret ota_password\n", "  - platform: esphome\n")

if "!secret" in src:
    sys.exit("generuj.py: w wersji publicznej zostało odwołanie !secret")

OUT_DIR.mkdir(parents=True, exist_ok=True)
for h in SRC_DIR.glob("*.h"):
    shutil.copy2(h, OUT_DIR / h.name)
(OUT_DIR / "esptool.yaml").write_text(
    "# WYGENEROWANE przez firmware/publiczny/generuj.py - nie edytuj ręcznie\n" + src,
    encoding="utf-8")
print(f"Zapisano {OUT_DIR / 'esptool.yaml'}")
