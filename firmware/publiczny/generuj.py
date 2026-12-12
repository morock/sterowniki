#!/usr/bin/env python3
"""Tworzy publiczną wersję firmware Bociek z firmware/esphome-kociol/sterownik.yaml.

Wersja publiczna nie zawiera żadnych haseł ani zapisanych sieci Wi-Fi:
- Wi-Fi ustawia się po wgraniu przez przeglądarkę (Improv Serial) albo przez
  sieć awaryjną "Bociek" (hasło w INSTRUKCJA.md) i portal konfiguracyjny,
- nazwa modułu dostaje końcówkę adresu MAC (kilka modułów w jednej sieci),
- sieć awaryjna ma jawne hasło z instrukcji,
- hasło panelu WWW i MQTT wpisuje się po wgraniu (zapisane w module),
- klucz API ustawia Home Assistant przy dodawaniu modułu,
- aktualizacje tylko ze strony projektu (http_request), co 6 h albo przyciskiem.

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
             "  device_name: bociek\n  friendly_name: Bociek\n")
src = zamien(src, "  friendly_name: ${friendly_name}\n  project:\n    name: kolajtool.rekuperator\n",
             "  friendly_name: ${friendly_name}\n  name_add_mac_suffix: true\n"
             "  project:\n    name: bociek.sterownik\n")

# Wi-Fi: bez zapisanych sieci, sieć awaryjna bez hasła, Improv przez USB
src = zamien(src, """  networks:
    - ssid: !secret wifi_ssid_1
      password: !secret wifi_password_1
    - ssid: !secret wifi_ssid_2
      password: !secret wifi_password_2
  ap:
    ssid: !secret ap_ssid
    password: !secret ap_password
""", """  # bez Wi-Fi moduł nie restartuje się co 15 min (kocioł liczy dalej)
  reboot_timeout: 0s
  ap:
    ssid: Bociek
    # hasło sieci awaryjnej jest celowo jawne (opisane w instrukcji):
    # chroni przed przypadkowym podłączeniem, wymaga bycia obok modułu
    password: Bociek-sqvfdj
""")
src = zamien(src, "\ncaptive_portal:\n", "\ncaptive_portal:\n\n# Ustawienie Wi-Fi z przeglądarki zaraz po wgraniu (ESP Web Tools)\nimprov_serial:\n")

# wersja publiczna: brak hasła panelu w programie - ustawia się je po wgraniu
# (zdalne_zastosuj w sterownik.yaml; puste = panel bez hasła)
src = zamien(src, '  publiczna: "false"\n', '  publiczna: "true"\n')
src = zamien(src, "    password: !secret web_password\n", "    password: ustaw-w-module\n")

# API: klucz szyfrowania ustawia Home Assistant przy dodawaniu modułu
# (zapisany w module); bez Home Assistanta moduł się nie restartuje
src = zamien(src, "  encryption:\n    key: !secret api_encryption_key\n",
             "  reboot_timeout: 0s\n  encryption: {}\n")

# Aktualizacje: tylko ze strony projektu (https), bez wgrywania przez sieć
# lokalną - bez hasła mógłby to zrobić każdy w tej samej sieci
src = zamien(src, "  - platform: esphome\n    password: !secret ota_password\n",
             "  - platform: http_request\n    id: ota_http\n")
src = zamien(src, "\n# Czas i data z internetu (serwery NTP)", """
http_request:
  timeout: 30s

update:
  - platform: http_request
    id: aktualizacja
    name: "Oprogramowanie"
    source: https://morock.github.io/sterowniki/firmware/manifest.json
    update_interval: 6h
    web_server: { sorting_group_id: grp_zdalne }
    on_update_available:
      - if:
          condition:
            switch.is_on: auto_aktualizacja
          then:
            - lambda: |-
                kolaj::loguj(kolaj::K_INFO, "Aktualizacja do " + id(aktualizacja).update_info.latest_version,
                             id(czas).now().timestamp);
            - update.perform: aktualizacja

# Czas i data z internetu (serwery NTP)""")
src = zamien(src, "switch:\n  - platform: template\n    id: mqtt_wl\n", """switch:
  - platform: template
    id: auto_aktualizacja
    name: "Aktualizuj automatycznie"
    icon: mdi:update
    entity_category: config
    optimistic: true
    restore_mode: RESTORE_DEFAULT_ON
    web_server: { sorting_group_id: grp_zdalne }
  - platform: template
    id: mqtt_wl
""")
src = zamien(src, "button:\n  - platform: template\n    id: usun_haslo_www\n", """button:
  - platform: template
    name: "Sprawdź aktualizację"
    icon: mdi:cloud-download-outline
    entity_category: config
    web_server: { sorting_group_id: grp_zdalne }
    on_press:
      - component.update: aktualizacja
  - platform: template
    id: usun_haslo_www
""")

if "!secret" in src:
    sys.exit("generuj.py: w wersji publicznej zostało odwołanie !secret")

OUT_DIR.mkdir(parents=True, exist_ok=True)
for h in SRC_DIR.glob("*.h"):
    shutil.copy2(h, OUT_DIR / h.name)
(OUT_DIR / "bociek.yaml").write_text(
    "# WYGENEROWANE przez firmware/publiczny/generuj.py - nie edytuj ręcznie\n" + src,
    encoding="utf-8")
print(f"Zapisano {OUT_DIR / 'bociek.yaml'}")
