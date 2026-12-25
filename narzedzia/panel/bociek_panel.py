#!/usr/bin/env python3
"""Bociek Panel – spis modułów w sieci domowej, ich programów i aktualizacji.

Znajduje moduły ESPHome przez mDNS (_esphomelib._tcp oraz _bociek._tcp),
porównuje wersje z firmware/index.json na stronie projektu i pokazuje
wszystko na stronie WWW (domyślnie http://localhost:8080).

Aktualizacja jednym kliknięciem jest dostępna tylko dla programów publicznych
(ze strony projektu). Programy prywatne i domowe (kanał „dom”, projekty spoza
bociek.*) panel tylko pokazuje: wgranie publicznego programu skasowałoby
ich ustawienia i liczniki.

Ze sieci modułów (UDP 45028, siec_modulow.py) bierze na żywo rolę, opis stanu i ostrzeżenia,
a w dane.json pamięta znane moduły, ich własne nazwy i pokoje oraz zdarzenia (pamiec.py).

Uruchomienie:  python bociek_panel.py [--port 8080] [--adres 0.0.0.0]
               python bociek_panel.py --ustaw-haslo   (hasło do zmian; oglądać można bez niego)
               python bociek_panel.py --demo          (zmyślone moduły, bez sieci)
               python bociek_panel.py --ha            (dodatek do Home Assistanta, uruchamia go Dockerfile)
Bez Pythona:   BociekPortal.exe (buduje go .github/workflows/portal.yml)
Wymaga:        pip install zeroconf
Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
"""
import argparse
import configparser
import getpass
import ipaddress
import json
import os
import pathlib
import re
import signal
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from konto_net import BladKonta, Konto
from pamiec import Pamiec, Sesje
from powiadomienia import Powiadomienia, ZlyAdres
from siec_modulow import SiecModulow

try:
    from zeroconf import ServiceBrowser, ServiceStateChange, Zeroconf
except ImportError:   # potrzebny tylko do szukania modułów, nie do --demo i testów
    ServiceBrowser = ServiceStateChange = Zeroconf = None

WERSJA_PANELU = "0.7.0"
STRONA = "https://morock.github.io/sterowniki/"
TYP_ESPHOME = "_esphomelib._tcp.local."
TYP_BOCIEK = "_bociek._tcp.local."
ENCJA_AKTUALIZACJI = "Oprogramowanie"
PRZYCISK_SPRAWDZ = "Sprawdź aktualizację"
EXE = bool(getattr(sys, "frozen", False))       # jeden plik dla Windows
KATALOG = pathlib.Path(__file__).resolve().parent   # panel.html i demo.json; w pliku exe katalog tymczasowy
# panel.ini i dane.json: w pliku exe poza katalogiem tymczasowym, bo ten znika po zamknięciu programu
KATALOG_DANYCH = pathlib.Path(os.environ.get("LOCALAPPDATA") or pathlib.Path.home()) / "Bociek Portal" if EXE else KATALOG
HA_BRAMA, HA_NADZORCA, HA_PORT = "172.30.32.1", "172.30.32.2", 45080   # stałe adresy sieci dodatków Home Assistanta

blokada = threading.Lock()
moduly = {}        # klucz: nazwa hosta mDNS (np. bociek-a1b2c3.local.)
indeks = {"buildy": [], "pobrano": None, "blad": None}
plytki = {}        # id płytki -> nazwa z katalog.json
zadania = {}       # klucz modułu -> {"stan": ..., "opis": ..., "czas": ...}
ustawienia = {}
siec = SiecModulow()
pamiec = Pamiec(None)
sesje = Sesje()
konto = Konto(pamiec, "", WERSJA_PANELU)
powiadom = Powiadomienia(pamiec)
ROZMIAR_ZAPYTANIA = 4096
CISZA = 180        # tyle sekund bez modułu, zanim powstanie zdarzenie "zniknął"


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


