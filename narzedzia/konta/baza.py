"""Baza serwera kont (SQLite): konta, domy, moduły, zgłoszenia i statystyki.

Zasady (materialy/portal.md): żadnych haseł, adresów IP, nazw Wi-Fi ani historii temperatur. Linki, sesje i klucze domów
są w bazie tylko jako skróty, więc sam plik bazy nie pozwala się zalogować.
"""
import hashlib
import json
import re
import secrets
import sqlite3
import threading
import time

DZIEN = 86400
LINK_S, SESJA_S, KOD_S = 15 * 60, 30 * DZIEN, 15 * 60
AKTYWNY_S = 2 * DZIEN      # moduł liczy się jako pracujący, gdy był widziany w ciągu 2 dni
ANONIM_S = 90 * DZIEN      # tyle żyje anonimowy dom, który przestał się zgłaszać
DOMOW_NA_KONTO, MODULOW_W_DOMU = 5, 100
LITERY = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"   # bez znaków, które łatwo pomylić

SCHEMAT = """
create table if not exists konta(id integer primary key, email text unique not null, admin int not null default 0,
  blokada int not null default 0, utworzone int not null, ostatnio int);
create table if not exists linki(skrot text primary key, konto int not null references konta on delete cascade, wygasa int not null);
create table if not exists sesje(skrot text primary key, konto int not null references konta on delete cascade, wygasa int not null);
create table if not exists domy(id integer primary key, konto int references konta on delete cascade, anonim int not null, nazwa text not null default '',
  klucz text unique not null, kod text unique, kod_wygasa int, utworzony int not null, ostatnio int, wersja text);
create table if not exists moduly(dom int not null references domy on delete cascade, nr text not null, nazwa text, plytka text, program text,
  wersja text, online int not null, ostrzezenie int not null, widziany int not null, primary key(dom, nr));
create table if not exists prosby(dom int not null references domy on delete cascade, nr text not null, kiedy int not null, primary key(dom, nr));
create table if not exists zgloszenia(id integer primary key, konto int not null references konta on delete cascade, kiedy int not null,
  temat text not null, tresc text not null, odpowiedz text not null default '', zamkniete int not null default 0);
create table if not exists dziennik(id integer primary key, kiedy int not null, kto text not null, co text not null);
create table if not exists dni(dzien text primary key, moduly int not null, domy int not null, konta int not null);
"""


# kolumny dołożone po 0.1.0: starsza baza dostaje je przy starcie
NOWE_KOLUMNY = (("domy", "aktualizacje", "int not null default 0"), ("moduly", "nowsza", "text not null default ''"),
                ("moduly", "mozna", "int not null default 0"), ("moduly", "zadanie", "text not null default ''"))
PROSBA_S = 15 * 60         # niedoręczona prośba o aktualizację przepada


class Blad(Exception):
    def __init__(self, tekst, kod=400):
        super().__init__(tekst)
        self.kod = kod


def skrot(t):
    return hashlib.sha256(str(t).encode()).hexdigest()


def tekst(t, ile, wiersze=False):
    """Zwykły tekst od obcych: bez znaków sterujących i nie dłuższy niż ile."""
    t = str(t if t is not None else "")
    t = re.sub(r"[^\S\n]+" if wiersze else r"\s+", " ", t)
    return "".join(z for z in t if z == "\n" or z.isprintable()).strip()[:ile]


def popraw_email(e):
    e = str(e or "").strip().lower()
    if len(e) > 120 or not re.fullmatch(r"[^\s@<>\",;:]+@[^\s@<>\",;:]+\.[^\s@<>\",;:.]{2,}", e):
        raise Blad("To nie wygląda na adres e-mail.")
    return e


