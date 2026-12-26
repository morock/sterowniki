#!/usr/bin/env python3
"""Obrazki do pokazu na module (firmware/moduly/pokaz.h): trzy ekrany trybu awaryjnego i bociek.

Najpierw test_awaryjny.cpp zapisuje ekrany (./test_awaryjny KATALOG), potem:
    python3 narzedzia/pokaz_obrazy.py KATALOG bociek.png
Wynik, firmware/publiczny/pokaz_obrazy.z, rozpakowuje generuj_moduly.py (tylko moduł przenośny ze strony).
Każdy obrazek ma 16 kolorów: szerokość i wysokość (po 2 bajty), 16 x BGRA, potem po 4 bity na punkt. Całość: zlib.
"""
import pathlib
import struct
import sys
import zlib
from PIL import Image

kat = pathlib.Path(sys.argv[1])
obrazy = [Image.open(kat / f"pokaz{i}.ppm").crop((0, 0, 320, 192)) for i in (1, 2, 3)]
b = Image.open(sys.argv[2]).convert("RGBA").resize((88, 88), Image.LANCZOS)
wynik = b""
for o in [*obrazy, b]:
    alfa = o.getchannel("A") if o.mode == "RGBA" else None
    q = o.convert("RGB").quantize(15 if alfa else 16, method=Image.MEDIANCUT, dither=Image.NONE)
    pal = (q.getpalette() + [0] * 48)[:48]
    p = list(q.getdata())
    if alfa:  # ostatni kolor = przezroczysty
        p = [x if a > 127 else 15 for x, a in zip(p, alfa.getdata())]
    w, h = o.size
    wynik += struct.pack("<HH", w, h)
    for i in range(16):
        wynik += bytes((pal[3 * i + 2], pal[3 * i + 1], pal[3 * i], 0 if alfa and i == 15 else 255))
    wynik += bytes(p[i] << 4 | p[i + 1] for i in range(0, w * h, 2))
z = zlib.compress(wynik, 9)
cel = pathlib.Path(__file__).resolve().parents[1] / "firmware" / "publiczny" / "pokaz_obrazy.z"
cel.write_bytes(z)
print(f"{cel}: {len(z)} B, w programie {len(wynik)} B")
