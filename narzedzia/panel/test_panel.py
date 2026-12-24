"""Próby panelu bez sieci i modułów:  python3 test_panel.py"""
import json
import pathlib
import struct
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request
from http.server import ThreadingHTTPServer

import bociek_panel as p
import siec_modulow as s
import powiadomienia as pw
from pamiec import Pamiec, Sesje


def pakiet(typ, dane, kto=b"kotlownia", wersja=3, magic=s.MAGIC, dlugosc=None):
    return struct.pack("<IBBH24s", magic, wersja, typ, len(dane) if dlugosc is None else dlugosc, kto) + dane


OBECNY = struct.pack("<BB42s", 0, 1, "Mało węgla".encode())


class Siec(unittest.TestCase):
    def test_ogloszenia(self):
        x = s.SiecModulow()
        self.assertTrue(x.przyjmij(pakiet(21, OBECNY), "192.0.2.1", 100))
        self.assertTrue(x.przyjmij(pakiet(26, struct.pack("<20s32sh10s", b"Piec", b"w piwnicy", -1, b"")), "192.0.2.1", 101))
        self.assertTrue(x.przyjmij(pakiet(29, struct.pack("<B3x20s", 4, b"Kociol")), "192.0.2.1", 102))
        d = x.dla("192.0.2.1", 110)
        self.assertEqual((d["rola"], d["alarm"], d["opis"], d["wlasna_nazwa"], d["ekran"], d["czujnikow"]), ("kociol", True, "Mało węgla", "Piec", "Kociol", 4))
        self.assertIsNone(x.dla("192.0.2.1", 200))

    def test_bez_ekranu(self):
        stare = p.pamiec, dict(p.moduly), dict(p.siec.stan)
        p.pamiec = Pamiec(None)
        p.moduly.clear(), p.siec.stan.clear()
        try:
            for i, projekt in enumerate(("bociek.czujniki", "bociek.moduly")):
                m = {"host": f"m{i}.local.", "ip": f"192.0.2.{i}", "esphome": {"project_name": projekt}, "bociek": {}, "online": True,
                     "widziany": time.time(), "port_www": 80, "uslugi": []}
                p.moduly[m["host"]] = m
                kto = f"m{i}".encode()
                p.siec.przyjmij(pakiet(21, struct.pack("<BB42s", 1, 0, b""), kto), m["ip"])
                p.siec.przyjmij(pakiet(29, struct.pack("<B3x20s", 1, b"Czujniki"), kto), m["ip"])
            d = {o["projekt"]: o["siec"] for o in p.spis()}
            self.assertEqual((d["bociek.czujniki"]["rola"], d["bociek.czujniki"]["ekran"]), ("czujniki", None))
            self.assertEqual((d["bociek.moduly"]["rola"], d["bociek.moduly"]["ekran"]), ("ekran", "Czujniki"))
        finally:
            p.pamiec = stare[0]
            p.moduly.clear(), p.moduly.update(stare[1]), p.siec.stan.clear(), p.siec.stan.update(stare[2])

    def test_smieci(self):
        x = s.SiecModulow()
        for zle in (b"", b"abc", pakiet(21, OBECNY, magic=1), pakiet(21, OBECNY, wersja=9), pakiet(21, OBECNY, dlugosc=3), pakiet(21, b"x"),
                    pakiet(20, OBECNY), pakiet(21, OBECNY, kto=b"")):
            self.assertFalse(x.przyjmij(zle, "192.0.2.1"))
        for i in range(200):
            x.przyjmij(pakiet(21, OBECNY), f"198.51.100.{i}", 100)
        self.assertEqual(len(x.stan), s.NAJWIECEJ)
        self.assertTrue(x.przyjmij(pakiet(21, OBECNY), "192.0.2.9", 1000))


