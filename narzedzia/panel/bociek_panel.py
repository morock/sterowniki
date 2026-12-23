#!/usr/bin/env python3
"""Bociek Panel – spis modułów w sieci domowej, ich programów i aktualizacji.

Znajduje moduły ESPHome przez mDNS (_esphomelib._tcp oraz _bociek._tcp),
porównuje wersje z firmware/index.json na stronie projektu i pokazuje
wszystko na stronie WWW (domyślnie http://localhost:8080).

Aktualizacja jednym kliknięciem jest dostępna tylko dla programów publicznych
(ze strony projektu). Programy prywatne i domowe (kanał „dom”, projekty spoza
bociek.*) panel tylko pokazuje: wgranie publicznego programu skasowałoby
ich ustawienia i liczniki.

Uruchomienie:  python bociek_panel.py [--port 8080] [--adres 0.0.0.0]
Wymaga:        pip install zeroconf
Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
"""
import argparse
import configparser
import ipaddress
import json
import pathlib
import re
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from zeroconf import ServiceBrowser, ServiceStateChange, Zeroconf

WERSJA_PANELU = "0.1.1"
STRONA = "https://morock.github.io/sterowniki/"
TYP_ESPHOME = "_esphomelib._tcp.local."
TYP_BOCIEK = "_bociek._tcp.local."
ENCJA_AKTUALIZACJI = "Oprogramowanie"
PRZYCISK_SPRAWDZ = "Sprawdź aktualizację"
KATALOG = pathlib.Path(__file__).resolve().parent

blokada = threading.Lock()
moduly = {}        # klucz: nazwa hosta mDNS (np. bociek-a1b2c3.local.)
indeks = {"buildy": [], "pobrano": None, "blad": None}
plytki = {}        # id płytki -> nazwa z katalog.json
zadania = {}       # klucz modułu -> {"stan": ..., "opis": ..., "czas": ...}
ustawienia = {}


# ---------------------------------------------------------------- pomocnicze
def wersja_krotka(tekst):
    liczby = re.findall(r"\d+", tekst or "")
    return tuple(int(x) for x in liczby) if liczby else None


def txt_slownik(info):
    wynik = {}
    for k, v in (info.properties or {}).items():
        k = k.decode("utf-8", "replace") if isinstance(k, bytes) else str(k)
        v = v.decode("utf-8", "replace") if isinstance(v, bytes) else (v or "")
        wynik[k] = v
    return wynik


def adres_ip(info):
    adresy = info.parsed_addresses()
    ipv4 = [a for a in adresy if ipaddress.ip_address(a).version == 4]
    return (ipv4 or adresy or [None])[0]


def pobierz_json(url, czas=15):
    req = urllib.request.Request(url, headers={"User-Agent": f"BociekPanel/{WERSJA_PANELU}"})
    with urllib.request.urlopen(req, timeout=czas) as odp:
        return json.loads(odp.read().decode("utf-8"))


# ---------------------------------------------------------------- spis wersji
def odswiez_indeks():
    zrodlo = ustawienia["indeks"]
    try:
        if zrodlo.startswith("http"):
            dane = pobierz_json(zrodlo)
        else:
            dane = json.loads(pathlib.Path(zrodlo).read_text(encoding="utf-8"))
        with blokada:
            indeks.update(buildy=dane.get("buildy", []), pobrano=time.time(), blad=None)
    except Exception as e:  # brak internetu nie zatrzymuje panelu
        with blokada:
            indeks["blad"] = str(e)
    try:
        kat = pobierz_json(urllib.parse.urljoin(ustawienia["strona"], "katalog.json"))
        with blokada:
            plytki.clear()
            plytki.update({p["id"]: p.get("pl", p["id"]) for p in kat.get("plytki", [])})
    except Exception:
        pass


def petla_indeksu():
    while True:
        odswiez_indeks()
        time.sleep(60 if indeks["blad"] else 600)  # po błędzie próbujemy szybciej


