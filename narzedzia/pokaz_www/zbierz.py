#!/usr/bin/env python3
"""Zbiera prawdziwe ekrany programu do strony „Bociek w przeglądarce”.

    python3 narzedzia/pokaz_www/zbierz.py QEMU PLIK.factory.bin KATALOG_WYNIKU [en]

PLIK = moduł przenośny skompilowany z dodatkiem pokaz_www.yaml (opis w materialy/projekt.md). Skrypt dotyka po kolei
wszystkich klawiszy w emulatorze, zapisuje obraz każdego ekranu i dokąd prowadzi każdy klawisz. Klawisze, które coś
restartują, szukają sieci albo sięgają do sprzętu, omija.
"""
import collections, hashlib, json, os, re, select, socket, subprocess, sys, tempfile, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import emulator

OMIJAJ = re.compile(r"restart|awaryjn|recovery|uspij|sleep now|szukaj|search|scan|WPS|monitor|aktualiz|update|sprawdz|check|instaluj|install|polacz|connect|radio|wygas|screen off|blokad|zablokuj|lock|"
                    r"\bpokaz\b|\bdemo\b|kopia|backup|\btest|pomiar|zapisz|save|kasuj|delete|usun|zeruj|reset|jezyk|language|obroc|rotate|dalej|zaloguj", re.I)
MAKS, GLEBOKO, CZAS = 260, 6, float(os.environ.get("CZAS", 3000))