class Baza:
    def __init__(self, plik=":memory:"):
        self.b = threading.RLock()
        self.db = sqlite3.connect(plik, check_same_thread=False, isolation_level=None)
        self.db.row_factory = sqlite3.Row
        self.db.execute("pragma foreign_keys=on")
        self.db.execute("pragma journal_mode=wal")
        self.db.execute("pragma secure_delete=on")   # usunięte konto znika też z wnętrza pliku
        self.db.executescript(SCHEMAT)
        for tab, kol, typ in NOWE_KOLUMNY:
            if kol not in [x["name"] for x in self.q(f"pragma table_info({tab})")]:
                self.db.execute(f"alter table {tab} add column {kol} {typ}")

    def q(self, sql, *a):
        with self.b:
            return [dict(x) for x in self.db.execute(sql, a).fetchall()]

    def jeden(self, sql, *a):
        w = self.q(sql, *a)
        return w[0] if w else None

    def zmien(self, sql, *a):
        with self.b:
            return self.db.execute(sql, a).rowcount

    def razem(self):
        """with baza.razem(): kilka zmian albo żadna."""
        return _Razem(self)

    def zapisz_w_dzienniku(self, kto, co):
        self.zmien("insert into dziennik(kiedy, kto, co) values(?,?,?)", int(time.time()), kto, co)
        self.zmien("delete from dziennik where id <= (select max(id) from dziennik) - 1000")

    # ---- konta i logowanie ----
    def konto(self, email, admin=False):
        email = popraw_email(email)
        self.zmien("insert or ignore into konta(email, admin, utworzone) values(?,?,?)", email, int(admin), int(time.time()))
        return self.jeden("select * from konta where email=?", email)

    def nowy_link(self, konto):
        t = secrets.token_urlsafe(32)
        with self.razem():
            self.zmien("delete from linki where konto=?", konto)   # ważny jest tylko ostatni
            self.zmien("insert into linki values(?,?,?)", skrot(t), konto, int(time.time()) + LINK_S)
        return t

    def zaloguj(self, link):
        """Link działa raz. Oddaje znak sesji."""
        teraz = int(time.time())
        with self.razem():
            k = self.jeden("select k.* from linki l join konta k on k.id=l.konto where l.skrot=? and l.wygasa>? and not k.blokada", skrot(link), teraz)
            if not k:
                raise Blad("Ten link już nie działa. Poproś o nowy.", 401)
            self.zmien("delete from linki where konto=?", k["id"])
            t = secrets.token_urlsafe(32)
            self.zmien("insert into sesje values(?,?,?)", skrot(t), k["id"], teraz + SESJA_S)
            self.zmien("update konta set ostatnio=? where id=?", teraz, k["id"])
        return t

    def kto(self, sesja):
        return self.jeden("select k.* from sesje s join konta k on k.id=s.konto where s.skrot=? and s.wygasa>? and not k.blokada",
                          skrot(sesja), int(time.time())) if sesja else None

    def wyloguj(self, sesja, konto, wszedzie=False):
        if wszedzie:
            self.zmien("delete from sesje where konto=?", konto)
        else:
            self.zmien("delete from sesje where skrot=?", skrot(sesja))

    def usun_konto(self, konto):
        with self.razem():
            k = self.jeden("select * from konta where id=?", konto)
            if not k:
                raise Blad("Nie ma takiego konta.", 404)
            if k["admin"] and self.jeden("select count(*) n from konta where admin and not blokada")["n"] < 2:
                raise Blad("To ostatni administrator. Najpierw dodaj drugiego.", 409)
            self.zmien("delete from konta where id=?", konto)
            self.zmien("delete from dziennik where instr(co, ?) or kto=?", k["email"], k["email"])   # adres nie zostaje nigdzie

    def zablokuj(self, konto, wl):
        with self.razem():
            k = self.jeden("select * from konta where id=?", konto)
            if not k:
                raise Blad("Nie ma takiego konta.", 404)
            if k["admin"]:
                raise Blad("Konta administratora nie można zablokować.", 409)
            self.zmien("update konta set blokada=? where id=?", int(wl), konto)
            if wl:
                for t in ("sesje", "linki"):
                    self.zmien(f"delete from {t} where konto=?", konto)
        return k

    # ---- domy ----
    def nowy_dom(self, anonim):
        """Portal domowy zgłasza się pierwszy raz. Klucz zna tylko on, kod wpisze właściciel po zalogowaniu."""
        klucz, teraz = secrets.token_urlsafe(32), int(time.time())
        kod = None if anonim else "".join(secrets.choice(LITERY) for _ in range(8))
        self.zmien("insert into domy(anonim, klucz, kod, kod_wygasa, utworzony) values(?,?,?,?,?)", int(bool(anonim)), skrot(klucz),
                   skrot(kod) if kod else None, teraz + KOD_S if kod else None, teraz)
        return {"klucz": klucz, "kod": kod and kod[:4] + "-" + kod[4:], "wazny_s": KOD_S if kod else None}

    def polacz(self, konto, kod, nazwa):
        kod = re.sub(r"[^A-Z0-9]", "", str(kod or "").upper())
        with self.razem():
            if self.jeden("select count(*) n from domy where konto=?", konto)["n"] >= DOMOW_NA_KONTO:
                raise Blad(f"Na jednym koncie może być najwyżej {DOMOW_NA_KONTO} domów.", 409)
            d = self.jeden("select id from domy where kod=? and kod_wygasa>? and konto is null", skrot(kod), int(time.time()))
            if not d:
                raise Blad("Zły albo stary kod. Pokaż w portalu domowym nowy.", 404)
            self.zmien("update domy set konto=?, kod=null, kod_wygasa=null, nazwa=? where id=?", konto, tekst(nazwa, 40) or "Dom", d["id"])

    def dom(self, klucz):
        d = self.jeden("select * from domy where klucz=?", skrot(klucz)) if klucz else None
        if not d:
            raise Blad("Nieznany dom. Połącz portal z kontem od nowa.", 401)
        return d

    def raport(self, klucz, dane):
        """Spis modułów z portalu domowego. Zapisujemy wyłącznie pola wymienione niżej, reszta przepada."""
        d, teraz = self.dom(klucz), int(time.time())
        if not d["anonim"] and not d["konto"]:
            return {"polaczony": False}
        lista = dane.get("moduly")
        if not isinstance(lista, list) or len(lista) > MODULOW_W_DOMU:
            raise Blad("Zły spis modułów.")
        zgoda = not d["anonim"] and dane.get("aktualizacje") is True
        with self.razem():
            nry = set()
            for m in lista:
                nr = m.get("nr") if isinstance(m, dict) else None
                if not isinstance(nr, str) or not re.fullmatch(r"[0-9a-f]{16}", nr):
                    raise Blad("Zły numer modułu.")
                nry.add(nr)
                self.zmien("insert or replace into moduly(dom, nr, nazwa, plytka, program, wersja, online, ostrzezenie, widziany, nowsza, mozna, zadanie) "
                           "values(?,?,?,?,?,?,?,?,?,?,?,?)", d["id"], nr, None if d["anonim"] else tekst(m.get("nazwa"), 40),
                           tekst(m.get("plytka"), 40), tekst(m.get("program"), 40), tekst(m.get("wersja"), 24), int(bool(m.get("online"))),
                           0 if d["anonim"] else int(bool(m.get("ostrzezenie"))), teraz, "" if d["anonim"] else tekst(m.get("nowsza"), 24),
                           int(zgoda and m.get("mozna") is True), m.get("zadanie") if not d["anonim"] and m.get("zadanie") in ("praca", "ok", "blad") else "")
            for x in self.q("select nr from moduly where dom=?", d["id"]):
                if x["nr"] not in nry:
                    self.zmien("delete from moduly where dom=? and nr=?", d["id"], x["nr"])
            self.zmien("update domy set ostatnio=?, wersja=?, aktualizacje=? where id=?", teraz, tekst(dane.get("portal"), 24), int(zgoda), d["id"])
            # prośby właściciela: same numery modułów, każda oddana raz. Co i skąd wgrać, wie tylko portal domowy
            nrs = [x["nr"] for x in self.q("select p.nr from prosby p join moduly m on m.dom=p.dom and m.nr=p.nr where p.dom=? and p.kiedy>? and m.mozna", d["id"], teraz - PROSBA_S)]
            self.zmien("delete from prosby where dom=?", d["id"])
            for nr in nrs:
                self.zmien("update moduly set zadanie='przekazane' where dom=? and nr=?", d["id"], nr)
        return {"polaczony": True, "aktualizuj": nrs} if zgoda else {"polaczony": True}

    def popros(self, konto, dom, nr):
        """Właściciel prosi o aktualizację swojego modułu. Dom odbierze to przy następnym meldunku."""
        with self.razem():
            m = self.jeden("select m.* from moduly m join domy d on d.id=m.dom where d.id=? and d.konto=? and d.aktualizacje and m.nr=?", dom, konto, str(nr))
            if not m or not m["mozna"] or not m["online"] or m["zadanie"] in ("praca", "przekazane"):
                raise Blad("Tego modułu nie można teraz zaktualizować z konta.", 409)
            self.zmien("insert or replace into prosby values(?,?,?)", dom, m["nr"], int(time.time()))

    def usun_dom(self, dom, konto):
        if not self.zmien("delete from domy where id=? and konto=?", dom, konto):
            raise Blad("Nie ma takiego domu.", 404)

    def rozlacz(self, klucz):
        self.zmien("delete from domy where id=?", self.dom(klucz)["id"])

    # ---- to, co widzi użytkownik ----
    def moje(self, konto):
        domy = self.q("select id, nazwa, ostatnio, wersja, aktualizacje from domy where konto=? order by nazwa", konto)
        for d in domy:
            d["moduly"] = self.q("select m.nr, nazwa, plytka, program, wersja, online, ostrzezenie, widziany, nowsza, mozna, "
                                 "case when p.nr is null then zadanie else 'czeka' end zadanie from moduly m left join prosby p on p.dom=m.dom and p.nr=m.nr and p.kiedy>? "
                                 "where m.dom=? order by nazwa collate nocase", int(time.time()) - PROSBA_S, d["id"])
        return {"domy": domy, "zgloszenia": self.q("select id, kiedy, temat, tresc, odpowiedz, zamkniete from zgloszenia where konto=? order by id desc limit 50", konto)}

    def zglos(self, konto, temat, tresc):
        temat, tresc = tekst(temat, 80), tekst(tresc, 2000, True)
        if not temat or not tresc:
            raise Blad("Wpisz temat i opis.")
        if self.jeden("select count(*) n from zgloszenia where konto=? and kiedy>?", konto, int(time.time()) - DZIEN)["n"] >= 10:
            raise Blad("Najwyżej 10 zgłoszeń dziennie.", 429)
        self.zmien("insert into zgloszenia(konto, kiedy, temat, tresc) values(?,?,?,?)", konto, int(time.time()), temat, tresc)

    # ---- to, co widzi administrator: liczby, bez nazw modułów i domów ----
    def statystyki(self):
        od = int(time.time()) - AKTYWNY_S
        ile = lambda pole: self.q(f"select coalesce(nullif({pole},''),'nie wiadomo') nazwa, count(*) ile from moduly where widziany>? group by 1 order by 2 desc, 1", od)
        return {
            "konta": self.jeden("select count(*) n from konta")["n"],
            "domy": self.jeden("select count(*) n from domy where ostatnio>? and not anonim", od)["n"],
            "anonimowe": self.jeden("select count(*) n from domy where ostatnio>? and anonim", od)["n"],
            "moduly": self.jeden("select count(*) n from moduly where widziany>?", od)["n"],
            "online": self.jeden("select count(*) n from moduly where widziany>? and online", int(time.time()) - 3600)["n"],
            "wersje": self.q("select coalesce(nullif(program,''),'nie wiadomo') program, coalesce(nullif(wersja,''),'?') wersja, count(*) ile "
                             "from moduly where widziany>? group by 1,2 order by 1, 3 desc", od),
            "plytki": ile("plytka"), "programy": ile("program"),
            "dni": self.q("select * from (select * from dni order by dzien desc limit 90) order by dzien"),
        }

    def lista_kont(self):
        return self.q("""select k.id, k.email, k.admin, k.blokada, k.utworzone, k.ostatnio, count(distinct d.id) domy, count(m.nr) moduly
            from konta k left join domy d on d.konto=k.id left join moduly m on m.dom=d.id group by k.id order by k.email""")

    def lista_zgloszen(self):
        return self.q("select z.*, k.email from zgloszenia z join konta k on k.id=z.konto order by z.zamkniete, z.id desc limit 200")

    def odpowiedz(self, nr, tresc, zamknij):
        if not self.zmien("update zgloszenia set odpowiedz=?, zamkniete=? where id=?", tekst(tresc, 2000, True), int(bool(zamknij)), nr):
            raise Blad("Nie ma takiego zgłoszenia.", 404)

    # ---- porządki, co godzinę ----
    def porzadki(self):
        teraz = int(time.time())
        with self.razem():
            self.zmien("delete from linki where wygasa<?", teraz)
            self.zmien("delete from sesje where wygasa<?", teraz)
            self.zmien("delete from domy where konto is null and not anonim and kod_wygasa<?", teraz)
            self.zmien("delete from domy where anonim and coalesce(ostatnio, utworzony)<?", teraz - ANONIM_S)
            s = self.statystyki()
            self.zmien("insert or replace into dni values(?,?,?,?)", time.strftime("%Y-%m-%d"), s["moduly"], s["domy"] + s["anonimowe"], s["konta"])

    def wszystko_o(self, konto):
        """Kopia danych użytkownika (RODO)."""
        k = self.jeden("select email, utworzone, ostatnio from konta where id=?", konto)
        return json.dumps({"konto": k, **self.moje(konto)}, ensure_ascii=False, indent=1)


class _Razem:
    def __init__(self, baza):
        self.baza = baza

    def __enter__(self):
        self.baza.b.acquire()
        self.zewn = not self.baza.db.in_transaction
        try:
            if self.zewn:
                self.baza.db.execute("begin immediate")
        except BaseException:
            self.baza.b.release()
            raise

    def __exit__(self, typ, *_):
        try:
            if self.zewn:
                self.baza.db.execute("rollback" if typ else "commit")
        finally:
            self.baza.b.release()
