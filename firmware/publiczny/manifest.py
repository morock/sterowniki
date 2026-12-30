#!/usr/bin/env python3
"""Zbiera skompilowany firmware Bociek i tworzy manifest dla ESP Web Tools.

Użycie:
  python3 firmware/publiczny/manifest.py <katalog_kompilacji> <katalog_wyjściowy>
      [--yaml bociek.yaml] [--chip ESP32-S3] [--nazwa Bociek] [--prefiks bociek]

Wynik: <prefiks>-<wersja>.factory.bin (instalacja przez USB),
       <prefiks>-<wersja>.ota.bin (aktualizacja przez Wi-Fi) i manifest.json.
ESP8266 nie ma osobnego obrazu „factory”: wtedy oba pliki to firmware.bin.
"""
import argparse
import hashlib
import json
import pathlib
import re
import shutil
import sys

p = argparse.ArgumentParser()
p.add_argument("build")
p.add_argument("out")
p.add_argument("--yaml", default="bociek.yaml")
p.add_argument("--chip", default="ESP32-S3")
p.add_argument("--nazwa", default="Bociek")
p.add_argument("--prefiks", default="bociek")
p.add_argument("--zmiany", action="store_true", help="w opisie aktualizacji lista zmian (narzedzia/zmiany.py)")
a = p.parse_args()

build = pathlib.Path(a.build).resolve()
out = pathlib.Path(a.out).resolve()

yaml = (build / a.yaml).read_text(encoding="utf-8")
m = re.search(r'^\s*wersja:\s*"([^"]+)"', yaml, re.M)
if not m:
    sys.exit(f"manifest.py: brak 'wersja' w {a.yaml}")
wersja = m.group(1)


def znajdz(*wzorce):
    for w in wzorce:
        pliki = sorted((build / ".esphome").rglob(w))
        if pliki:
            return pliki[0]
    wszystkie = "\n".join(str(p) for p in (build / ".esphome").rglob("*.bin"))
    sys.exit(f"manifest.py: nie znaleziono {wzorce}. Pliki .bin:\n{wszystkie}")


factory = znajdz("*.factory.bin", "firmware.bin")
ota = znajdz("*.ota.bin", "firmware.bin")

out.mkdir(parents=True, exist_ok=True)
f_name = f"{a.prefiks}-{wersja}.factory.bin"
o_name = f"{a.prefiks}-{wersja}.ota.bin"
shutil.copy2(factory, out / f_name)
shutil.copy2(ota, out / o_name)

opis = f"{a.nazwa} {wersja}"
if a.zmiany:
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "narzedzia"))
    sys.dont_write_bytecode = True
    from zmiany import streszczenie
    opis = streszczenie()
manifest = {
    "name": a.nazwa,
    "version": wersja,
    "home_assistant_domain": "esphome",
    "new_install_prompt_erase": True,
    "builds": [{
        "chipFamily": a.chip,
        "parts": [{"path": f_name, "offset": 0}],
        "ota": {
            "path": o_name,
            "md5": hashlib.md5((out / o_name).read_bytes()).hexdigest(),
            "summary": opis,
        },
    }],
}
# strona może przed instalacją zapisać nazwę i Wi-Fi w ustawieniach modułu (strona/nvs.js), jeśli program umie je przejąć
uklad = build / "uklad.h"
if uklad.is_file() and "kolaj_start" in uklad.read_text(encoding="utf-8"):
    manifest["bociek_start"] = True
(out / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False), encoding="utf-8")
print(json.dumps(manifest, indent=2, ensure_ascii=False))