class PamiecTest(unittest.TestCase):
    def test_zapis_i_haslo(self):
        with tempfile.TemporaryDirectory() as k:
            plik = pathlib.Path(k) / "dane.json"
            a = Pamiec(plik)
            self.assertTrue(a.haslo_ok("cokolwiek"))
            a.opisz("m1", {"nazwa": "  Ekran   w kuchni ", "pokoj": "K" * 99, "obce": 1})
            a.zdarzenie("nowy", "m1", "Ekran", "Nowy")
            a.ustaw_haslo("tajne-haslo")
            self.assertNotIn("tajne-haslo", plik.read_text(encoding="utf-8"))
            b = Pamiec(plik)
            self.assertEqual(b.opisy["m1"], {"nazwa": "Ekran w kuchni", "pokoj": "K" * 40})
            self.assertTrue(b.haslo_ok("tajne-haslo") and not b.haslo_ok("inne") and len(b.zdarzenia) == 1)
            plik.write_text("{zepsute", encoding="utf-8")
            self.assertRaises(SystemExit, Pamiec, plik)

    def test_hamulec(self):
        x = Sesje()
        for _ in range(5):
            x.zle("a", 100)
        self.assertTrue(x.zablokowany("a", 110) and not x.zablokowany("b", 110) and not x.zablokowany("a", 161))


class Zdarzenia(unittest.TestCase):
    def setUp(self):
        p.moduly.clear(), p.siec.stan.clear()
        p.pamiec = Pamiec(None)

    def test_przebieg(self):
        t, stan = time.time(), {}
        m = p.moduly["a.local."] = {"host": "a.local.", "nazwa_mdns": "a", "esphome": {"project_name": "bociek.moduly", "project_version": "0.1", "mac": "AA"},
                                    "bociek": {}, "uslugi": set(), "ip": "192.0.2.5", "port_www": 80, "online": True, "widziany": t}
        ile = lambda: [z["rodzaj"] for z in p.pamiec.zdarzenia]
        p.pilnuj_zdarzen(stan, t)
        self.assertEqual(ile(), ["nowy"])
        p.siec.stan["192.0.2.5"] = {"nazwa": "a", "kiedy": t, "rola": "kociol", "alarm": True, "opis": "Malo wegla"}
        p.pilnuj_zdarzen(stan, t), p.pilnuj_zdarzen(stan, t)
        self.assertEqual(ile(), ["nowy", "alarm"])
        p.siec.stan.clear()          # cisza w sieci to jeszcze nie koniec ostrzeżenia
        m["online"] = False
        p.pilnuj_zdarzen(stan, t + 60)   # restart modułu
        self.assertEqual(ile(), ["nowy", "alarm"])
        p.pilnuj_zdarzen(stan, t + 400)
        m["online"], m["widziany"], m["esphome"]["project_version"] = True, t + 500, "0.2"
        p.siec.stan["192.0.2.5"] = {"nazwa": "a", "kiedy": t + 500, "rola": "kociol", "alarm": False, "opis": "Pali"}
        p.pilnuj_zdarzen(stan, t + 500)
        self.assertEqual(ile(), ["nowy", "alarm", "zniknal", "wrocil", "wersja", "koniec_alarmu"])
        p.moduly.clear(), p.siec.stan.clear()   # po restarcie panelu moduł jest na liście z pamięci
        o = p.spis()
        self.assertTrue(len(o) == 1 and not o[0]["online"] and o[0]["wersja"] == "0.2")


