#!/usr/bin/env python3
"""Składa stronę Bociek (PL + EN) z szablonu i treści podstron.

Treść podstron: strona/strony/<język>/<klucz>.html (bez nagłówka i stopki).
Wszystko poniżej linii <!-- SKRYPTY --> trafia na koniec strony.
W treści można użyć {{root}} – ścieżka do katalogu głównego strony
(np. {{root}}firmware/manifest.json) – i {{link:klucz}} – adres innej podstrony
w tym samym języku.

Polski jest w katalogu głównym, angielski w /en/.
Użycie: python3 strona/build.py [katalog_wyjściowy]   (domyślnie _site)
"""
import html
import pathlib
import re
import shutil
import sys

KATALOG = pathlib.Path(__file__).resolve().parent

# Licznik odwiedzin GoatCounter (bez ciasteczek, nie zbiera danych osobowych).
# Wpisz nazwę konta z goatcounter.com (np. "bociek" dla bociek.goatcounter.com).
# Puste = licznik wyłączony.
LICZNIK = ""
WYJSCIE = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "_site").resolve()

# klucz: (plik PL, plik EN)
PLIKI = {
    "start": ("index.html", "index.html"),
    "plytki": ("plytki.html", "boards.html"),
    "aplikacje": ("aplikacje.html", "apps.html"),
    "pogodynka": ("pogodynka.html", "weather.html"),
    "rekuperacja": ("rekuperacja.html", "ventilation.html"),
    "kociol": ("kociol.html", "boiler.html"),
    "instalacja": ("instalacja.html", "install.html"),
    "plany": ("plany.html", "roadmap.html"),
    "wesprzyj": ("wesprzyj.html", "support.html"),
}

# pozycje menu (klucz, który zostaje podświetlony też dla podstron)
MENU = ["plytki", "aplikacje", "instalacja", "plany", "wesprzyj"]
NADRZEDNA = {"pogodynka": "aplikacje", "rekuperacja": "aplikacje", "kociol": "aplikacje"}
# przycisk „Dalej” na dole strony
DALEJ = {
    "plytki": "aplikacje", "aplikacje": "instalacja", "pogodynka": "rekuperacja",
    "rekuperacja": "kociol", "kociol": "instalacja", "instalacja": "plany", "plany": "wesprzyj",
}
# stare adresy -> nowe (tylko PL, strona była wcześniej tylko po polsku)
PRZEKIEROWANIA = {"sprzet.html": "plytki.html"}

