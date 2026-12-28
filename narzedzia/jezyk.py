#!/usr/bin/env python3
"""Języki modułów z ekranem: napisy w programie są po polsku, tłumaczenia w firmware/moduly/jezyki/en.tsv (polski<TAB>angielski).

  python3 narzedzia/jezyk.py            sprawdza tłumaczenia i zapisuje firmware/moduly/jezyk_en.h
  python3 narzedzia/jezyk.py --brak [katalog]   napisy bez tłumaczenia (katalog: złożona wersja na inną płytkę)
"""
import pathlib
import re
import sys

KAT = pathlib.Path(__file__).resolve().parent.parent / "firmware/moduly"
NAPIS = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
# napisy, których użytkownik na ekranie nie zobaczy: logi, klucze, pliki, nazwy dla Home Assistanta
POMIN_WIERSZ = re.compile(r'ESP_LOG|^\s*#|nvs_|fopen|strftime|static_assert|^\s*-?\s*(name|id|platform|entity_id|service|action|ssid|password|icon|url|unit_of_measurement'
                          r'|device_class|key|topic|tag|format|format_text|file|substitutions|friendly_name)\s*:|std::regex|esp_err_to_name|nullptr_t')
PLIKI = sorted(p for p in list(KAT.glob("*.h")) + [KAT / "kociol.yaml", KAT / "piec.yaml", KAT / "zdalny.yaml", KAT / "podzial_awaryjny.yaml", KAT / "pogodynka.yaml"]
               if p.name not in ("jezyk.h", "jezyk_en.h", "duze_cyfry.h", "panel_www.h", "kopia.h", "pakiet.h", "zamaz.h", "zrzut.h"))


PLIKI += sorted(KAT.glob("plytki/*/radio*.h"))
SYMBOL = {"OK": "f00c", "REFRESH": "f021", "WARNING": "f071", "LEFT": "f053", "RIGHT": "f054", "TRASH": "f2ed", "SAVE": "f0c7",
          "PLAY": "f04b", "STOP": "f04d", "EYE_OPEN": "f06e", "SHUFFLE": "f074"}


def bez_komentarza(w, yaml):
    if yaml and re.match(r"\s*#", w):
        return ""
    w = re.sub(r'(^|\s)//.*', "", w) if '"' not in w.split("//")[0] or w.split("//")[0].count('"') % 2 == 0 else w
    return re.sub(r"/\*.*?\*/", "", w)


def napisy():
    """[(plik, wiersz, napis tak jak w kodzie)] w kolejności z plików; sąsiednie "a" "b" sklejone."""
    wynik = []
    for p in PLIKI:
        yaml, poprz = p.suffix == ".yaml", None
        for nr, w in enumerate(p.read_text(encoding="utf-8").splitlines(), 1):
            w = bez_komentarza(w, yaml)
            if not w.strip() or POMIN_WIERSZ.search(w):
                poprz = None
                continue
            w = re.sub(r"\bLV_SYMBOL_(\w+)", lambda m: f'"\\u{SYMBOL[m[1]]}"' if m[1] in SYMBOL else m[0], w)
            m, kon = None, 0
            for m in NAPIS.finditer(w):
                if poprz and not w[kon:m.start()].strip():
                    poprz[2] += m[1]
                else:
                    poprz = [p.name, nr, m[1]]
                    wynik.append(poprz)
                kon = m.end()
            if m is None or w[kon:].strip():
                poprz = None
    return wynik


def polski(t):
    t = re.sub(r"\\x[0-9A-Fa-f]{2}|\\u[0-9A-Fa-f]{4}|\\U[0-9A-Fa-f]{8}|\\n|%[-+0-9.*]*l*[a-zA-Z]|\$\{\w+\}", " ", t)
    return bool(re.search(r"[A-Za-z]{2}", t))


IKONY = r"(?:[\ue000-\uf8ff]|\\u[EeFf][0-9A-Fa-f]{3}|\\xE[EF]\\x[0-9A-Fa-f]{2}\\x[0-9A-Fa-f]{2}|\*|\s|\\n)*"


def slownik(jez="en", dodatki=True):
    """Tłumaczenia; "=" po tabulatorze: napis celowo zostaje taki sam.
    en_licznik.tsv: napisy licznika, osobna tabela tylko na płytkach z Z_LICZNIK (zwykła 2,8" nie ma na nie miejsca)."""
    d = {}
    wiersze = (KAT / f"jezyki/{jez}.tsv").read_text(encoding="utf-8").splitlines()
    if dodatki:
        wiersze += (KAT / f"jezyki/{jez}_licznik.tsv").read_text(encoding="utf-8").splitlines()
    for nr, w in enumerate(wiersze, 1):
        if not w.strip():
            continue
        pl, _, obcy = w.partition("\t")
        if not obcy:
            raise SystemExit(f"{jez}.tsv:{nr}: brak tabulatora albo tłumaczenia")
        if pl in d:
            raise SystemExit(f"{jez}.tsv:{nr}: powtórzone „{pl}”")
        d[pl] = pl if obcy == "=" else obcy
    return d


def tlumacz(t, d):
    """Cały napis albo jego środek: ikona, gwiazdka, odstępy i nowe wiersze z brzegów zostają na miejscu."""
    if t in d:
        return d[t]
    m = re.fullmatch(rf"({IKONY})(.*?)({IKONY})", t, re.S)
    if m[2] in d:
        return m[1] + d[m[2]] + m[3]
    # nowe wiersze z brzegu mogą należeć do napisu w słowniku
    m = re.fullmatch(r"(\s*)(.*?)(\s*)", t, re.S)
    if m[2] in d:
        return m[1] + d[m[2]] + m[3]
    m = re.fullmatch(r"(.*?)((?:\s|\\n)*)", t, re.S)
    return d[m[1]] + m[2] if m[1] in d else None


