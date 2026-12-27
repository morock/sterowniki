#!/usr/bin/env python3
"""Odbiera trasy GPX z modułów Bociek w domowej sieci (moduł: Ustawienia -> Czujniki, bateria -> GPS -> Ustaw).

    python trasy_odbior.py [katalog]

Przy pierwszym uruchomieniu wymyśla kod i pokazuje go: ten kod wpisuje się na module. Trasy trafiają do
<katalog>/<nazwa modułu>/RRRR-MM-DD_GG-MM.gpx. Nie potrzebuje niczego poza Pythonem i nic nie wysyła do internetu.
Działa tylko w sieci lokalnej: portu 45029 nie wystawiać na zewnątrz.
"""
import hashlib, hmac, ipaddress, os, re, secrets, socket, sys, threading, time

PORT = 45029
MAKS = 20_000_000
ZNAKI = "abcdefghjkmnpqrstuvwxyz23456789"  # bez znaków, które łatwo pomylić


def podpis(kod, *czesci):
    m = hmac.new(kod.encode(), digestmod=hashlib.sha256)
    for c in czesci:
        m.update(c if isinstance(c, bytes) else c.encode())
    return m.hexdigest()


def wczytaj_kod(katalog):
    p = os.path.join(katalog, "kod.txt")
    try:
        k = open(p, encoding="utf-8").read().strip()
        if len(k) >= 6:
            return k
    except OSError:
        pass
    k = "".join(secrets.choice(ZNAKI) for _ in range(10))
    with open(p, "w", encoding="utf-8") as f:
        f.write(k + "\n")
    return k


def lokalny(ip):
    a = ipaddress.ip_address(ip)
    return a.is_private or a.is_loopback or a.is_link_local


def pytania(kod, port, stop):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("", port))
    s.settimeout(1)
    while not stop.is_set():
        try:
            d, a = s.recvfrom(200)
        except (TimeoutError, ConnectionResetError):  # drugi: Windows po odpowiedzi do zamkniętego portu
            continue
        m = re.fullmatch(rb"BOCIEK-TRASY\? ([0-9a-f]{32})", d)
        if m and lokalny(a[0]):
            s.sendto(f"BOCIEK-TRASY! {port} {podpis(kod, 'serwer', m[1])}".encode(), a)
    s.close()


def linia(f, maks):
    t = f.readline(maks)
    if not t.endswith(b"\n"):
        raise ValueError("urwane połączenie")
    return t


def odbierz(s, kod, katalog, uzyte):
    s.settimeout(20)
    f = s.makefile("rb")
    n = linia(f, 200)
    m = re.fullmatch(rb"TRASA ([0-9a-f]{32}) ([A-Za-z0-9_-]{1,24}) ([0-9][0-9_-]{5,30}\.gpx) ([0-9]{1,8})\n", n)
    if not m or int(m[4]) > MAKS:
        raise ValueError("zły nagłówek")
    dane = f.read(int(m[4]))
    stopka = linia(f, 70).strip().decode("ascii", "replace")
    if len(dane) != int(m[4]) or not hmac.compare_digest(stopka, podpis(kod, n, dane)):
        raise ValueError("zły podpis (inny kod?)")
    if m[1] in uzyte:
        raise ValueError("powtórzone połączenie")
    uzyte.add(m[1])
    d = os.path.join(katalog, m[2].decode())
    os.makedirs(d, exist_ok=True)
    cel = os.path.join(d, m[3].decode())
    if os.path.exists(cel) and open(cel, "rb").read() != dane:  # druga trasa o tej samej nazwie nie kasuje pierwszej
        cel = f"{cel[:-4]}_{int(time.time())}.gpx"
    with open(cel + ".tmp", "wb") as g:
        g.write(dane)
    os.replace(cel + ".tmp", cel)
    s.sendall(f"OK {podpis(kod, 'mam', stopka)}\n".encode())
    return cel, len(dane)


def uruchom(katalog, port=PORT, stop=None, pisz=print):
    stop = stop or threading.Event()
    os.makedirs(katalog, exist_ok=True)
    kod = wczytaj_kod(katalog)
    t = socket.socket()
    if os.name != "nt":
        t.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    t.bind(("", port))
    t.listen(4)
    t.settimeout(1)
    threading.Thread(target=pytania, args=(kod, port, stop), daemon=True).start()
    pisz(f"Kod do wpisania na module: {kod}\nTrasy trafią do: {os.path.abspath(katalog)}\nCzekam na moduły (Ctrl+C kończy).")
    uzyte = set()
    while not stop.is_set():
        try:
            s, a = t.accept()
        except TimeoutError:
            continue
        with s:
            if not lokalny(a[0]):
                continue
            try:
                cel, n = odbierz(s, kod, katalog, uzyte)
                pisz(f"{time.strftime('%d.%m %H:%M')}  {os.path.relpath(cel, katalog)}  ({n // 1024} kB)")
            except (OSError, ValueError) as e:
                pisz(f"{time.strftime('%d.%m %H:%M')}  odrzucone: {e}")
    t.close()


if __name__ == "__main__":
    try:
        uruchom(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "trasy"))
    except KeyboardInterrupt:
        pass
