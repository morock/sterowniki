"""Zrzuty ekranu z modulu 7" (800x480) przez Wi-Fi.
zrzut.py <plik yaml/secrets z kluczem API> <adres> <katalog> ekran[:okres[:slupek]] ...
"""
import asyncio, re, sys, zlib, struct, os
from aioesphomeapi import APIClient, LogLevel

t = open(sys.argv[1], encoding='utf8').read()
m = re.search(r'encryption: *\{?\s*key: *"([^"]+)"', t) or re.search(r'api\w*: *"([^"]{40,})"', t)
SZER, WYS, PAS = 800, 480, 8

def png(sciezka, piks):
    wiersze = b''.join(b'\0' + b''.join(bytes(((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31))
                       for c in piks[y * SZER:(y + 1) * SZER]) for y in range(WYS))
    k = lambda n, d: struct.pack('>I', len(d)) + n + d + struct.pack('>I', zlib.crc32(n + d))
    open(sciezka, 'wb').write(b'\x89PNG\r\n\x1a\n' + k(b'IHDR', struct.pack('>IIBBBBB', SZER, WYS, 8, 2, 0, 0, 0)) +
                              k(b'IDAT', zlib.compress(wiersze)) + k(b'IEND', b''))

async def main():
    c = APIClient(sys.argv[2], 6053, None, noise_psk=m.group(1))
    await c.connect(login=True)
    _, uslugi = await c.list_entities_services()
    u = {x.name: x for x in uslugi}
    obraz, ma, koniec = [0] * (SZER * WYS), bytearray(SZER * WYS), asyncio.Event()

    def log(w):
        x = re.sub(r'\x1b\[[0-9;]*m', '', w.message.decode(errors='replace'))
        z = re.search(r'\[zrzut:\d+\].*?: ([ZK]) (.*)', x)
        if not z:
            if re.search(r'\[[WE]\]|\[ekran|historia|pamiec|kociol|Karta', x): print(x)
            return
        if z[1] == 'K': return koniec.set()
        x1, y1, w_, i, d = z[2].split()
        x1, y1, w_, i = int(x1), int(y1), int(w_), int(i)
        for j in range(0, len(d) - 5, 6):
            kol, ile = int(d[j + 2:j + 4] + d[j:j + 2], 16), int(d[j + 4:j + 6], 16)
            for _ in range(ile):
                p = (y1 + i // w_) * SZER + x1 + i % w_
                if 0 <= p < len(obraz): obraz[p], ma[p] = kol, 1
                i += 1

    c.subscribe_logs(log, log_level=LogLevel.LOG_LEVEL_INFO)
    for co in sys.argv[4:]:
        a = [int(v) for v in co.split(':')]
        (await c.execute_service(u['ekran'], {'nr': a[0]})) if a[0]<90 else None
        await asyncio.sleep(2.5)
        if len(a) > 1:
            await c.execute_service(u['wykres'], {'okres': a[1], 'slupek': a[2] if len(a) > 2 else -1})
            await asyncio.sleep(0.5)
        if len(a) > 3:
            await c.execute_service(u['przewin'], {'y': a[3]})
            await asyncio.sleep(0.5)
        ma[:] = bytes(len(ma))
        for proba in range(8):  # brakujace pasy jeszcze raz (takze po zerwaniu polaczenia)
            for y in range(0, WYS, PAS):
                if all(ma[y * SZER:(y + PAS) * SZER]): continue
                koniec.clear()
                try:
                    await c.execute_service(u['zrzut'], {'y': y, 'wys': PAS})
                    await asyncio.wait_for(koniec.wait(), 3)
                except asyncio.TimeoutError: pass
                except Exception:
                    print('ponowne laczenie...')
                    await asyncio.sleep(3)
                    try:
                        await c.connect(login=True)
                        c.subscribe_logs(log, log_level=LogLevel.LOG_LEVEL_INFO)
                    except Exception: await asyncio.sleep(3)
        s = os.path.join(sys.argv[3], 'ekran_' + co.replace(':', '_') + '.png')
        png(s, obraz)
        print(s, 'brakuje pikseli:', ma.count(0))
    pass
    await asyncio.sleep(1)
    await c.disconnect()

asyncio.run(main())
