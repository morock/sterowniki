"""Nasłuch sieci modułów Boćka (UDP 45028): rola, opis stanu, ostrzeżenie i ekran na żywo.

Moduły same rozgłaszają te dane co 5 s (firmware/moduly/synchro.h). Panel tylko słucha: nic nie wysyła
i nie potrzebuje klucza sieci, więc nie może niczym sterować. Pakiety nie są podpisane, dlatego ich
treść służy wyłącznie do pokazania na stronie.
"""
import socket
import struct
import time

PORT = 45028
MAGIC = 0x4B4F4332
WERSJE = (2, 3)
NAGLOWEK = struct.Struct("<IBBH24s")
OBECNY = struct.Struct("<BB42s")
NAZWA = struct.Struct("<20s32sh10s")
EKRAN = struct.Struct("<B3x20s")
S_OBECNY, S_NAZWA, S_EKRAN = 21, 26, 29
ROLE = {0: "kociol", 1: "ekran", 2: "akwarium", 3: "rekuperacja"}
NAJWIECEJ = 64     # tylu nadawców naraz; reszta jest pomijana
SWIEZE = 30        # po tylu sekundach bez ogłoszenia dane uznajemy za stare


def napis(b):
    t = b.split(b"\0", 1)[0].decode("utf-8", "ignore")
    return "".join(c for c in t if c.isprintable()).strip()


def rozbierz(pakiet):
    """Zwraca (nazwa nadawcy, słownik zmian) albo None, gdy to nie jest ogłoszenie modułu."""
    if len(pakiet) < NAGLOWEK.size:
        return None
    magic, wersja, typ, dlugosc, kto = NAGLOWEK.unpack_from(pakiet)
    dane = pakiet[NAGLOWEK.size:]
    kto = napis(kto)
    if magic != MAGIC or wersja not in WERSJE or dlugosc != len(dane) or not kto:
        return None
    if typ == S_OBECNY and len(dane) == OBECNY.size:
        rola, alarm, opis = OBECNY.unpack(dane)
        return kto, {"rola": ROLE.get(rola, "ekran"), "alarm": bool(alarm), "opis": napis(opis)}
    if typ == S_NAZWA and len(dane) == NAZWA.size:
        nazwa, opis, _, _ = NAZWA.unpack(dane)
        return kto, {"wlasna_nazwa": napis(nazwa), "wlasny_opis": napis(opis)}
    if typ == S_EKRAN and len(dane) == EKRAN.size:
        ile, co = EKRAN.unpack(dane)
        return kto, {"czujnikow": ile, "ekran": napis(co)}
    return None


class SiecModulow:
    def __init__(self):
        self.stan = {}   # ip -> dane z ogłoszeń
        self.blad = None

    def przyjmij(self, pakiet, ip, teraz=None):
        x = rozbierz(pakiet)
        if not x:
            return False
        teraz = teraz or time.time()
        if ip not in self.stan:
            if len(self.stan) >= NAJWIECEJ:
                stare = [k for k, v in self.stan.items() if teraz - v["kiedy"] > 600]
                if not stare:
                    return False
                for k in stare:
                    del self.stan[k]
            self.stan[ip] = {"nazwa": x[0], "kiedy": teraz}
        nowy = dict(self.stan[ip], nazwa=x[0], kiedy=teraz, **x[1])
        self.stan[ip] = nowy   # podmiana całości: czytający nie zobaczy połowy zmian
        return True

    def dla(self, ip, teraz=None):
        s = self.stan.get(ip)
        return s if s and (teraz or time.time()) - s["kiedy"] <= SWIEZE else None

    def sluchaj(self):
        while True:
            try:
                with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as g:
                    g.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                    g.bind(("", PORT))
                    self.blad = None
                    while True:
                        try:
                            pakiet, (ip, _) = g.recvfrom(2048)
                        except ConnectionResetError:   # Windows: poprzedni odbiorca zniknął
                            continue
                        self.przyjmij(pakiet, ip)
            except OSError as e:
                self.blad = str(e)
                time.sleep(30)
