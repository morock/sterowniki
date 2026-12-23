#!/usr/bin/env python3
"""Kopia ustawień modułu Boćka przez jego panel WWW (także modułów bez ekranu i karty SD).

  python narzedzia/kopia_ustawien.py zapisz 192.168.1.113              -> kopia-192.168.1.113.json
  python narzedzia/kopia_ustawien.py porownaj kopia.json 192.168.1.113 -> co by się zmieniło
  python narzedzia/kopia_ustawien.py wgraj kopia.json 192.168.1.113    -> po wymianie płytki

Zapisuje tylko ustawienia (progi, kalibracje, wybór czujników). Nie rusza przekaźników, biegów,
pozycji serw ani haseł i kluczy: te trzeba wpisać ręcznie. Panel z hasłem: --haslo (zapyta).
Potrzebny tylko Python 3.
"""
import argparse, getpass, json, sys, time, urllib.error, urllib.parse, urllib.request

RODZAJE = ("number", "select", "switch", "text")
KONFIG = 1  # entity_category: 0 zwykłe, 1 ustawienie, 2 diagnostyka


def klient(adres, haslo):
    if not haslo:
        return urllib.request.build_opener()
    m = urllib.request.HTTPPasswordMgrWithDefaultRealm()
    m.add_password(None, f"http://{adres}/", "admin", haslo)
    return urllib.request.build_opener(urllib.request.HTTPDigestAuthHandler(m), urllib.request.HTTPBasicAuthHandler(m))


def odczytaj(k, adres):
    """Stany wszystkich encji ze strumienia /events (panel WWW dostaje je tak samo)."""
    encje, ost, koniec = {}, time.time(), time.time() + 40
    r = k.open(f"http://{adres}/events", timeout=5)
    try:
        while time.time() < koniec and time.time() - ost < 4:
            w = r.readline()
            if not w:
                break
            if not w.startswith(b"data:"):
                continue
            try:
                d = json.loads(w[5:])
            except ValueError:
                continue
            # pierwszy, pełny opis ma entity_category; późniejsze zmiany już nie
            if isinstance(d, dict) and "entity_category" in d and d.get("id") not in encje:
                encje[d["id"]] = d
                ost = time.time()
    except TimeoutError:
        pass
    finally:
        r.close()
    if not encje:
        sys.exit(f"{adres}: panel WWW nie podał żadnych danych")
    return encje


def ustawienia(encje):
    wynik, pominiete = {}, []
    for nr, d in sorted(encje.items()):
        rodzaj = nr.split("/", 1)[0]
        if rodzaj not in RODZAJE or d.get("entity_category") != KONFIG:
            continue
        if rodzaj == "text" and (d.get("state") == "********" or d.get("mode") in (1, "password")):
            pominiete.append(nr)
            continue
        w = d.get("value")
        if w is None or str(w).lower() == "nan":
            continue
        wynik[nr] = w
    return wynik, pominiete


def rowne(a, b):
    try:
        return abs(float(a) - float(b)) < 1e-4
    except (TypeError, ValueError):
        return a == b


def ustaw(k, adres, nr, w):
    rodzaj, nazwa = nr.split("/", 1)
    akcja, par = {"number": ("set", {"value": w}), "text": ("set", {"value": w}), "select": ("set", {"option": w}),
                  "switch": ("turn_on" if w else "turn_off", {})}[rodzaj]
    url = f"http://{adres}/{rodzaj}/{urllib.parse.quote(nazwa, safe='/')}/{akcja}"
    if par:
        url += "?" + urllib.parse.urlencode(par, quote_via=urllib.parse.quote)
    k.open(urllib.request.Request(url, data=b"", method="POST"), timeout=10).close()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("co", choices=("zapisz", "porownaj", "wgraj"))
    p.add_argument("args", nargs="+", metavar="plik/adres")
    p.add_argument("--haslo", action="store_true", help="panel WWW ma hasło")
    a = p.parse_args()
    if len(a.args) != (1 if a.co == "zapisz" else 2):
        p.error("zapisz ADRES  albo  porownaj/wgraj PLIK ADRES")
    adres = a.args[-1]
    k = klient(adres, getpass.getpass("Hasło panelu WWW: ") if a.haslo else None)
    try:
        teraz, haslowe = ustawienia(odczytaj(k, adres))
        if a.co == "zapisz":
            plik = f"kopia-{adres.replace(':', '_')}.json"
            with open(plik, "w", encoding="utf-8") as f:
                json.dump({"modul": adres, "kiedy": time.strftime("%Y-%m-%d %H:%M"), "ustawienia": teraz}, f, ensure_ascii=False, indent=1)
            print(f"{plik}: {len(teraz)} ustawień")
            for h in haslowe:
                print(f"  bez hasła/klucza: {h}")
            return
        with open(a.args[0], encoding="utf-8") as f:
            kopia = json.load(f)["ustawienia"]
        brak = [n for n in kopia if n not in teraz]
        zmiany = [n for n in kopia if n in teraz and not rowne(kopia[n], teraz[n])]
        for n in zmiany:
            print(f"  {n}: {teraz[n]} -> {kopia[n]}")
            if a.co == "wgraj":
                ustaw(k, adres, n, kopia[n])
                time.sleep(0.2)
        for n in brak:
            print(f"  tego modułu nie dotyczy: {n}")
        if a.co == "porownaj" or not zmiany:
            print(f"różnic: {len(zmiany)}, pominiętych: {len(brak)}")
            return
        time.sleep(12)  # część ustawień moduł pokazuje i zapisuje po 10 s
        po, _ = ustawienia(odczytaj(k, adres))
        zle = [n for n in zmiany if not rowne(kopia[n], po.get(n))]
        print(f"wgrane: {len(zmiany) - len(zle)} z {len(zmiany)}")
        for n in zle:
            print(f"  NIE przyjęte: {n} (jest {po.get(n)})")
        sys.exit(1 if zle else 0)
    except urllib.error.HTTPError as e:
        sys.exit("Panel prosi o hasło: dodaj --haslo" if e.code == 401 and not a.haslo else f"{adres}: błąd {e.code}")
    except OSError as e:
        sys.exit(f"{adres}: brak połączenia ({e})")


if __name__ == "__main__":
    main()
