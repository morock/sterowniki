#!/usr/bin/env python3
"""Bociek Konta – serwer kont: panel użytkownika, panel administratora i statystyki.

Moduły się z nim nie łączą. Dane przysyła portal domowy (narzedzia/panel), i to dopiero, gdy właściciel się zgodzi.
Serwer niczym nie steruje. Jedyne, co może przekazać do domu, to numer modułu, który właściciel chce zaktualizować; portal domowy
przyjmie to tylko po zgodzie włączonej w domu i sam bierze program ze strony projektu.

Uruchomienie:  python bociek_konta.py --admin ja@example.com     (pierwszy raz: zakłada konto i pokazuje link do logowania)
               python bociek_konta.py                            (http://localhost:8090)
               python bociek_konta.py --demo                     (zmyślone dane, nic nie zapisuje)
Ustawienia:    konta.ini (wzór: konta.ini.przyklad). Nic nie trzeba instalować, wystarczy Python 3.10.
Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
"""
import argparse
import configparser
import json
import os
import pathlib
import re
import smtplib
import ssl
import sys
import threading
import time
import urllib.parse
import urllib.request
from email.message import EmailMessage
from http.cookies import SimpleCookie
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from baza import Baza, Blad, popraw_email, tekst

WERSJA = "0.3.0"
KATALOG = pathlib.Path(__file__).resolve().parent
REPO = "morock/sterowniki"
PLIKI = {"/": ("konta.html", "text/html; charset=utf-8"), "/konta.js": ("konta.js", "text/javascript; charset=utf-8"),
         "/konta.css": ("konta.css", "text/css; charset=utf-8"), "/prywatnosc": ("prywatnosc.html", "text/html; charset=utf-8"),
         "/privacy": ("prywatnosc-en.html", "text/html; charset=utf-8"), "/jezyk.js": ("jezyk.js", "text/javascript; charset=utf-8")}
MAX_TRESC = 64 * 1024

ust = {"adres": "http://localhost:8090", "rejestracja": "zaproszenie", "za_tunelem": False, "smtp": None, "demo": False, "kontakt": ""}
baza = None
pobrania = {"wydania": [], "kiedy": None, "blad": None}


# ---------------------------------------------------------------- hamulec
class Hamulec:
    """Najwyżej tyle prób z jednego miejsca w danym czasie."""
    def __init__(self):
        self.b, self.kto = threading.Lock(), {}

    def sprawdz(self, klucz, ile, okno):
        teraz = time.time()
        with self.b:
            if len(self.kto) > 5000:
                self.kto = {k: v for k, v in self.kto.items() if v and teraz - v[-1] < 3600}
            l = [t for t in self.kto.get(klucz, ()) if teraz - t < okno]
            if len(l) >= ile:
                raise Blad("Za dużo prób. Odczekaj chwilę.", 429)
            self.kto[klucz] = l + [teraz]


hamulec = Hamulec()


# ---------------------------------------------------------------- poczta i pobrania
def link_do(token):
    return f"{ust['adres']}/#wejdz={token}"   # za # : link nie trafia do logów serwera ani tunelu


def wyslij_link(email, token):
    s = ust["smtp"]
    if not s:   # próba bez poczty: link widać tylko w oknie serwera
        print(f"Link do logowania dla {email} (15 minut, jeden raz):\n  {link_do(token)}", flush=True)
        return
    m = EmailMessage()
    m["Subject"], m["From"], m["To"] = "Logowanie do Boćka / Bociek login", s["nadawca"], email
    m.set_content(f"Link do logowania (działa 15 minut, jeden raz):\n\n{link_do(token)}\n\nJeśli to nie Ty, nic nie rób. Bez tego linku nikt się nie zaloguje.\n\n"
                  "In English: this login link works for 15 minutes and only once. If it was not you, just ignore this message.")
    try:
        with smtplib.SMTP(s["serwer"], s["port"], timeout=20) as p:
            p.starttls(context=ssl.create_default_context())
            p.login(s["login"], s["haslo"])
            p.send_message(m)
    except (OSError, smtplib.SMTPException) as e:
        print(f"Poczta: nie wysłano ({type(e).__name__})", flush=True)


def policz_pobrania(wydania):
    """Z odpowiedzi GitHuba: ile razy pobrano pliki programu, z podziałem na wydania i programy."""
    wynik = []
    for w in wydania:
        pliki = {}
        for a in w.get("assets", []):
            if a["name"].endswith(".bin") or a["name"].endswith(".exe"):
                nazwa = re.sub(r"-v?\d+(\.\d+)+.*$", "", a["name"])
                pliki[nazwa] = pliki.get(nazwa, 0) + a.get("download_count", 0)
        wynik.append({"wersja": w.get("tag_name", "?"), "data": (w.get("published_at") or "")[:10], "razem": sum(pliki.values()),
                      "pliki": sorted(({"nazwa": k, "ile": v} for k, v in pliki.items()), key=lambda x: (-x["ile"], x["nazwa"]))})
    return wynik


