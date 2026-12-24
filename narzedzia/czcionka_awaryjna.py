"""Rysuje czcionki programu awaryjnego (4 bity na punkt, z polskimi literami) do firmware/awaryjny/czcionki.h.

  python3 narzedzia/czcionka_awaryjna.py Montserrat-500.ttf Montserrat-600.ttf
Czcionka Montserrat jest na licencji SIL OFL 1.1 (ta sama, której używa ekran programu głównego)."""
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

ZNAKI = "".join(chr(i) for i in range(32, 127)) + "ąćęłńóśźżĄĆĘŁŃÓŚŹŻ°"
CEL = pathlib.Path(__file__).resolve().parents[1] / "firmware/awaryjny/czcionki.h"


def zrob(nazwa, plik, px):
    f = ImageFont.truetype(plik, px)
    gora = f.getmetrics()[0]
    dane, opis = [], []
    for z in ZNAKI:
        x0, y0, x1, y1 = f.getbbox(z)
        if x1 <= x0 or y1 <= y0:
            x0 = y0 = x1 = y1 = 0
        w, h = x1 - x0, y1 - y0
        im = Image.new("L", (max(w, 1), max(h, 1)))
        ImageDraw.Draw(im).text((-x0, -y0), z, font=f, fill=255)
        opis.append(f"{{{ord(z)},{len(dane)},{w},{h},{x0},{y0 - gora + round(px * 0.95)},{round(f.getlength(z))}}}")
        b = [p >> 4 for p in im.getdata()] if w and h else []
        b += [0] * (len(b) & 1)
        dane += [b[i] << 4 | b[i + 1] for i in range(0, len(b), 2)]
    t = f"static const uint8_t {nazwa}_D[{len(dane)}] = {{{','.join(map(str, dane))}}};\n"
    t += f"static const AwZnak {nazwa}_Z[{len(opis)}] = {{{','.join(opis)}}};\n"
    return t + f"static const AwCzcionka {nazwa} = {{{nazwa}_D, {nazwa}_Z, {len(opis)}}};\n", len(dane)


a, la = zrob("AW_MALA", sys.argv[1], 13)
b, lb = zrob("AW_DUZA", sys.argv[2], 18)
CEL.write_text("""// Wygenerowane przez narzedzia/czcionka_awaryjna.py - nie poprawiać ręcznie. Montserrat, licencja SIL OFL 1.1.
#pragma once
#include <cstdint>
namespace kolaj {
struct AwZnak {
  uint16_t kod, od;
  uint8_t w, h;
  int8_t x, y;
  uint8_t dalej;
};
struct AwCzcionka {
  const uint8_t *dane;
  const AwZnak *znaki;
  int ile;
};
""" + a + b + "}  // namespace kolaj\n")
print(la + lb, "B")