JEZYKI = {
    "pl": {
        "root": "",
        "menu": {"plytki": "Płytki", "aplikacje": "Aplikacje", "instalacja": "Instalacja",
                 "plany": "Plany", "wesprzyj": "Wesprzyj", "start": "Start",
                 "pogodynka": "Pogodynka", "rekuperacja": "Rekuperacja", "kociol": "Kocioł"},
        "tytuly": {
            "start": ("Bociek – otwarte sterowniki dla domu na ESP32",
                      "Bociek: darmowe, otwarte oprogramowanie na moduły ESP32 i ESP8266. Pogodynka, "
                      "rekuperacja, kocioł na ekogroszek. Instalacja z przeglądarki, Home Assistant."),
            "plytki": ("Płytki – Bociek", "Na jakich płytkach działa Bociek: ESP32, ESP8266, ekrany 2,8\" i 3,5\"."),
            "aplikacje": ("Aplikacje – Bociek", "Pogodynka, rekuperacja i kocioł: co potrafi każda aplikacja Bociek."),
            "pogodynka": ("Pogodynka – Bociek", "Temperatura i wilgotność w domu i na zewnątrz, trendy, wykresy, punkt rosy."),
            "rekuperacja": ("Rekuperacja – Bociek", "Sterownik rekuperatora: sprawność odzysku ciepła, oblodzenie, biegi, harmonogram."),
            "kociol": ("Kocioł na ekogroszek – Bociek", "Monitoring kotła z zasobnikiem: spalanie, prognoza zasypu, popielnik, temperatury."),
            "instalacja": ("Instalacja z przeglądarki – Bociek", "Wgraj Boćka na płytkę prosto z przeglądarki i ustaw Wi-Fi."),
            "plany": ("Plany rozwoju – Bociek", "Co dalej w projekcie Bociek."),
            "wesprzyj": ("Wesprzyj projekt – Bociek", "Jak pomóc w rozwoju darmowego projektu Bociek."),
        },
        "dalej": "Dalej",
        "motyw": "Motyw strony",
        "motywy": {"zielony": "Zielony", "czarny": "Czarny", "turkusowy": "Turkusowy", "mietowy": "Miętowy"},
        "inny_jezyk": ("en", "EN", "English"),
        "stopka": "projekt otwarty na licencji GPL-3.0",
        "zastrzezenie": "Oprogramowanie jest dostarczane bez gwarancji. Sterownik kotła tylko monitoruje "
                        "jego pracę i nie zastępuje fabrycznej automatyki ani zabezpieczeń.",
    },
    "en": {
        "root": "../",
        "menu": {"plytki": "Boards", "aplikacje": "Apps", "instalacja": "Install",
                 "plany": "Roadmap", "wesprzyj": "Support", "start": "Home",
                 "pogodynka": "Weather station", "rekuperacja": "Ventilation", "kociol": "Boiler"},
        "tytuly": {
            "start": ("Bociek – open-source home controllers for ESP32",
                      "Bociek: free, open-source firmware for ESP32 and ESP8266 modules. Weather station, "
                      "heat recovery ventilation, coal boiler monitor. Install from your browser, Home Assistant ready."),
            "plytki": ("Boards – Bociek", "Boards supported by Bociek: ESP32, ESP8266, 2.8\" and 3.5\" displays."),
            "aplikacje": ("Apps – Bociek", "Weather station, ventilation and boiler: what each Bociek app does."),
            "pogodynka": ("Weather station – Bociek", "Indoor and outdoor temperature and humidity, trends, charts, dew point."),
            "rekuperacja": ("Ventilation – Bociek", "Heat recovery ventilation controller: efficiency, frost detection, fan speeds, schedule."),
            "kociol": ("Coal boiler monitor – Bociek", "Monitor for a pellet/coal boiler with a hopper: consumption, refill forecast, ash pan, temperatures."),
            "instalacja": ("Install from your browser – Bociek", "Flash Bociek to your board straight from the browser and set up Wi-Fi."),
            "plany": ("Roadmap – Bociek", "What is next for Bociek."),
            "wesprzyj": ("Support the project – Bociek", "How to help the free Bociek project grow."),
        },
        "dalej": "Next",
        "motyw": "Page theme",
        "motywy": {"zielony": "Green", "czarny": "Black", "turkusowy": "Turquoise", "mietowy": "Mint"},
        "inny_jezyk": ("pl", "PL", "Polski"),
        "stopka": "open-source project, GPL-3.0 licence",
        "zastrzezenie": "The software comes with no warranty. The boiler controller only monitors the boiler "
                        "and does not replace its factory controls or safety devices.",
    },
}

szablon = (KATALOG / "szablon.html").read_text(encoding="utf-8")


def adres(jezyk, klucz, z_jezyka):
    """Adres podstrony `klucz` w języku `jezyk`, widziany ze strony w języku `z_jezyka`."""
    plik = PLIKI[klucz][0 if jezyk == "pl" else 1]
    if jezyk == z_jezyka:
        return plik
    return ("en/" if jezyk == "en" else "../") + plik


