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
import json
import pathlib
import re
import shutil
import zipfile
import subprocess
import sys
from collections import OrderedDict
from datetime import datetime
from zoneinfo import ZoneInfo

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
    "wiedza": ("wiedza.html", "knowledge.html"),
    "aplikacje": ("aplikacje.html", "apps.html"),
    "pogodynka": ("pogodynka.html", "weather.html"),
    "rekuperacja": ("rekuperacja.html", "ventilation.html"),
    "kociol": ("kociol.html", "boiler.html"),
    "pogodynka7": ("pogodynka7.html", "weather7.html"),
    "moduly28": ("moduly28.html", "modules28.html"),
    "radio": ("radio.html", "radio.html"),
    "demo": ("demo.html", "demo.html"),
    "instalacja": ("instalacja.html", "install.html"),
    "instrukcje": ("instrukcje.html", "guides.html"),
    "czujniki": ("czujniki.html", "sensors.html"),
    "obudowy": ("obudowy.html", "cases.html"),
    "plany": ("plany.html", "roadmap.html"),
    "wesprzyj": ("wesprzyj.html", "support.html"),
    "zmiany": ("zmiany.html", "changes.html"),
}

# pozycje menu (klucz, który zostaje podświetlony też dla podstron)
MENU = ["plytki", "instrukcje", "obudowy", "wiedza", "aplikacje", "instalacja", "plany", "wesprzyj"]
NADRZEDNA = {"pogodynka": "aplikacje", "rekuperacja": "aplikacje", "kociol": "aplikacje", "radio": "aplikacje",
             "pogodynka7": "aplikacje", "moduly28": "aplikacje", "czujniki": "plytki", "demo": "aplikacje"}
# przycisk „Dalej” na dole strony
DALEJ = {
    "czujniki": "instrukcje", "plytki": "czujniki", "wiedza": "aplikacje", "aplikacje": "instalacja", "pogodynka": "rekuperacja",
    "rekuperacja": "kociol", "kociol": "radio", "radio": "pogodynka7", "pogodynka7": "moduly28", "moduly28": "instalacja", "instalacja": "plany", "plany": "wesprzyj",
}
# stare adresy -> nowe (tylko PL, strona była wcześniej tylko po polsku)
PRZEKIEROWANIA = {"sprzet.html": "plytki.html"}

