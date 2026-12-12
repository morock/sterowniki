#!/usr/bin/env python3
"""Składa strony EspTool z szablonu i treści podstron.

Każda podstrona to plik w strona/strony/ zawierający tylko treść (bez nagłówka
i stopki). Wszystko poniżej linii <!-- SKRYPTY --> trafia na koniec strony.
Kolejność menu i tytuły są w liście STRONY poniżej.

Użycie: python3 strona/build.py [katalog_wyjściowy]   (domyślnie _site)
"""
import html
import pathlib
import shutil
import sys

KATALOG = pathlib.Path(__file__).resolve().parent
WYJSCIE = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "_site").resolve()

# plik, etykieta w menu, tytuł karty, opis dla wyszukiwarek
STRONY = [
    ("index.html", "Start", "EspTool – otwarte sterowniki do kotła i rekuperacji",
     "EspTool: otwarte sterowniki na ESP32-S3 z ekranem dotykowym. Monitoring kotła na "
     "ekogroszek i sterowanie rekuperacją. Obsługa z telefonu i Home Assistant."),
    ("kociol.html", "Kocioł", "Kocioł na ekogroszek – EspTool",
     "Monitoring kotła z zasobnikiem: spalanie, prognoza zasypu, popielnik, temperatury, pompa CO."),
    ("rekuperacja.html", "Rekuperacja", "Rekuperacja – EspTool",
     "Sterownik rekuperatora: sprawność odzysku ciepła, oblodzenie, biegi, harmonogram, auto boost."),
    ("sprzet.html", "Sprzęt", "Sprzęt i funkcje – EspTool",
     "Płytka JC3248W535 (ESP32-S3, ekran 3,5\"), złącza, czujniki i funkcje wspólne modułów."),
    ("instalacja.html", "Instalacja", "Instalacja z przeglądarki – EspTool",
     "Wgraj EspTool na płytkę prosto z przeglądarki, ustaw Wi-Fi i połącz z Home Assistant."),
    ("plany.html", "Plany", "Plany rozwoju – EspTool",
     "Co dalej w projekcie EspTool: przejściówka plug and play, raporty, alarmy, nowe sterowniki."),
    ("wesprzyj.html", "Wesprzyj", "Wesprzyj projekt – EspTool",
     "Jak pomóc w rozwoju darmowego projektu EspTool."),
]

szablon = (KATALOG / "szablon.html").read_text(encoding="utf-8")
WYJSCIE.mkdir(parents=True, exist_ok=True)

for i, (plik, etykieta, tytul, opis) in enumerate(STRONY):
    zrodlo = (KATALOG / "strony" / plik).read_text(encoding="utf-8")
    tresc, _, skrypty = zrodlo.partition("<!-- SKRYPTY -->")

    menu = []
    for p, e, *_ in STRONY[1:]:
        klasy = ["nav-cta"] if p == "wesprzyj.html" else []
        aktywna = ' aria-current="page"' if p == plik else ""
        if aktywna:
            klasy.append("active")
        k = f' class="{" ".join(klasy)}"' if klasy else ""
        menu.append(f'      <a href="{p}"{k}{aktywna}>{e}</a>')

    dalej = ""
    if 0 < i < len(STRONY) - 1:
        p, e, *_ = STRONY[i + 1]
        dalej = (f'<div class="wrap dalej"><a href="{p}">Dalej: <b>{e}</b> →</a></div>')

    strona = (szablon
              .replace("{{tytul}}", html.escape(tytul))
              .replace("{{opis}}", html.escape(opis))
              .replace("{{menu}}", "\n".join(menu))
              .replace("{{tresc}}", tresc.strip())
              .replace("{{dalej}}", dalej)
              .replace("{{skrypty}}", skrypty.strip()))
    (WYJSCIE / plik).write_text(strona, encoding="utf-8")

shutil.copy2(KATALOG / "style.css", WYJSCIE / "style.css")
print(f"Zapisano {len(STRONY)} stron do {WYJSCIE}")
