#!/usr/bin/env python3
"""Szuka stacji internetowych w katalogu radio-browser.info i sprawdza, czy strumień gra (tylko MP3).

Kolejność = popularność (kliknięcia w ostatniej dobie, potem głosy). Wynik: stacje.tsv
(grupa, kraj, kliknięcia, głosy, kb/s, próbkowanie, nazwa, adres, tagi, tytuł utworu).
Użycie:  python szukaj_stacji.py [plik_wynikowy]      (tylko biblioteka standardowa, ok. 1-2 minuty)
"""
import concurrent.futures as cf
import json
import sys
import urllib.parse
import urllib.request

UA = {"User-Agent": "stacje/1.0"}
SERWERY = ["https://de1.api.radio-browser.info", "https://all.api.radio-browser.info", "https://de2.api.radio-browser.info"]
SWIETA_SLOWA = ["christmas", "xmas", "święta", "swieta", "swiat", "święt", "swiet", "kolęd", "koled", "noel", "weihnacht"]


def pytaj(**p):
    p = {"codec": "MP3", "hidebroken": "true", "order": "clickcount", "reverse": "true", "limit": "60", **p}
    for s in SERWERY:
        try:
            r = urllib.request.Request(s + "/json/stations/search?" + urllib.parse.urlencode(p), headers=UA)
            return json.load(urllib.request.urlopen(r, timeout=20))
        except Exception as e:
            blad = e
    print("BLAD katalogu", p, blad, file=sys.stderr)
    return []


BR = [0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320]
BR2 = [0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160]


def ramka(b):
    """Dwie kolejne ramki MPEG audio warstwy III: (kb/s, Hz) albo None."""
    def jedna(i):
        if i + 4 > len(b) or b[i] != 0xFF or b[i + 1] & 0xE0 != 0xE0:
            return None
        wer, war, br, sr = b[i + 1] >> 3 & 3, b[i + 1] >> 1 & 3, b[i + 2] >> 4, b[i + 2] >> 2 & 3
        if wer == 1 or war != 1 or br in (0, 15) or sr == 3:
            return None
        hz = [44100, 48000, 32000][sr] // {3: 1, 2: 2, 0: 4}[wer]
        kb = (BR if wer == 3 else BR2)[br]
        return kb, hz, (144 if wer == 3 else 72) * kb * 1000 // hz + (b[i + 2] >> 1 & 1)
    for i in range(len(b) - 4):
        a = jedna(i)
        if a and jedna(i + a[2]):
            return a[:2]
    return None


def sprawdz(s):
    url = (s.get("url_resolved") or s["url"]).strip()
    if any(x in url.lower() for x in (".m3u", ".pls", ".aac")):
        return None
    try:
        r = urllib.request.urlopen(urllib.request.Request(url, headers={**UA, "Icy-MetaData": "1"}), timeout=10)
        meta = int(r.headers.get("icy-metaint") or 0)
        b = b""
        while len(b) < (meta + 4100 if 0 < meta <= 65536 else 16000):
            x = r.read(4096)
            if not x:
                break
            b += x
        f = ramka(b[:meta] if meta else b)
        t = b[meta + 1:meta + 1 + b[meta] * 16].decode("utf-8", "replace").split("StreamTitle='")[-1].split("';")[0] if 0 < meta < len(b) else ""
        return (url, *f, t.strip("\0 ")) if f else None
    except Exception:
        return None


def main():
    grupy = {"SW_PL": [], "SW_ZAGR": [], "MOROCK": [], "RMF": []}
    for w in ("christmas", "xmas", "weihnacht"):
        grupy["SW_ZAGR"] += pytaj(name=w) + pytaj(tag=w)
    for w in ("święta", "swieta", "christmas", "xmas", "kolęd", "koled", "święt", "swiat"):
        grupy["SW_PL"] += pytaj(name=w, countrycode="PL") + pytaj(tag=w, countrycode="PL")
    for w in ("dubstep", "techno", "dance", "electronic", "classical", "drum and bass", "trance", "melodic techno",
              "organic house", "progressive house", "bass", "modern classical", "neoclassical", "downtempo", "edm", "psytrance"):
        grupy["MOROCK"] += pytaj(tag=w, limit="40")
    grupy["RMF"] = pytaj(name="rmf", countrycode="PL", limit="200")
    zadania, byly = [], set()
    for g in ("SW_PL", "SW_ZAGR", "RMF", "MOROCK"):
        for s in grupy[g]:
            if g == "SW_ZAGR" and s["countrycode"] == "PL":
                continue
            k = (s.get("url_resolved") or s["url"]).split("?")[0].rstrip("/")
            if k in byly:
                continue
            byly.add(k)
            zadania.append((g, s))
    with cf.ThreadPoolExecutor(32) as ex:
        wyniki = list(ex.map(lambda z: sprawdz(z[1]), zadania))
    n = 0
    with open(sys.argv[1] if len(sys.argv) > 1 else "stacje.tsv", "w", encoding="utf-8") as f:
        for (g, s), w in sorted(zip(zadania, wyniki), key=lambda x: (x[0][0], -x[0][1]["clickcount"], -x[0][1]["votes"])):
            if not w:
                continue
            n += 1
            f.write("\t".join(str(x).replace("\t", " ").replace("\n", " ") for x in (
                g, s["countrycode"], s["clickcount"], s["votes"], w[1], w[2], s["name"].strip()[:60], w[0], s["tags"][:60], w[3][:50])) + "\n")
    print(f"sprawdzone {len(zadania)}, gra {n}")


if __name__ == "__main__":
    main()