class Strona(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        p.moduly.clear(), p.siec.stan.clear(), p.zadania.clear()
        p.pamiec, p.sesje = Pamiec(None), Sesje()
        p.ustawienia.update(demo=True, strona="", nazwy=("portal.example.org",))
        p.wczytaj_demo()
        cls.s = ThreadingHTTPServer(("127.0.0.1", 0), p.Obsluga)
        threading.Thread(target=cls.s.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.s.shutdown(), cls.s.server_close()

    def pytaj(self, sciezka, tresc=None, **nagl):
        n = {k.replace("_", "-"): v for k, v in nagl.items()}
        r = urllib.request.Request(f"http://127.0.0.1:{self.s.server_port}{sciezka}", headers=n, data=None if tresc is None else json.dumps(tresc).encode())
        try:
            with urllib.request.urlopen(r, timeout=10) as o:
                b = o.read()
                return o.status, json.loads(b) if b[:1] == b"{" else b
        except urllib.error.HTTPError as e:
            return e.code, json.loads(e.read())

    def test_strona(self):
        self.assertIn(b"<title>Bociek Portal", self.pytaj("/")[1])
        d = self.pytaj("/api/moduly")[1]
        self.assertEqual(len(d["moduly"]), 6)
        self.assertEqual([m["pokaz"] for m in d["moduly"] if m["mozna_aktualizowac"]], ["Czujnik w salonie", "Kocioł"])
        for zly in ("zla.example.com", "192.0.2.1.example.com", ""):
            self.assertEqual(self.pytaj("/api/moduly", Host=zly)[0], 403, zly)
        for dobry in ("serv:8080", "192.0.2.7:8080", "[::1]:8080", "serv.local", "portal.example.org"):
            self.assertEqual(self.pytaj("/api/moduly", Host=dobry)[0], 200, dobry)
        for zla in ("/../pamiec.py", "/dane.json", "/panel.ini"):
            self.assertEqual(self.pytaj(zla)[0], 404)

    def test_zmiany(self):
        d = self.pytaj("/api/moduly")[1]["moduly"]
        k = d[0]["klucz"]
        self.assertEqual(self.pytaj("/api/opis", {"klucz": k, "nazwa": "x"})[0], 403)   # bez nagłówka strony panelu
        self.assertEqual(self.pytaj("/api/opis", {"klucz": k, "nazwa": "Nowa"}, X_Bociek="1")[0], 200)
        self.assertIn("Nowa", [m["pokaz"] for m in self.pytaj("/api/moduly")[1]["moduly"]])
        self.assertEqual(self.pytaj("/api/zapomnij", {"klucz": k}, X_Bociek="1")[0], 409)
        self.assertEqual(self.pytaj("/api/opis", [1], X_Bociek="1")[0], 400)
        p.pamiec.ustaw_haslo("dobre-haslo")
        try:
            host = "/api/aktualizuj?host=kotlownia.local."
            self.assertEqual(self.pytaj(host, {}, X_Bociek="1")[0], 401)
            self.assertEqual(self.pytaj("/api/zaloguj", {"haslo": "zle"}, X_Bociek="1")[0], 401)
            t = self.pytaj("/api/zaloguj", {"haslo": "dobre-haslo"}, X_Bociek="1")[1]["sesja"]
            self.assertEqual(self.pytaj(host, {}, X_Bociek="1", X_Bociek_Sesja=t)[0], 202)
            self.assertEqual(self.pytaj(host, {}, X_Bociek="1", X_Bociek_Sesja=t)[0], 409)
            self.assertEqual(self.pytaj("/api/aktualizuj?host=akwarium.local.", {}, X_Bociek="1", X_Bociek_Sesja=t)[0], 409)  # program domowy
            self.pytaj("/api/wyloguj", {}, X_Bociek="1", X_Bociek_Sesja=t)
            self.assertEqual(self.pytaj("/api/odswiez", {}, X_Bociek="1", X_Bociek_Sesja=t)[0], 401)
            for _ in range(5):
                self.pytaj("/api/zaloguj", {"haslo": "zle"}, X_Bociek="1")
            self.assertEqual(self.pytaj("/api/zaloguj", {"haslo": "dobre-haslo"}, X_Bociek="1")[0], 429)
        finally:
            p.pamiec.haslo = None

    def test_dodatek_ha(self):
        """Dodatek HA: przez Home Assistanta wolno wszystko, z sieci domowej bez hasła tylko oglądać, a domyślnie nic."""
        nadzorca, k = p.HA_NADZORCA, self.pytaj("/api/moduly")[1]["moduly"][0]["klucz"]
        opis = lambda: self.pytaj("/api/opis", {"klucz": k, "nazwa": "Z HA"}, X_Bociek="1")[0]
        p.ustawienia.update(ha=True, tylko_ha=True)
        try:
            self.assertEqual((self.pytaj("/")[0], self.pytaj("/api/moduly")[0], opis()), (403, 403, 403))
            p.HA_NADZORCA = "127.0.0.1"
            d = self.pytaj("/api/moduly", Host="dom.example.com")
            self.assertEqual((d[0], d[1]["moze_zmieniac"], d[1]["haslo"], opis()), (200, True, False, 200))
            self.assertEqual(self.pytaj("/api/opis", {"klucz": k, "nazwa": "x"})[0], 403)   # nadal tylko ze strony portalu
            p.HA_NADZORCA = nadzorca
            p.ustawienia.update(tylko_ha=False)
            self.assertEqual((self.pytaj("/api/moduly")[1]["moze_zmieniac"], opis()), (False, 403))
        finally:
            p.HA_NADZORCA = nadzorca
            p.ustawienia.update(ha=False, tylko_ha=False)

    def test_opcje_ha(self):
        with tempfile.TemporaryDirectory() as kat:
            o = pathlib.Path(kat) / "options.json"
            stara, p.pamiec = p.pamiec, Pamiec(pathlib.Path(kat) / "dane.json")
            try:
                o.write_text('{"dostep_z_sieci": false}')
                self.assertEqual(p.opcje_ha(kat), ({"nazwy": "", "login": "", "haslo": "", "konta": ""}, False))
                o.write_text('{"dostep_z_sieci": true, "haslo_portalu": "dobre-haslo", "login_modulow": "a"}')
                self.assertEqual(p.opcje_ha(kat)[1], True)
                skrot = p.pamiec.haslo
                self.assertTrue(p.pamiec.haslo_ok("dobre-haslo"))
                p.opcje_ha(kat)
                self.assertIs(p.pamiec.haslo, skrot)   # to samo hasło: bez ponownego zapisu
                o.write_text('{"dostep_z_sieci": true, "haslo_portalu": "krotkie"}')
                self.assertRaises(SystemExit, p.opcje_ha, kat)
                o.write_text('{"dostep_z_sieci": true}')
                p.opcje_ha(kat)
                self.assertIsNone(p.pamiec.haslo)
            finally:
                p.pamiec = stara

    def test_wersja_dodatku(self):
        self.assertIn(f'version: "{p.WERSJA_PANELU}"', (pathlib.Path(__file__).parent / "config.yaml").read_text(encoding="utf-8"))



class Konta(unittest.TestCase):
    """Portal i serwer kont razem: od kodu do odłączenia."""
    def setUp(self):
        import sys
        sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "konta"))
        try:
            import baza
            import bociek_konta as k
        except ImportError:
            self.skipTest("nie ma katalogu narzedzia/konta")
        self.k = k
        k.baza, k.hamulec = baza.Baza(), k.Hamulec()
        self.s = k.Serwer(("127.0.0.1", 0), k.Obsluga)
        k.ust.update(adres=f"http://127.0.0.1:{self.s.server_address[1]}", smtp=None, demo=False)
        threading.Thread(target=self.s.serve_forever, daemon=True).start()
        self.osoba = k.baza.konto("ola@example.com")["id"]
        self.pamiec = Pamiec(None)
        self.konto = p.Konto(self.pamiec, k.ust["adres"], "0")
        wspolne = {"plytka": "CYD", "program": "Bociek", "wersja": "0.53", "online": True, "ip": "192.0.2.9", "mac": "AA:BB:CC:00:11:22"}
        self.moduly = [dict(wspolne, klucz="aabbcc001122", pokaz="Kotłownia", kanal="publiczny", projekt="bociek.moduly", siec={"alarm": True, "opis": "Mało węgla"}),
                       dict(wspolne, klucz="y", pokaz="Biurko", kanal="prywatny", projekt="esptool.kociol28", aplikacja="kociol28", program=None, siec=None),
                       dict(wspolne, klucz="x", pokaz="Cudzy ESPHome", kanal="inne", projekt=None, siec=None)]

    def tearDown(self):
        if hasattr(self, "s"):
            self.s.shutdown(), self.s.server_close()

    def test_wylaczone(self):
        self.konto.wyslij(self.moduly)
        self.assertEqual(self.k.baza.q("select * from domy"), [])
        k = p.Konto(self.pamiec, "", "0")
        self.assertFalse(k.stan()["dostepne"])
        self.assertRaises(p.BladKonta, k.polacz, False)
        self.assertRaises(SystemExit, p.Konto, self.pamiec, "http://konta.example.com", "0")

    def test_calosc(self):
        self.konto.polacz(False)
        kod = self.konto.stan()["kod"]
        self.konto.wyslij(self.moduly)
        self.assertEqual(self.k.baza.q("select * from moduly"), [])     # bez kodu nic nie wyszło
        self.k.baza.polacz(self.osoba, kod, "Dom")
        self.konto.wyslij(self.moduly)
        self.assertTrue(self.konto.stan()["polaczony"])
        m = self.k.baza.moje(self.osoba)["domy"][0]["moduly"]
        self.assertEqual([(x["nazwa"], x["program"], x["ostrzezenie"]) for x in m], [("Biurko", "Bociek", 0), ("Kotłownia", "Bociek", 1)])
        z = "\n".join(self.k.baza.db.iterdump())
        for tajne in ("192.0.2.9", "aabbcc001122", "AA:BB", "Mało węgla", "Cudzy", self.pamiec.konto["klucz"]):
            self.assertNotIn(tajne, z)
        self.assertNotIn(self.pamiec.konto["klucz"], json.dumps(self.konto.stan()))
        self.konto.rozlacz()
        self.assertEqual((self.k.baza.q("select * from domy"), self.pamiec.konto), ([], None))

    def test_aktualizacje_z_konta(self):
        zlecone = []
        self.konto.zlec = lambda o: zlecone.append(o["pokaz"])
        nowe = {"mozna_aktualizowac": True, "stan": "do_aktualizacji", "najnowsza": "0.54"}
        m = self.moduly[0]
        for i, (nazwa, siec) in enumerate((("Salon", {"rola": "ekran"}), ("Piec", {"rola": "kociol"}), ("Wentylacja", {"rola": "rekuperacja"}), ("Nieznany", None))):
            self.moduly.append(dict(m, klucz=f"m{i}", pokaz=nazwa, siec=siec, **nowe))
        self.moduly.append(dict(m, klucz="m9", pokaz="Aktualny", siec={"rola": "ekran"}, mozna_aktualizowac=False, stan="aktualne"))
        self.assertRaises(p.BladKonta, self.konto.ustaw_zgode, True)
        self.konto.polacz(False)
        self.k.baza.polacz(self.osoba, self.konto.kod, "Dom")
        self.konto.wyslij(self.moduly)
        nry = [x["nr"] for x in self.konto.spis(self.moduly, False, self.pamiec.konto["sol"])]
        # serwer, który prosi o wszystko, także bez zgody i o obce numery
        prawdziwe = self.konto.pytaj
        self.konto.pytaj = lambda *a: dict(prawdziwe(*a), aktualizuj=nry + ["f" * 16, 5, None], plik="http://zle.example.com/x.bin")
        self.konto.wyslij(self.moduly)
        self.assertEqual(zlecone, [])
        self.konto.ustaw_zgode(True)
        self.konto.wyslij(self.moduly)
        self.konto.wyslij(self.moduly)
        self.assertEqual(zlecone, ["Salon"])          # i najwyżej raz na pół godziny
        self.konto.pytaj = lambda *a: dict(prawdziwe(*a), aktualizuj="smieci")
        self.konto.wyslij(self.moduly)
        # cała droga: prośba na koncie, odbiór w domu
        self.konto.pytaj, self.konto.zlecone = prawdziwe, {}
        d = self.k.baza.moje(self.osoba)["domy"][0]
        x = {y["nazwa"]: y for y in d["moduly"]}
        self.assertEqual([n for n, y in x.items() if y["mozna"]], ["Salon"])
        self.assertEqual(x["Piec"]["nowsza"], "0.54")
        self.k.baza.popros(self.osoba, d["id"], x["Salon"]["nr"])
        self.konto.wyslij(self.moduly)
        self.assertEqual(zlecone, ["Salon", "Salon"])
        self.konto.ustaw_zgode(False)
        self.assertFalse(self.konto.stan()["aktualizacje"])

    def test_kiedy_wysyla(self):
        self.assertFalse(self.konto.pora(self.moduly, 1000))
        self.konto.polacz(True)
        self.assertTrue(self.konto.pora(self.moduly, 1000))
        self.assertFalse(self.konto.pora(self.moduly, 1030))
        self.moduly[0]["online"] = False
        self.assertTrue(self.konto.pora(self.moduly, 1060))
        self.assertFalse(self.konto.pora(self.moduly, 1600))
        self.assertTrue(self.konto.pora(self.moduly, 1660))

    def test_odlaczony_na_serwerze(self):
        self.konto.polacz(True)
        self.konto.wyslij(self.moduly)
        self.assertEqual([(x["nazwa"], x["ostrzezenie"]) for x in self.k.baza.q("select * from moduly")], [(None, 0)])
        self.k.baza.zmien("delete from domy")
        self.konto.wyslij(self.moduly)
        self.assertIsNone(self.pamiec.konto)
        self.assertIn("nie zna", self.konto.stan()["blad"])

    def test_stary_kod_i_brak_serwera(self):
        self.konto.polacz(False)
        self.konto.kod_do = 0
        self.konto.wyslij(self.moduly)
        self.assertIsNone(self.pamiec.konto)
        self.konto.polacz(True)
        self.s.shutdown(), self.s.server_close()
        self.konto.wyslij(self.moduly)
        self.assertIn("Brak połączenia", self.konto.stan()["blad"])
        self.assertIsNotNone(self.pamiec.konto)       # chwilowa awaria nie rozłącza
        self.assertRaises(p.BladKonta, self.konto.rozlacz)
        self.assertIsNotNone(self.pamiec.konto)
        del self.s


