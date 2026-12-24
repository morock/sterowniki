"""Powiadomienia portalu: moduł zniknął na dłużej albo ma ostrzeżenie. Wysyła je webhook Home Assistanta.

Portal zna tylko adres webhooka i nic więcej w Home Assistancie nie może. Adres działa jak hasło: nie pokazuje się
na stronie, w dzienniku ani w błędach. Ustawienia leżą w dane.json.
"""
import ipaddress
import json
import re
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

ZNIKNAL = 600      # tyle sekund bez modułu, zanim pójdzie powiadomienie (zwykły restart i aktualizacja się mieszczą)
ALARM = 30         # ostrzeżenie musi trwać co najmniej tyle
SPOKOJ = 1800      # to samo ostrzeżenie najwyżej raz na tyle sekund
RAZEM = 3          # od tylu modułów naraz jedno wspólne powiadomienie
WAZNE = 3600       # niewysłane po takim czasie przepada
DOMYSLNE = {"adres": "", "zniknal": True, "alarm": True, "bez": []}


class ZlyAdres(ValueError):
    pass


def sprawdz_adres(adres):
    adres = str(adres or "").strip()
    if not adres:
        return ""
    try:
        u = urllib.parse.urlparse(adres)
        host, _ = u.hostname, u.port
    except ValueError:
        raise ZlyAdres("To nie jest poprawny adres.") from None
    if u.scheme not in ("http", "https") or not host or u.username or "/api/webhook/" not in u.path or len(adres) > 300 or not adres.isascii() or any(c <= " " for c in adres):
        raise ZlyAdres("Wklej cały adres webhooka z Home Assistanta, np. http://homeassistant.local:8123/api/webhook/…")
    if u.scheme == "http":   # bez szyfrowania tylko w domu
        try:
            domowy = ipaddress.ip_address(host).is_private
        except ValueError:
            domowy = "." not in host or host.endswith((".local", ".lan", ".home", ".internal", ".ts.net"))
        if not domowy:
            raise ZlyAdres("Poza domem adres musi zaczynać się od https://")
    return adres


class _BezPrzekierowan(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *a, **k):
        return None


# bez pośrednika (proxy): webhook jest w sieci domowej
_otwieracz = urllib.request.build_opener(_BezPrzekierowan, urllib.request.ProxyHandler({}))


def wyslij(adres, tresc):
    """Zwraca None albo opis błędu, bez adresu."""
    z = urllib.request.Request(adres, json.dumps(tresc, ensure_ascii=False).encode(), {"Content-Type": "application/json", "User-Agent": "BociekPanel"})
    try:
        with _otwieracz.open(z, timeout=10):
            return None
    except urllib.error.HTTPError as e:
        return f"Home Assistant odpowiedział błędem {e.code}."
    except (OSError, ValueError):
        return "Brak połączenia z Home Assistantem."