JEZYKI = {
    "pl": {
        "root": "",
        "menu": {"plytki": "Płytki", "instrukcje": "Instrukcje", "obudowy": "Obudowy", "wiedza": "Wiedza", "aplikacje": "Aplikacje", "instalacja": "Instalacja",
                 "plany": "Plany", "wesprzyj": "Wesprzyj", "start": "Start",
                 "pogodynka": "Pogodynka", "rekuperacja": "Rekuperacja", "kociol": "Kocioł", "radio": "Radio",
                 "pogodynka7": "Pogodynka 7\"", "moduly28": "Moduły 2,8\"", "czujniki": "Moduły i czujniki",
                 "zmiany": "Co nowego"},
        "tytuly": {
            "start": ("Bociek – otwarte sterowniki dla domu na ESP32",
                      "Bociek: darmowe, otwarte oprogramowanie na moduły ESP32 i ESP8266. Pogodynka, "
                      "rekuperacja, kocioł na ekogroszek. Instalacja z przeglądarki, Home Assistant."),
            "plytki": ("Płytki – Bociek", "Na jakich płytkach działa Bociek: ESP32 i ESP8266, ekrany od 0,42\" do 7\", porównanie procesorów."),
            "wiedza": ("Wiedza sprawdzona w praktyce – Bociek", "Pamięć, pułapki i pomiary płytek ESP32 i ESP8266, sprawdzone na prawdziwym sprzęcie: CYD, KinCony, T-Display, S2 Mini."),
            "aplikacje": ("Aplikacje – Bociek", "Pogodynka, rekuperacja i kocioł: co potrafi każda aplikacja Bociek."),
            "pogodynka": ("Pogodynka – Bociek", "Temperatura i wilgotność w domu i na zewnątrz, trendy, wykresy, punkt rosy."),
            "rekuperacja": ("Rekuperacja – Bociek", "Sterownik rekuperatora: sprawność odzysku ciepła, oblodzenie, biegi, harmonogram."),
            "kociol": ("Kocioł na ekogroszek – Bociek", "Monitoring kotła z zasobnikiem: spalanie, prognoza zasypu, popielnik, temperatury."),
            "radio": ("Radio internetowe – Bociek", "Radio internetowe na płytce z ekranem 3,5\": stacje MP3, ekran dotykowy, głośnik, Home Assistant."),
            "pogodynka7": ("Pogodynka 7\" – Bociek", "Pogoda z internetu na ekranie dotykowym 7 cali: teraz, co 3 godziny, 7 dni, smog PM2,5, Home Assistant."),
            "demo": ("Demo modułu z ekranem – Bociek", "Poklikaj ekran modułu Bociek 2,8\" w przeglądarce: kocioł, rekuperacja, zegar i akwarium."),
            "instalacja": ("Instalacja z przeglądarki – Bociek", "Wgraj Boćka na płytkę prosto z przeglądarki i ustaw Wi-Fi."),
            "instrukcje": ("Instrukcje do modułów – Bociek", "Instrukcja krok po kroku do każdej płytki: wgranie programu, Wi-Fi, podłączenie czujników, obsługa i pomoc."),
            "czujniki": ("Moduły i czujniki do ESP32 – Bociek", "LCD 20x4, PCF8574, MCP23017, INA3221, AM312, radio 433 MHz, LTC3780: zdjęcia, możliwości, podłączenie do CYD 2,8\" i schematy."),
            "obudowy": ("Kreator obudowy – Bociek", "Dobierz obudowę do druku 3D do swojej płytki i dodatków."),
            "plany": ("Plany rozwoju – Bociek", "Co dalej w projekcie Bociek."),
            "wesprzyj": ("Wesprzyj projekt – Bociek", "Jak pomóc w rozwoju darmowego projektu Bociek."),
            "moduly28": ("Moduły 2,8\" – jeden program, wiele ról – Bociek", "Wspólny program na płytki CYD 2,8\": kocioł, zegar, pogoda, akwarium, rekuperacja, bateria INA219 / INA3221. Moduły w domu widzą się nawzajem."),
            "zmiany": ("Co nowego – Bociek", "Historia zmian strony i oprogramowania Bociek."),
        },
        "dalej": "Dalej",
        "motyw": "Motyw strony",
        "motywy": {"zielony": "Zielony", "czarny": "Czarny", "turkusowy": "Turkusowy", "mietowy": "Miętowy"},
        "inny_jezyk": ("en", "EN", "English"),
        "stopka": "projekt otwarty na licencji GPL-3.0",
        "wersja": "Wersja strony {nr} z {data}",
        "dni": ["pon.", "wt.", "śr.", "czw.", "pt.", "sob.", "niedz."],
        "kategorie": {"strona": "strona", "firmware": "firmware", "zdjecia": "zdjęcia", "ci": "publikacja", "materialy": "materiały"},
        "zastrzezenie": "Oprogramowanie jest dostarczane bez gwarancji. Sterownik kotła tylko monitoruje "
                        "jego pracę i nie zastępuje fabrycznej automatyki ani zabezpieczeń.",
    },
    "en": {
        "root": "../",
        "menu": {"plytki": "Boards", "instrukcje": "Guides", "obudowy": "Cases", "wiedza": "Know-how", "aplikacje": "Apps", "instalacja": "Install",
                 "plany": "Roadmap", "wesprzyj": "Support", "start": "Home",
                 "pogodynka": "Weather station", "rekuperacja": "Ventilation", "kociol": "Boiler", "radio": "Radio",
                 "pogodynka7": "Weather station 7\"", "moduly28": "2.8\" modules", "czujniki": "Add-on modules",
                 "zmiany": "What's new"},
        "tytuly": {
            "start": ("Bociek – open-source home controllers for ESP32",
                      "Bociek: free, open-source firmware for ESP32 and ESP8266 modules. Weather station, "
                      "heat recovery ventilation, coal boiler monitor. Install from your browser, Home Assistant ready."),
            "plytki": ("Boards – Bociek", "Boards supported by Bociek: ESP32 and ESP8266, displays from 0.42\" to 7\", processors compared."),
            "wiedza": ("Know-how tested on real boards – Bociek", "Memory sizes, pitfalls and measurements for ESP32 and ESP8266 boards, tested on real hardware: CYD, KinCony, T-Display, S2 Mini."),
            "aplikacje": ("Apps – Bociek", "Weather station, ventilation and boiler: what each Bociek app does."),
            "pogodynka": ("Weather station – Bociek", "Indoor and outdoor temperature and humidity, trends, charts, dew point."),
            "rekuperacja": ("Ventilation – Bociek", "Heat recovery ventilation controller: efficiency, frost detection, fan speeds, schedule."),
            "kociol": ("Coal boiler monitor – Bociek", "Monitor for a pellet/coal boiler with a hopper: consumption, refill forecast, ash pan, temperatures."),
            "radio": ("Internet radio – Bociek", "Internet radio on the 3.5\" touch-screen board: MP3 stations, speaker, Home Assistant."),
            "pogodynka7": ("Weather station 7\" – Bociek", "Internet weather on a 7-inch touch screen: now, every 3 hours, 7 days, PM2.5 smog, Home Assistant."),
            "demo": ("Module screen demo – Bociek", "Click through the screen of a 2.8\" Bociek module in your browser: boiler, ventilation, clock and aquarium."),
            "instalacja": ("Install from your browser – Bociek", "Flash Bociek to your board straight from the browser and set up Wi-Fi."),
            "instrukcje": ("Module guides – Bociek", "Step-by-step guide for every board: installing, Wi-Fi, wiring sensors, everyday use and troubleshooting."),
            "czujniki": ("Add-on modules and sensors for ESP32 – Bociek", "20x4 LCD, PCF8574, MCP23017, INA3221, AM312, 433 MHz radio, LTC3780: photos, features, wiring to the CYD 2.8\" board and diagrams."),
            "obudowy": ("Case finder – Bociek", "Find a 3D-printed case for your board and extras."),
            "plany": ("Roadmap – Bociek", "What is next for Bociek."),
            "wesprzyj": ("Support the project – Bociek", "How to help the free Bociek project grow."),
            "moduly28": ("2.8\" modules – one program, many roles – Bociek", "One program for CYD 2.8\" boards: boiler, clock, weather, aquarium, ventilation, INA219 / INA3221 battery. Modules at home see each other."),
            "zmiany": ("What's new – Bociek", "Change history of the Bociek website and firmware."),
        },
        "dalej": "Next",
        "motyw": "Page theme",
        "motywy": {"zielony": "Green", "czarny": "Black", "turkusowy": "Turquoise", "mietowy": "Mint"},
        "inny_jezyk": ("pl", "PL", "Polski"),
        "stopka": "open-source project, GPL-3.0 licence",
        "wersja": "Site version {nr}, {data}",
        "dni": ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"],
        "kategorie": {"strona": "website", "firmware": "firmware", "zdjecia": "photos", "ci": "publishing", "materialy": "materials"},
        "zastrzezenie": "The software comes with no warranty. The boiler controller only monitors the boiler "
                        "and does not replace its factory controls or safety devices.",
    },
}

