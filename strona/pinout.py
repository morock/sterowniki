#!/usr/bin/env python3
"""Rysuje schematy podłączenia (pinout) płytek do strona/img/pinout-*.svg.

Układ pinów przepisany z napisów na płytkach (zdjęcia w obrazy/), przypisania
z firmware/czujniki/bociek-czujniki-*.yaml. Uruchom po zmianie pinów w firmware:
    python3 strona/pinout.py
Rysunki nie są generowane przez build.py, tylko zapisane w repo.
"""
import html
import pathlib

IMG = pathlib.Path(__file__).resolve().parent / "img"

# kolory funkcji (rysunek ma własne jasne tło, działa przy każdym motywie strony)
KOLORY = {
    "dht": "#1d6fb8", "1w": "#7a3db8", "we": "#c96a12",
    "prz": "#c0392b", "i2c": "#0e7f86", "v": "#23884a", "gnd": "#2b2b2b",
}
OPISY = {
    "pl": {"dht1": "DHT22 nr 1", "dht2": "DHT22 nr 2", "1w": "DS18B20",
           "we1": "wejście 1", "we2": "wejście 2", "prz1": "przekaźnik 1",
           "prz2": "przekaźnik 2", "sda": "I²C SDA", "scl": "I²C SCL", "v": "+3,3 V", "gnd": "GND (masa)"},
    "en": {"dht1": "DHT22 no. 1", "dht2": "DHT22 no. 2", "1w": "DS18B20",
           "we1": "input 1", "we2": "input 2", "prz1": "relay 1",
           "prz2": "relay 2", "sda": "I²C SDA", "scl": "I²C SCL", "v": "+3.3 V", "gnd": "GND"},
}
KAT = {"dht1": "dht", "dht2": "dht", "1w": "1w", "we1": "we", "we2": "we",
       "prz1": "prz", "prz2": "prz", "sda": "i2c", "scl": "i2c", "v": "v", "gnd": "gnd"}

