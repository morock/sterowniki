#!/usr/bin/env python3
"""Programy, których ten bieg nie kompilował, bierze z już opublikowanej strony (szybka publikacja „[tylko 28p]”).

Sprawdza sumę kontrolną. Każdy błąd inny niż „nie ma takiego programu” przerywa publikację, więc strona zostaje stara.

    python3 strona/dociagnij.py _site [PROGRAM...]   # z nazwami: tylko te programy
"""
import concurrent.futures
import hashlib
import json
import pathlib
import sys
import time
import urllib.error
import urllib.request

from indeks_firmware import BUILDY, STRONA


def pobierz(adres):
    for proba in range(4):
        try:
            with urllib.request.urlopen(f"{STRONA}{adres}?t={time.time_ns()}", timeout=60) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return None
            if proba == 3:
                raise
        except OSError:
            if proba == 3:
                raise
        time.sleep(3 * (proba + 1))


def program(site, katalog):
    m = pobierz(f"{katalog}/manifest.json")
    if m is None:
        return None
    d = json.loads(m)
    cel = site / katalog
    cel.mkdir(parents=True, exist_ok=True)
    for b in d["builds"]:
        for p in [*b["parts"], b.get("ota")]:
            if not p:
                continue
            nazwa = p["path"]
            dane = pobierz(f"{katalog}/{nazwa}")
            if dane is None or "/" in nazwa or ("md5" in p and hashlib.md5(dane).hexdigest() != p["md5"]):
                sys.exit(f"{katalog}/{nazwa}: brak pliku albo zła suma kontrolna")
            (cel / nazwa).write_bytes(dane)
    a = pobierz(f"{katalog}/program-awaryjny.json") if katalog.endswith("/modul28p-cyd28") else None
    if a:  # program awaryjny modułu przenośnego (od 0.68; starego awaryjny.json celowo nie ma, patrz awaryjny_nowy.h)
        o = json.loads(a)
        dane = pobierz(f"{katalog}/{o['plik']}")
        if dane is None or "/" in o["plik"] or hashlib.md5(dane).hexdigest() != o["md5"]:
            sys.exit(f"{katalog}/{o['plik']}: brak pliku albo zła suma kontrolna")
        (cel / o["plik"]).write_bytes(dane)
        (cel / "program-awaryjny.json").write_bytes(a)
    (cel / "manifest.json").write_bytes(m)
    return f"{katalog}: {d['version']}"


def main():
    site = pathlib.Path(sys.argv[1])
    if sys.argv[2:]:
        for n in sys.argv[2:]:
            for k in ("firmware/", "beta/firmware/"):
                print(program(site, k + n) or f"{k + n}: brak na stronie")
        return
    repo = pathlib.Path(__file__).resolve().parent.parent
    nazwy = {b for b in BUILDY if b != "kociol"}
    nazwy |= {"czujniki-" + p.stem.removeprefix("bociek-czujniki-") for p in (repo / "firmware/czujniki").glob("bociek-czujniki-*.yaml")}
    spis = {b["build"] for b in json.loads(pobierz("firmware/index.json") or b'{"buildy": []}')["buildy"]} - {"kociol"}
    katalogi = [k + n for k in ("firmware", "beta/firmware") for n in ["", *("/" + x for x in sorted(nazwy | spis))]]
    with concurrent.futures.ThreadPoolExecutor(6) as p:
        for w in p.map(lambda k: program(site, k), katalogi):
            if w:
                print(w)
    brak = [n for n in spis if not (site / "firmware" / n / "manifest.json").exists()]
    if brak or not spis:
        sys.exit(f"Niepełny kanał stabilny: {brak}")


if __name__ == "__main__":
    main()
