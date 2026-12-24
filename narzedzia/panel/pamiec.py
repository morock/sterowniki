"""Pamięć panelu w pliku dane.json: znane moduły, własne nazwy i pokoje, zdarzenia, skrót hasła.

Plik zostaje na tym komputerze i nie trafia do repozytorium.
"""
import hashlib
import hmac
import json
import os
import pathlib
import secrets
import threading
import time

ZDARZEN = 500
POLA_OPISU = {"nazwa": 40, "pokoj": 40, "notatka": 300}
SKROT_KROKOW = 300_000


class Pamiec:
    def __init__(self, plik):
        self.plik = pathlib.Path(plik) if plik else None   # None = tylko w pamięci (tryb pokazowy, testy)
        self.blokada = threading.RLock()
        self.znane, self.opisy, self.zdarzenia, self.haslo, self.konto, self.powiadomienia = {}, {}, [], None, None, None
        self.brudne = False
        if self.plik and self.plik.exists():
            try:
                d = json.loads(self.plik.read_text(encoding="utf-8"))
                self.znane, self.opisy = d.get("znane", {}), d.get("opisy", {})
                self.zdarzenia, self.haslo, self.konto = d.get("zdarzenia", []), d.get("haslo"), d.get("konto")
                self.powiadomienia = d.get("powiadomienia")
            except (ValueError, AttributeError) as e:
                # hasła nie wolno zgubić po cichu: uszkodzony plik zostaje obok, a panel nie startuje
                raise SystemExit(f"Uszkodzony plik {self.plik}: {e}. Popraw go albo zmień mu nazwę.")

    def zapisz(self, zawsze=False):
        with self.blokada:
            if not self.plik or not (self.brudne or zawsze):
                return
            tresc = json.dumps({"znane": self.znane, "opisy": self.opisy, "zdarzenia": self.zdarzenia,
                                "haslo": self.haslo, "konto": self.konto, "powiadomienia": self.powiadomienia}, ensure_ascii=False, indent=1)
            tmp = self.plik.with_suffix(".tmp")
            tmp.write_text(tresc, encoding="utf-8")
            if os.name != "nt":
                os.chmod(tmp, 0o600)   # w środku jest klucz do serwera kont i adres webhooka
            os.replace(tmp, self.plik)
            self.brudne = False

    def zdarzenie(self, rodzaj, klucz, nazwa, tekst, kiedy=None):
        with self.blokada:
            self.zdarzenia.append({"kiedy": kiedy or time.time(), "rodzaj": rodzaj, "modul": klucz, "nazwa": nazwa, "tekst": tekst})
            del self.zdarzenia[:-ZDARZEN]
            self.brudne = True

    def opisz(self, klucz, pola):
        with self.blokada:
            o = {k: " ".join(str(pola.get(k) or "").split())[:n] for k, n in POLA_OPISU.items()}
            o = {k: v for k, v in o.items() if v}
            if o:
                self.opisy[klucz] = o
            else:
                self.opisy.pop(klucz, None)
            self.brudne = True

    def zapomnij(self, klucz):
        with self.blokada:
            self.znane.pop(klucz, None)
            self.opisy.pop(klucz, None)
            self.brudne = True

    # ---- hasło do zmian ----
    def ustaw_haslo(self, haslo):
        sol = secrets.token_bytes(16)
        with self.blokada:
            self.haslo = {"sol": sol.hex(), "skrot": self._skrot(haslo, sol)} if haslo else None
            self.zapisz(zawsze=True)

    def haslo_ok(self, haslo):
        if not self.haslo:
            return True
        return hmac.compare_digest(self._skrot(haslo, bytes.fromhex(self.haslo["sol"])), self.haslo["skrot"])

    @staticmethod
    def _skrot(haslo, sol):
        return hashlib.pbkdf2_hmac("sha256", haslo.encode("utf-8"), sol, SKROT_KROKOW).hex()


class Sesje:
    """Zalogowani (tylko w pamięci programu) i hamulec na zgadywanie hasła."""
    WAZNOSC = 30 * 86400

    def __init__(self):
        self.tokeny, self.proby = {}, {}
        self.blokada = threading.Lock()

    def zablokowany(self, ip, teraz=None):
        ile, kiedy = self.proby.get(ip, (0, 0))
        return ile >= 5 and (teraz or time.time()) - kiedy < 60

    def zle(self, ip, teraz=None):
        teraz = teraz or time.time()
        with self.blokada:
            ile, kiedy = self.proby.get(ip, (0, 0))
            self.proby[ip] = (ile + 1 if teraz - kiedy < 60 else 1, teraz)
            if len(self.proby) > 200:
                self.proby = {k: v for k, v in self.proby.items() if teraz - v[1] < 60}

    def nowa(self, ip):
        t = secrets.token_urlsafe(32)
        with self.blokada:
            self.proby.pop(ip, None)
            self.tokeny = {k: v for k, v in self.tokeny.items() if v > time.time()}
            self.tokeny[t] = time.time() + self.WAZNOSC
        return t

    def wazna(self, token):
        return self.tokeny.get(token or "", 0) > time.time()

    def usun(self, token):
        with self.blokada:
            self.tokeny.pop(token or "", None)