# None = przerwa w listwie, "" = pin bez opisu
PLYTKI = {
    "esp32-devkit": {
        "nazwa": "ESP32 DevKit V1 (30 pin)", "modul": "ESP-WROOM-32", "usb": "lewo",
        "gora": "VIN GND D13 D12 D14 D27 D26 D25 D33 D32 D35 D34 VN VP EN".split(),
        "dol": "3V3 GND D15 D2 D4 RX2 TX2 D5 D18 D19 D21 RX0 TX0 D22 D23".split(),
        "uzyte": {("dol", "D4"): "dht1", ("gora", "D27"): "dht2", ("dol", "D18"): "1w",
                  ("gora", "D32"): "we1", ("gora", "D33"): "we2",
                  ("dol", "D21"): "sda", ("dol", "D22"): "scl",
                  ("gora", "D25"): "prz1", ("gora", "D26"): "prz2",
                  ("dol", "3V3"): "v", ("dol", "GND"): "gnd"},
        "ksztalt": "okragle",
    },
    "nodemcu": {
        "nazwa": "NodeMCU v2 / v3 (ESP8266)", "modul": "ESP-12", "usb": "prawo",
        "gora": "D0 D1 D2 D3 D4 3V G D5 D6 D7 D8 RX TX G 3V".split(),
        "dol": "A0 G VU S3 S2 S1 SC SO SK G 3V EN RST G VIN".split(),
        "uzyte": {("gora", "D5"): "dht1", ("gora", "D6"): "dht2", ("gora", "D7"): "1w",
                  ("gora", "D2"): "we1", ("gora", "D1"): "prz1",
                  ("gora", "3V"): "v", ("gora", "G"): "gnd"},
        "ksztalt": "okragle",
    },
    "d1r1": {
        "nazwa": "Wemos D1 R1 (ESP8266)", "modul": "ESP-12F", "usb": "lewo",
        "gora": ["D15", "D14", "", "GND", "D13", "D12", "D11", "D10", "D9", "D8", None,
                 "D7", "D6", "D5", "D4", "D3", "D2", "D1", "D0"],
        "dol": ["", "5V", "RESET", "3.3V", "5V", "GND", "GND", "VIN", None,
                "A0", "", "", "", "", ""],
        "uzyte": {("gora", "D5"): "dht1", ("gora", "D6"): "dht2", ("gora", "D7"): "1w",
                  ("gora", "D4"): "we1", ("gora", "D3"): "prz1",
                  ("dol", "3.3V"): "v", ("dol", "GND"): "gnd"},
        "ksztalt": "kwadratowe",
    },
    # T-Display i S2 Mini: widok od strony elementów, obrócony tak, że USB jest po lewej
    "tdisplay": {
        "nazwa": "LilyGO T-Display (ESP32)", "modul": {"pl": 'ekran 1,14"', "en": '1.14" screen'}, "usb": "lewo",
        "gora": "3V G G 12 13 15 2 17 22 21 G G".split(),
        "dol": "5V G 27 26 25 33 32 39 38 37 36 3V".split(),
        "uzyte": {("dol", "27"): "dht1", ("dol", "26"): "dht2", ("dol", "25"): "1w",
                  ("dol", "33"): "we1", ("dol", "32"): "we2",
                  ("gora", "17"): "sda", ("gora", "13"): "scl",
                  ("gora", "21"): "prz1", ("gora", "22"): "prz2",
                  ("gora", "3V"): "v", ("gora", "G"): "gnd"},
        "ksztalt": "okragle",
    },
    "c3oled": {
        "nazwa": {"pl": 'ESP32-C3 + OLED 0,42"', "en": 'ESP32-C3 + OLED 0.42"'}, "modul": None, "usb": "lewo",
        "gora": "10 9 8 7 6 5 4 3".split(),
        "dol": "V5 GD V3 RX TX 2 1 0".split(),
        "uzyte": {("gora", "3"): "dht1", ("gora", "4"): "dht2", ("gora", "10"): "1w",
                  ("dol", "2"): "we1", ("dol", "1"): "we2",
                  ("gora", "5"): "sda", ("gora", "6"): "scl",
                  ("gora", "7"): "prz1", ("dol", "0"): "prz2",
                  ("dol", "V3"): "v", ("dol", "GD"): "gnd"},
        "ksztalt": "okragle",
    },
    "s2mini": {
        "nazwa": "Wemos S2 Mini (ESP32-S2)", "modul": None, "usb": "lewo", "h": 270, "legenda": True,
        "gora": "3V3 12 11 9 7 5 3 EN".split(),
        "gora_w": "14 13 10 8 6 4 2 1".split(),
        "dol_w": "15 GND 16 18 33 35 37 39".split(),
        "dol": "VBUS GND 17 21 34 36 38 40".split(),
        "uzyte": {("dol_w", "16"): "dht1", ("dol_w", "18"): "dht2", ("dol_w", "33"): "1w",
                  ("dol_w", "35"): "we1", ("dol_w", "37"): "we2",
                  ("gora_w", "8"): "sda", ("gora", "9"): "scl",
                  ("dol_w", "39"): "prz1", ("dol", "40"): "prz2",
                  ("gora", "3V3"): "v", ("dol_w", "GND"): "gnd"},
        "ksztalt": "okragle",
    },
}

ROZSTAW, MARGINES, PRZERWA = 46, 70, 26


