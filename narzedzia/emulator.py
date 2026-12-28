#!/usr/bin/env python3
"""Próbny start gotowego programu w emulatorze (QEMU Espressifa) przed publikacją.

    python3 narzedzia/emulator.py QEMU PLIK.factory.bin [log]

Bierze dokładnie ten plik, który pójdzie na stronę. Do pamięci ustawień wpisuje tylko znacznik "proba": program nie włącza
wtedy radia (emulator go nie ma) i po starcie sam przechodzi przez Pokaz. Kod wyjścia 1 = restart, awaria albo Pokaz
nie doszedł do końca. Nie sprawdza: Wi-Fi, dotyku, karty SD, czujników ani obrazu na prawdziwym ekranie.
"""
import os, re, struct, subprocess, sys, tempfile, time, zlib

NVS, ROZMIAR, LIMIT = 0x390000, 0x400000, 420
ZLE = re.compile(r"Guru Meditation|abort\(\)|assert failed|Backtrace:|Stack smashing|stack overflow|CORRUPT HEAP|SW_CPU_RESET|WDT_RESET|WDT_SYS|TG\dWDT")


def crc(b):
    return zlib.crc32(b, 0xFFFFFFFF) & 0xFFFFFFFF


def ustawienia(proba="1"):
    """Jedna strona NVS: kolaj_start/proba, a przy "en" także język ekranu kolaj_jez/jezyk (układ jak w strona/nvs.js)"""
    b = bytearray(b"\xff" * 4096)
    struct.pack_into("<II", b, 0, 0xFFFFFFFE, 0)
    b[8] = 0xFE
    struct.pack_into("<I", b, 28, crc(bytes(b[4:28])))

    def wpis(nr, ns, typ, ile, klucz, dane, tresc=b""):
        e = bytearray(struct.pack("<BBBB", ns, typ, ile, 0xFF) + b"\0" * 4 + klucz.encode().ljust(16, b"\0") + dane)
        struct.pack_into("<I", e, 4, crc(bytes(e[:4] + e[8:])))
        b[64 + nr * 32:64 + nr * 32 + 32] = e
        b[96 + nr * 32:96 + nr * 32 + len(tresc)] = tresc
        for i in range(nr, nr + ile):  # 2 bity na wpis: 11 pusty, 10 zapisany
            b[32 + i // 4] &= ~(1 << (i % 4 * 2))

    wpis(0, 0, 0x01, 1, "kolaj_start", b"\x01" + b"\xff" * 7)
    t = proba.encode() + b"\0"
    wpis(1, 1, 0x21, 2, "proba", struct.pack("<HHI", len(t), 0xFFFF, crc(t)), t)
    if proba == "en":
        wpis(3, 0, 0x01, 1, "kolaj_jez", b"\x02" + b"\xff" * 7)
        wpis(4, 2, 0x01, 1, "jezyk", b"\x01" + b"\xff" * 7)
    return b


def main():
    qemu, plik = sys.argv[1:3]
    log = sys.argv[3] if len(sys.argv) > 3 else tempfile.mktemp()
    f = open(plik, "rb").read()
    if len(f) > NVS:
        sys.exit("Plik zachodzi na ustawienia modułu")
    obraz = bytearray(b"\xff" * ROZMIAR)
    obraz[:len(f)] = f
    obraz[NVS:NVS + 4096] = ustawienia()
    with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as o:
        o.write(obraz)
    open(log, "wb").close()
    p = subprocess.Popen([qemu, "-display", "none", "-machine", "esp32", "-m", "4M", "-drive", f"file={o.name},if=mtd,format=raw", "-serial", f"file:{log}",
                          "-global", "driver=timer.esp32.timg,property=wdt_disable,value=true"], stdin=subprocess.DEVNULL)
    od, wynik, t = time.time(), None, ""
    try:
        while wynik is None:
            time.sleep(1)
            t = re.sub(r"\x1b\[[0-9;]*m", "", open(log, "rb").read().decode("utf-8", "replace"))
            k = re.search(r"Koniec: ekran (\d+) z (\d+)", t)
            if ZLE.search(t) or len(re.findall(r"rst:0x", t)) > 1:
                time.sleep(2)
                wynik = "AWARIA: program się zrestartował"
            elif k:
                wynik = "" if k[1] == k[2] else f"Pokaz przerwany na ekranie {k[1]} z {k[2]}"
            elif p.poll() is not None:
                wynik = f"Emulator zakończył się sam (kod {p.returncode})"
            elif time.time() - od > LIMIT:
                wynik = f"Przez {LIMIT} s Pokaz nie doszedł do końca"
    finally:
        p.kill()
        p.wait()
        os.unlink(o.name)
    if wynik:
        t = re.sub(r"\x1b\[[0-9;]*m", "", open(log, "rb").read().decode("utf-8", "replace"))
        print(t[-6000:])
        sys.exit(f"\nPROBA NIEUDANA. {wynik}")
    print(f"Emulator: start i cały Pokaz ({k[2]} ekranów) bez awarii, {time.time() - od:.0f} s")


if __name__ == "__main__":
    main()
