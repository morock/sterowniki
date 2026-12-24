#!/usr/bin/env python3
"""Tworzy publiczną wersję Pogodynki (CYD 2,8") z firmware/moduly/pogodynka.yaml (sama baza wspólnego programu, bez kotła).

Te same zasady co generuj.py (kocioł): bez haseł i zapisanych sieci Wi-Fi,
Improv Serial i sieć awaryjna "Bociek", końcówka MAC w nazwie, klucz API
ustawia Home Assistant, panel WWW bez hasła, dopóki nie wpiszesz go w module,
aktualizacje tylko ze strony projektu.

Użycie: python3 firmware/publiczny/generuj_pogodynka.py [katalog_wyjściowy]
Dla wersji 7" i 4,3" wspólnego programu (generuj_moduly.py):
       generuj_pogodynka.py <katalog> <plik pogodynka.yaml> <adres manifestu>
       - zmienia tylko ten plik (nazwę urządzenia ustawia plik płytki), bez kopiowania .h.
"""
import pathlib
import re
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC_DIR = ROOT / "moduly"
OUT_DIR = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ROOT.parent / "build-pogodynka").resolve()
MANIFEST = "https://morock.github.io/sterowniki/firmware/pogodynka-cyd28/manifest.json"
MODUL = len(sys.argv) > 3
if MODUL:
    MANIFEST = sys.argv[3]


def zamien(tekst, stare, nowe, ile=1):
    n = tekst.count(stare)
    if n != ile:
        sys.exit(f"generuj_pogodynka.py: oczekiwano {ile} wystąpień, jest {n}:\n{stare}")
    return tekst.replace(stare, nowe)


src = pathlib.Path(sys.argv[2] if MODUL else SRC_DIR / "pogodynka.yaml").read_text(encoding="utf-8")

if not MODUL:
    src = zamien(src, "  device_name: pogodynka\n  friendly_name: Pogodynka\n",
                 "  device_name: bociek-pogodynka\n  friendly_name: Bociek Pogodynka\n")
src = zamien(src, "  friendly_name: ${friendly_name}\n  project:\n    name: esptool.pogodynka\n",
             "  friendly_name: ${friendly_name}\n  name_add_mac_suffix: true\n"
             "  project:\n    name: bociek.pogodynka\n")
src = zamien(src, "EspTool ${program} v${wersja}", "Bociek ${program} v${wersja}", 2)
src = zamien(src, "#  EspTool - POGODYNKA DOMOWA", "#  Bociek - POGODYNKA DOMOWA (wersja publiczna)")

src = zamien(src, """  networks:
    - ssid: !secret wifi_ssid_1
      password: !secret wifi_password_1
    - ssid: !secret wifi_ssid_2
      password: !secret wifi_password_2
  ap:
    ssid: !secret ap_ssid
    password: !secret ap_password
""", """  ap:
    ssid: Bociek
    # hasło sieci awaryjnej celowo jawne (instrukcja na stronie)
    password: Bociek-sqvfdj
""")
src = zamien(src, "\ncaptive_portal:\n", "\ncaptive_portal:\n\nimprov_serial:\n")

# panel WWW: bez wpisanego w module hasła działa bez logowania
src = zamien(src, "    password: !secret web_password\n", "    password: ustaw-w-module\n")
src = zamien(src, """          if (ws != nullptr && !h.empty()) {
            strncpy(haslo, h.c_str(), sizeof(haslo) - 1);
            haslo[sizeof(haslo) - 1] = 0;
            ws->set_auth_username("admin");
            ws->set_auth_password(haslo);
          }
""", """          if (ws != nullptr && !h.empty()) {
            strncpy(haslo, h.c_str(), sizeof(haslo) - 1);
            haslo[sizeof(haslo) - 1] = 0;
            ws->set_auth_username("admin");
            ws->set_auth_password(haslo);
          } else if (ws != nullptr) {
            ws->set_auth_username(nullptr);
          }
""")
src = zamien(src, '"ustawione" : "z secrets.yaml"', '"ustawione" : "brak"')

src = zamien(src, "  encryption:\n    key: !secret api_encryption_key\n",
             "  encryption: {}\n")
src = zamien(src, "  - platform: esphome\n    password: !secret ota_password\n",
             "  - platform: http_request\n    id: ota_http\n")
src = zamien(src, "\n# Czas z internetu (NTP), zapasowo z Home Assistanta", f"""
http_request:
  timeout: 30s

update:
  - platform: http_request
    id: aktualizacja
    name: "Oprogramowanie"
    source: {MANIFEST}
    update_interval: 6h
    web_server: {{ sorting_group_id: grp_zdalne }}
    on_update_available:
      - if:
          condition:
            and:
              - switch.is_on: auto_aktualizacja
              # nie cofaj do starszej wersji, gdy na stronie jest jeszcze poprzednia
              - lambda: 'return pogoda::nowsza_wersja(id(aktualizacja).update_info.latest_version.c_str(), "${{wersja}}");'
          then:
            - lambda: |-
                pogoda::loguj(pogoda::K_INFO, "Aktualizacja do " + id(aktualizacja).update_info.latest_version,
                              id(czas).now().timestamp);
            - update.perform: aktualizacja

# Czas z internetu (NTP), zapasowo z Home Assistanta""")
src = zamien(src, "\nswitch:\n", """
switch:
  - platform: template
    id: auto_aktualizacja
    name: "Aktualizuj automatycznie"
    icon: mdi:update
    entity_category: config
    optimistic: true
    restore_mode: RESTORE_DEFAULT_ON
    web_server: { sorting_group_id: grp_zdalne }
""")
src = zamien(src, "\nbutton:\n", """
button:
  - platform: template
    name: "Sprawdź aktualizację"
    icon: mdi:cloud-download-outline
    entity_category: config
    web_server: { sorting_group_id: grp_zdalne }
    on_press:
      - component.update: aktualizacja
""")

if "!secret" in src:
    sys.exit("generuj_pogodynka.py: w wersji publicznej zostało odwołanie !secret")

if MODUL:
    pathlib.Path(sys.argv[2]).write_text(
        "# WYGENEROWANE przez firmware/publiczny/generuj_pogodynka.py - nie edytuj ręcznie\n" + src, encoding="utf-8")
    print(f"Zapisano {sys.argv[2]}")
    sys.exit(0)

OUT_DIR.mkdir(parents=True, exist_ok=True)
# tylko pliki .h, których używa sama Pogodynka (w firmware/moduly leżą też pliki kotła)
for h in re.findall(r"^    - (\w+\.h)\b", src, re.M):
    shutil.copy2(SRC_DIR / h, OUT_DIR / h)
(OUT_DIR / "bociek-pogodynka.yaml").write_text(
    "# WYGENEROWANE przez firmware/publiczny/generuj_pogodynka.py - nie edytuj ręcznie\n" + src,
    encoding="utf-8")
print(f"Zapisano {OUT_DIR / 'bociek-pogodynka.yaml'}")