def klucz(o):
    """Stały znak modułu: MAC, a gdy go nie ma, nazwa w sieci."""
    return re.sub(r"[^0-9a-f]", "", (o.get("mac") or "").lower()) or o["host"]


def spis():
    """Wszystkie moduły: z mDNS, z sieci modułów i zapamiętane z poprzednich dni. Wołać z blokadą."""
    lista = bez_powtorek(ocen(m) for m in moduly.values())
    adresy = {o["ip"] for o in lista}
    teraz = time.time()
    for ip, s in list(siec.stan.items()):   # starsze płytki i takie, których mDNS nie dochodzi
        if ip not in adresy and siec.dla(ip, teraz):
            lista.append({"host": "udp:" + s["nazwa"], "nazwa": s["nazwa"], "nazwa_mdns": None, "ip": ip, "www": f"http://{ip}",
                          "online": True, "widziany": s["kiedy"], "projekt": None, "aplikacja": None, "program": None, "build": None,
                          "plytka": None, "uklad": None, "board": None, "wersja": None, "najnowsza": None, "zmiany": None,
                          "esphome": None, "mac": None, "kanal": "nieznany", "stan": "nieznany", "mozna_aktualizowac": False, "zadanie": None})
    sa = set()
    for o in lista:
        o["klucz"] = klucz(o)
        sa.add(o["klucz"])
        s = siec.dla(o["ip"], teraz) if o["ip"] else None
        if s:
            o["online"] = True
            o["widziany"] = max(o["widziany"], s["kiedy"])
        o["siec"] = {k: s.get(k) for k in ("rola", "alarm", "opis", "wlasna_nazwa", "wlasny_opis", "ekran", "czujnikow")} if s else None
        if s and o["projekt"] == "bociek.czujniki":   # płytka bez ekranu ogłasza się tak samo jak moduł z ekranem
            o["siec"]["ekran"] = None
            if s["rola"] == "ekran":
                o["siec"]["rola"] = "czujniki"
    for k, z in pamiec.znane.items():
        if k not in sa:
            lista.append(dict(z, klucz=k, online=False, siec=None, zadanie=None, mozna_aktualizowac=False))
    for o in lista:
        o["opis"] = pamiec.opisy.get(o["klucz"], {})
        o["pokaz"] = o["opis"].get("nazwa") or (o["siec"] or {}).get("wlasna_nazwa") or o["nazwa"]
    return sorted(lista, key=lambda x: (x["kanal"] == "inne", x["pokaz"].lower()))


def spis_z_blokada():
    with blokada:
        return spis()


# ---------------------------------------------------------------- zdarzenia
DO_PAMIECI = ("host", "nazwa", "nazwa_mdns", "ip", "www", "widziany", "projekt", "aplikacja", "program", "build", "plytka", "uklad",
              "board", "wersja", "najnowsza", "zmiany", "esphome", "mac", "kanal", "stan")


