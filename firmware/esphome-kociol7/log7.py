"""Log modułu przez Wi-Fi (API): log7.py <secrets.yaml> <adres> [sekundy] [wzorzec]"""
import asyncio, re, sys
from aioesphomeapi import APIClient, LogLevel, ReconnectLogic
t = open(sys.argv[1], encoding='utf8').read()
m = re.search(r'encryption: *\{?\s*key: *"([^"]+)"', t) or re.search(r'api\w*: *"([^"]{40,})"', t)
SEK = int(sys.argv[3]) if len(sys.argv) > 3 else 40
WZ = re.compile(sys.argv[4]) if len(sys.argv) > 4 else None
async def main():
    c = APIClient(sys.argv[2], 6053, None, noise_psk=m.group(1))
    def log(w):
        x = re.sub(r'\x1b\[[0-9;]*m', '', w.message.decode(errors='replace'))
        if '[zrzut' in x: return
        if WZ is None or WZ.search(x): print(x[:220], flush=True)
    koniec = asyncio.get_event_loop().time() + SEK
    while asyncio.get_event_loop().time() < koniec:
        try:
            await c.connect(login=True)
            print('-- polaczono', flush=True)
            c.subscribe_logs(log, log_level=LogLevel.LOG_LEVEL_DEBUG, dump_config=False)
            while asyncio.get_event_loop().time() < koniec and c._connection:
                await asyncio.sleep(0.5)
            print('-- rozlaczono', flush=True)
        except Exception as e:
            print('-- blad:', type(e).__name__, str(e)[:100], flush=True)
            await asyncio.sleep(2)
    try: await c.disconnect()
    except Exception: pass
asyncio.run(main())
