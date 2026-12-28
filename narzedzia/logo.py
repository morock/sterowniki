#!/usr/bin/env python3
"""Logo z jednego obrazka: python3 narzedzia/logo.py LOGO_512.png -> strona/bociek.png i firmware/moduly/logo.h (ekran Info).
Bocian w pokazie na module: narzedzia/pokaz_obrazy.py."""
import pathlib, sys
from PIL import Image

R = pathlib.Path(__file__).resolve().parent.parent
b = Image.open(sys.argv[1]).convert("RGBA")
b.resize((192, 192), Image.LANCZOS).save(R / "strona/bociek.png", optimize=True)
o = b.resize((48, 48), Image.LANCZOS)
t = Image.new("RGB", o.size, (23, 37, 31))
t.paste(o, mask=o.getchannel("A"))
q = t.quantize(15, method=Image.MEDIANCUT, dither=Image.NONE)
pal = (q.getpalette() + [0] * 48)[:48]
p = [x if a > 127 else 15 for x, a in zip(q.tobytes(), o.getchannel("A").tobytes())]  # 15 = przezroczysty
w = b"".join(bytes((pal[3 * i + 2], pal[3 * i + 1], pal[3 * i], 0 if i == 15 else 255)) for i in range(16)) + bytes(p[i] << 4 | p[i + 1] for i in range(0, len(p), 2))
h = R / "firmware/moduly/logo.h"
s = h.read_text(encoding="utf-8")
a, z = s.index("LOGO_DANE[] = {\n") + 16, s.index("};\nstatic const lv_image")
h.write_text(s[:a] + "".join(",".join(map(str, w[i:i + 40])) + ",\n" for i in range(0, len(w), 40)) + s[z:], encoding="utf-8")
