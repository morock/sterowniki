"""Wspólne dla skryptów płytek: zamiana kawałka programu, która nie zważa na TL("...") z jezyk.h.

Skrypty mają wpisany kod bez TL(). Napis, który w programie stoi w TL(), zostaje w nim także po zamianie.
"""
import re

NAPIS = r'"(?:[^"\\\n]|\\.)*"'


def _owin(m, nowe):
    byly = set(re.findall(rf"TL\(({NAPIS})\)", m[0]))
    return re.sub(rf"(?<!TL\(){NAPIS}", lambda n: f"TL({n[0]})" if n[0] in byly else n[0], nowe)


def zamien(tekst, stare, nowe, ile):
    """Tekst po zamianie i liczba znalezionych miejsc."""
    n = tekst.count(stare)
    if n == ile or "TL(" not in tekst:
        return tekst.replace(stare, nowe), n
    czesci, kon = [], 0
    for m in re.finditer(NAPIS, stare):
        czesci += [re.escape(stare[kon:m.start()]), rf"(?:TL\({re.escape(m[0])}\)|{re.escape(m[0])})"]
        kon = m.end()
    wzor = re.compile("".join(czesci) + re.escape(stare[kon:]))
    n = len(wzor.findall(tekst))
    return wzor.sub(lambda m: _owin(m, nowe), tekst), n