def pilnuj_zdarzen(poprzednie, teraz):
    """Porównuje spis z poprzednim i dopisuje zdarzenia. poprzednie: klucz -> (w sieci, wersja, ostrzeżenie)."""
    with blokada:
        lista = [o for o in spis() if o["kanal"] != "inne"]
    for o in lista:
        k = o["klucz"]
        w_sieci = o["online"] or teraz - (o["widziany"] or 0) < CISZA
        ostrz = o["siec"]["opis"] if o["siec"] and o["siec"]["alarm"] else None
        stare = poprzednie.get(k)
        nazwa = o["pokaz"]
        wersja = o["wersja"] or (stare[1] if stare else None)
        if stare is None:
            if k not in pamiec.znane and w_sieci:
                pamiec.zdarzenie("nowy", k, nazwa, "Nowy moduł w sieci" + (f", wersja {wersja}" if wersja else ""), teraz)
        else:
            if stare[0] and not w_sieci:
                pamiec.zdarzenie("zniknal", k, nazwa, "Moduł zniknął z sieci", teraz)
            elif w_sieci and not stare[0]:
                pamiec.zdarzenie("wrocil", k, nazwa, "Moduł wrócił do sieci", teraz)
            if wersja and stare[1] and wersja != stare[1]:
                pamiec.zdarzenie("wersja", k, nazwa, f"Program {stare[1]} → {wersja}", teraz)
            if ostrz and not stare[2]:
                pamiec.zdarzenie("alarm", k, nazwa, ostrz, teraz)
            elif stare[2] and not ostrz and o["siec"]:
                pamiec.zdarzenie("koniec_alarmu", k, nazwa, "Ostrzeżenie minęło", teraz)
        if stare and stare[2] and not o["siec"]:
            ostrz = stare[2]   # moduł zamilkł w trakcie ostrzeżenia: nie wiadomo, czy minęło
        poprzednie[k] = (w_sieci, wersja, ostrz)
        if o["online"]:
            z = {p: o.get(p) for p in DO_PAMIECI}
            with pamiec.blokada:
                stary = pamiec.znane.get(k)
                if not stary or any(stary.get(p) != z[p] for p in DO_PAMIECI if p != "widziany") or z["widziany"] - stary["widziany"] > 600:
                    pamiec.znane[k] = z
                    pamiec.brudne = True


def petla_zdarzen():
    time.sleep(20)   # po starcie najpierw niech zgłoszą się moduły
    with blokada:
        # to, co panel pamięta, uznajemy za obecne: zniknięcie zgłosi dopiero po CISZA
        start = time.time()
        for k, z in pamiec.znane.items():
            z["widziany"] = max(z["widziany"] or 0, start - CISZA + 60) if start - (z["widziany"] or 0) < 86400 else z["widziany"]
        poprzednie = {k: (start - (z["widziany"] or 0) < CISZA, z.get("wersja"), None) for k, z in pamiec.znane.items()}
    while True:
        try:
            pilnuj_zdarzen(poprzednie, time.time())
            pamiec.zapisz()
        except Exception as e:   # błąd jednego obiegu (np. pełny dysk) nie wyłącza pilnowania
            print("Zdarzenia:", e)
        time.sleep(10)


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


def zacznij(host):
    """Sprawdza i zaczyna aktualizację; razem, żeby dwa kliknięcia nie zaczęły dwóch wgrań."""
    with blokada:
        m = moduly.get(host)
        if not m or not ocen(m)["mozna_aktualizowac"] or zadania.get(host, {}).get("stan") == "praca":
            return False
        zadania[host] = {"stan": "praca", "opis": "Łączę się z modułem…", "czas": time.time()}
    if not ustawienia.get("demo"):
        threading.Thread(target=aktualizuj, args=(host,), daemon=True).start()
    return True


