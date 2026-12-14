#!/usr/bin/env python3
"""Tworzy publiczną wersję Pogodynki 7" (Sunton ESP32-8048S070C)
z firmware/esphome-pogodynka7/pogodynka7.yaml.

Te same zasady co generuj_radio.py: bez haseł i zapisanych sieci Wi-Fi,
Improv Serial i sieć awaryjna "Bociek", końcówka MAC w nazwie, klucz API
ustawia Home Assistant, aktualizacje tylko ze strony projektu.
Panel WWW bez hasła (pogodynka niczym nie steruje).

Użycie: python3 firmware/publiczny/generuj_pogodynka7.py [katalog_wyjściowy]
"""
import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC_DIR = ROOT / "esphome-pogodynka7"
OUT_DIR = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ROOT.parent / "build-pogodynka7").resolve()
MANIFEST = "https://morock.github.io/sterowniki/firmware/pogodynka7-8048s070/manifest.json"


def zamien(tekst, stare, nowe, ile=1):
    n = tekst.count(stare)
    if n != ile:
        sys.exit(f"generuj_pogodynka7.py: oczekiwano {ile} wystąpień, jest {n}:\n{stare}")
    return tekst.replace(stare, nowe)


src = (SRC_DIR / "pogodynka7.yaml").read_text(encoding="utf-8")

src = zamien(src, "  device_name: pogodynka7\n  friendly_name: Pogodynka 7\n",
             "  device_name: bociek-pogodynka7\n  friendly_name: Bociek Pogodynka 7\n")
src = zamien(src, "  friendly_name: ${friendly_name}\n  project:\n    name: esptool.pogodynka7\n",
             "  friendly_name: ${friendly_name}\n  name_add_mac_suffix: true\n"
             "  project:\n    name: bociek.pogodynka7\n")
src = zamien(src, "#  EspTool - POGODYNKA 7\"", "#  Bociek - POGODYNKA 7\" (wersja publiczna)")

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

# panel WWW bez logowania
src = zamien(src, """  auth:
    type: digest
    username: admin
    password: !secret web_password
""", "")
src = zamien(src, "# Panel WWW: http://<adres IP>, login admin", "# Panel WWW: http://<adres IP>")

src = zamien(src, "  encryption:\n    key: !secret api_encryption_key\n", "  encryption: {}\n")
src = zamien(src, "  - platform: esphome\n    password: !secret ota_password\n",
             "  - platform: http_request\n    id: ota_http\n")
# http_request jest już w pogodynka7.yaml (open-meteo)
src = zamien(src, "\ntime:\n", f"""
update:
  - platform: http_request
    id: aktualizacja
    name: "Oprogramowanie"
    source: {MANIFEST}
    update_interval: 6h
    on_update_available:
      - if:
          condition:
            switch.is_on: auto_aktualizacja
          then:
            - update.perform: aktualizacja

time:
""")
src = zamien(src, "\nbutton:\n", """
switch:
  - platform: template
    id: auto_aktualizacja
    name: "Aktualizuj automatycznie"
    icon: mdi:update
    entity_category: config
    optimistic: true
    restore_mode: RESTORE_DEFAULT_ON

button:
  - platform: template
    name: "Sprawdź aktualizację"
    icon: mdi:cloud-download-outline
    entity_category: config
    on_press:
      - component.update: aktualizacja
""")

if "!secret" in src:
    sys.exit("generuj_pogodynka7.py: w wersji publicznej zostało odwołanie !secret")

OUT_DIR.mkdir(parents=True, exist_ok=True)
for h in SRC_DIR.glob("*.h"):
    shutil.copy2(h, OUT_DIR / h.name)
(OUT_DIR / "bociek-pogodynka7.yaml").write_text(
    "# WYGENEROWANE przez firmware/publiczny/generuj_pogodynka7.py - nie edytuj ręcznie\n" + src,
    encoding="utf-8")
print(f"Zapisano {OUT_DIR / 'bociek-pogodynka7.yaml'}")