class PowiadomieniaTest(unittest.TestCase):
    ADRES = "http://homeassistant.local:8123/api/webhook/tajny-kawalek"

    def setUp(self):
        self.poszlo, self.blad = [], None
        self.w = pw.Powiadomienia(Pamiec(None), lambda a, t: self.blad or self.poszlo.append(t))
        self.w.ustaw({"adres": self.ADRES})
        self.t = time.time()

    def krok(self, ile, **moduly):   # nazwa=(w sieci, ostrzeżenie)
        for _ in range(max(1, ile // 10)):
            self.t += 10
            for n, (jest, _a) in moduly.items():
                if jest:
                    self.widziany[n] = self.t
            self.w.sprawdz([{"klucz": n, "pokaz": n, "online": j, "widziany": self.widziany.get(n, 0),
                             "siec": {"alarm": bool(a), "opis": a or "ok"} if j else None} for n, (j, a) in moduly.items()], self.t)
            self.w.oproznij(self.t)

    widziany = {}

    def rodzaje(self):
        r = [(x["rodzaj"], x["tytul"]) for x in self.poszlo]
        self.poszlo.clear()
        return r

    def test_adres(self):
        for zly in ("abc", "ftp://a/api/webhook/x", "http://example.org/api/webhook/x", "http://8.8.8.8/api/webhook/x", "http://a:b@ha.local/api/webhook/x",
                    "http://ha.local/inne", "http://ha.local:x/api/webhook/x", "http://ha.local/api/webhook/x y", "http://[::1/api/webhook/x"):
            self.assertRaises(pw.ZlyAdres, pw.sprawdz_adres, zly)
        for dobry in (self.ADRES, "http://192.168.1.5:8123/api/webhook/x", "https://example.org/api/webhook/x", ""):
            self.assertEqual(pw.sprawdz_adres(dobry), dobry)
        self.assertNotIn("tajny", json.dumps(self.w.pokaz()))

    def test_zniknal_i_wrocil(self):
        self.krok(60, a=(1, ""), b=(1, ""))
        self.krok(300, a=(0, ""), b=(1, ""))   # restart albo aktualizacja
        self.krok(60, a=(1, ""), b=(1, ""))
        self.assertEqual(self.rodzaje(), [])
        self.krok(3600, a=(0, ""), b=(1, ""))
        self.assertEqual(self.rodzaje(), [("zniknal", "a")])
        self.krok(60, a=(1, ""), b=(1, ""))
        self.assertEqual(self.rodzaje(), [("wrocil", "a")])

    def test_wiele_naraz(self):
        self.krok(60, a=(1, ""), b=(1, ""), c=(1, ""))
        self.krok(900, a=(0, ""), b=(0, ""), c=(0, ""))
        self.assertEqual(self.rodzaje(), [("zniknal", "Moduły: 3")])

    def test_dawno_wylaczony(self):
        self.widziany = {"stary": self.t - 86400}
        self.krok(1200, stary=(0, ""))
        self.assertEqual(self.rodzaje(), [])

    def test_alarm(self):
        self.krok(60, a=(1, ""))
        self.krok(10, a=(1, "Mało węgla: 9,5 kg"))
        self.krok(10, a=(1, ""))
        self.assertEqual(self.rodzaje(), [])   # mignięcie
        self.krok(120, a=(1, "Mało węgla: 9,5 kg"))
        self.krok(120, a=(1, "Mało węgla: 9,4 kg"))
        self.assertEqual(self.rodzaje(), [("alarm", "a")])
        self.krok(60, a=(1, "PIEC CHYBA ZGASŁ, woda 31°C"))   # inne ostrzeżenie idzie od razu
        self.assertEqual(self.rodzaje(), [("alarm", "a")])
        self.krok(60, a=(1, ""))
        self.krok(60, a=(1, "Mało węgla: 9,3 kg"))
        self.assertEqual(self.rodzaje(), [])   # to samo w ciągu pół godziny

    def test_wylaczone_i_pominiete(self):
        self.w.ustaw({"bez": ["a"], "alarm": False})
        self.krok(60, a=(1, ""), b=(1, "x"))
        self.krok(900, a=(0, ""), b=(1, "x"))
        self.assertEqual(self.rodzaje(), [])
        self.w.ustaw({"adres": "", "bez": [], "alarm": True})
        self.krok(900, a=(1, ""), b=(0, ""))
        self.assertEqual(self.rodzaje(), [])

    def test_ha_nie_odpowiada(self):
        self.krok(60, a=(1, ""))
        self.blad = "Brak połączenia z Home Assistantem."
        self.krok(700, a=(0, ""))
        self.assertEqual((self.w.pokaz()["blad"], len(self.w.kolejka)), (self.blad, 1))
        self.blad = None
        self.krok(10, a=(0, ""))
        self.assertEqual((self.rodzaje(), self.w.pokaz()["blad"]), ([("zniknal", "a")], None))
        self.blad = "x"
        self.krok(60, a=(1, ""))
        self.krok(3700, a=(1, ""))
        self.assertEqual(self.w.kolejka, [])   # po godzinie przepada

    def test_wysylka_http(self):
        from http.server import BaseHTTPRequestHandler
        dostal = []

        class Ha(BaseHTTPRequestHandler):
            def do_POST(self):
                dostal.append(json.loads(self.rfile.read(int(self.headers["Content-Length"]))))
                self.send_response(302 if "przekieruj" in self.path else 200)
                self.send_header("Location", "http://127.0.0.1:1/")
                self.end_headers()

            def log_message(self, *a):
                pass
        h = ThreadingHTTPServer(("127.0.0.1", 0), Ha)
        threading.Thread(target=h.serve_forever, daemon=True).start()
        try:
            baza = f"http://127.0.0.1:{h.server_port}/api/webhook/"
            w = pw.Powiadomienia(Pamiec(None))
            self.assertIn("zapisz", w.proba())
            w.ustaw({"adres": baza + "tajne"})
            self.assertIsNone(w.proba())
            self.assertEqual(dostal[0]["tekst"], "Powiadomienia działają.")
            self.assertEqual(pw.wyslij(baza + "przekieruj", {}), "Home Assistant odpowiedział błędem 302.")
        finally:
            h.shutdown(), h.server_close()
        self.assertEqual(pw.wyslij(baza + "tajne", {}), "Brak połączenia z Home Assistantem.")


if __name__ == "__main__":
    unittest.main()