def rysuj(klucz, p, jezyk):
    op = OPISY[jezyk]
    n = max(len(p["gora"]), len(p["dol"]))
    szer_plytki = MARGINES * 2 + (n - 1) * ROZSTAW + PRZERWA
    leg = p.get("legenda")   # zamiast odnośników: legenda pod płytką (płytki z podwójnymi rzędami)
    gora_uz = not leg and any(r == "gora" for r, _ in p["uzyte"])
    dol_uz = not leg and any(r == "dol" for r, _ in p["uzyte"])
    x0, y0, h = 40, (128 if gora_uz else 24), p.get("h", 170)          # płytka
    W, H = szer_plytki + 80, y0 + h + (128 if dol_uz else 24) + (126 if leg else 0)
    yg, yd = y0 + 22, y0 + h - 22     # rzędy pinów
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" '
         f'font-family="system-ui,-apple-system,Segoe UI,Roboto,sans-serif">',
         f'<rect width="{W}" height="{H}" rx="16" fill="#f3f5f2"/>',
         f'<rect x="{x0}" y="{y0}" width="{szer_plytki}" height="{h}" rx="10" fill="#17191b"/>']
    # moduł i USB – dla orientacji, jak na zdjęciu
    mx = x0 + szer_plytki - 210 if p["usb"] == "lewo" else x0 + 40
    modul = p["modul"][jezyk] if isinstance(p["modul"], dict) else p["modul"]
    my = y0 + h / 2 - 25
    if modul: s.append(f'<rect x="{mx}" y="{my}" width="170" height="50" rx="4" fill="#9aa1a6"/>'
             f'<text x="{mx + 85}" y="{my + 30}" font-size="15" text-anchor="middle" fill="#1d1f21">{html.escape(modul)}</text>')
    ux = x0 - 12 if p["usb"] == "lewo" else x0 + szer_plytki - 34
    s.append(f'<rect x="{ux}" y="{y0 + h / 2 - 20}" width="46" height="40" rx="4" fill="#c9ccce"/>'
             f'<text x="{ux + 23}" y="{y0 + h / 2 + 5}" font-size="13" text-anchor="middle" fill="#1d1f21">USB</text>')
    nx = x0 + szer_plytki / 2
    s.append(f'<text x="{nx}" y="{y0 + h / 2 + 6}" font-size="17" font-weight="600" '
             f'text-anchor="middle" fill="#e8ebe6" opacity=".9">{html.escape(p["nazwa"][jezyk] if isinstance(p["nazwa"], dict) else p["nazwa"])}</text>')
    if p["usb"] == "prawo":  # nazwa nie może nachodzić na moduł
        s[-1] = s[-1].replace(f'x="{x0 + szer_plytki / 2}"', f'x="{x0 + szer_plytki / 2 + 90}"')
    uzyte_raz = set()
    legenda = []
    rzedy = [("gora", yg, -1), ("dol", yd, 1)]
    if "gora_w" in p:
        rzedy += [("gora_w", yg + 58, -1), ("dol_w", yd - 58, 1)]
    for rzad, y, kier in rzedy:
        x = x0 + MARGINES
        for etyk in p[rzad]:
            if etyk is None:
                x += PRZERWA
                continue
            funk = p["uzyte"].get((rzad, etyk))
            if funk and (rzad, etyk) in uzyte_raz:
                funk = None   # ten sam opis drugi raz w rzędzie (np. G, 3V) – zaznacz tylko pierwszy
            if funk:
                uzyte_raz.add((rzad, etyk))
            kol = KOLORY[KAT[funk]] if funk else None
            if p["ksztalt"] == "kwadratowe":
                s.append(f'<rect x="{x - 9}" y="{y - 9}" width="18" height="18" rx="2" '
                         f'fill="{kol or "#3a3d40"}" stroke="{"#fff" if kol else "#6b7075"}" stroke-width="2"/>')
            else:
                s.append(f'<circle cx="{x}" cy="{y}" r="9" fill="{kol or "#b9bdc0"}" '
                         f'stroke="{"#fff" if kol else "#6b7075"}" stroke-width="{3 if kol else 2}"/>')
            if etyk:
                ly = y + 27 if kier < 0 else y - 19
                s.append(f'<text x="{x}" y="{ly}" font-size="13" text-anchor="middle" '
                         f'fill="{"#fff" if kol else "#c7cbc5"}" font-weight="{700 if kol else 400}">{etyk}</text>')
            if funk and (leg or rzad.endswith("_w")):
                legenda.append((etyk, funk, kol))
            elif funk:
                # odnośnik na zewnątrz płytki, tekst pod kątem 45°
                y1 = y0 - 8 if kier < 0 else y0 + h + 8
                y2 = y1 + kier * 16
                s.append(f'<line x1="{x}" y1="{y + kier * 10}" x2="{x}" y2="{y2}" stroke="{kol}" stroke-width="2.5"/>')
                tx, ty = x + 4, y2 + kier * 6
                s.append(f'<text x="{tx}" y="{ty}" font-size="15" font-weight="700" fill="{kol}" '
                         f'transform="rotate({-45 if kier < 0 else 45} {tx} {ty})">{html.escape(op[funk])}</text>')
            x += ROZSTAW
    if legenda:
        kolejnosc = list(OPISY[jezyk])
        legenda.sort(key=lambda e: kolejnosc.index(e[1]))
        kol_szer = (W - 80) / 3
        for i, (etyk, funk, kol) in enumerate(legenda):
            lx = 40 + (i % 3) * kol_szer
            ly = y0 + h + 36 + (i // 3) * 30
            s.append(f'<circle cx="{lx + 9}" cy="{ly - 5}" r="8" fill="{kol}"/>'
                     f'<text x="{lx + 24}" y="{ly}" font-size="15" fill="#1d1f21"><tspan font-weight="700">{html.escape(etyk)}</tspan> '
                     f'<tspan fill="{kol}" font-weight="700">{html.escape(op[funk].replace(etyk, "").strip(" ()") or op[funk])}</tspan></text>')
    s.append("</svg>\n")
    (IMG / f"pinout-{klucz}{'' if jezyk == 'pl' else '-en'}.svg").write_text("\n".join(s), encoding="utf-8")
    return W, H


if __name__ == "__main__":
    for klucz, p in PLYTKI.items():
        for jezyk in ("pl", "en"):
            print(klucz, jezyk, rysuj(klucz, p, jezyk))
