#!/usr/bin/env python3
"""Zbiera skompilowany firmware EspTool i tworzy manifest dla ESP Web Tools.

Użycie: python3 firmware/publiczny/manifest.py <katalog_kompilacji> <katalog_wyjściowy>
Wynik: esptool-<wersja>.factory.bin (instalacja przez USB),
       esptool-<wersja>.ota.bin (aktualizacja przez Wi-Fi) i manifest.json.
"""
import hashlib
import json
import pathlib
import re
import shutil
import sys

build = pathlib.Path(sys.argv[1]).resolve()
out = pathlib.Path(sys.argv[2]).resolve()

yaml = (build / "esptool.yaml").read_text(encoding="utf-8")
m = re.search(r'^\s*wersja:\s*"([^"]+)"', yaml, re.M)
if not m:
    sys.exit("manifest.py: brak 'wersja' w esptool.yaml")
wersja = m.group(1)


def znajdz(wzorzec):
    pliki = sorted((build / ".esphome").rglob(wzorzec))
    if not pliki:
        wszystkie = "\n".join(str(p) for p in (build / ".esphome").rglob("*.bin"))
        sys.exit(f"manifest.py: nie znaleziono {wzorzec}. Pliki .bin:\n{wszystkie}")
    return pliki[0]


factory = znajdz("*.factory.bin")
ota = znajdz("*.ota.bin")

out.mkdir(parents=True, exist_ok=True)
f_name = f"esptool-{wersja}.factory.bin"
o_name = f"esptool-{wersja}.ota.bin"
shutil.copy2(factory, out / f_name)
shutil.copy2(ota, out / o_name)

manifest = {
    "name": "EspTool",
    "version": wersja,
    "home_assistant_domain": "esphome",
    "new_install_prompt_erase": True,
    "builds": [{
        "chipFamily": "ESP32-S3",
        "parts": [{"path": f_name, "offset": 0}],
        "ota": {
            "path": o_name,
            "md5": hashlib.md5((out / o_name).read_bytes()).hexdigest(),
            "summary": f"EspTool {wersja}",
        },
    }],
}
(out / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False), encoding="utf-8")
print(json.dumps(manifest, indent=2, ensure_ascii=False))