# ---------------------------------------------------------------- mDNS
class Nasluch:
    def __init__(self, zc):
        self.zc = zc

    def __call__(self, zeroconf, service_type, name, state_change):
        threading.Thread(target=self.obsluz, args=(service_type, name, state_change), daemon=True).start()

    def obsluz(self, typ, nazwa, zmiana):
        if zmiana is ServiceStateChange.Removed:
            with blokada:
                for m in moduly.values():
                    if nazwa in m["uslugi"]:
                        m["uslugi"].discard(nazwa)
                        if not m["uslugi"]:
                            m["online"] = False
            return
        info = self.zc.get_service_info(typ, nazwa, timeout=3000)
        if not info or not info.server:
            return
        txt = txt_slownik(info)
        with blokada:
            m = moduly.setdefault(info.server, {
                "host": info.server, "esphome": {}, "bociek": {}, "uslugi": set(),
                "ip": None, "port_www": 80, "online": True, "widziany": 0,
            })
            m["uslugi"].add(nazwa)
            m["online"] = True
            m["widziany"] = time.time()
            m["ip"] = adres_ip(info) or m["ip"]
            if typ == TYP_ESPHOME:
                m["esphome"] = txt
                m["nazwa_mdns"] = nazwa.split(".")[0]
            else:
                m["bociek"] = txt
                m["port_www"] = info.port or 80


def odswiezaj_widzianych(zc):
    """Co minutę pyta ponownie o znane moduły, żeby wiedzieć, które są w sieci."""
    while True:
        time.sleep(60)
        with blokada:
            lista = [(m["host"], list(m["uslugi"])) for m in moduly.values()]
        for host, uslugi in lista:
            for nazwa in uslugi:
                typ = TYP_BOCIEK if "._bociek." in nazwa else TYP_ESPHOME
                info = zc.get_service_info(typ, nazwa, timeout=2000)
                with blokada:
                    m = moduly.get(host)
                    if m and info:
                        m["widziany"] = time.time()
                        m["online"] = True
                        m["ip"] = adres_ip(info) or m["ip"]
        with blokada:
            for m in moduly.values():
                if time.time() - m["widziany"] > 300:
                    m["online"] = False


# ---------------------------------------------------------------- ocena modułu
def ocen(m):
    e, b = m["esphome"], m["bociek"]
    projekt = e.get("project_name", "")
    wersja = b.get("wersja") or e.get("project_version")
    build = b.get("build")
    kanal = b.get("kanal")
    buildy = {x["build"]: x for x in indeks["buildy"]}

    if not build and projekt.startswith("bociek.") and projekt != "bociek.czujniki":
        pasujace = [x for x in indeks["buildy"] if x.get("projekt") == projekt]
        if len(pasujace) == 1:
            build = pasujace[0]["build"]
    if not kanal:
        if projekt.startswith("bociek.") and projekt != "bociek.czujniki":
            kanal = "publiczny"
        elif projekt == "bociek.czujniki":
            kanal = "nieznany"   # stara wersja bez _bociek._tcp: nie wiemy, czy to program domowy
        elif projekt:
            kanal = "prywatny"
        else:
            kanal = "inne"

    najnowsza = buildy.get(build, {}).get("wersja") if build else None
    if kanal == "inne":
        stan = "inne"
    elif kanal == "prywatny":
        stan = "prywatny"
    elif not najnowsza or not wersja:
        stan = "nieznany"
    else:
        a, n = wersja_krotka(wersja), wersja_krotka(najnowsza)
        stan = "aktualne" if a == n else ("do_aktualizacji" if a < n else "nowsze")

    plytka_id = b.get("plytka")
    wpis = buildy.get(build, {})
    zadanie = zadania.get(m["host"])
    return {
        "host": m["host"],
        "nazwa": e.get("friendly_name") or m.get("nazwa_mdns") or m["host"],
        "nazwa_mdns": m.get("nazwa_mdns"),
        "ip": m["ip"],
        "www": f"http://{m['ip']}" + ("" if m["port_www"] == 80 else f":{m['port_www']}") if m["ip"] else None,
        "online": m["online"],
        "widziany": m["widziany"],
        "projekt": projekt or None,
        "aplikacja": b.get("app") or (projekt.split(".", 1)[1] if "." in projekt else None),
        "program": wpis.get("nazwa"),
        "build": build,
        "plytka": plytki.get(plytka_id, plytka_id) if plytka_id else None,
        "uklad": e.get("platform") or wpis.get("uklad"),
        "board": e.get("board"),
        "wersja": wersja,
        "najnowsza": najnowsza,
        "zmiany": wpis.get("zmiany"),
        "esphome": e.get("version"),
        "mac": e.get("mac"),
        "kanal": kanal,
        "stan": stan,
        "mozna_aktualizowac": kanal == "publiczny" and stan == "do_aktualizacji" and m["online"],
        "zadanie": zadanie,
    }