def z_konta(o):
    if zacznij(o["host"]):
        pamiec.zdarzenie("wersja", o["klucz"], o["pokaz"], "Aktualizacja zlecona z konta w internecie")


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
        opis = "Panel WWW modułu wymaga hasła: wpisz login i hasło modułów w ustawieniach portalu." if e.code == 401 \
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
class Serwer(ThreadingHTTPServer):
    daemon_threads = True
    # w Windows SO_REUSEADDR pozwala dwóm programom zająć ten sam port naraz
    allow_reuse_address = os.name != "nt"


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

    def z_ha(self):
        """Strona otwarta wewnątrz Home Assistanta: łączy się nadzorca, a użytkownika sprawdził już HA."""
        return bool(ustawienia.get("ha")) and self.client_address[0] == HA_NADZORCA

    def host_ok(self):
        """Obca strona w internecie może podstawić własną domenę pod adres panelu (DNS rebinding),
        więc przyjmujemy tylko adresy IP, nazwy domowe i te wpisane w panel.ini (nazwy = ...)."""
        if self.z_ha():
            return True
        if ustawienia.get("tylko_ha"):
            return False
        h = (self.headers.get("Host") or "").strip().lower()
        h = h[1:h.index("]")] if h.startswith("[") and "]" in h else h.rsplit(":", 1)[0] if h.count(":") == 1 else h
        try:
            ipaddress.ip_address(h)
            return True
        except ValueError:
            return bool(h) and ("." not in h or h.endswith((".local", ".lan", ".home", ".home.arpa", ".ts.net")) or h in ustawienia.get("nazwy", ()))

    def token(self):
        return self.headers.get("X-Bociek-Sesja")

    def moze_zmieniac(self):
        if self.z_ha():
            return True
        if ustawienia.get("ha") and not pamiec.haslo:   # w dodatku HA sieć domowa bez hasła tylko ogląda
            return False
        return not pamiec.haslo or sesje.wazna(self.token())

    def odmowa(self):
        return "Otwórz portal z menu Home Assistanta." if ustawienia.get("tylko_ha") else "Nieznana nazwa komputera. Wpisz ją w ustawieniach portalu (nazwy)."

    def do_GET(self):
        if not self.host_ok():
            return self.wyslij(403, {"blad": self.odmowa()})
        sciezka = urllib.parse.urlparse(self.path).path
        if sciezka in ("/", "/index.html"):
            self.wyslij(200, (KATALOG / "panel.html").read_bytes(), "text/html; charset=utf-8")
        elif sciezka == "/jezyk.js":
            self.wyslij(200, (KATALOG / "jezyk.js").read_bytes(), "text/javascript; charset=utf-8")
        elif sciezka == "/api/moduly":
            with blokada:
                lista = spis()
            self.wyslij(200, {"moduly": lista, "indeks_pobrano": indeks["pobrano"], "indeks_blad": indeks["blad"],
                              "siec_blad": siec.blad, "wersja_panelu": WERSJA_PANELU, "strona": ustawienia["strona"],
                              "haslo": bool(pamiec.haslo) and not self.z_ha(), "moze_zmieniac": self.moze_zmieniac(), "demo": bool(ustawienia.get("demo")), "konto": bool(konto.adres),
                              "powiadomienia": not ustawienia.get("demo")})
        elif sciezka == "/api/konto":
            if not self.moze_zmieniac():
                return self.wyslij(401, {"blad": "Zaloguj się, żeby zobaczyć konto."})
            with blokada:
                lista = spis()
            self.wyslij(200, dict(konto.stan(), podglad=[{k: v for k, v in m.items() if k != "nr"} for m in konto.spis(lista, False, "00")]))
        elif sciezka == "/api/powiadomienia":
            if not self.moze_zmieniac():
                return self.wyslij(401, {"blad": "Zaloguj się, żeby zobaczyć powiadomienia."})
            self.wyslij(200, powiadom.pokaz())
        elif sciezka == "/api/zdarzenia":
            with pamiec.blokada:
                self.wyslij(200, {"zdarzenia": pamiec.zdarzenia[::-1][:200]})
        else:
            self.wyslij(404, {"blad": "nie ma"})

    def tresc(self):
        try:
            ile = int(self.headers.get("Content-Length") or 0)
            if not 0 <= ile <= ROZMIAR_ZAPYTANIA:
                return None
            d = json.loads(self.rfile.read(ile) or b"{}")
            return d if isinstance(d, dict) else None
        except ValueError:
            return None

    def odrzuc_tresc(self, ile):
        """Nieprzeczytana treść zrywa w Windows połączenie, zanim dojdzie odpowiedź z odmową."""
        try:
            self.rfile.read(max(0, min(int(self.headers.get("Content-Length") or 0), ile)))
        except (ValueError, OSError):
            pass

    def do_POST(self):
        # nagłówka X-Bociek obca strona nie wyśle bez zgody panelu (CORS), więc nie naciśnie nic za użytkownika
        if not self.host_ok() or self.headers.get("X-Bociek") != "1":
            self.odrzuc_tresc(ROZMIAR_ZAPYTANIA)
            return self.wyslij(403, {"blad": "Odrzucone: zapytanie spoza strony panelu."})
        u = urllib.parse.urlparse(self.path)
        d = self.tresc()
        if d is None:
            return self.wyslij(400, {"blad": "Złe zapytanie."})
        if u.path == "/api/zaloguj":
            return self.zaloguj(str(d.get("haslo") or ""))
        if u.path == "/api/wyloguj":
            sesje.usun(self.token())
            return self.wyslij(200, {"ok": True})
        if not pamiec.haslo and not self.moze_zmieniac():
            return self.wyslij(403, {"blad": "Zmieniać można w Home Assistancie albo po ustawieniu hasła portalu w opcjach dodatku."})
        if not self.moze_zmieniac():
            return self.wyslij(401, {"blad": "Zaloguj się, żeby coś zmienić."})
        q = urllib.parse.parse_qs(u.query)
        if u.path == "/api/aktualizuj" and q.get("host"):
            if not zacznij(q["host"][0]):
                return self.wyslij(409, {"blad": "Tego modułu nie można teraz aktualizować."})
            self.wyslij(202, {"ok": True})
        elif u.path in ("/api/opis", "/api/zapomnij"):
            with blokada:
                o = next((x for x in spis() if x["klucz"] == d.get("klucz")), None)
            if not o:
                return self.wyslij(404, {"blad": "Nie ma takiego modułu."})
            if u.path == "/api/opis":
                pamiec.opisz(o["klucz"], d)
            elif o["online"]:
                return self.wyslij(409, {"blad": "Ten moduł jest w sieci, więc wróciłby na listę."})
            else:
                with blokada:
                    for h in [h for h, m in moduly.items() if klucz(ocen(m)) == o["klucz"]]:
                        del moduly[h]
                pamiec.zapomnij(o["klucz"])
            pamiec.zapisz()
            self.wyslij(200, {"ok": True})
        elif u.path in ("/api/konto/polacz", "/api/konto/rozlacz", "/api/konto/zgoda"):
            if ustawienia.get("demo"):
                return self.wyslij(409, {"blad": "W pokazie nie ma łączenia z kontem."})
            try:
                if u.path.endswith("zgoda"):
                    konto.ustaw_zgode(d.get("wl") is True)
                elif u.path.endswith("polacz"):
                    konto.polacz(d.get("anonim") is True)
                else:
                    konto.rozlacz()
            except (BladKonta, PermissionError) as e:
                return self.wyslij(502, {"blad": str(e) or "Serwer kont odmówił."})
            self.wyslij(200, konto.stan())
        elif u.path in ("/api/powiadomienia", "/api/powiadomienia/proba"):
            if ustawienia.get("demo"):
                return self.wyslij(409, {"blad": "W pokazie nie ma powiadomień."})
            if u.path.endswith("proba"):
                blad = powiadom.proba()
                return self.wyslij(502 if blad else 200, {"blad": blad} if blad else {"ok": True})
            try:
                powiadom.ustaw(d)
            except ZlyAdres as e:
                return self.wyslij(400, {"blad": str(e)})
            self.wyslij(200, powiadom.pokaz())
        elif u.path == "/api/odswiez":
            if not ustawienia.get("demo"):
                odswiez_indeks()
            self.wyslij(200, {"ok": True})
        else:
            self.wyslij(404, {"blad": "nie ma"})

    def zaloguj(self, haslo):
        ip = self.client_address[0]
        if sesje.zablokowany(ip):
            return self.wyslij(429, {"blad": "Za dużo prób. Poczekaj minutę."})
        if not pamiec.haslo:
            return self.wyslij(409, {"blad": "Panel nie ma ustawionego hasła."})
        if len(haslo) > 200 or not pamiec.haslo_ok(haslo):
            sesje.zle(ip)
            return self.wyslij(401, {"blad": "Złe hasło."})
        self.wyslij(200, {"sesja": sesje.nowa(ip)})