def odswiez_pobrania():
    try:
        r = urllib.request.Request(f"https://api.github.com/repos/{REPO}/releases?per_page=30",
                                   headers={"User-Agent": "BociekKonta", "Accept": "application/vnd.github+json"})
        with urllib.request.urlopen(r, timeout=20) as o:
            pobrania.update(wydania=policz_pobrania(json.loads(o.read())), kiedy=int(time.time()), blad=None)
    except Exception as e:
        pobrania["blad"] = type(e).__name__


def petla():
    while True:
        try:
            baza.porzadki()
            if not ust["demo"]:
                odswiez_pobrania()
        except Exception as e:
            print("Porządki:", type(e).__name__, e, flush=True)
        time.sleep(3600)


# ---------------------------------------------------------------- polecenia (metoda, ścieżka) -> funkcja(zapytanie, dane)
def api_ja(z, d):
    k = z.konto()
    return {"email": k["email"], "admin": bool(k["admin"]), "wersja": WERSJA, "demo": ust["demo"]} if k else \
        {"email": None, "rejestracja": ust["rejestracja"], "wersja": WERSJA, "demo": ust["demo"], "poczta": bool(ust["smtp"])}


def api_link(z, d):
    email = popraw_email(d.get("email"))
    hamulec.sprawdz(("link", z.ip()), 10, 3600)
    hamulec.sprawdz(("link", email), 4, 3600)
    k = baza.jeden("select * from konta where email=?", email)
    if not k and ust["rejestracja"] == "otwarta":
        k = baza.konto(email)
    if k and not k["blokada"]:
        threading.Thread(target=wyslij_link, args=(email, baza.nowy_link(k["id"])), daemon=True).start()
    return {"ok": True}   # ta sama odpowiedź, gdy konta nie ma: nikt nie sprawdzi, kto tu jest


def api_wejdz(z, d):
    hamulec.sprawdz(("wejdz", z.ip()), 20, 600)
    z.ciasteczko = baza.zaloguj(d.get("link"))
    return {"ok": True}


def api_wyloguj(z, d):
    baza.wyloguj(z.sesja(), z.ktos()["id"], bool(d.get("wszedzie")))
    z.ciasteczko = ""
    return {"ok": True}


def api_polacz(z, d):
    k = z.ktos()
    hamulec.sprawdz(("kod", k["id"]), 10, 900)
    hamulec.sprawdz(("kod", z.ip()), 20, 900)
    baza.polacz(k["id"], d.get("kod"), d.get("nazwa"))
    return {"ok": True}


def api_aktualizuj(z, d):
    k = z.ktos()
    hamulec.sprawdz(("aktualizuj", k["id"]), 30, 3600)
    baza.popros(k["id"], liczba(d.get("dom")), d.get("nr"))
    return {"ok": True}


def api_usun_konto(z, d):
    k = z.ktos()
    if str(d.get("email") or "").strip().lower() != k["email"]:
        raise Blad("Wpisz swój adres e-mail, żeby potwierdzić.")
    baza.usun_konto(k["id"])
    z.ciasteczko = ""
    return {"ok": True}


def api_admin(z, d):
    z.admin()
    return {"statystyki": baza.statystyki(), "pobrania": pobrania, "konta": baza.lista_kont(), "zgloszenia": baza.lista_zgloszen(),
            "dziennik": baza.q("select kiedy, kto, co from dziennik order by id desc limit 100"), "rejestracja": ust["rejestracja"], "poczta": bool(ust["smtp"])}


def api_zapros(z, d):
    a, email = z.admin(), popraw_email(d.get("email"))
    k = baza.konto(email)
    if k["blokada"]:
        raise Blad("To konto jest zablokowane.", 409)
    if k["admin"] and k["id"] != a["id"]:
        raise Blad("Link dla innego administratora wysyła się tylko pocztą, ze strony logowania.", 403)
    baza.zapisz_w_dzienniku(a["email"], f"zaproszenie dla {email}")
    return {"link": link_do(baza.nowy_link(k["id"]))}