def bez_powtorek(lista):
    """Jedna płytka = jeden wiersz. Po wgraniu programu pod inną nazwą ten sam MAC
    ma w sieci kilka nazw: zostaje wpis, który jest w sieci i był widziany ostatnio."""
    wynik = {}
    for o in lista:
        klucz = re.sub(r"[^0-9a-f]", "", (o["mac"] or "").lower()) or o["host"]
        stary = wynik.get(klucz)
        if stary is None or (o["online"], o["widziany"]) > (stary["online"], stary["widziany"]):
            wynik[klucz] = o
    return list(wynik.values())


# ---------------------------------------------------------------- aktualizacja
def otwieracz():
    login, haslo = ustawienia.get("login"), ustawienia.get("haslo")
    if not login:
        return urllib.request.build_opener()
    mgr = urllib.request.HTTPPasswordMgrWithDefaultRealm()
    mgr.add_password(None, "http://", login, haslo or "")
    return urllib.request.build_opener(urllib.request.HTTPDigestAuthHandler(mgr),
                                       urllib.request.HTTPBasicAuthHandler(mgr))


def zapytaj(baza, sciezka, metoda="GET", czas=10):
    req = urllib.request.Request(baza + urllib.parse.quote(sciezka), method=metoda, data=b"" if metoda == "POST" else None)
    with otwieracz().open(req, timeout=czas) as odp:
        tresc = odp.read()
        return json.loads(tresc) if tresc[:1] in (b"{", b"[") else None


def ustaw_zadanie(host, stan, opis):
    with blokada:
        zadania[host] = {"stan": stan, "opis": opis, "czas": time.time()}


def aktualizuj(host):
    with blokada:
        m = moduly.get(host)
        o = ocen(m) if m else None
    if not o or not o["mozna_aktualizowac"]:
        ustaw_zadanie(host, "blad", "Tego modułu nie można aktualizować z panelu.")
        return
    baza = o["www"]
    sciezka = f"/update/{ENCJA_AKTUALIZACJI}"
    try:
        ustaw_zadanie(host, "praca", "Moduł sprawdza aktualizację…")
        try:
            zapytaj(baza, f"/button/{PRZYCISK_SPRAWDZ}/press", "POST")
        except urllib.error.HTTPError:
            pass  # starsze programy nie mają przycisku: moduł sprawdza sam co 6 h
        stan = {}
        for _ in range(20):
            stan = zapytaj(baza, sciezka) or {}
            if "AVAILABLE" in str(stan.get("state", "")).upper() or "INSTALL" in str(stan.get("state", "")).upper():
                break
            time.sleep(2)
        else:
            ustaw_zadanie(host, "blad", f"Moduł nie widzi nowej wersji (stan: {stan.get('state', '?')}). "
                                        "Sprawdź, czy ma dostęp do internetu.")
            return
        zapytaj(baza, sciezka + "/install", "POST")
        ustaw_zadanie(host, "praca", "Moduł pobiera i wgrywa program, potem uruchomi się ponownie (1–3 min).")
    except urllib.error.HTTPError as e:
        opis = "Panel WWW modułu wymaga hasła: wpisz login i hasło w panel.ini." if e.code == 401 \
            else f"Moduł odpowiedział błędem {e.code}."
        ustaw_zadanie(host, "blad", opis)
    except Exception as e:
        ustaw_zadanie(host, "blad", f"Brak połączenia z modułem: {e}")


def pilnuj_zadan():
    """Kończy zadanie, gdy moduł zgłosi nową wersję; po 10 min uznaje je za nieudane."""
    while True:
        time.sleep(5)
        with blokada:
            for host, z in list(zadania.items()):
                m = moduly.get(host)
                if z["stan"] == "praca" and m and ocen(m)["stan"] == "aktualne":
                    zadania[host] = {"stan": "ok", "opis": "Zaktualizowano.", "czas": time.time()}
                elif z["stan"] == "praca" and time.time() - z["czas"] > 600:
                    zadania[host] = {"stan": "blad", "opis": "Moduł nie zgłosił nowej wersji w ciągu 10 min.",
                                     "czas": time.time()}
                elif z["stan"] in ("ok", "blad") and time.time() - z["czas"] > 1800:
                    del zadania[host]