szablon = (KATALOG / "szablon.html").read_text(encoding="utf-8")
REPO = KATALOG.parent
STREFA = ZoneInfo("Europe/Warsaw")


def historia():
    """Lista zmian z git: (sha, czas, temat, kategorie). Pusta, gdy brak gita."""
    try:
        wynik = subprocess.run(
            ["git", "log", "--no-merges", "--name-only", "--format=\x1e%h\x1f%cI\x1f%s"],
            cwd=REPO, capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return []
    zmiany = []
    for wpis in wynik.split("\x1e")[1:]:
        naglowek, _, pliki = wpis.partition("\n")
        sha, czas, temat = naglowek.split("\x1f", 2)
        kat = []
        for plik in pliki.split():
            k = ("zdjecia" if plik.startswith(("obrazy/", "strona/img/")) else
                 "strona" if plik.startswith(("strona/", "vendor/")) else
                 "firmware" if plik.startswith("firmware/") else
                 "ci" if plik.startswith(".github/") else
                 "materialy" if plik.startswith("materialy/") else None)
            if k and k not in kat:
                kat.append(k)
        zmiany.append((sha, datetime.fromisoformat(czas).astimezone(STREFA), temat, kat))
    return zmiany


def wersje_firmware():
    """Aktualne wersje aplikacji z plików yaml (substitutions: wersja)."""
    pliki = [("Kocioł / rekuperacja", "Boiler / ventilation", "firmware/esphome-kociol/sterownik.yaml"),
             ("Pogodynka (CYD 2,8\")", "Weather station (CYD 2.8\")", "firmware/moduly/pogodynka.yaml"),
             ("Radio internetowe (3,5\" S3)", "Internet radio (3.5\" S3)", "firmware/esphome-radio/radio.yaml"),
             ("Pogodynka 7\" (S3)", "Weather station 7\" (S3)", "firmware/esphome-pogodynka7/pogodynka7.yaml"),
             ("Moduły 2,8\" – wspólny program (w testach)", "2.8\" modules – common program (testing)", "firmware/moduly/kociol.yaml"),
             ("Moduły 7\" – wspólny program (w testach)", "7\" modules – common program (testing)", "firmware/moduly/plytki/7/przygotuj7.py"),
             ("Moduły 4,3\" – wspólny program, radio i MP3 (w testach)", "4.3\" modules – common program, radio and MP3 (testing)", "firmware/moduly/plytki/43/przygotuj43.py"),
             ("Pogodynka 3,5\" (CYD 3,5\")", "Weather station 3.5\" (CYD 3.5\")", "firmware/esphome-pogodynka35/pogodynka35.yaml"),
             ("Miernik Wi-Fi (T-Display)", "Wi-Fi meter (T-Display)", "firmware/esphome-miernik/bociek-miernik.yaml"),
             ("Pogodynka i czujniki (ESP32, NodeMCU)", "Weather and sensors (ESP32, NodeMCU)",
              "firmware/czujniki/bociek-czujniki-esp32.yaml")]
    wynik = []
    for pl, en, plik in pliki:
        sciezka = REPO / plik
        if sciezka.exists():
            m = re.search(r'^\s*wersja:\s*"([^"]+)"', sciezka.read_text(encoding="utf-8"), re.M)
            if m:
                wynik.append((pl, en, m.group(1)))
                continue
            # 7" i 4,3": wersja wspólnego programu 2,8" + warstwa płytki (WERSJA_7 / WERSJA_43)
            w = re.search(r'^WERSJA_\d+ = "([^"]+)"', sciezka.read_text(encoding="utf-8"), re.M)
            baza = re.search(r'^\s*wersja:\s*"([^"]+)"',
                             (REPO / "firmware/moduly/kociol.yaml").read_text(encoding="utf-8"), re.M)
            if w and baza:
                wynik.append((pl, en, f"{baza.group(1)}-{w.group(1)}"))
    return wynik


ZMIANY = historia()
WERSJE_FW = wersje_firmware()
GITHUB = "https://github.com/morock/sterowniki/commit/"


def wersja_strony(J):
    if not ZMIANY:
        return J["wersja"].format(nr="dev", data="–")
    _, czas, _, _ = ZMIANY[0]
    return J["wersja"].format(nr=len(ZMIANY), data=czas.strftime("%d.%m.%Y, %H:%M"))


def lista_zmian(J):
    if not ZMIANY:
        return "<p>–</p>"
    dni = OrderedDict()
    for z in ZMIANY[:150]:
        dni.setdefault(z[1].date(), []).append(z)
    out = []
    for dzien, wpisy in dni.items():
        out.append(f'<h2 class="h3 zm-dzien">{J["dni"][dzien.weekday()]} {dzien.strftime("%d.%m.%Y")}</h2>\n<ul class="zmiany">')
        for sha, czas, temat, kat in wpisy:
            tagi = "".join(f'<span class="zm-tag zm-{k}">{J["kategorie"][k]}</span>' for k in kat)
            out.append(f'  <li><time>{czas.strftime("%H:%M")}</time><span class="zm-txt">{html.escape(temat)} {tagi}</span>'
                       f'<a class="zm-sha" href="{GITHUB}{sha}">{sha}</a></li>')
        out.append("</ul>")
    return "\n".join(out)


def tabela_wersji(jezyk):
    wiersze = "".join(f"<tr><td>{pl if jezyk == 'pl' else en}</td><td><b>{w}</b></td></tr>" for pl, en, w in WERSJE_FW)
    return f'<div class="table-wrap"><table class="matrix"><tbody>{wiersze}</tbody></table></div>'


# Zbiór wiedzy: jedno źródło (wiedza.json) dla strony, wiedza.md / en/knowledge.md i llms.txt
WIEDZA = json.loads((KATALOG / "wiedza.json").read_text(encoding="utf-8"))
ADRES = "https://morock.github.io/sterowniki/"
W_TXT = {
    "pl": {"ok": ("ok", "sprawdzone"), "czesc": ("test", "częściowo sprawdzone"), "dok": ("plan", "z dokumentacji"),
           "pamiec": "Układ i pamięć płytek", "rozmiary": "Ile zajmuje program czujników", "stan": "Stan na", "dotyczy": "Dotyczy",
           "n_pamiec": ("Płytka", "Układ", "Flash", "PSRAM", "Skąd wiemy"), "n_rozmiary": ("Płytka", "RAM", "Flash"),
           "tytul": "Bociek: wiedza o płytkach ESP32 i ESP8266 sprawdzona w praktyce"},
    "en": {"ok": ("ok", "tested"), "czesc": ("test", "partly tested"), "dok": ("plan", "from documentation"),
           "pamiec": "Chip and memory of each board", "rozmiary": "How much the sensor firmware takes", "stan": "As of", "dotyczy": "Applies to",
           "n_pamiec": ("Board", "Chip", "Flash", "PSRAM", "How we know"), "n_rozmiary": ("Board", "RAM", "Flash"),
           "tytul": "Bociek: ESP32 and ESP8266 board know-how, tested on real hardware"},
}


def wiedza_tabele(j):
    e = "" if j == "pl" else "_en"
    liczba = (lambda x: x + " %") if j == "pl" else (lambda x: x.replace(",", ".") + "%")
    return {"pamiec": [(w["plytka" + e], w["uklad"], w["flash"], w["psram"], w["skad" + e]) for w in WIEDZA["pamiec"]],
            "rozmiary": [(w["plytka" + e], liczba(w["ram"]), liczba(w["flash"])) for w in WIEDZA["rozmiary"]["wiersze"]]}


def wiedza_html(j, co):
    T, kod = W_TXT[j], lambda t: re.sub(r"`([^`]+)`", r"<code>\1</code>", html.escape(t, quote=False))
    if co in ("pamiec", "rozmiary"):
        glowa = "".join(f"<th>{n}</th>" for n in T["n_" + co])
        ciala = "".join("<tr>" + "".join(f"<td>{html.escape(k, quote=False)}</td>" for k in w) + "</tr>\n" for w in wiedza_tabele(j)[co])
        return f'<div class="table-wrap"><table><thead><tr>{glowa}</tr></thead><tbody>\n{ciala}</tbody></table></div>'
    out = []
    for t in WIEDZA["tematy"]:
        out.append(f'<div class="wiedza-temat" id="{t["id"]}">\n<h2 class="h3">{t[j]}</h2>')
        for w in (w for w in WIEDZA["wpisy"] if w["temat"] == t["id"]):
            klasa, znak = T[w["pewnosc"]]
            plytki = ", ".join(w["plytki" if j == "pl" else "plytki_en"])
            out.append(f'<article class="wiedza" id="{w["id"]}"><h3><a href="#{w["id"]}">{kod(w[j]["tytul"])}</a> <span class="status {klasa}">{znak}</span></h3>'
                       f'<p>{kod(w[j]["tekst"])}</p><p class="small">{T["dotyczy"]}: {html.escape(plytki, quote=False)}</p></article>')
        out.append("</div>")
    return "\n".join(out)


def wiedza_md(j):
    """Ta sama treść jako czysty tekst: dla asystentów AI i do kopiowania."""
    T, tab = W_TXT[j], wiedza_tabele(j)
    out = [f"# {T['tytul']}", "", f"{T['stan']}: {WIEDZA['stan']}. {ADRES}{'' if j == 'pl' else 'en/'}{PLIKI['wiedza'][j != 'pl']}. {WIEDZA['licencja']}.", ""]
    for co in ("pamiec", "rozmiary"):
        n = T["n_" + co]
        out += [f"## {T[co]}" + (f" (ESPHome {WIEDZA['rozmiary']['esphome']})" if co == "rozmiary" else ""), "",
                "| " + " | ".join(n) + " |", "|" + "---|" * len(n), *("| " + " | ".join(w) + " |" for w in tab[co]), ""]
    for t in WIEDZA["tematy"]:
        out += [f"## {t[j]}", ""]
        for w in (w for w in WIEDZA["wpisy"] if w["temat"] == t["id"]):
            out += [f"### {w[j]['tytul']}", "", f"[{T[w['pewnosc']][1]}] {w[j]['tekst']}", "",
                    f"{T['dotyczy']}: {', '.join(w['plytki' if j == 'pl' else 'plytki_en'])}", ""]
    return "\n".join(out)


def llms_txt():
    """llms.txt: spis treści dla asystentów AI (llmstxt.org)."""
    out = ["# Bociek", "", "> Free, open-source (GPL-3.0) home controller firmware for ESP32 and ESP8266 boards, built with ESPHome: weather station, "
           "heat recovery ventilation, coal boiler monitor, sensors, internet radio. Installs from the browser, works with Home Assistant.", "",
           "The know-how files list facts checked on real boards. Each entry is marked: tested, partly tested or from documentation.", "", "## Know-how", "",
           f"- [Board know-how (English)]({ADRES}en/knowledge.md): memory sizes, pitfalls, measurements",
           f"- [Wiedza o płytkach (polski)]({ADRES}wiedza.md): to samo po polsku",
           f"- [The same as JSON]({ADRES}wiedza.json): both languages", "", "## Pages", ""]
    out += [f"- [{J['tytuly'][k][0]}]({ADRES}en/{PLIKI[k][1]}): {J['tytuly'][k][1]}" for J in [JEZYKI["en"]] for k in PLIKI if k != "wiedza"]
    return "\n".join(out + ["", "## Source", "", "- [GitHub](https://github.com/morock/sterowniki): firmware and website", ""])


def instrukcje_html(j):
    """Strona Instrukcje: z instrukcje.json, katalogu płytek i spisu obudów."""
    D = json.loads((KATALOG / "instrukcje.json").read_text(encoding="utf-8"))
    ob = json.loads((KATALOG / "obudowy.json").read_text(encoding="utf-8"))
    kat = json.loads((KATALOG / "katalog.json").read_text(encoding="utf-8"))
    plytki = {p["id"]: p for p in kat["plytki"] + ob["plytki_dodatkowe"]}
    buildy = {(b["plytka"], b["aplikacja"]) for b in kat["buildy"]}
    T = D["teksty"][j]
    zdj = lambda m: "{{root}}" + m["img"]
    nazwa = lambda m: html.escape(plytki[m["id"]][j])
    model = lambda m: html.escape(plytki[m["id"]].get("model_en" if j == "en" else "model") or plytki[m["id"]].get("model", ""))
    lista = lambda L: "<ul>" + "".join(f"<li>{x}</li>" for x in L) + "</ul>"
    pary = lambda L: [x[j] for x in L]
    ekrany = f'<h3>{T["ekr"]}</h3><p>{T["ekr1"]}</p><div class="ekrany">' + "".join(
        f'<figure class="ekran"><img src="{{{{root}}}}{x["img_en" if j == "en" else "img"]}" alt="{html.escape(x[j])}" width="640" height="480" loading="lazy">'
        f'<figcaption>{html.escape(x[j])}</figcaption></figure>' for x in D["ekrany"]) + "</div>"
    out = ['<div class="choices" id="wybor-instrukcji">']
    out += [f'<a class="choice z-foto" href="#{m["id"]}"><img src="{zdj(m)}" alt="" loading="lazy" width="160" height="120"><b>{nazwa(m)}</b><small>{model(m)}</small></a>'
            for m in D["moduly"]]
    out.append("</div>")
    for m in D["moduly"]:
        i, ekran = m["id"], m["aplikacja"] in ("modul28p", "modul35", "modul7", "panel43")
        wgr = [T["wgr_brak"]]
        if m["aplikacja"]:
            if (i, m["aplikacja"]) not in buildy:
                sys.exit(f"build.py: instrukcje.json: {i}: nie ma programu {m['aplikacja']} w katalog.json")
            adr = f'{{{{link:instalacja}}}}?plytka={i}&amp;aplikacja={m["aplikacja"]}'
            wgr = [T["wgr0"].replace("{i}", adr)] + pary(m["wgranie"]) + ([] if m["wgranie"] else [T["wgr2"]]) + [T["wgr1"]]
        obudowy = [o for o in ob["obudowy"] if i in o["plytki"]]
        ok, nie, wym = ("Wydrukowana i sprawdzona", "Jeszcze nietestowana w praktyce", "Wymiary") if j == "pl" else ("Printed and checked", "Not tested in practice yet", "Size")
        obud = "".join(
            f'<div class="instr-ob"><img src="{{{{root}}}}{o["img"]}" alt="{html.escape(o[j])}" loading="lazy" width="640" height="480"><div>'
            f'<b>{html.escape(o[j])}</b><p>{ok if o["sprawdzona"] else nie}'
            + (f'. {wym}: {o["wymiary"] if j == "pl" else o["wymiary"].replace(",", ".")}' if o.get("wymiary") else "") + "</p>"
            + (f'<p>{html.escape(o["uwaga_" + j])}</p>' if o.get("uwaga_" + j) else "")
            + '<p class="instr-stl">' + " ".join(f'<a href="{{{{root}}}}{f}" download>{f.split("/")[-1]}</a>' for f in o["pliki"]) + "</p></div></div>"
            for o in obudowy)
        tab = "".join(f'<tr><td>{html.escape(x["gdzie"])}</td><td>{html.escape(x[j])}</td></tr>' for x in m["podlacz"])
        out.append(f"""<article class="instr" id="{i}">
<div class="instr-gora"><img src="{zdj(m)}" alt="{nazwa(m)}" loading="lazy" width="640" height="480"><div><h2>{nazwa(m)}</h2><p>{model(m)}</p>
<button type="button" class="btn ghost instr-druk">{T["druk"]}</button></div></div>
{f"<p>{T['test']}</p>" if m.get("test") else ""}
<h3>{T["prz"]}</h3>{lista(pary(m["przygotuj"]))}
<h3>{T["wgr"]}</h3>{lista(wgr)}
<h3>{T["wifi"]}</h3>{lista([T["wifi1"], T["wifi2"]] + ([T["wifi3"]] if ekran else []) + [T["wifi4"]])}
<h3>{T["pod"]}</h3><p>{T["wyl"]} <a href="{{{{link:plytki}}}}">{T["rys"]}</a></p>
<div class="table-wrap"><table><thead><tr><th>{T["gdzie"]}</th><th>{T["co"]}</th></tr></thead><tbody>{tab}</tbody></table></div>{lista(pary(m["uwagi"]))}
<h3>{T["obs"]}</h3>{lista(pary(m["obsluga"]))}
{ekrany if ekran else ""}
<h3>{T["ob"]}</h3>{lista([T["ob1"].replace("{n}", str(len(obudowy))).replace("{k}", "{{link:obudowy}}?plytka=" + i), T["ob2"]])}<div class="instr-obudowy">{obud}</div>
<h3>{T["pr"]}</h3>{lista(pary(m["problemy"]) + [T["pr0"]])}
</article>""")
    testy = " (" + T["wtest"] + ")"
    out.append(f'<section id="wiecej"><h2>{T["wie"]}</h2><p>{T["wie1"]}</p>' + "".join(
        f'<details class="fold" id="{x["id"]}"><summary>{html.escape(x[j])}{testy if x["testy"] else ""}</summary>{lista(pary(x["kroki"]))}</details>'
        for x in D["wiecej"]) + "</section>")
    return "\n".join(out)


KOLORY = {"V": "#e5484d", "5": "#f08c00", "G": "#868e96", "D": "#3b82f6", "C": "#d4a106", "S": "#2f9e44"}


def schemat_svg(s, j, en, tytul):
    """Schemat połączeń: bloki obok siebie, przewody między sąsiednimi blokami."""
    e = lambda x: html.escape(en.get(x, x) if j == "en" else x)
    B, PRZERWA, W = 170, 80, 26
    wys = 58 + W * max(max(len(b[1]), len(b[2])) for b in s["bloki"])
    szer = len(s["bloki"]) * B + (len(s["bloki"]) - 1) * PRZERWA
    y = lambda L, p: 54 + W * L.index(p)
    o = [f'<svg viewBox="0 0 {szer} {wys}" style="min-width:{int(szer * .8)}px;max-width:{int(szer * 1.25)}px" role="img" aria-label="{html.escape(tytul)}">']
    for n in range(len(s["bloki"]) - 1):
        druty = [d for d in s["druty"] if d[0] == n]
        for _, a, b, k in druty:
            x1, x2 = n * (B + PRZERWA) + B, (n + 1) * (B + PRZERWA)
            y1, y2 = y(s["bloki"][n][2], a), y(s["bloki"][n + 1][1], b)
            o.append(f'<path d="M{x1} {y1}C{x1 + 40} {y1} {x2 - 40} {y2} {x2} {y2}" fill="none" stroke="{KOLORY[k]}" stroke-width="3" stroke-linejoin="round"/>')
    for n, (naz, lewe, prawe) in enumerate(s["bloki"]):
        x = n * (B + PRZERWA)
        o.append(f'<rect x="{x + 1}" y="1" width="{B - 2}" height="{wys - 2}" rx="10" class="sch-blok"/><text x="{x + B / 2}" y="24" text-anchor="middle" class="sch-tyt">{html.escape(naz[j == "en"])}</text>')
        for strona_, piny in ((0, lewe), (1, prawe)):
            for p in piny:
                px = x + B * strona_
                o.append(f'<circle cx="{px + (-5 if strona_ else 5)}" cy="{y(piny, p)}" r="4" class="sch-pin"/><text x="{px + (-15 if strona_ else 15)}" y="{y(piny, p) + 4}" text-anchor="{"end" if strona_ else "start"}">{e(p)}</text>')
    return "".join(o) + "</svg>"


def czujniki_html(j):
    """Strona Moduły i czujniki: z czujniki.json."""
    D = json.loads((KATALOG / "czujniki.json").read_text(encoding="utf-8"))
    T, en = D["teksty"][j], D["piny_en"]
    e = html.escape
    tx = lambda v: e(v[j] if isinstance(v, dict) else v)
    lista = lambda L, t="ul": f"<{t}>" + "".join(f"<li>{tx(v)}</li>" for v in L) + f"</{t}>"
    zdj = lambda p: f"{{{{root}}}}img/{p}.webp"
    out = ['<div class="choices" id="wybor-instrukcji" data-moduly>']
    out += [f'<a class="choice z-foto" href="#{m["id"]}"><img src="{zdj(m["img"].split()[0])}" alt="" loading="lazy" width="160" height="120"><b>{tx(m["nazwa"])}</b><small>{e(m["model"])}</small></a>' for m in D["moduly"]]
    out.append("</div>")
    legenda = "".join(f'<span><i style="background:{k}"></i>{e(n)}</span>' for k, n in zip(KOLORY.values(), T["kol"]))
    for m in D["moduly"]:
        foto = "".join(f'<figure class="photo"><img src="{zdj(p)}" alt="{tx(m["nazwa"])}, {e(m["model"])}: {T["tyl" if p.endswith("-tyl") else "przod"]}" width="960" height="640" loading="lazy">'
                       f'<figcaption>{T["tyl" if p.endswith("-tyl") else "przod"].capitalize()}</figcaption></figure>' for p in m["img"].split())
        sch = (f'<h3>{T["sch"]}</h3><div class="table-wrap schemat">{schemat_svg(m["schemat"], j, en, T["sch"] + ": " + m["model"])}</div><p class="sch-leg">{legenda}</p>') if m["schemat"] else ""
        tab = "".join(f"<tr><td>{e(a)}</td><td>{tx(b)}</td></tr>" for a, b in m["piny"])
        out.append(f"""<article class="instr" id="{m["id"]}">
<div class="board-top"><h2>{tx(m["nazwa"])}</h2><span class="status {m["stan"]}">{T[m["stan"]]}</span></div><p class="board-model">{e(m["model"])}</p>
<p>{tx(m["opis"])}</p>
<div class="photos two">{foto}</div>
<h3>{T["co"]}</h3>{lista(m["moze"])}
<h3>{T["pod"]}</h3><div class="table-wrap"><table><thead><tr><th>{T["pin"]}</th><th>{T["do"]}</th></tr></thead><tbody>{tab}</tbody></table></div>
{sch}
<h3>{T["jak"]}</h3>{lista(m["kroki"], "ol")}
<h3>{T["uw"]}</h3>{lista(m["uwagi"])}
</article>""")
    return "\n".join(out)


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
            "{{adres_strony}}": "https://morock.github.io/sterowniki/" + ("en/" if jezyk == "en" else "") + PLIKI[klucz][0 if jezyk == "pl" else 1],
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
            "{{wersja_strony}}": wersja_strony(J),
            "{{zmiany_href}}": adres(jezyk, "zmiany", jezyk),
            "{{zmiany}}": J["menu"]["zmiany"],
            "{{lista_zmian}}": lista_zmian(J) if klucz == "zmiany" else "",
            "{{wiedza_pamiec}}": wiedza_html(jezyk, "pamiec") if klucz == "wiedza" else "",
            "{{wiedza_rozmiary}}": wiedza_html(jezyk, "rozmiary") if klucz == "wiedza" else "",
            "{{wiedza_wpisy}}": wiedza_html(jezyk, "wpisy") if klucz == "wiedza" else "",
            "{{instrukcje}}": instrukcje_html(jezyk) if klucz == "instrukcje" else "",
            "{{czujniki}}": czujniki_html(jezyk) if klucz == "czujniki" else "",
            "{{wiedza_stan}}": WIEDZA["stan"],
            "{{wersje_firmware}}": tabela_wersji(jezyk) if klucz == "zmiany" else "",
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

(WYJSCIE / "wiedza.md").write_text(wiedza_md("pl"), encoding="utf-8")
(WYJSCIE / "en" / "knowledge.md").write_text(wiedza_md("en"), encoding="utf-8")
(WYJSCIE / "llms.txt").write_text(llms_txt(), encoding="utf-8")

shutil.copy2(KATALOG / "style.css", WYJSCIE / "style.css")
for plik in ("bociek.png", "katalog.json", "wiedza.json", "nvs.js", "instalator.js", "demo.js", "klikany.js", "obudowy.json", "obudowy.js", "instrukcje.js"):
    if (KATALOG / plik).exists():
        shutil.copy2(KATALOG / plik, WYJSCIE / plik)
for kat in ("img", "font", "stl", "klikany"):
    if (KATALOG / kat).is_dir():
        shutil.copytree(KATALOG / kat, WYJSCIE / kat, dirs_exist_ok=True)

# wszystkie obudowy w jednej paczce, folder na projekt
def paczka_obudow():
    ob = json.loads((KATALOG / "obudowy.json").read_text(encoding="utf-8"))["obudowy"]
    opis = ["Obudowy do druku 3D - Bociek", ADRES + "obudowy.html", "Projekty bez oznaczenia 'sprawdzona' nie byly jeszcze testowane w praktyce.", ""]
    with zipfile.ZipFile(WYJSCIE / "stl" / "obudowy-wszystkie.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for n, o in enumerate(ob, 1):
            kat = f"{n:02d}-{o['id']}"
            for f in o["pliki"]:
                z.write(KATALOG / f, f"{kat}/{f.split('/')[-1]}")
            opis += [f"{kat}: {o['pl']}" + (" (sprawdzona)" if o["sprawdzona"] else "")]
            opis += ["    " + t for t in (o.get("wymiary"), o.get("uwaga_pl")) if t]
        z.writestr("CZYTAJ.txt", "\ufeff" + "\r\n".join(opis) + "\r\n")


paczka_obudow()


def demo_dane():
    """Kolory i nazwy motywów oraz wersja dla demo.js, wprost z programu modułów (motywy.h, kociol.yaml)."""
    h = (REPO / "firmware/moduly/motywy.h").read_text(encoding="utf-8")
    nazwy = re.findall(r'"([^"]+)"', re.search(r"MOTYW_TXT\[MOTYWOW\] = \{(.*?)\};", h, re.S).group(1))
    paleta = re.search(r"PALETA\[KOLOROW\]\[MOTYWOW\] = \{(.*?)\n\};", h, re.S).group(1)
    wiersze = [re.findall(r"0x([0-9A-F]{6})", w) for w in paleta.splitlines()]
    kolory = {w[0]: w for w in wiersze if w}
    if len(nazwy) < 2 or any(len(w) != len(nazwy) for w in kolory.values()):
        raise SystemExit("demo: nie rozumiem palety w motywy.h")
    wersja = re.search(r'^\s*wersja:\s*"([^"]+)"', (REPO / "firmware/moduly/kociol.yaml").read_text(encoding="utf-8"), re.M).group(1)
    return json.dumps({"wersja": wersja, "motywy": nazwy, "kolory": kolory}, ensure_ascii=False)


(WYJSCIE / "demo-dane.js").write_text(f"window.BOCIEK = {demo_dane()};\n", encoding="utf-8")
print(f"Zapisano {len(PLIKI)} stron × {len(JEZYKI)} języki do {WYJSCIE}")