def bajty(t):
    """Napis z kodu C jako bajty (tak, jak widzi go program)."""
    w, i = bytearray(), 0
    for m in re.finditer(r"\\x([0-9A-Fa-f]{2})|\\u([0-9A-Fa-f]{4})|\\U([0-9A-Fa-f]{8})|\\(.)|([^\\]+)", t, re.S):
        if m[1]:
            w.append(int(m[1], 16))
        elif m[2] or m[3]:
            w += chr(int(m[2] or m[3], 16)).encode()
        elif m[4]:
            w += {"n": "\n", "t": "\t", "r": "\r"}.get(m[4], m[4]).encode()
        else:
            w += m[5].encode()
    return bytes(w)


def skrot(b):   # FNV-1a, ten sam wzór w jezyk.h
    h = 2166136261
    for x in b:
        h = (h ^ x) * 16777619 & 0xFFFFFFFF
    return h


def formaty(t):
    return re.findall(r"%[-+#0-9.*]*(?:hh|h|ll|l|z)?[a-zA-Z%]", t)


def tablica(jez="en", dodatki=True):
    """{skrót: (polski, obcy)} dla napisów z programu; po drodze sprawdza błędy."""
    d, wynik, bledy, brak, dlugie = slownik(jez, dodatki), {}, [], [], []
    # cały słownik też: część napisów dokładają dopiero skrypty płytek
    for f, nr, t in napisy() + [("słownik", 0, t) for t in d]:
        if not polski(t):
            continue
        o = tlumacz(t, d)
        if o is None:
            brak.append((f, nr, t))
            continue
        if formaty(o) != formaty(t):
            bledy.append(f"{f}:{nr}: inne pola %: „{t}” / „{o}”")
        if any(ord(z) > 126 and not 0xE000 <= ord(z) <= 0xF8FF and z != "°" for z in o):
            bledy.append(f"znak spoza czcionki: {o}")
        if len(o) > max(len(t) * 1.25, len(t) + 4) and len(t) < 45:
            dlugie.append((f, nr, t, o))
        b, c = bajty(t), bajty(o)
        if b != c:
            h = skrot(b)
            if wynik.get(h, (b, c)) != (b, c):
                bledy.append(f"dwa napisy o tym samym skrócie: {t}")
            wynik[h] = (b, c)
    zrodla = {b for b, _ in wynik.values()}
    for b, c in wynik.values():   # napis przetłumaczony dwa razy ma się już nie zmienić
        if c in zrodla:
            bledy.append(f"tłumaczenie jest też polskim napisem: {b.decode()} -> {c.decode()}")
    return wynik, bledy, brak, dlugie


def zapisz(jez="en"):
    t, bledy, brak, dlugie = tablica(jez)
    if bledy:
        raise SystemExit("\n".join(bledy))
    glowna = tablica(jez, False)[0]
    tr = ["// Zrobione przez narzedzia/jezyk.py z jezyki/en.tsv i en_licznik.tsv. Nie poprawiać ręcznie.", "#pragma once", "#include <cstdint>", "namespace kolaj {"]
    tr += tabela("EN", glowna) + ["#ifdef Z_LICZNIK"] + tabela("LIC", {h: x for h, x in t.items() if h not in glowna}) + ["#endif", "}  // namespace kolaj", ""]
    (KAT / "jezyk_en.h").write_text("\n".join(tr), encoding="utf-8")
    print(f"bez tłumaczenia {len(brak)}, wyraźnie dłuższych {len(dlugie)}")


def tabela(p, t):
    teksty, gdzie = bytearray(), {}
    for h in sorted(t):
        c = t[h][1]
        if c not in gdzie:
            gdzie[c] = len(teksty)
            teksty += c + b"\0"
    if len(teksty) > 65535:
        raise SystemExit("za dużo tekstu na 16-bitowe położenie")
    ascii_ = "".join(chr(x) if 32 <= x < 127 and x not in b'"\\?' else f"\\{x:03o}" for x in teksty)
    wiersze = re.findall(r"(?:\\\d{3}|[^\\]){1,150}", ascii_)
    n = sorted(t)
    tr = [f"inline constexpr unsigned {p}_ILE = {len(n)};", f"inline constexpr uint32_t {p}_SKROT[{p}_ILE] = {{"]
    tr += ["  " + ", ".join(f"0x{h:08X}" for h in n[i:i + 12]) + "," for i in range(0, len(n), 12)]
    tr += ["};", f"inline constexpr uint16_t {p}_GDZIE[{p}_ILE] = {{"]
    tr += ["  " + ", ".join(str(gdzie[t[h][1]]) for h in n[i:i + 24]) + "," for i in range(0, len(n), 24)]
    tr += ["};", f"inline constexpr char {p}_TEKST[] ="] + [f'  "{w}"' for w in wiersze] + ["  ;"]
    print(f"{p}: {len(n)} napisów, {len(teksty)} B tekstu + {6 * len(n)} B spisu")
    return tr


if __name__ == "__main__":
    if "--brak" in sys.argv:
        if sys.argv[-1] != "--brak":
            PLIKI = [p for p in pathlib.Path(sys.argv[-1]).iterdir() if p.name in {x.name for x in PLIKI}]
        for f, nr, t in tablica()[2]:
            print(f"{f}:{nr}: {t}")
    elif "--dlugie" in sys.argv:
        for x in tablica()[3]:
            print("{}:{}: {} -> {}".format(*x))
    else:
        zapisz()
