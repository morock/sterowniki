"""Łączność z serwerem kont (narzedzia/konta). Domyślnie wyłączona: nic nie wychodzi z domu, dopóki właściciel nie kliknie.

Ruch idzie tylko stąd na zewnątrz. Z odpowiedzi serwera portal czyta "polaczony" i, po osobnej zgodzie właściciela,
numery modułów do aktualizacji. Serwer nie podaje wersji, adresu ani pliku: moduł bierze program ze strony projektu, tak jak po kliknięciu w domu.
"""
import hashlib
import hmac
import json
import re
import secrets
import time
import urllib.error
import urllib.parse
import urllib.request

# programy kompilowane w domu nie mają nazwy w spisie na stronie
NAZWY = {"kociol28": "Bociek", "pogodynka35": 'Bociek 3,5"', "pogodynka7": 'Bociek 7"', "czujniki": "Bociek Czujniki", "rekuperator": "Rekuperator",
         "awaryjny": "Program awaryjny"}


PONOWNIE_S = 1800                      # ten sam moduł na prośbę z konta najwyżej raz na pół godziny
BEZ_ZDALNYCH = ("kociol", "rekuperacja")   # aktualizacja je restartuje, więc tylko z domu


class BladKonta(Exception):
    pass


class Konto:
    def __init__(self, pamiec, adres, wersja, zlec=None):
        self.pamiec, self.wersja = pamiec, wersja
        self.adres = (adres or "").rstrip("/")
        u = urllib.parse.urlparse(self.adres)
        if self.adres and u.scheme != "https" and u.hostname not in ("localhost", "127.0.0.1"):
            raise SystemExit("panel.ini: adres serwera kont musi zaczynać się od https://")
        self.kod, self.kod_do, self.wyslano, self.blad = None, 0, None, None
        self.obraz, self.proba = None, 0
        self.zlec, self.zlecone = zlec, {}   # zlec(moduł) zaczyna aktualizację w portalu domowym

    @property
    def dane(self):
        k = self.pamiec.konto
        return k if k and k.get("adres") == self.adres else None   # klucz jednego serwera nie trafi do innego

    def stan(self):
        k = self.dane
        return {"dostepne": bool(self.adres), "serwer": urllib.parse.urlparse(self.adres).netloc, "wlaczone": bool(k), "anonim": bool(k and k["anonim"]),
                "polaczony": bool(k and k.get("polaczony")), "aktualizacje": self.zgoda(k), "wyslano": self.wyslano, "blad": self.blad, "adres": self.adres,
                "kod": self.kod if self.kod and time.time() < self.kod_do and not (k and k.get("polaczony")) else None}

    @staticmethod
    def zgoda(k):
        return bool(k and not k["anonim"] and k.get("aktualizacje") is True)

    def ustaw_zgode(self, wl):
        k = self.dane
        if not k or k["anonim"] or not k["polaczony"]:
            raise BladKonta("Najpierw połącz dom z kontem.")
        self.zapisz(dict(k, aktualizacje=bool(wl)))

    @staticmethod
    def z_konta(o):
        """Czy ten moduł wolno zaktualizować na prośbę z konta. Gdy rola jest nieznana, nie wolno."""
        return bool(o.get("mozna_aktualizowac") and o.get("siec") and o["siec"].get("rola") not in BEZ_ZDALNYCH)

    @staticmethod
    def numer(o, sol):
        return hmac.new(bytes.fromhex(sol), o["klucz"].encode(), hashlib.sha256).hexdigest()[:16]

    def wykonaj(self, prosby, moduly, sol):
        if not isinstance(prosby, list) or not self.zlec:
            return
        teraz = time.time()
        for o in moduly:
            if self.numer(o, sol) in prosby and self.z_konta(o) and teraz - self.zlecone.get(o["klucz"], 0) > PONOWNIE_S:
                self.zlecone[o["klucz"]] = teraz
                self.zlec(o)

    def spis(self, moduly, anonim, sol):
        """Dokładnie to, co wychodzi z domu, i nic więcej. Numer modułu jest losowy: bez MAC-a."""
        lista = []
        for o in moduly:
            # do konta idą wszystkie Boćki właściciela, do anonimowych statystyk tylko programy publiczne
            if o["kanal"] == "inne" or anonim and not (o.get("projekt") or "").startswith("bociek."):
                continue
            m = {"nr": self.numer(o, sol), "plytka": o.get("plytka") or o.get("board") or "",
                 "program": o.get("program") or NAZWY.get(o.get("aplikacja")) or o.get("aplikacja") or "", "wersja": o.get("wersja") or "", "online": bool(o["online"])}
            if not anonim:
                m["nazwa"] = o["pokaz"]
                m["nowsza"] = o.get("najnowsza") or "" if o.get("stan") == "do_aktualizacji" else ""
                m["mozna"] = self.z_konta(o)
                m["zadanie"] = (o.get("zadanie") or {}).get("stan") or ""
                m["ostrzezenie"] = bool(o.get("siec") and o["siec"].get("alarm"))
            lista.append(m)
        return lista[:100]

    def pytaj(self, sciezka, tresc, klucz=None):
        n = {"Content-Type": "application/json", "X-Bociek": "1", "User-Agent": f"BociekPanel/{self.wersja}"}
        if klucz:
            n["X-Bociek-Dom"] = klucz
        try:
            with _otwieracz.open(urllib.request.Request(self.adres + sciezka, json.dumps(tresc, ensure_ascii=False).encode(), n), timeout=15) as o:
                d = json.loads(o.read(65536))
                return d if isinstance(d, dict) else {}
        except urllib.error.HTTPError as e:
            if e.code == 401:
                raise PermissionError from None
            raise BladKonta(f"Serwer kont odpowiedział błędem {e.code}.") from None
        except (OSError, ValueError):
            raise BladKonta("Brak połączenia z serwerem kont.") from None

    def zapisz(self, k):
        with self.pamiec.blokada:
            self.pamiec.konto = k
            self.pamiec.zapisz(zawsze=True)

    def polacz(self, anonim):
        if not self.adres:
            raise BladKonta("Serwer kont nie jest jeszcze ustawiony.")
        if self.dane:
            self.rozlacz()
        d = self.pytaj("/api/dom/nowy", {"anonim": bool(anonim)})
        klucz, kod = d.get("klucz"), d.get("kod")
        if not isinstance(klucz, str) or not re.fullmatch(r"[\w-]{20,100}", klucz) or not (anonim or re.fullmatch(r"[A-Z0-9-]{4,12}", str(kod))):
            raise BladKonta("Serwer kont odpowiedział niezrozumiale.")
        self.kod, self.kod_do = kod, time.time() + 900
        self.wyslano = self.blad = None
        self.zapisz({"adres": self.adres, "klucz": klucz, "anonim": bool(anonim), "polaczony": bool(anonim), "sol": secrets.token_hex(16)})

    def rozlacz(self):
        k = self.dane
        if k:
            try:
                self.pytaj("/api/dom/rozlacz", {}, k["klucz"])   # najpierw serwer, żeby jego dane na pewno zniknęły
            except PermissionError:
                pass   # serwer już nie zna tego domu
        self.zapisz(None)
        self.kod = self.wyslano = self.blad = None

    def wyslij(self, moduly):
        k = self.dane
        if not k:
            return
        if not k["polaczony"] and time.time() > self.kod_do:   # nikt nie wpisał kodu na czas
            self.zapisz(None)
            self.kod = None
            return
        try:
            # dopóki nikt nie wpisał kodu, pytamy tylko, czy już: spis zostaje w domu
            d = self.pytaj("/api/dom/raport", {"portal": self.wersja, "aktualizacje": self.zgoda(k), "moduly": self.spis(moduly, k["anonim"], k["sol"]) if k["polaczony"] else []}, k["klucz"])
            if self.dane is not k:
                return
            self.blad = None
            if d.get("polaczony") is True and not k["polaczony"]:
                self.zapisz(dict(k, polaczony=True))
                return self.wyslij(moduly)
            if k["polaczony"]:
                self.wyslano = time.time()
            if self.zgoda(k):
                self.wykonaj(d.get("aktualizuj"), moduly, k["sol"])
        except PermissionError:   # właściciel odłączył dom na serwerze albo kod wygasł
            if self.dane is k:
                self.zapisz(None)
                self.kod, self.blad = None, "Serwer nie zna już tego domu. Można połączyć go od nowa."
        except BladKonta as e:
            self.blad = str(e)

    def pora(self, moduly, teraz):
        """Czy wysłać: co 10 minut (ze zgodą na aktualizacje co minutę), a gdy coś się zmieniło, już po pół minucie."""
        k = self.dane
        if not k:
            return False
        if not k["polaczony"]:
            return True
        obraz = json.dumps([self.zgoda(k), self.spis(moduly, k["anonim"], k["sol"])], sort_keys=True)
        if obraz == self.obraz and teraz - self.proba < (55 if self.zgoda(k) else 600):
            return False
        self.obraz, self.proba = obraz, teraz
        return True

    def petla(self, spis):
        if self.dane:
            time.sleep(45)   # po starcie portal dopiero szuka modułów, inaczej wysłałby, że żadnego nie ma w sieci
        while True:
            try:
                moduly = spis()
                if self.pora(moduly, time.time()):
                    self.wyslij(moduly)
            except Exception as e:
                print("Konto:", type(e).__name__, flush=True)
            k = self.dane
            koniec = time.time() + (30 if k and k["polaczony"] else 15)
            while time.time() < koniec and self.dane is k:   # zmiana (połącz, odłącz) budzi od razu
                time.sleep(1)


class _BezPrzekierowan(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *a, **k):   # klucz domu nie pójdzie pod inny adres
        return None


_otwieracz = urllib.request.build_opener(_BezPrzekierowan)
