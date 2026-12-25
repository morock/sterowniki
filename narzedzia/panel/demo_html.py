#!/usr/bin/env python3
"""Pokaz portalu jako jeden plik HTML bez serwera (na stronę projektu):  python demo_html.py portal-demo.html"""
import json
import pathlib
import sys

import bociek_panel as p

JS = """<script>
// Pokaz bez serwera: te same odpowiedzi, które dałby portal, na zmyślonych modułach
{ const D = %s, start = Date.now() / 1000 - D.teraz;
  D.zdarzenia.forEach(z => z.kiedy += start); D.moduly.moduly.forEach(m => m.widziany += start); D.moduly.indeks_pobrano += start;
  const L = D.moduly.moduly, zdarzenie = (m, tekst) => D.zdarzenia.unshift({ kiedy: Date.now() / 1000, rodzaj: "wersja", nazwa: m.pokaz, tekst });
  window.DEMO = async (sciezka, tresc) => {
    const u = new URL(sciezka, "http://x");
    if (u.pathname === "/api/moduly") return structuredClone(D.moduly);
    if (u.pathname === "/api/zdarzenia") return { zdarzenia: D.zdarzenia };
    if (u.pathname === "/api/aktualizuj") {
      const m = L.find(x => x.host === u.searchParams.get("host"));
      m.mozna_aktualizowac = false; m.zadanie = { stan: "praca", opis: "Moduł pobiera i wgrywa program…" };
      setTimeout(() => { zdarzenie(m, "Program " + m.wersja + " → " + m.najnowsza); m.wersja = m.najnowsza; m.stan = "aktualne"; m.zadanie = { stan: "ok", opis: "Zaktualizowano." }; }, 6000);
    }
    const i = L.findIndex(x => x.klucz === tresc?.klucz);
    if (u.pathname === "/api/zapomnij") L.splice(i, 1);
    if (u.pathname === "/api/opis") { const { klucz, ...o } = tresc; L[i].opis = o; L[i].pokaz = o.nazwa || L[i].nazwa; }
    return { ok: true };
  }; }
</script>
"""


def main():
    p.ustawienia.update(demo=True, strona="", nazwy=())
    p.wczytaj_demo()
    dane = {"teraz": p.time.time(), "zdarzenia": p.pamiec.zdarzenia[::-1],
            "moduly": {"moduly": p.spis(), "indeks_pobrano": p.indeks["pobrano"], "indeks_blad": None, "siec_blad": None,
                       "wersja_panelu": p.WERSJA_PANELU, "strona": "", "haslo": False, "moze_zmieniac": True, "demo": True}}
    js = JS % json.dumps(dane, ensure_ascii=False).replace("<", "\\u003c")
    html = (p.KATALOG / "panel.html").read_text(encoding="utf-8")
    assert html.count("<script>") == 1
    zewn = '<script src="jezyk.js"></script>'
    assert html.count(zewn) == 1
    html = html.replace(zewn, "<script >\n" + (p.KATALOG / "jezyk.js").read_text(encoding="utf-8") + "</script>")
    pathlib.Path(sys.argv[1]).write_text(html.replace("<script>", js + "<script>"), encoding="utf-8")


if __name__ == "__main__":
    main()