for jezyk, J in JEZYKI.items():
    katalog = WYJSCIE if jezyk == "pl" else WYJSCIE / "en"
    katalog.mkdir(parents=True, exist_ok=True)
    inny, inny_kod, inny_nazwa = J["inny_jezyk"]

    for klucz in PLIKI:
        zrodlo = (KATALOG / "strony" / jezyk / f"{klucz}.html").read_text(encoding="utf-8")
        tresc, _, skrypty = zrodlo.partition("<!-- SKRYPTY -->")

        aktywny = NADRZEDNA.get(klucz, klucz)
        menu = []
        for m in MENU:
            klasy = ["nav-cta"] if m == "wesprzyj" else []
            biezaca = ' aria-current="page"' if m == aktywny else ""
            if biezaca:
                klasy.append("active")
            k = f' class="{" ".join(klasy)}"' if klasy else ""
            menu.append(f'      <a href="{adres(jezyk, m, jezyk)}"{k}{biezaca}>{J["menu"][m]}</a>')

        dalej = ""
        if klucz in DALEJ:
            d = DALEJ[klucz]
            dalej = (f'<div class="wrap dalej"><a href="{adres(jezyk, d, jezyk)}">'
                     f'{J["dalej"]}: <b>{J["menu"][d]}</b> →</a></div>')

        tytul, opis = J["tytuly"][klucz]
        podstawienia = {
            "{{lang}}": jezyk,
            "{{tytul}}": html.escape(tytul),
            "{{opis}}": html.escape(opis),
            "{{menu}}": "\n".join(menu),
            "{{tresc}}": tresc.strip(),
            "{{dalej}}": dalej,
            "{{skrypty}}": skrypty.strip(),
            "{{licznik}}": (f'<script data-goatcounter="https://{LICZNIK}.goatcounter.com/count" '
                            'async src="//gc.zgo.at/count.js"></script>') if LICZNIK else "",
            "{{start}}": adres(jezyk, "start", jezyk),
            "{{inny_jezyk_href}}": adres(inny, klucz, jezyk),
            "{{inny_jezyk_kod}}": inny_kod,
            "{{inny_jezyk_nazwa}}": inny_nazwa,
            "{{inny_jezyk}}": inny,
            "{{motyw}}": J["motyw"],
            "{{stopka}}": J["stopka"],
            "{{zastrzezenie}}": J["zastrzezenie"],
            "{{wesprzyj}}": J["menu"]["wesprzyj"],
            "{{wesprzyj_href}}": adres(jezyk, "wesprzyj", jezyk),
        }
        for kod, nazwa in J["motywy"].items():
            podstawienia["{{motyw_" + kod + "}}"] = nazwa
        strona = szablon
        for a, b in podstawienia.items():
            strona = strona.replace(a, b)
        strona = re.sub(r"\{\{link:(\w+)\}\}", lambda m: adres(jezyk, m.group(1), jezyk), strona)
        strona = strona.replace("{{root}}", J["root"])
        if "{{" in strona:
            sys.exit(f"build.py: nieznany znacznik w {jezyk}/{klucz}: "
                     + re.search(r"\{\{[^}]*\}\}", strona).group(0))
        (katalog / PLIKI[klucz][0 if jezyk == "pl" else 1]).write_text(strona, encoding="utf-8")

for stary, nowy in PRZEKIEROWANIA.items():
    (WYJSCIE / stary).write_text(
        f'<!DOCTYPE html><meta charset="utf-8"><meta http-equiv="refresh" content="0; url={nowy}">'
        f'<link rel="canonical" href="{nowy}"><a href="{nowy}">{nowy}</a>\n', encoding="utf-8")

shutil.copy2(KATALOG / "style.css", WYJSCIE / "style.css")
for plik in ("bociek.svg", "katalog.json", "instalator.js"):
    if (KATALOG / plik).exists():
        shutil.copy2(KATALOG / plik, WYJSCIE / plik)
if (KATALOG / "img").is_dir():
    shutil.copytree(KATALOG / "img", WYJSCIE / "img", dirs_exist_ok=True)
print(f"Zapisano {len(PLIKI)} stron × {len(JEZYKI)} języki do {WYJSCIE}")
