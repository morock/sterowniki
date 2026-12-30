#!/usr/bin/env python3
"""Historia zmian dla modułu: firmware/moduly/changelog.txt -> firmware/moduly/zmiany_dane.h (ekran "Co nowego").

    python3 narzedzia/zmiany.py            zapisuje nagłówek
    python3 narzedzia/zmiany.py --sprawdz  tylko sprawdza, czy jest aktualny

Bez polskich znaków (czcionki ekranu). Teksty są ściśnięte metodą par bajtów: kod 128..255 znaczy dwa inne kody.
Rozpakowanie nie potrzebuje pamięci. Dwa zestawy: pełny i 6 ostatnich wersji (małe miejsce na program).
"""
import collections
import pathlib
import re
import sys

MOD = pathlib.Path(__file__).resolve().parents[1] / "firmware" / "moduly"
CEL = MOD / "zmiany_dane.h"
OGONKI = str.maketrans("ąćęłńóśźżĄĆĘŁŃÓŚŹŻ°–„”", "acelnoszzACELNOSZZ -\"\"")
SKROT = 2


def wersje(plik="changelog.txt"):
    s = (MOD / plik).read_text(encoding="utf-8")
    for c in re.split(r"\n(?=(?:v\d|Program awaryjny|Moduł przen))", s):
        m = re.match(r"v(\S+)(?: - \d{4}-(\d\d)-(\d\d)[ (]*([^\n]*?)\)?)?(?:\n|$)", c)
        if not m:
            continue
        t = c[m.end():].strip("\n") or m.group(4)  # sam tytuł
        t = re.sub(r"\n(?!\s*- )\s*", " ", re.sub(r"\n\s*\n", "\n", t))  # dalszy ciąg punktu w tej samej linii
        t = re.sub(r"(^|\n)\s*- ", r"\1", t).translate(OGONKI).strip()
        zle = {z for z in t if z != "\n" and not 32 <= ord(z) < 127}
        if zle:
            sys.exit(f"zmiany.py: {m.group(1)}: znaki spoza ekranu {zle}")
        yield m.group(1), f"{m.group(3)}.{m.group(2)}", t


def scisnij(teksty):
    d, pary = [list(t.encode()) for t in teksty], []
    for kod in range(128, 256):
        ile = collections.Counter()
        for x in d:
            ile.update(zip(x, x[1:]))
        para, n = max(ile.items(), key=lambda p: (p[1], p[0]))
        if n < 4:
            break
        pary.append(para)
        for j, x in enumerate(d):
            y, i = [], 0
            while i < len(x):
                if i + 1 < len(x) and (x[i], x[i + 1]) == para:
                    y.append(kod)
                    i += 2
                else:
                    y.append(x[i])
                    i += 1
            d[j] = y
    return d, pary


def tablice(w):
    d, pary = scisnij([t for _, _, t in w])
    dane, od = [], []
    for x in d:
        od.append(len(dane))
        dane += x
    od.append(len(dane))
    lin = lambda x: ",\n".join(",".join(map(str, x[i:i + 60])) for i in range(0, len(x), 60))
    return (f"inline const uint8_t ZM_PARY[][2] = {{{','.join('{%d,%d}' % p for p in pary)}}};\n"
            f"inline const char *const ZM_WERSJE[][2] = {{{','.join('{"%s","%s"}' % (a, b) for a, b, _ in w)}}};\n"
            f"inline const uint16_t ZM_OD[] = {{{','.join(map(str, od))}}};\n"
            f"inline const uint8_t ZM_DANE[] = {{\n{lin(dane)}}};\n"), len(dane) + 2 * len(pary) + 10 * len(w)


# "summary" w manifeście: moduł pokazuje z tego, co zmieni aktualizacja (zmiany_od w moduly/nowosci.h).
# Najnowsze wersje, ile się zmieści w `ile` bajtach na język; bez opisu angielskiego zostaje polski.
def streszczenie(ile=1500):
    en = {a: t for a, _, t in wersje("changelog_en.txt")}

    def zloz(teksty):
        x, n = [], 0
        for a, t in teksty:
            n += len(a) + len(t) + 4
            if x and n > ile:
                break
            x.append(f"v{a}: {t}")
        return "\n".join(x)
    w = list(wersje())
    return zloz((a, t) for a, _, t in w) + "\n#en\n" + zloz((a, en.get(a, t)) for a, _, t in w)


def main():
    w = list(wersje())
    pelny, ile = tablice(w)
    krotki, ile_k = tablice(w[:SKROT])
    tekst = ("// WYGENEROWANE przez narzedzia/zmiany.py z changelog.txt\n#pragma once\n#include <cstdint>\nnamespace kolaj {\n"
             "#ifdef ZMIANY_WSZYSTKIE\n" + pelny + "#else\n" + krotki + "#endif\n}  // namespace kolaj\n")
    if "--sprawdz" in sys.argv:
        if CEL.read_text(encoding="utf-8") != tekst:
            sys.exit("zmiany.py: zmiany_dane.h nieaktualny, uruchom: python3 narzedzia/zmiany.py")
    else:
        CEL.write_text(tekst, encoding="utf-8")
        print(f"{len(w)} wersji, pełna historia {ile} B, {SKROT} ostatnich {ile_k} B")


if __name__ == "__main__":
    main()