def api_konto(z, d):
    a, nr = z.admin(), liczba(d.get("id"))
    co = d.get("co")
    if co in ("zablokuj", "odblokuj"):
        k = baza.zablokuj(nr, co == "zablokuj")
    elif co == "usun":
        k = baza.jeden("select * from konta where id=?", nr) or {"email": "?", "admin": 0}
        if k["admin"]:
            raise Blad("Administrator usuwa konto sam, w swoich ustawieniach.", 409)
        baza.usun_konto(nr)
    else:
        raise Blad("Nie znam takiego polecenia.")
    baza.zapisz_w_dzienniku(a["email"], f"konto nr {nr}: usunięte" if co == "usun" else f"{k['email']}: {co}")
    return {"ok": True}


def api_odpowiedz(z, d):
    a, nr = z.admin(), liczba(d.get("id"))
    baza.odpowiedz(nr, d.get("tresc"), d.get("zamknij"))
    baza.zapisz_w_dzienniku(a["email"], f"odpowiedź na zgłoszenie {nr}")
    return {"ok": True}


def api_dom_nowy(z, d):
    hamulec.sprawdz(("dom", z.ip()), 10, 3600)
    return baza.nowy_dom(bool(d.get("anonim")))


def api_dom_raport(z, d):
    klucz = z.headers.get("X-Bociek-Dom")
    hamulec.sprawdz(("raport", z.ip()), 60, 600)
    return baza.raport(klucz, d)


def liczba(x):
    try:
        return int(x)
    except (TypeError, ValueError):
        raise Blad("Zły numer.")


def ok(f):
    def g(z, d):
        f(z, d)
        return {"ok": True}
    return g


GET = {"/api/ja": api_ja, "/api/moje": lambda z, d: baza.moje(z.ktos()["id"]), "/api/admin": api_admin}
POST = {"/api/link": api_link, "/api/wejdz": api_wejdz, "/api/wyloguj": api_wyloguj, "/api/polacz": api_polacz, "/api/aktualizuj": api_aktualizuj,
        "/api/usun-dom": ok(lambda z, d: baza.usun_dom(liczba(d.get("id")), z.ktos()["id"])),
        "/api/zglos": ok(lambda z, d: baza.zglos(z.ktos()["id"], d.get("temat"), d.get("tresc"))),
        "/api/usun-konto": api_usun_konto, "/api/admin/zapros": api_zapros, "/api/admin/konto": api_konto, "/api/admin/odpowiedz": api_odpowiedz,
        "/api/dom/nowy": api_dom_nowy, "/api/dom/raport": api_dom_raport,
        "/api/dom/rozlacz": ok(lambda z, d: baza.rozlacz(z.headers.get("X-Bociek-Dom")))}


class Serwer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = os.name != "nt"


