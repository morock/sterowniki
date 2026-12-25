#!/usr/bin/env python3
"""Spis wszystkich wersji programu na stronie: firmware/index.json.

Uruchamiany przy publikacji, gdy firmware leży już w <katalog_strony>/firmware.
Panel modułów (i każdy, kto chce) pobiera jeden plik i porównuje wersje
z tym, co moduły ogłaszają w sieci (mDNS _esphomelib._tcp i _bociek._tcp).

    python3 strona/indeks_firmware.py _site
"""
import datetime
import json
import pathlib
import sys

STRONA = "https://morock.github.io/sterowniki/"
REPO = "https://github.com/morock/sterowniki/blob/main/"

# build -> (nazwa projektu ESPHome w wersji publicznej, opis zmian w repo)
# Build "kociol" to firmware/manifest.json (adres sprzed podziału na katalogi).
BUILDY = {
    "kociol": ("bociek.sterownik", "firmware/esphome-kociol/changelog.txt"),
    "pogodynka-cyd28": ("bociek.pogodynka", "firmware/moduly/changelog-pogodynka.txt"),
    "pogodynka-cyd35": ("bociek.pogodynka35", "firmware/esphome-pogodynka35/changelog.txt"),
    "pogodynka7-8048s070": ("bociek.pogodynka7", "firmware/esphome-pogodynka7/changelog.txt"),
    "modul28-cyd28": ("bociek.modul28", "firmware/moduly/changelog.txt"),
    "modul28p-cyd28": ("bociek.modul28p", "firmware/moduly/changelog.txt"),
    "modul7-8048s070": ("bociek.modul7", "firmware/moduly/plytki/7/changelog.txt"),
    "panel43-jc4880p443": ("bociek.panel43", "firmware/moduly/plytki/43/changelog.txt"),
    "panel35-jc3248w535": ("bociek.panel35", "firmware/moduly/plytki/35/changelog.txt"),
    "panel35r-cyd35": ("bociek.panel35r", "firmware/moduly/plytki/35r/changelog.txt"),
    "radio-jc3248w535": ("bociek.radio", "firmware/esphome-radio/changelog.txt"),
    "miernik-tdisplay": ("bociek.miernik", "firmware/esphome-miernik/changelog.txt"),
}
CZUJNIKI = ("bociek.czujniki", "firmware/czujniki/changelog.txt")


def main():
    site = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "_site")
    fw = site / "firmware"
    katalog = json.loads((pathlib.Path(__file__).parent / "katalog.json").read_text(encoding="utf-8"))

    manifesty = {"kociol": fw / "manifest.json"}
    for m in sorted(fw.glob("*/manifest.json")):
        manifesty[m.parent.name] = m

    buildy = []
    for build, plik in manifesty.items():
        if not plik.exists():
            continue
        m = json.loads(plik.read_text(encoding="utf-8"))
        sciezka = plik.relative_to(site).as_posix()
        projekt, zmiany = BUILDY.get(build, CZUJNIKI if build.startswith("czujniki-") else (None, None))
        z_katalogu = [b for b in katalog["buildy"] if b["manifest"] == sciezka]
        buildy.append({
            "build": build,
            "projekt": projekt,
            "nazwa": m.get("name"),
            "wersja": m.get("version"),
            "uklad": (m.get("builds") or [{}])[0].get("chipFamily"),
            "manifest": STRONA + sciezka,
            "aplikacje": sorted({b["aplikacja"] for b in z_katalogu}),
            "plytki": sorted({b["plytka"] for b in z_katalogu}),
            "zmiany": REPO + zmiany if zmiany else None,
        })

    wynik = {
        "wygenerowano": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
        "strona": STRONA,
        "buildy": buildy,
    }
    (fw / "index.json").write_text(json.dumps(wynik, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(f"firmware/index.json: {len(buildy)} wersji programu")


if __name__ == "__main__":
    main()