# ---------------------------------------------------------------- tryb pokazowy
def wczytaj_demo():
    d = json.loads((KATALOG / "demo.json").read_text(encoding="utf-8"))
    teraz = time.time()
    indeks.update(buildy=d["buildy"], pobrano=teraz, blad=None)
    plytki.update(d["plytki"])
    for x in d["moduly"]:
        moduly[x["host"]] = {"host": x["host"], "nazwa_mdns": x["host"].split(".")[0], "esphome": x["esphome"], "bociek": x["bociek"],
                             "uslugi": set(), "ip": x["ip"], "port_www": 80, "online": x.get("online", True),
                             "widziany": teraz - x.get("temu", 0)}
        if x.get("siec"):
            siec.stan[x["ip"]] = dict(x["siec"], nazwa=x["host"].split(".")[0], kiedy=teraz + 10 * 365 * 86400)
        if x.get("opis"):
            pamiec.opisz(klucz({"mac": x["esphome"].get("mac"), "host": x["host"]}), x["opis"])
    for z in d["zdarzenia"]:
        pamiec.zdarzenie(z["rodzaj"], "", z["nazwa"], z["tekst"], teraz - z["temu"])


# ---------------------------------------------------------------- start
def opcje_ha(katalog):
    """Opcje dodatku HA jako te same nazwy co w panel.ini; ustawia też hasło portalu (w dane.json tylko skrót)."""
    o = json.loads((pathlib.Path(katalog) / "options.json").read_text(encoding="utf-8"))
    h = o.get("haslo_portalu") or ""
    if h and len(h) < 8:
        raise SystemExit("Hasło portalu musi mieć co najmniej 8 znaków.")
    if h != "" and not (pamiec.haslo and pamiec.haslo_ok(h)) or h == "" and pamiec.haslo:
        pamiec.ustaw_haslo(h)
    return {"nazwy": o.get("nazwy") or "", "login": o.get("login_modulow") or "", "haslo": o.get("haslo_modulow") or "", "konta": o.get("serwer_kont") or ""}, bool(o.get("dostep_z_sieci"))