class Obsluga(BaseHTTPRequestHandler):
    timeout = 20            # powolne połączenia nie zajmą serwera
    ciasteczko = None
    server_version, sys_version = "Bociek", ""

    def log_message(self, *a):
        pass

    def ip(self):
        # nagłówkowi z tunelu wierzymy tylko, gdy serwer stoi za tunelem na tym samym komputerze
        return (ust["za_tunelem"] and self.client_address[0] == "127.0.0.1" and self.headers.get("CF-Connecting-IP")) or self.client_address[0]

    def nazwa_ciasteczka(self):
        return "__Host-bociek" if ust["adres"].startswith("https:") else "bociek"

    def sesja(self):
        c = SimpleCookie()
        try:
            c.load(self.headers.get("Cookie") or "")
        except Exception:
            return None
        x = c.get(self.nazwa_ciasteczka())
        return x.value if x else None

    def konto(self):
        return baza.kto(self.sesja())

    def ktos(self):
        k = self.konto()
        if not k:
            raise Blad("Zaloguj się.", 401)
        return k

    def admin(self):
        k = self.ktos()
        if not k["admin"]:
            raise Blad("To może zrobić tylko administrator.", 403)
        return k

    def wyslij(self, kod, tresc, typ="application/json; charset=utf-8", plik=None):
        dane = tresc if isinstance(tresc, bytes) else json.dumps(tresc, ensure_ascii=False).encode()
        self.send_response(kod)
        https = ust["adres"].startswith("https:")
        n = {"Content-Type": typ, "Content-Length": str(len(dane)), "Cache-Control": "no-store", "X-Content-Type-Options": "nosniff",
             "Referrer-Policy": "no-referrer", "X-Frame-Options": "DENY",
             "Content-Security-Policy": "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'"}
        if https:
            n["Strict-Transport-Security"] = "max-age=31536000"
        if plik:
            n["Content-Disposition"] = f'attachment; filename="{plik}"'
        if self.ciasteczko is not None:
            n["Set-Cookie"] = f"{self.nazwa_ciasteczka()}={self.ciasteczko}; Path=/; HttpOnly; SameSite=Strict; Max-Age={30 * 86400 if self.ciasteczko else 0}" + ("; Secure" if https else "")
        for k, v in n.items():
            self.send_header(k, v)
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(dane)

    def obsluz(self, polecenia, dane):
        f = polecenia.get(urllib.parse.urlparse(self.path).path)
        try:
            if not f:
                raise Blad("Nie ma takiej strony.", 404)
            self.wyslij(200, f(self, dane))
        except Blad as e:
            self.ciasteczko = None
            self.wyslij(e.kod, {"blad": str(e)})
        except (BrokenPipeError, ConnectionError, TimeoutError):
            pass
        except Exception as e:
            print(f"Błąd {self.command} {urllib.parse.urlparse(self.path).path}: {type(e).__name__}: {e}", flush=True)
            self.ciasteczko = None
            self.wyslij(500, {"blad": "Coś poszło nie tak po stronie serwera."})

    def host_ok(self):
        return (self.headers.get("Host") or "").lower() == urllib.parse.urlparse(ust["adres"]).netloc.lower()

    def do_GET(self):
        if not self.host_ok():
            return self.wyslij(403, {"blad": "Zły adres. Otwórz " + ust["adres"]})
        s = urllib.parse.urlparse(self.path).path
        if s in PLIKI:
            nazwa, typ = PLIKI[s]
            tresc = (KATALOG / nazwa).read_bytes()
            if nazwa.startswith("prywatnosc"):
                tresc = tresc.replace(b"{KONTAKT}", (tekst(ust["kontakt"], 120).replace("&", "&amp;").replace("<", "&lt;") or "(uzupełnij w konta.ini)").encode())
            return self.wyslij(200, tresc, typ)
        if s == "/api/moje-dane":
            k = self.konto()
            return self.wyslij(200, baza.wszystko_o(k["id"]).encode(), plik="bociek-moje-dane.json") if k else self.wyslij(401, {"blad": "Zaloguj się."})
        self.obsluz(GET, {})

    do_HEAD = do_GET

    def odrzuc_tresc(self, ile):
        """Nieprzeczytana treść zrywa w Windows połączenie, zanim dojdzie odpowiedź z odmową."""
        try:
            self.rfile.read(max(0, min(int(self.headers.get("Content-Length") or 0), ile)))
        except (ValueError, OSError):
            pass

    def do_POST(self):
        # nagłówka X-Bociek obca strona nie wyśle bez zgody serwera, a ciasteczko ma SameSite=Strict
        if not self.host_ok() or self.headers.get("X-Bociek") != "1":
            self.odrzuc_tresc(MAX_TRESC)
            return self.wyslij(403, {"blad": "Odrzucone: zapytanie spoza strony."})
        try:
            ile = int(self.headers.get("Content-Length") or 0)
            if not 0 <= ile <= MAX_TRESC:
                raise ValueError
            d = json.loads(self.rfile.read(ile) or b"{}")
            if not isinstance(d, dict):
                raise ValueError
        except (ValueError, RecursionError):
            self.close_connection = True
            return self.wyslij(400, {"blad": "Złe zapytanie."})
        self.obsluz(POST, d)


