#!/usr/bin/env python3
"""Obrazki do pokazu na module (firmware/moduly/pokaz.h): trzy ekrany trybu awaryjnego i bociek.

Najpierw test_awaryjny.cpp zapisuje ekrany (./test_awaryjny KATALOG), potem:
    python3 narzedzia/pokaz_obrazy.py KATALOG bociek.png
Wynik, firmware/moduly/pokaz_obrazy.h (ok. 96 kB w programie), dokładają tylko moduły z programem awaryjnym.
Każdy obrazek ma 16 kolorów (LVGL I4): 16 x BGRA, potem po 4 bity na punkt.
"""
import pathlib
import sys
from PIL import Image

kat = pathlib.Path(sys.argv[1])
obrazy = [Image.open(kat / f"pokaz{i}.ppm").crop((0, 0, 320, 192)) for i in (1, 2, 3)]
b = Image.open(sys.argv[2]).convert("RGBA").resize((88, 88), Image.LANCZOS)
tab, opisy, ile = "", "", 0
for nr, o in enumerate([*obrazy, b]):
    alfa = o.getchannel("A") if o.mode == "RGBA" else None
    q = o.convert("RGB").quantize(15 if alfa else 16, method=Image.MEDIANCUT, dither=Image.NONE)
    pal = (q.getpalette() + [0] * 48)[:48]
    p = list(q.getdata())
    if alfa:  # ostatni kolor = przezroczysty
        p = [x if a > 127 else 15 for x, a in zip(p, alfa.getdata())]
    w, h = o.size
    wynik = b""
    for i in range(16):
        wynik += bytes((pal[3 * i + 2], pal[3 * i + 1], pal[3 * i], 0 if alfa and i == 15 else 255))
    wynik += bytes(p[i] << 4 | p[i + 1] for i in range(0, w * h, 2))
    ile += len(wynik)
    tab += f"alignas(4) static const uint8_t POKAZ_{nr}[] = {{\n" + "".join(",".join(map(str, wynik[i:i + 80])) + ",\n" for i in range(0, len(wynik), 80)) + "};\n"
    opisy += (f"    {{.header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_I4, .flags = 0, .w = {w}, .h = {h}, .stride = {w // 2}, .reserved_2 = 0}}, "
              f".data_size = {len(wynik)}, .data = POKAZ_{nr}, .reserved = nullptr, .reserved_2 = nullptr}},\n")
cel = pathlib.Path(__file__).resolve().parents[1] / "firmware" / "moduly" / "pokaz_obrazy.h"
cel.write_text('// WYGENEROWANE przez narzedzia/pokaz_obrazy.py\n#pragma once\n#include "lvgl.h"\nnamespace kolaj {\n' + tab +
               "static const lv_image_dsc_t POKAZ_OBRAZ[] = {\n" + opisy + "};\n}  // namespace kolaj\n", encoding="utf-8")
print(f"{cel}: {ile} B w programie")
