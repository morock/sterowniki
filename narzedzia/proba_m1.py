#!/usr/bin/env python3
"""Próbna wersja prosto na moduł w domu, bez publikowania (od 0.94). Uruchamiać Pythonem, w którym jest ESPHome:

    python narzedzia/proba_m1.py KATALOG              pobierz gałąź, zbuduj, wgraj przez Wi-Fi, sprawdź numer
    python narzedzia/proba_m1.py KATALOG --usb        to samo po kablu
    python narzedzia/proba_m1.py KATALOG --buduj      tylko zbuduj
    python narzedzia/proba_m1.py KATALOG --awaryjny   raz, po kablu: program awaryjny ze stałym hasłem strony

KATALOG leży poza repozytorium i ma plik proba.json:
    {"adres": "...", "port": "COM...", "mac": "...", "haslo": "..."}
Hasło strony trybu awaryjnego wersji publicznej jest losowe i widać je tylko na ekranie. Ten sam program awaryjny ze
stałym hasłem (--awaryjny) pozwala wgrywać bez dotykania modułu; nadal naprawia się i aktualizuje ze strony.
Zbudowane pliki programu awaryjnego mają w środku hasło: nie wynosić ich z tego komputera.

Numer próby: 0.93.1, 0.93.2 (nowsze od 0.93, starsze od wydania 0.94), wpisany w firmware/moduly/kociol.yaml.
"""
import asyncio
import inspect
import json
import re
import subprocess
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
GALAZ = "mobilna-bez-hasel"


def koniec(t):
    sys.exit("BLAD: " + t)