def portal_juz_dziala(port):
    try:
        with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(f"http://127.0.0.1:{port}/api/moduly", timeout=3) as r:
            return "wersja_panelu" in json.loads(r.read())
    except (OSError, ValueError):
        return False


def przerwij(*_):
    raise KeyboardInterrupt


def main():
    for strumien in (sys.stdout, sys.stderr):   # konsola Windows bez polskich liter nie zatrzyma programu
        if strumien and hasattr(strumien, "reconfigure"):
            strumien.reconfigure(errors="replace")
    KATALOG_DANYCH.mkdir(parents=True, exist_ok=True)
    plik = configparser.ConfigParser()
    plik.read(KATALOG_DANYCH / "panel.ini", encoding="utf-8")
    c = plik["panel"] if plik.has_section("panel") else {}
    ap = argparse.ArgumentParser(description="Bociek Panel – moduły w sieci i ich aktualizacje")
    ap.add_argument("--port", type=int, default=int(c.get("port", 8080)))
    ap.add_argument("--adres", default=c.get("adres", "0.0.0.0"), help="0.0.0.0 = dostęp z całej sieci domowej")
    ap.add_argument("--strona", default=c.get("strona", STRONA))
    ap.add_argument("--indeks", default=c.get("indeks", ""), help="adres lub plik index.json (do testów)")
    ap.add_argument("--dane", default=str(KATALOG_DANYCH / "dane.json"), help="plik pamięci panelu")
    ap.add_argument("--ustaw-haslo", action="store_true", help="ustaw albo usuń hasło do zmian i zakończ")
    ap.add_argument("--demo", action="store_true", help="zmyślone moduły, bez sieci i bez zapisu")
    ap.add_argument("--ha", nargs="?", const="/data", metavar="KATALOG", help="dodatek do Home Assistanta (opcje i dane w KATALOG)")
    ap.add_argument("--bez-przegladarki", action="store_true", help="plik exe: nie otwieraj strony po starcie")
    a = ap.parse_args()
    if a.ha:
        a.dane, a.port = str(pathlib.Path(a.ha) / "dane.json"), HA_PORT
    global pamiec
    pamiec = Pamiec(None if a.demo else a.dane)
    if a.ustaw_haslo:
        h = getpass.getpass("Nowe hasło (puste = bez hasła): ")
        if h and len(h) < 8:
            raise SystemExit("Hasło musi mieć co najmniej 8 znaków.")
        if h != getpass.getpass("Powtórz: "):
            raise SystemExit("Hasła się różnią, nic nie zmieniono.")
        pamiec.ustaw_haslo(h)
        print("Hasło ustawione." if h else "Hasło usunięte.", "Uruchom panel od nowa.")
        return
    z_sieci = True
    if a.ha:
        c, z_sieci = opcje_ha(a.ha)
        a.adres = "0.0.0.0" if z_sieci else HA_BRAMA
    ustawienia.update(demo=a.demo, ha=bool(a.ha), tylko_ha=not z_sieci, nazwy=tuple(x.strip().lower() for x in c.get("nazwy", "").split(",") if x.strip()),
                      strona=a.strona, indeks=a.indeks or urllib.parse.urljoin(a.strona, "firmware/index.json"),
                      login=c.get("login", ""), haslo=c.get("haslo", ""))

    global konto, powiadom
    powiadom = Powiadomienia(pamiec)
    konto = Konto(pamiec, "" if a.demo else c.get("konta", ""), WERSJA_PANELU, z_konta)

    # port najpierw: drugie uruchomienie tylko otwiera stronę i nie rusza pliku z danymi
    try:
        serwer = Serwer((a.adres, a.port), Obsluga)
    except OSError as e:
        if EXE and portal_juz_dziala(a.port):
            print("Portal już działa, otwieram stronę.")
            webbrowser.open(f"http://localhost:{a.port}")
            return
        raise SystemExit(f"Nie mogę otworzyć portu {a.port} ({e}). Zmień port w {KATALOG_DANYCH / 'panel.ini'}: [panel] port = 8090")

    zc = None
    if a.demo:
        wczytaj_demo()
    else:
        if Zeroconf is None:
            raise SystemExit("Brakuje biblioteki: pip install -r requirements.txt")
        threading.Thread(target=petla_indeksu, daemon=True).start()
        zc = Zeroconf()
        ServiceBrowser(zc, [TYP_ESPHOME, TYP_BOCIEK], handlers=[Nasluch(zc)])
        for cel, arg in ((odswiezaj_widzianych, (zc,)), (pilnuj_zadan, ()), (siec.sluchaj, ()), (petla_zdarzen, ()), (konto.petla, (spis_z_blokada,)),
                         (powiadom.petla, (spis_z_blokada,))):
            threading.Thread(target=cel, args=arg, daemon=True).start()

    signal.signal(signal.SIGTERM, przerwij)   # zatrzymanie dodatku: zdarzenia mają się zapisać
    print(f"Bociek Portal {WERSJA_PANELU}: " + ("otwórz go z menu Home Assistanta" if ustawienia["tylko_ha"] else f"http://localhost:{a.port}  (Ctrl+C kończy)"), flush=True)
    if EXE:
        print(f"Nie zamykaj tego okna, bo portal przestanie działać. Dane: {KATALOG_DANYCH}", flush=True)
        if not a.bez_przegladarki:
            threading.Timer(1, webbrowser.open, (f"http://localhost:{a.port}",)).start()
    try:
        serwer.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        if zc:
            zc.close()
            pamiec.zapisz()


if __name__ == "__main__":
    try:
        main()
    except SystemExit as e:
        # okno pliku exe zniknęłoby, zanim ktoś przeczyta, co jest nie tak
        if EXE and isinstance(e.code, str) and sys.stdin and sys.stdin.isatty():
            print(e.code)
            input("Enter zamyka okno.")
        raise
