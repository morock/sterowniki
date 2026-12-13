#!/usr/bin/env python3
"""Tworzy publiczną wersję Radia (płytka 3,5" JC3248W535) z firmware/esphome-radio/radio.yaml.

Te same zasady co generuj_pogodynka.py: bez haseł i zapisanych sieci Wi-Fi,
Improv Serial i sieć awaryjna "Bociek", końcówka MAC w nazwie, klucz API
ustawia Home Assistant, aktualizacje tylko ze strony projektu.
Panel WWW bez hasła (radio nie steruje żadnymi urządzeniami).

Użycie: python3 firmware/publiczny/generuj_radio.py [katalog_wyjściowy]
"""
import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC_DIR = ROOT / "esphome-radio"
OUT_DIR = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ROOT.parent / "build-radio").resolve()
MANIFEST = "https://morock.github.io/sterowniki/firmware/radio-jc3248w535/manifest.json"


def zamien(tekst, stare, nowe, ile=1):
    n = tekst.count(stare)
    if n != ile:
        sys.exit(f"generuj_radio.py: oczekiwano {ile} wystąpień, jest {n}:\n{stare}")
    return tekst.replace(stare, nowe)


src = (SRC_DIR / "radio.yaml").read_text(encoding="utf-8")

src = zamien(src, "  device_name: radio\n  friendly_name: Radio\n",
             "  device_name: bociek-radio\n  friendly_name: Bociek Radio\n")
src = zamien(src, "  friendly_name: ${friendly_name}\n  project:\n    name: esptool.radio\n",
             "  friendly_name: ${friendly_name}\n  name_add_mac_suffix: true\n"
             "  project:\n    name: bociek.radio\n")
src = zamien(src, "#  EspTool - RADIO INTERNETOWE", "#  Bociek - RADIO INTERNETOWE (wersja publiczna)")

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
# http_request jest już w radio.yaml (tytuły z rmfon.pl / rds.eurozet.pl)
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
src = zamien(src, "\nswitch:\n", """
switch:
  - platform: template
    id: auto_aktualizacja
    name: "Aktualizuj automatycznie"
    icon: mdi:update
    entity_category: config
    optimistic: true
    restore_mode: RESTORE_DEFAULT_ON
""")
src = zamien(src, "\nbutton:\n", """
button:
  - platform: template
    name: "Sprawdź aktualizację"
    icon: mdi:cloud-download-outline
    entity_category: config
    on_press:
      - component.update: aktualizacja
""")

if "!secret" in src:
    sys.exit("generuj_radio.py: w wersji publicznej zostało odwołanie !secret")

OUT_DIR.mkdir(parents=True, exist_ok=True)
for h in SRC_DIR.glob("*.h"):
    shutil.copy2(h, OUT_DIR / h.name)
(OUT_DIR / "bociek-radio.yaml").write_text(
    "# WYGENEROWANE przez firmware/publiczny/generuj_radio.py - nie edytuj ręcznie\n" + src,
    encoding="utf-8")
print(f"Zapisano {OUT_DIR / 'bociek-radio.yaml'}")
