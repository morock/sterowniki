"""Próby serwera kont, bez internetu i bez zapisu:  python3 test_konta.py"""
import json
import pathlib
import re
import threading
import time
import unittest
import urllib.error
import urllib.request

import bociek_konta as k
from baza import Baza, Blad

MODUL = {"nr": "0123456789abcdef", "nazwa": "Kotłownia", "plytka": "CYD", "program": "Bociek", "wersja": "0.53", "online": True, "ostrzezenie": True,
         "ip": "192.0.2.7", "ssid": "Tajna siec", "opis": "57 stopni"}


class Probka(unittest.TestCase):
    def setUp(self):
        k.baza = Baza()
        k.hamulec = k.Hamulec()
        self.linki = {}
        self.stary = k.wyslij_link
        k.wyslij_link = lambda email, t: self.linki.__setitem__(email, t)
        self.s = k.Serwer(("127.0.0.1", 0), k.Obsluga)
        k.ust.update(adres=f"http://127.0.0.1:{self.s.server_address[1]}", rejestracja="zaproszenie", za_tunelem=False, smtp=None, demo=False)
        threading.Thread(target=self.s.serve_forever, daemon=True).start()
        self.admin = self.wejdz(k.baza.nowy_link(k.baza.konto("admin@example.com", True)["id"]))
        self.ola = self.wejdz(k.baza.nowy_link(k.baza.konto("ola@example.com")["id"]))

    def tearDown(self):
        k.wyslij_link = self.stary
        self.s.shutdown(), self.s.server_close()

    def pytaj(self, sciezka, tresc=None, sesja=None, **nagl):
        n = {"X-Bociek": "1"} | ({"Cookie": f"bociek={sesja}"} if sesja else {}) | {a.replace("_", "-"): b for a, b in nagl.items()}
        r = urllib.request.Request(k.ust["adres"] + sciezka, None if tresc is None else json.dumps(tresc).encode(), n)
        try:
            with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(r, timeout=5) as o:
                self.nagl, b = o.headers, o.read()
                return o.status, json.loads(b) if "json" in o.headers["Content-Type"] else b.decode()
        except urllib.error.HTTPError as e:
            return e.code, json.loads(e.read())

    def wejdz(self, link):
        kod, _ = self.pytaj("/api/wejdz", {"link": link})
        self.assertEqual(kod, 200)
        self.assertIn("HttpOnly; SameSite=Strict", self.nagl["Set-Cookie"])
        return self.nagl["Set-Cookie"].split(";")[0].split("=", 1)[1]

    def dom(self, sesja, moduly=(MODUL,)):
        _, d = self.pytaj("/api/dom/nowy", {})
        self.assertEqual(self.pytaj("/api/dom/raport", {"moduly": list(moduly)}, X_Bociek_Dom=d["klucz"])[1], {"polaczony": False})
        self.assertEqual(self.pytaj("/api/polacz", {"kod": d["kod"].lower(), "nazwa": "Dom"}, sesja)[0], 200)
        self.assertEqual(self.pytaj("/api/dom/raport", {"moduly": list(moduly), "portal": "0.4.0"}, X_Bociek_Dom=d["klucz"])[1], {"polaczony": True})
        return d

    def test_link_dziala_raz(self):
        t = k.baza.nowy_link(k.baza.konto("ola@example.com")["id"])
        self.wejdz(t)
        self.assertEqual(self.pytaj("/api/wejdz", {"link": t})[0], 401)
        t = k.baza.nowy_link(1)
        k.baza.zmien("update linki set wygasa=?", int(time.time()) - 1)
        self.assertEqual(self.pytaj("/api/wejdz", {"link": t})[0], 401)

    def test_nie_zdradza_kont(self):
        a = self.pytaj("/api/link", {"email": "ola@example.com"})
        b = self.pytaj("/api/link", {"email": "obcy@example.com"})
        time.sleep(.2)
        self.assertEqual(a, b)
        self.assertEqual(list(self.linki), ["ola@example.com"])
        for _ in range(3):
            kod = self.pytaj("/api/link", {"email": "ola@example.com"})[0]
        self.assertEqual((kod, self.pytaj("/api/link", {"email": "ola@example.com"})[0]), (200, 429))

    def test_dom_i_prywatnosc(self):
        d = self.dom(self.ola)
        m = self.pytaj("/api/moje", sesja=self.ola)[1]["domy"][0]["moduly"][0]
        self.assertEqual((m["nazwa"], m["online"], m["ostrzezenie"]), ("Kotłownia", 1, 1))
        wszystko = "\n".join(k.baza.db.iterdump())
        for tajne in ("192.0.2.7", "Tajna siec", "57 stopni", d["klucz"], d["kod"], self.ola):
            self.assertNotIn(tajne, wszystko)
        a = json.dumps(self.pytaj("/api/admin", sesja=self.admin)[1], ensure_ascii=False)
        self.assertNotIn("Kotłownia", a)       # administrator widzi liczby, nie nazwy
        self.assertEqual(self.pytaj("/api/polacz", {"kod": d["kod"]}, self.admin)[0], 404)   # kod działa raz
        self.assertEqual(self.pytaj("/api/moje", sesja=self.admin)[1]["domy"], [])
        nr = self.pytaj("/api/moje", sesja=self.ola)[1]["domy"][0]["id"]
        self.assertEqual(self.pytaj("/api/usun-dom", {"id": nr}, self.admin)[0], 404)        # cudzego domu nie ruszy
        self.assertEqual(self.pytaj("/api/dom/raport", {"moduly": []}, X_Bociek_Dom=d["klucz"])[0], 200)
        self.assertEqual(self.pytaj("/api/moje", sesja=self.ola)[1]["domy"][0]["moduly"], [])
        self.assertEqual(self.pytaj("/api/dom/rozlacz", {}, X_Bociek_Dom=d["klucz"])[0], 200)
        self.assertEqual(self.pytaj("/api/dom/raport", {"moduly": []}, X_Bociek_Dom=d["klucz"])[0], 401)

    def test_anonimowy(self):
        d = self.pytaj("/api/dom/nowy", {"anonim": True})[1]
        self.assertIsNone(d["kod"])
        self.pytaj("/api/dom/raport", {"moduly": [MODUL]}, X_Bociek_Dom=d["klucz"])
        x = k.baza.jeden("select * from moduly")
        self.assertEqual((x["nazwa"], x["ostrzezenie"], x["wersja"]), (None, 0, "0.53"))
        s = self.pytaj("/api/admin", sesja=self.admin)[1]["statystyki"]
        self.assertEqual((s["anonimowe"], s["domy"], s["moduly"], s["wersje"][0]["wersja"]), (1, 0, 1, "0.53"))

    def test_uprawnienia(self):
        for s, t in (("/api/admin", None), ("/api/admin/zapros", {"email": "x@example.com"}), ("/api/admin/konto", {"id": 1, "co": "usun"}), ("/api/admin/odpowiedz", {"id": 1})):
            self.assertEqual(self.pytaj(s, t, self.ola)[0], 403)
            self.assertEqual(self.pytaj(s, t)[0], 401)
        self.assertEqual(self.pytaj("/api/moje")[0], 401)
        self.assertEqual(self.pytaj("/api/zglos", {"temat": "a", "tresc": "b"}, self.ola, X_Bociek="0")[0], 403)
        self.assertEqual(self.pytaj("/api/ja", Host="zla.example.com")[0], 403)

    def test_administrator(self):
        link = self.pytaj("/api/admin/zapros", {"email": "jan@example.com"}, self.admin)[1]["link"]
        jan = self.wejdz(link.split("wejdz=")[1])
        nr = k.baza.konto("jan@example.com")["id"]
        self.assertEqual(self.pytaj("/api/admin/konto", {"id": nr, "co": "zablokuj"}, self.admin)[0], 200)
        self.assertEqual(self.pytaj("/api/moje", sesja=jan)[0], 401)
        self.assertEqual(self.pytaj("/api/admin/konto", {"id": nr, "co": "usun"}, self.admin)[0], 200)
        self.assertNotIn("jan@example.com", "\n".join(k.baza.db.iterdump()))
        self.assertEqual(self.pytaj("/api/admin/konto", {"id": 1, "co": "zablokuj"}, self.admin)[0], 409)
        self.assertEqual(self.pytaj("/api/usun-konto", {"email": "admin@example.com"}, self.admin)[0], 409)   # ostatni administrator zostaje
        k.baza.konto("drugi@example.com", True)
        self.assertEqual(self.pytaj("/api/admin/zapros", {"email": "drugi@example.com"}, self.admin)[0], 403)

    def test_konto(self):
        self.dom(self.ola)
        self.pytaj("/api/zglos", {"temat": "Nie działa", "tresc": "<script>x</script>"}, self.ola)
        nr = self.pytaj("/api/admin", sesja=self.admin)[1]["zgloszenia"][0]["id"]
        self.pytaj("/api/admin/odpowiedz", {"id": nr, "tresc": "Już działa", "zamknij": True}, self.admin)
        self.assertEqual(self.pytaj("/api/moje", sesja=self.ola)[1]["zgloszenia"][0]["odpowiedz"], "Już działa")
        self.assertIn("Kotłownia", json.dumps(self.pytaj("/api/moje-dane", sesja=self.ola)[1], ensure_ascii=False))
        self.assertEqual(self.pytaj("/api/usun-konto", {"email": "nie@example.com"}, self.ola)[0], 400)
        self.assertEqual(self.pytaj("/api/usun-konto", {"email": "Ola@example.com"}, self.ola)[0], 200)
        z = "\n".join(k.baza.db.iterdump())
        for x in ("ola@example.com", "Kotłownia", "Nie działa"):
            self.assertNotIn(x, z)

    def test_aktualizacje(self):
        m = dict(MODUL, nowsza="0.54", mozna=True, zadanie="")
        d = self.dom(self.ola, [m])
        nr = self.pytaj("/api/moje", sesja=self.ola)[1]["domy"][0]["id"]
        raport = lambda zgoda=True, **x: self.pytaj("/api/dom/raport", {"moduly": [dict(m, **x)], "aktualizacje": zgoda}, X_Bociek_Dom=d["klucz"])[1]
        prosba = lambda sesja=self.ola, n=MODUL["nr"]: self.pytaj("/api/aktualizuj", {"dom": nr, "nr": n}, sesja)[0]
        stan = lambda: self.pytaj("/api/moje", sesja=self.ola)[1]["domy"][0]["moduly"][0]["zadanie"]
        self.assertEqual(prosba(), 409)                       # bez zgody w domu
        self.assertEqual(raport()["aktualizuj"], [])
        self.assertEqual((prosba(None), prosba(self.admin), prosba(n="f" * 16)), (401, 409, 409))   # cudzego domu nie ruszy nawet administrator
        self.assertEqual((prosba(), stan()), (200, "czeka"))
        self.assertEqual(raport()["aktualizuj"], [MODUL["nr"]])
        self.assertEqual((stan(), prosba()), ("przekazane", 409))
        self.assertEqual(raport(zadanie="praca")["aktualizuj"], [])   # każda prośba tylko raz
        self.assertEqual((stan(), prosba()), ("praca", 409))
        raport()
        self.assertEqual(prosba(), 200)
        self.assertNotIn("aktualizuj", raport(False))         # zgoda cofnięta: prośba przepada
        self.assertEqual(raport()["aktualizuj"], [])
        prosba()
        k.baza.zmien("update prosby set kiedy=1")
        self.assertEqual(raport()["aktualizuj"], [])          # stara prośba przepada
        self.assertEqual(raport(mozna=False)["polaczony"], True)
        self.assertEqual(prosba(), 409)

    def test_starsza_baza(self):
        import sqlite3
        import tempfile
        with tempfile.TemporaryDirectory() as kat:
            plik = kat + "/k.db"
            db = sqlite3.connect(plik)
            db.executescript("""create table domy(id integer primary key, konto int, anonim int not null, nazwa text not null default '', klucz text unique not null,
                kod text unique, kod_wygasa int, utworzony int not null, ostatnio int, wersja text);
                create table moduly(dom int not null, nr text not null, nazwa text, plytka text, program text, wersja text, online int not null, ostrzezenie int not null,
                widziany int not null, primary key(dom, nr)); insert into moduly values(1,'a','Stary','','','0.3',1,0,5);""")
            db.commit(), db.close()
            for _ in range(2):
                b = Baza(plik)
                self.assertEqual(b.q("select nazwa, nowsza, mozna from moduly"), [{"nazwa": "Stary", "nowsza": "", "mozna": 0}])
                b.db.close()

    def test_smieci(self):
        d = self.dom(self.ola)
        for zle in ({}, {"moduly": 5}, {"moduly": [5]}, {"moduly": [{"nr": "x"}]}, {"moduly": [MODUL] * 101}):
            self.assertEqual(self.pytaj("/api/dom/raport", zle, X_Bociek_Dom=d["klucz"])[0], 400)
        self.assertEqual(len(self.pytaj("/api/moje", sesja=self.ola)[1]["domy"][0]["moduly"]), 1)   # zły raport niczego nie kasuje
        self.assertEqual(self.pytaj("/api/polacz", {"kod": None}, self.ola)[0], 404)
        self.assertEqual(self.pytaj("/api/usun-dom", {"id": [1]}, self.ola)[0], 400)
        self.assertRaises(Blad, k.baza.konto, "bez-malpy")

    def test_pobrania_porzadki_pokaz(self):
        w = k.policz_pobrania([{"tag_name": "v1", "published_at": "2026-12-23T10:00:00Z", "assets": [{"name": "bociek-0.16.ota.bin", "download_count": 2},
                              {"name": "bociek-0.16.factory.bin", "download_count": 3}, {"name": "spis.json", "download_count": 9}]}])
        self.assertEqual((w[0]["razem"], w[0]["pliki"]), (5, [{"nazwa": "bociek", "ile": 5}]))
        stary = k.baza.nowy_dom(True)
        k.baza.zmien("update domy set utworzony=1")
        k.baza.porzadki()
        self.assertRaises(Blad, k.baza.dom, stary["klucz"])
        self.assertEqual(len(k.baza.statystyki()["dni"]), 1)
        k.baza = Baza()
        k.wczytaj_demo()
        self.assertGreater(k.baza.statystyki()["moduly"], 10)

    def test_strona(self):
        for s in ("/", "/konta.js", "/konta.css", "/prywatnosc", "/privacy", "/jezyk.js"):
            self.assertEqual(self.pytaj(s)[0], 200)
        self.assertIn("default-src 'none'", self.nagl["Content-Security-Policy"])
        self.assertEqual(self.pytaj("/konta.db")[0], 404)
        html = (pathlib.Path(k.KATALOG) / "konta.html").read_text(encoding="utf-8")
        self.assertNotIn("style=", html)

    def test_jezyk(self):
        silniki = [(pathlib.Path(k.KATALOG).parent / x / "jezyk.js").read_text(encoding="utf-8").split("// ---- koniec silnika ----")[0].splitlines()[2:] for x in ("panel", "konta")]
        self.assertEqual(*silniki)   # jeden silnik w dwóch programach
        slownik = (pathlib.Path(k.KATALOG) / "jezyk.js").read_text(encoding="utf-8")
        for plik in ("baza.py", "bociek_konta.py"):
            for t in re.findall(r'(?<!f)"([^"]{8,})"', "\n".join(re.findall(r"raise Blad\((.*)", (pathlib.Path(k.KATALOG) / plik).read_text(encoding="utf-8")))):
                if not t.startswith(("Nieznany dom", "Zły spis", "Zły numer mod")):   # te czyta portal, nie człowiek
                    self.assertTrue(f'"{t}":' in slownik, t)


if __name__ == "__main__":
    unittest.main()