# ---------------------------------------------------------------- strona WWW
class Obsluga(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def wyslij(self, kod, tresc, typ="application/json; charset=utf-8"):
        dane = tresc if isinstance(tresc, bytes) else json.dumps(tresc, ensure_ascii=False).encode("utf-8")
        self.send_response(kod)
        self.send_header("Content-Type", typ)
        self.send_header("Content-Length", str(len(dane)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(dane)

    def do_GET(self):
        sciezka = urllib.parse.urlparse(self.path).path
        if sciezka in ("/", "/index.html"):
            self.wyslij(200, (KATALOG / "panel.html").read_bytes(), "text/html; charset=utf-8")
        elif sciezka == "/api/moduly":
            with blokada:
                lista = sorted(bez_powtorek(ocen(m) for m in moduly.values()), key=lambda x: (x["kanal"] == "inne", x["nazwa"].lower()))
                self.wyslij(200, {"moduly": lista, "indeks_pobrano": indeks["pobrano"], "indeks_blad": indeks["blad"],
                                  "wersja_panelu": WERSJA_PANELU, "strona": ustawienia["strona"]})
        else:
            self.wyslij(404, {"blad": "nie ma"})

    def do_POST(self):
        u = urllib.parse.urlparse(self.path)
        q = urllib.parse.parse_qs(u.query)
        if u.path == "/api/aktualizuj" and q.get("host"):
            host = q["host"][0]
            with blokada:
                m = moduly.get(host)
                mozna = bool(m) and ocen(m)["mozna_aktualizowac"]
                trwa = zadania.get(host, {}).get("stan") == "praca"
            if not mozna or trwa:
                self.wyslij(409, {"blad": "Tego modułu nie można teraz aktualizować."})
                return
            ustaw_zadanie(host, "praca", "Łączę się z modułem…")
            threading.Thread(target=aktualizuj, args=(host,), daemon=True).start()
            self.wyslij(202, {"ok": True})
        elif u.path == "/api/odswiez":
            odswiez_indeks()
            self.wyslij(200, {"ok": True})
        else:
            self.wyslij(404, {"blad": "nie ma"})


# ---------------------------------------------------------------- start
def main():
    plik = configparser.ConfigParser()
    plik.read(KATALOG / "panel.ini", encoding="utf-8")
    c = plik["panel"] if plik.has_section("panel") else {}
    ap = argparse.ArgumentParser(description="Bociek Panel – moduły w sieci i ich aktualizacje")
    ap.add_argument("--port", type=int, default=int(c.get("port", 8080)))
    ap.add_argument("--adres", default=c.get("adres", "0.0.0.0"), help="0.0.0.0 = dostęp z całej sieci domowej")
    ap.add_argument("--strona", default=c.get("strona", STRONA))
    ap.add_argument("--indeks", default=c.get("indeks", ""), help="adres lub plik index.json (do testów)")
    a = ap.parse_args()
    ustawienia.update(strona=a.strona, indeks=a.indeks or urllib.parse.urljoin(a.strona, "firmware/index.json"),
                      login=c.get("login", ""), haslo=c.get("haslo", ""))

    threading.Thread(target=petla_indeksu, daemon=True).start()
    zc = Zeroconf()
    nasluch = Nasluch(zc)
    ServiceBrowser(zc, [TYP_ESPHOME, TYP_BOCIEK], handlers=[nasluch])
    threading.Thread(target=odswiezaj_widzianych, args=(zc,), daemon=True).start()
    threading.Thread(target=pilnuj_zadan, daemon=True).start()

    serwer = ThreadingHTTPServer((a.adres, a.port), Obsluga)
    print(f"Bociek Panel {WERSJA_PANELU}: http://localhost:{a.port}  (Ctrl+C kończy)")
    try:
        serwer.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        zc.close()


if __name__ == "__main__":
    main()
