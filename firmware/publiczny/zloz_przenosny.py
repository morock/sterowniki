#!/usr/bin/env python3
"""Składa moduł przenośny (generuj_moduly.py 28p): jeden plik do instalacji przez USB i manifest.json.

  python3 firmware/publiczny/zloz_przenosny.py <katalog_kompilacji> <katalog_wyjściowy>

Plik factory zawiera bootloader, podział, wpis otadata wskazujący program główny, program awaryjny (0x10000)
i główny (0x110000). Kończy się przed NVS (0x390000), więc bez kasowania pamięci ustawienia modułu zostają.
"""
import pathlib
import struct
import subprocess
import sys
import zlib

BUILD, OUT = (pathlib.Path(x).resolve() for x in sys.argv[1:3])
# wersja domowa: python zloz_przenosny.py KOMPILACJA_GLOWNEGO PLIK.bin KOMPILACJA_AWARYJNEGO
# (katalogi z .esphome albo .esphome/build/<moduł>; plik zawiera hasła, zostaje na komputerze)
DOM = pathlib.Path(sys.argv[3]).resolve() if len(sys.argv) > 3 else None
NAZWA = "bociek-modul28p"


def plik(katalog, nazwa):
    p = sorted((katalog / ".esphome" if (katalog / ".esphome").is_dir() else katalog).rglob(nazwa))
    if len(p) != 1:
        sys.exit(f"zloz_przenosny.py: {nazwa} w {katalog}: {len(p)} plików")
    return p[0]


def dodaj(obraz, adres, dane, koniec):
    if adres + len(dane) > koniec:
        sys.exit(f"zloz_przenosny.py: pod 0x{adres:x} za duży plik ({len(dane)} B)")
    obraz[adres:adres + len(dane)] = dane


aw = DOM or BUILD / "awaryjny"
podzial = plik(BUILD, "partition-table.bin").read_bytes()
if podzial != plik(aw, "partition-table.bin").read_bytes():
    sys.exit("zloz_przenosny.py: programy mają różny podział pamięci")
glowny = plik(BUILD, "firmware.ota.bin").read_bytes()
# esp_ota_select_entry_t: numer 1 = ota_0, stan nieokreślony (bez cofania), suma liczona z samego numeru
numer = struct.pack("<I", 1)
wpis = numer + b"\xff" * 24 + struct.pack("<I", zlib.crc32(numer, 0xFFFFFFFF) & 0xFFFFFFFF)

obraz = bytearray(b"\xff" * (0x110000 + len(glowny)))
dodaj(obraz, 0x1000, plik(BUILD, "bootloader.bin").read_bytes(), 0x8000)
dodaj(obraz, 0x8000, podzial, 0x9000)
dodaj(obraz, 0x9000, wpis, 0xA000)
dodaj(obraz, 0x10000, plik(aw, "firmware.ota.bin").read_bytes(), 0x110000)
dodaj(obraz, 0x110000, glowny, 0x390000)

if DOM:
    OUT.write_bytes(obraz)
    print(f"Gotowe: {OUT} ({len(obraz)} B), zapisać pod 0x0 bez kasowania pamięci")
    sys.exit()

# program awaryjny osobno: moduły aktualizują go same (moduly/awaryjny_nowy.h)
import hashlib
import json
import re
awar = plik(aw, "firmware.ota.bin").read_bytes()
wersja = re.search(r'^  wersja_awaryjna: "([^"]+)"', (aw / "awaryjny.yaml").read_text(encoding="utf-8"), re.M).group(1)
OUT.mkdir(parents=True, exist_ok=True)
# suma w nazwie: opis i plik zawsze pasują do siebie, także gdy strona właśnie się podmienia (zły plik = 404 przed kasowaniem)
nazwa = f"modul28p-awaryjny-{wersja}-{awar[176:184].hex()[:8]}.ota.bin"
(OUT / nazwa).write_bytes(awar)
# app_elf_sha256 z esp_app_desc_t: 24 + 8 bajtów nagłówków, w opisie od 144
(OUT / "program-awaryjny.json").write_text(json.dumps({"wersja": wersja, "plik": nazwa, "md5": hashlib.md5(awar).hexdigest(), "sha": awar[176:184].hex()}), encoding="utf-8")

# manifest.py bierze plik *.factory.bin z .esphome
cel = plik(BUILD, "firmware.factory.bin")
cel.write_bytes(obraz)
subprocess.run([sys.executable, str(pathlib.Path(__file__).with_name("manifest.py")), str(BUILD), str(OUT),
                "--yaml", f"{NAZWA}.yaml", "--chip", "ESP32", "--nazwa", "Bociek Przenosny", "--prefiks", "modul28p-cyd28", "--zmiany"], check=True)