class Modul:
    def __init__(self, qemu, plik, jezyk):
        self.qemu, self.jezyk = qemu, jezyk
        f = open(plik, "rb").read()
        o = bytearray(b"\xff" * emulator.ROZMIAR)
        o[:len(f)] = f
        o[emulator.NVS:emulator.NVS + 4096] = emulator.ustawienia(jezyk)
        self.obraz = bytes(o)
        self.p = None
        self.starty = 0

    def start(self):
        self.stop()
        self.starty += 1
        self.kat = tempfile.mkdtemp()
        open(self.kat + "/f.bin", "wb").write(self.obraz)
        s = socket.socket()
        s.bind(("127.0.0.1", 0))
        s.listen(1)
        self.p = subprocess.Popen([self.qemu, "-display", "none", "-machine", "esp32", "-m", "4M", "-drive", f"file={self.kat}/f.bin,if=mtd,format=raw",
                                   "-serial", f"tcp:127.0.0.1:{s.getsockname()[1]}", "-global", "driver=timer.esp32.timg,property=wdt_disable,value=true"],
                                  stdin=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.s, _ = s.accept()
        s.close()
        self.b = b""
        self.czekaj(r"setup\(\) finished", 40)
        time.sleep(7)
        for _ in range(20):
            if self.podpis(3):
                break
        self.wyslij("G")
        ost, rowne = None, 0
        for _ in range(25):  # ekran główny jeszcze się układa: czekać, aż przez 2 s będzie taki sam
            time.sleep(0.4)
            b = self.podpis()
            rowne, ost = rowne + 1 if b == ost else 0, b
            if rowne >= 5:
                break

    def stop(self):
        if self.p:
            self.p.kill()
            self.p.wait()
            os.unlink(self.kat + "/f.bin")
            os.rmdir(self.kat)
            self.p = None

    def linie(self, ile):
        do = time.time() + ile
        while time.time() < do:
            if b"\n" in self.b:
                l, self.b = self.b.split(b"\n", 1)
                yield re.sub(r"\x1b\[[0-9;]*m", "", l.decode("utf-8", "replace")).rstrip("\r")
                continue
            if select.select([self.s], [], [], 0.2)[0]:
                d = self.s.recv(65536)
                if not d:
                    raise EOFError
                self.b += d

    def czekaj(self, wzor, ile):
        for l in self.linie(ile):
            m = re.search(wzor, l)
            if m:
                return m
            if emulator.ZLE.search(l):
                raise EOFError(l)
        return None

    def wyslij(self, t):
        self.s.sendall(t.encode() + b"\n")

    def podpis(self, ile=5):
        self.wyslij("H")
        m = self.czekaj(r"\[www:\d+\]: H (\d+) ([0-9a-f]{8})", ile)
        return m and (int(m[1]), m[2])

    def spokojny(self):
        """podpis, gdy ekran przestał się zmieniać; False = ciągle się rusza (gra)"""
        a = self.podpis()
        for _ in range(8):
            time.sleep(0.12)
            b = self.podpis()
            if a == b:
                return b, True
            a = b
        return a, False

    def krok(self, k):
        a = self.podpis()
        self.wyslij(k)
        time.sleep(0.3 if k[0] == "D" else 0.15)
        do = time.time() + 1.2  # wolny emulator: dotyk działa dopiero po chwili
        while k[0] != "G" and time.time() < do and self.podpis() == a:
            time.sleep(0.05)

    def klawisze(self):
        self.wyslij("K")
        w = []
        for l in self.linie(5):
            m = re.search(r"\]: K (\d+) (\d+) (\d+) (\d+) (\d)\|(.*)", l)
            if m:
                w.append(tuple(map(int, m.groups()[:5])) + (m[6],))
            m = re.search(r"\]: KONIEC (-?\d+) (-?\d+)", l)
            if m:
                return w, int(m[1]), int(m[2])
        return w, 0, 0

    def zdjecie(self):
        px = [0] * (320 * 240)
        for y in range(0, 240, 16):
            self.wyslij(f"Z {y}")
            for l in self.linie(8):
                m = re.search(r"\]: Z (\d+) (\d+) (\d+) (\d+) ([0-9A-F]+)", l)
                if m:
                    x, y0, w, i = map(int, m.groups()[:4])
                    for j in range(0, len(m[5]), 6):
                        c, n = int(m[5][j + 2:j + 4] + m[5][j:j + 2], 16), int(m[5][j + 4:j + 6], 16)
                        for _ in range(n):
                            px[(y0 + i // w) * 320 + x + i % w] = c
                            i += 1
                elif re.search(r"\]: K \d+$", l):
                    break
        from PIL import Image
        o = Image.new("RGB", (320, 240))
        o.putdata([((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31) for c in px])
        return o


def srodek(ks, i):
    """punkt klawisza, którego nic innego nie zasłania"""
    x1, y1, x2, y2 = ks[i][:4]
    for fx, fy in ((.5, .5), (.25, .5), (.75, .5), (.5, .25), (.5, .75), (.1, .1), (.9, .9), (.9, .1), (.1, .9)):
        x, y = int(x1 + (x2 - x1) * fx), int(y1 + (y2 - y1) * fy)
        if not any(k[0] <= x <= k[2] and k[1] <= y <= k[3] for k in ks[i + 1:]):
            return x, y
    return None


def main():
    qemu, plik, wynik = sys.argv[1:4]
    m = Modul(qemu, plik, sys.argv[4] if len(sys.argv) > 4 else "pl")
    os.makedirs(wynik, exist_ok=True)
    od, ekrany, obrazy, surowe = time.time(), {}, {}, {}
    m.start()

    ruchome = set()  # ekrany z licznikami (Info, sygnał Wi-Fi): poznawane po układzie, nie po treści

    def uklad(ks):
        return [k[:5] for k in ks]

    def ten_sam(p, ja):
        if p[1] == ja:
            return True
        if p[0] == ekrany[ja]["nr"] and uklad(m.klawisze()[0]) == uklad(ekrany[ja]["ks"]):
            ruchome.add(p[0])
            return True
        return False

    def znany(p):
        if p[1] in ekrany:
            return p[1]
        if p[0] in ruchome:
            u, o = m.klawisze(), m.zdjecie().tobytes()
            for k, e in ekrany.items():
                if e["nr"] == p[0] and (uklad(e["ks"]), e["gora"], e["dol"]) == (uklad(u[0]), u[1], u[2]):
                    # inny wybrany klawisz albo wykres to osobny ekran, a sam licznik nie (poniżej 2% punktów)
                    if sum(a != b for a, b in zip(o[::3], surowe[k][::3])) < 1500:
                        return k
        return None

    def idz(droga):
        m.krok("G")
        for k in droga:
            m.krok(k)
        return m.spokojny()

    def nowy(p, droga, zywy, rodzic):
        ks, gora, dol = m.klawisze()
        o = m.zdjecie()
        surowe[p[1]] = o.tobytes()
        o = o.quantize(64)
        h = hashlib.sha1(o.tobytes() + bytes(o.getpalette())).hexdigest()[:10]
        if h not in obrazy:
            obrazy[h] = o
            o.save(f"{wynik}/{h}.png", optimize=True)
        ekrany[p[1]] = dict(nr=p[0], obraz=h, droga=droga, zywy=zywy, rodzic=rodzic, gora=gora, dol=dol, ks=ks, cel={})

    def zapisz():
        ids = {k: n for n, k in enumerate(ekrany)}
        out = []
        for k, e in ekrany.items():
            pola = []
            for i, x in enumerate(e["ks"]):
                pola.append([*x[:4], ids.get(e["cel"].get(str(i)), -1), x[4] and x[5]])
            out.append(dict(o=e["obraz"], nr=e["nr"], r=ids.get(e["rodzic"], -1), g=ids.get(e["cel"].get("S -150"), -1), d=ids.get(e["cel"].get("S 150"), -1), k=pola))
        json.dump(out, open(wynik + "/ekrany.json", "w", encoding="utf-8"), ensure_ascii=False, separators=(",", ":"))

    p, _ = idz([])
    nowy(p, [], False, None)
    kolejka = collections.deque([p[1]])
    zepsute = collections.Counter()
    while kolejka and len(ekrany) < MAKS and time.time() - od < CZAS:
        ja = kolejka.popleft()
        e = ekrany[ja]
        ruchy = [f"S {n}" for n, x in ((150, e["dol"]), (-150, e["gora"])) if x > 4]
        for i, k in enumerate(e["ks"]):
            if k[4] == 1 and not OMIJAJ.search(k[5]) and srodek(e["ks"], i):
                ruchy.append(i)
        for r in ruchy:
            k = r if isinstance(r, str) else "D %d %d" % srodek(e["ks"], r)
            try:
                p, _ = idz(e["droga"])
                if not ten_sam(p, ja):  # wcześniejszy klawisz coś trwale zmienił: od nowa z czystą pamięcią
                    m.start()
                    p, _ = idz(e["droga"])
                    if not ten_sam(p, ja):
                        zepsute[ja] += 1
                        print("  nie da się wrócić:", e["nr"], e["droga"], "jest", p, "było", ja, flush=True)
                        if zepsute[ja] > 1:
                            break
                        continue
                m.krok(k)
                p, spokoj = m.spokojny()
                cel = znany(p)
                if not cel:
                    cel = p[1]
                    if not spokoj and p[0] == e["nr"]:
                        continue
                    nowy(p, e["droga"] + [k], not spokoj, ja)
                    # ten sam ekran po dotknięciu = przełącznik; jego klawiszy nie badamy, na stronie działają jak u rodzica
                    if spokoj and len(e["droga"]) + 1 < GLEBOKO and (p[0] != e["nr"] or p[0] == 0 or k[0] == "S" or not e["droga"]):
                        kolejka.append(p[1])
                e["cel"][str(r)] = cel
                if os.environ.get("GLOSNO"):
                    print(f"{time.time() - od:.0f} {e['nr']} {k} {e['ks'][r][5][:30] if isinstance(r, int) else ''} -> {p[0]} spokoj={spokoj} starty={m.starty}", flush=True)
            except (EOFError, OSError, TypeError) as x:
                print("  awaria po:", e["droga"], k, e["ks"][r][5] if isinstance(r, int) else "", repr(x)[:200], flush=True)
                m.start()
        print(f"{time.time() - od:.0f} s: ekran {e['nr']} głębokość {len(e['droga'])}, razem {len(ekrany)}, w kolejce {len(kolejka)}, starty {m.starty}", flush=True)
        zapisz()
    zapisz()
    m.stop()
    print("Gotowe:", len(ekrany), "ekranów,", len(obrazy), "obrazów")


if __name__ == "__main__":
    main()