class Powiadomienia:
    def __init__(self, pamiec, wyslij=wyslij):
        self.pamiec, self._wyslij = pamiec, wyslij
        self.blokada = threading.Lock()
        self.stan = {}      # klucz -> {"od": kiedy zniknął, "zgl": zgłoszony, "alarm_od", "alarm_kiedy", "alarm_tekst"}
        self.kolejka = []   # (kiedy, treść)
        self.blad, self.ostatnie = None, None

    @property
    def u(self):
        return dict(DOMYSLNE, **(self.pamiec.powiadomienia or {}))

    def pokaz(self):
        u = self.u
        return {"wlaczone": bool(u["adres"]), "zniknal": u["zniknal"], "alarm": u["alarm"], "bez": u["bez"],
                "blad": self.blad, "ostatnie": self.ostatnie, "minut": ZNIKNAL // 60}

    def ustaw(self, d):
        u = self.u
        if "adres" in d:   # puste = wyłączone; brak pola = bez zmian
            u["adres"] = sprawdz_adres(d["adres"])
        for k in ("zniknal", "alarm"):
            if k in d:
                u[k] = d[k] is True
        if "bez" in d:
            if not isinstance(d["bez"], list):
                raise ZlyAdres("Zła lista modułów.")
            u["bez"] = [str(x)[:80] for x in d["bez"][:200]]
        with self.pamiec.blokada:
            self.pamiec.powiadomienia = u
            self.pamiec.zapisz(zawsze=True)
        with self.blokada:
            self.blad = None
            if not u["adres"]:
                self.kolejka.clear()

    def proba(self):
        if not self.u["adres"]:
            return "Najpierw zapisz adres webhooka."
        return self._wyslij(self.u["adres"], {"rodzaj": "proba", "tytul": "Bociek", "tekst": "Powiadomienia działają.", "moduly": []})

    def sprawdz(self, lista, teraz):
        """lista: spis modułów z portalu. Dopisuje do kolejki to, o czym trzeba dać znać."""
        u, zniknely, wrocily = self.u, [], []
        with self.blokada:
            for o in lista:
                k, s = o["klucz"], o.get("siec")
                pierwszy = k not in self.stan
                x = self.stan.setdefault(k, {"od": None, "zgl": False, "alarm_od": None, "alarm_kiedy": {}, "alarm_tekst": None})
                cicho = k in u["bez"] or not u["adres"]
                if o["online"]:
                    if x["zgl"] and not cicho and u["zniknal"]:
                        wrocily.append(o["pokaz"])
                    x["od"], x["zgl"] = None, False
                else:
                    if x["od"] is None:
                        x["od"] = o.get("widziany") or teraz
                        if pierwszy and teraz - x["od"] > ZNIKNAL:   # nie było go już przy starcie portalu
                            x["zgl"] = True
                    if not x["zgl"] and teraz - x["od"] >= ZNIKNAL:
                        x["zgl"] = True
                        if not cicho and u["zniknal"]:
                            zniknely.append(o["pokaz"])
                if s and s.get("alarm"):
                    x["alarm_od"] = x["alarm_od"] or teraz
                    tekst = s.get("opis") or "Ostrzeżenie"
                    znak = re.sub(r"[\d\W]+", "", tekst)   # "Mało węgla: 9,5 kg" i "...9,4 kg" to to samo ostrzeżenie
                    if teraz - x["alarm_od"] >= ALARM and x["alarm_tekst"] != znak:
                        x["alarm_tekst"] = znak
                        if not cicho and u["alarm"] and teraz - x["alarm_kiedy"].get(znak, 0) >= SPOKOJ:
                            x["alarm_kiedy"] = {k: t for k, t in x["alarm_kiedy"].items() if teraz - t < SPOKOJ}
                            x["alarm_kiedy"][znak] = teraz
                            self._dodaj(teraz, "alarm", o["pokaz"], tekst, [o["pokaz"]])
                elif s:
                    x["alarm_od"] = x["alarm_tekst"] = None
            self._zbiorczo(teraz, "zniknal", zniknely, "nie ma w sieci od 10 minut")
            self._zbiorczo(teraz, "wrocil", wrocily, "jest znowu w sieci")

    def _zbiorczo(self, teraz, rodzaj, nazwy, tekst):
        if len(nazwy) >= RAZEM:
            self._dodaj(teraz, rodzaj, f"Moduły: {len(nazwy)}", ("Nie ma ich w sieci: " if rodzaj == "zniknal" else "Są znowu w sieci: ") + ", ".join(nazwy), nazwy)
        else:
            for n in nazwy:
                self._dodaj(teraz, rodzaj, n, "Modułu " + tekst if rodzaj == "zniknal" else "Moduł " + tekst, [n])

    def _dodaj(self, teraz, rodzaj, tytul, tekst, nazwy):
        self.kolejka.append((teraz, {"rodzaj": rodzaj, "tytul": tytul, "tekst": tekst[:400], "moduly": nazwy}))
        del self.kolejka[:-50]

    def oproznij(self, teraz):
        """Wysyła kolejkę. Po błędzie próbuje znowu w następnym obiegu, najwyżej przez godzinę."""
        with self.blokada:
            self.kolejka = [x for x in self.kolejka if teraz - x[0] < WAZNE]
            czeka = list(self.kolejka)
        for x in czeka:
            adres = self.u["adres"]
            if not adres:
                return
            blad = self._wyslij(adres, x[1])
            with self.blokada:
                self.blad = blad
                if blad:
                    return
                self.ostatnie = teraz
                if x in self.kolejka:
                    self.kolejka.remove(x)

    def petla(self, spis):
        time.sleep(60)   # po starcie moduły muszą się najpierw zgłosić
        nastepna = 0
        while True:
            try:
                teraz = time.time()
                self.sprawdz([o for o in spis() if o["kanal"] != "inne"], teraz)
                if self.kolejka and teraz >= nastepna:
                    self.oproznij(teraz)
                    nastepna = teraz + (60 if self.blad else 0)
            except Exception as e:
                print("Powiadomienia:", type(e).__name__, flush=True)
            time.sleep(10)