# ---------------------------------------------------------------- dane pokazowe
def wczytaj_demo():
    import random
    r = random.Random(5)
    ja = baza.konto("admin@example.com", True)
    wzor = [("Zegar w salonie", "CYD 2,8\"", "Bociek 2,8\"", "0.53"), ("Kotłownia", "CYD 2,8\"", "Bociek 2,8\"", "0.33"), ("Radio w kuchni", "JC4880P443 4,3\"", "Bociek 4,3\"", "0.45"),
            ("Czujnik na balkonie", "ESP32-C3 OLED", "Czujniki", "0.3.0"), ("Czujnik w piwnicy", "S2 Mini", "Czujniki", "0.3.1"), ("Garaż", "ESP8266", "Czujniki", "0.3.0")]
    for i in range(14):
        anonim = i > 5
        k = ja if i == 0 else None if anonim else baza.konto(f"osoba{i}@example.com")
        n = baza.nowy_dom(anonim)
        if k:
            baza.polacz(k["id"], n["kod"], "Dom" if i else "Mój dom")
        m = wzor if i == 0 else r.sample(wzor, r.randint(1, 4))
        baza.raport(n["klucz"], {"portal": "0.5.0", "aktualizacje": True, "moduly": [{"nr": f"{r.getrandbits(64):016x}", "nazwa": a, "plytka": b, "program": c, "wersja": w, "online": j != 4,
                                                               "ostrzezenie": i == 0 and j == 1,
                                                               "nowsza": "0.54" if j < 2 and w < "0.5" else "", "mozna": j == 0 or i == 0 and j == 3, "zadanie": ""} for j, (a, b, c, w) in enumerate(m)]})
    baza.zglos(baza.konto("osoba1@example.com")["id"], "Czujnik znika z listy", "Po restarcie routera czujnik pokazuje się dopiero po kilku minutach.")
    for i in range(30, 0, -1):
        baza.zmien("insert or replace into dni values(?,?,?,?)", time.strftime("%Y-%m-%d", time.localtime(time.time() - i * 86400)), 36 - i + r.randint(0, 3), 14 - i // 3, 6 - i // 6)
    pobrania.update(kiedy=int(time.time()), wydania=policz_pobrania([
        {"tag_name": "v2.0 (przykład)", "published_at": "2026-12-20", "assets": [{"name": "bociek-cyd28-2.0.ota.bin", "download_count": 41}, {"name": "bociek-czujniki-c3oled-2.0.ota.bin", "download_count": 17}]},
        {"tag_name": "v1.0 (przykład)", "published_at": "2026-12-01", "assets": [{"name": "bociek-cyd28-1.0.ota.bin", "download_count": 23}]}]))
    return ja


# ---------------------------------------------------------------- start
def main():
    global baza
    for s in (sys.stdout, sys.stderr):
        if s and hasattr(s, "reconfigure"):
            s.reconfigure(errors="replace")
    ap = argparse.ArgumentParser(description="Bociek Konta – serwer kont i statystyk")
    ap.add_argument("--ini", default=str(KATALOG / "konta.ini"))
    ap.add_argument("--admin", metavar="E-MAIL", help="załóż konto administratora i pokaż link do logowania")
    ap.add_argument("--demo", action="store_true", help="zmyślone dane w pamięci")
    a = ap.parse_args()
    p = configparser.ConfigParser(interpolation=None)
    p.read(a.ini, encoding="utf-8")
    c = p["konta"] if p.has_section("konta") else {}
    ust.update(adres=c.get("adres", ust["adres"]).rstrip("/"), rejestracja=c.get("rejestracja", "zaproszenie"), za_tunelem=c.get("za_tunelem", "nie") == "tak",
               kontakt=c.get("kontakt", ""), demo=a.demo)
    if ust["rejestracja"] not in ("zaproszenie", "otwarta"):
        raise SystemExit("konta.ini: rejestracja = zaproszenie albo otwarta")
    if ust["rejestracja"] == "otwarta" and not (c.get("smtp_serwer") and ust["kontakt"]):
        raise SystemExit("konta.ini: rejestracja otwarta wymaga poczty (smtp_...) i wpisanego kontaktu do polityki prywatności.")
    if c.get("smtp_serwer") and not a.demo:
        ust["smtp"] = {"serwer": c["smtp_serwer"], "port": int(c.get("smtp_port", 587)), "login": c.get("smtp_login", ""), "haslo": c.get("smtp_haslo", ""),
                       "nadawca": c.get("smtp_nadawca") or c.get("smtp_login", "")}
    u = urllib.parse.urlparse(ust["adres"])
    host, port = c.get("nasluch", "127.0.0.1"), int(c.get("port", u.port or 8090))
    if u.scheme != "https" and host not in ("127.0.0.1", "localhost"):
        print("Uwaga: bez https loguj się tylko w domowej sieci, w której ufasz wszystkim.")
    baza = Baza(":memory:" if a.demo else str(KATALOG / c.get("plik", "konta.db")))
    if not a.demo and os.name != "nt":
        os.chmod(KATALOG / c.get("plik", "konta.db"), 0o600)
    try:
        serwer = Serwer((host, port), Obsluga)
    except OSError as e:
        serwer = None
        if not a.admin:
            raise SystemExit(f"Nie mogę otworzyć portu {port} ({e}).")
    if a.demo:
        print(f"Pokaz, link administratora: {link_do(baza.nowy_link(wczytaj_demo()['id']))}", flush=True)
    elif a.admin:
        k = baza.konto(a.admin, True)
        baza.zmien("update konta set admin=1, blokada=0 where id=?", k["id"])
        print(f"Link administratora (15 minut, jeden raz):\n  {link_do(baza.nowy_link(k['id']))}", flush=True)
        if not serwer:   # serwer już działa w innym oknie i widzi tę samą bazę
            return
    threading.Thread(target=petla, daemon=True).start()
    print(f"Bociek Konta {WERSJA}: {ust['adres']}  (Ctrl+C kończy)", flush=True)
    try:
        serwer.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