def polecenie(*a, cwd=None):
    r = subprocess.run([str(x) for x in a], cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    t = r.stdout.decode("utf-8", "replace")
    if r.returncode:
        print(t[-3000:])
        koniec("nie udalo sie: " + " ".join(str(x) for x in a[:4]))
    return t


def buduj(kat, plik):
    od = time.time()
    t = polecenie(sys.executable, "-m", "esphome", "compile", plik, cwd=kat)
    for w in re.findall(r"^(?:RAM|Flash):.*$", t, re.M):
        print(w)
    b = [p for p in (kat / plik).parent.glob(".esphome/build/*/**/firmware.ota.bin") if p.stat().st_mtime > od - 5]
    if not b:  # nic się nie zmieniło, więc plik jest z poprzedniego razu
        b = list((kat / plik).parent.glob(".esphome/build/*/**/firmware.ota.bin"))
    if len(b) != 1:
        koniec(f"plikow programu: {len(b)}")
    print(f"zbudowane w {time.time() - od:.0f} s: {b[0].stat().st_size} B")
    return b[0]


def usb(u, plik, miejsce, maks):
    if plik.stat().st_size > maks:
        koniec("plik nie miesci sie w swoim miejscu")
    t = polecenie(sys.executable, "-m", "esptool", "--port", u["port"], "read-mac")
    if u["mac"].lower() not in t.lower():
        koniec("na tym porcie jest inna plytka")
    polecenie(sys.executable, "-m", "esptool", "--port", u["port"], "--baud", "460800", "write-flash", hex(miejsce), plik)
    print("wgrane po kablu")


async def _api(u, awaryjny=False):
    from aioesphomeapi import APIClient

    c = APIClient(u["adres"], 6053, None, noise_psk=u.get("klucz_api") or None)
    await asyncio.wait_for(c.connect(login=True), 15)
    try:
        _, akcje = await c.list_entities_services()
        if awaryjny:
            a = [x for x in akcje if x.name == "tryb_awaryjny"]
            if not a:
                koniec("modul nie ma akcji tryb_awaryjny")
            w = c.execute_service(a[0], {})
            if inspect.isawaitable(w):
                await w
            await asyncio.sleep(1)
            return ""
        return (await c.device_info()).project_version
    finally:
        try:
            await c.disconnect()
        except Exception:  # moduł właśnie uruchamia się ponownie
            pass


def _www(u):
    import requests
    from requests.auth import HTTPDigestAuth

    r = requests.get(f"http://{u['adres']}/events", stream=True, timeout=8, auth=HTTPDigestAuth("admin", u["haslo"]))
    od = time.time()
    for w in r.iter_lines(chunk_size=256):
        m = re.search(r'"value":"(Bociek [^"]* v[0-9][^"]*)"', w.decode("utf-8", "replace"))
        if m:
            return m.group(1)
        if time.time() - od > 8:
            break
    return ""


def _przycisk_awaryjny(u):
    import requests
    from requests.auth import HTTPDigestAuth

    r = requests.post(f"http://{u['adres']}/button/Tryb%20awaryjny/press", data="", timeout=8, auth=HTTPDigestAuth("admin", u["haslo"]))
    if r.status_code != 200:
        koniec(f"przycisk Tryb awaryjny: {r.status_code}")


def wersja_modulu(u):
    try:
        if not u.get("klucz_api"):  # bez klucza API czytamy ze strony modulu
            return _www(u)
        return asyncio.run(_api(u))
    except Exception:
        return ""


def wifi(u, plik):
    import requests
    from requests.auth import HTTPDigestAuth

    s = requests.Session()
    s.auth = HTTPDigestAuth("admin", u["haslo"])
    strona = f"http://{u['adres']}/"

    def tryb():
        try:
            r = s.get(strona, timeout=5)
            return r.status_code if r.status_code == 401 else 200 if "Tryb awaryjny" in r.text else 0
        except requests.RequestException:
            return 0

    if tryb() != 200:
        asyncio.run(_api(u, awaryjny=True)) if u.get("klucz_api") else _przycisk_awaryjny(u)
        for _ in range(30):
            time.sleep(2)
            if tryb():
                break
    t = tryb()
    if t == 401:
        koniec("modul jest w trybie awaryjnym, ale haslo nie pasuje: raz wgrac --awaryjny po kablu (modul sam wroci po 15 min)")
    if t != 200:
        koniec("strona trybu awaryjnego nie odpowiada")
    with open(plik, "rb") as f:  # nonce jest już znane z GET, więc plik idzie tylko raz
        r = s.post(strona + "update", files={"update": ("firmware.ota.bin", f, "application/octet-stream")}, timeout=240)
    if r.status_code != 200 or "fail" in r.text.lower():
        koniec(f"wgrywanie: {r.status_code} {r.text[:200]}")
    print("wgrane przez Wi-Fi")


def main():
    if len(sys.argv) < 2:
        koniec("podaj KATALOG")
    kat, opcje = Path(sys.argv[1]).resolve(), set(sys.argv[2:])
    if kat == REPO or REPO in kat.parents:
        koniec("KATALOG ma byc poza repozytorium")
    if opcje - {"--usb", "--buduj", "--awaryjny", "--bez-git"}:
        koniec("nieznana opcja")
    u = {} if opcje == {"--buduj", "--bez-git"} else json.loads((kat / "proba.json").read_text(encoding="utf-8"))
    if "--bez-git" not in opcje:
        polecenie("git", "fetch", "origin", GALAZ, cwd=REPO)
        if polecenie("git", "status", "--porcelain", cwd=REPO).strip():
            koniec("w repozytorium sa niezapisane zmiany")
        polecenie("git", "checkout", "--detach", f"origin/{GALAZ}", cwd=REPO)
    print(polecenie("git", "log", "--oneline", "-1", cwd=REPO).strip())
    wer = re.search(r'^  wersja: "([^"]+)"', (REPO / "firmware/moduly/kociol.yaml").read_text(encoding="utf-8"), re.M).group(1)
    b = kat / "b"
    polecenie(sys.executable, "-B", REPO / "firmware/publiczny/generuj_moduly.py", "28p", b, cwd=REPO)
    if "--awaryjny" in opcje:
        p = b / "awaryjny/awaryjny_publiczny.yaml"
        t = p.read_text(encoding="utf-8")
        if t.count('  haslo_www: ""\n') != 1 or not re.fullmatch(r"[^\"\\$\n]{8,}", u["haslo"]):
            koniec("haslo strony")
        p.write_text(t.replace('  haslo_www: ""\n', f'  haslo_www: "{u["haslo"]}"\n'), encoding="utf-8")
        return usb(u, buduj(b, "awaryjny/przenosny.yaml"), 0x10000, 0x100000)
    plik = buduj(b, "bociek-modul28p.yaml")
    if "--buduj" in opcje:
        return
    if "--usb" in opcje:
        usb(u, plik, 0x110000, 0x280000)
    else:
        wifi(u, plik)
    od = time.time()
    while time.time() - od < 120:
        time.sleep(5)
        w = wersja_modulu(u)
        if w:
            print(f"modul odpowiada po {time.time() - od:.0f} s, wersja: {w}")
            return None if wer in w else koniec(f"mialo byc {wer}")
    koniec("modul nie odpowiedzial w 2 minuty")


if __name__ == "__main__":
    main()
