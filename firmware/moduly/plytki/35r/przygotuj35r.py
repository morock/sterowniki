#!/usr/bin/env python3
"""Składa wspólny program 2,8" (pogodynka.yaml + kociol.yaml + pliki .h) w wersji
na płytkę 3,5" Sunton ESP32-3248S035R: zwykły ESP32 (4 MB flash, bez PSRAM), ekran
ST7796 320x480, dotyk rezystancyjny XPT2046.

Płytka jest bliską krewną CYD 2,8", więc różnic jest mało:
  - ekran ST7796 i dotyk na jednej magistrali SPI (CLK 14, MOSI 13, MISO 12), podświetlenie IO27,
  - drugi czujnik DHT / DS18B20 na IO21 (IO27 to tu podświetlenie),
  - rysowanie powiększone do 480x320 (../35/plytka35.h, plytka35r_cyfry.h),
  - mniejszy bufor rysowania, bo ekran ma dwa razy więcej punktów, a pamięci jest tyle samo.
Karta SD, dioda RGB, głośnik IO26, fotorezystor IO34, przycisk BOOT: jak na 2,8". Bez radia (za mało flash).

Użycie:  python przygotuj35r.py [katalog_kompilacji]   (domyślnie ~\\dev\\esphome-kociol35r)
secrets.yaml w katalogu kompilacji trzeba mieć osobno (nie jest kopiowany ani czytany).
"""
import importlib.util
import pathlib
import re
import shutil
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent))
import zamiana  # noqa: E402

TU = pathlib.Path(__file__).resolve().parent
MOD = TU.parents[1]
CEL = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path.home() / "dev" / "esphome-kociol35r").resolve()

# wersja warstwy (dopisywana do wersji wspólnego programu, np. 0.31-35r.01)
WERSJA = "35r.01"

_s = importlib.util.spec_from_file_location("przygotuj7", TU.parent / "7" / "przygotuj7.py")
P7 = importlib.util.module_from_spec(_s)
_s.loader.exec_module(P7)


def zamien(nazwa, tekst, stare, nowe, ile=1):
    wynik, n = zamiana.zamien(tekst, stare, nowe, ile)
    if n != ile:
        sys.exit(f"przygotuj35r.py: {nazwa}: oczekiwano {ile} wystąpień, jest {n}:\n{stare}")
    return wynik


def wytnij(nazwa, tekst, wzor, nowe):
    m = re.search(wzor, tekst, re.S)
    if not m:
        sys.exit(f"przygotuj35r.py: {nazwa}: nie znaleziono:\n{wzor}")
    return tekst.replace(m.group(0), nowe, 1)


def pogodynka_yaml(t):
    z = lambda s, n, ile=1: zamien("pogodynka.yaml", t, s, n, ile)
    w = lambda wz, n: wytnij("pogodynka.yaml", t, wz, n)
    t = z("  includes:\n    - jezyk.h  # pierwszy: podmienia lv_label_set_text i str_sprintf\n    - jezyk_en.h\n    - ekran.h\n", "  includes:\n    - jezyk.h  # pierwszy: podmienia lv_label_set_text i str_sprintf\n    - jezyk_en.h\n    - plytka35.h\n    - ekran.h\n")
    t = z("    - duze_cyfry.h\n", "    - duze_cyfry.h\n    - plytka35r_cyfry.h\n")
    t = z("  build_flags:\n", "  build_flags:\n    - -DPLYTKA35R\n")
    # ST7796: sekwencja startowa i obrót z ESPHome, bez rozpoznawania sterownika
    t = z("          id(lcd).set_init_sequence(sz.init, sz.dlugosc);\n"
          "          id(lcd).set_model(pogoda::EK_TXT[pogoda::wyswietlacz.uzyty()]);\n",
          "          (void) sz;\n")
    t = z("      - lambda: 'pogoda::wyswietlacz.madctl(id(lcd), id(orientacja));'\n", "", 2)
    t = z("  # przed startem LVGL: obejście alokatora pamięci na ESP32 bez PSRAM (pogoda.h)\n",
          "  # 3,5\": duże cyfry 36 / 48 / 64 (plytka35r_cyfry.h)\n"
          "  - priority: 950\n    then:\n"
          "      - lambda: 'pogoda::cyfry35_ustaw(id(f35_c36).get_lv_font(), id(f35_c48).get_lv_font(), id(f35_c64).get_lv_font());'\n"
          "  # przed startem LVGL: obejście alokatora pamięci na ESP32 bez PSRAM (pogoda.h)\n")
    t = z("ESP32-2432S028 2.8\\\" 320x240", "ESP32-3248S035R 3.5\\\" 480x320")
    # drugi czujnik IO21, podświetlenie IO27 (na 2,8" odwrotnie)
    t = z("pogoda::czujniki.ustaw(1, 27, id(dht2), id(ow2));", "pogoda::czujniki.ustaw(1, 21, id(dht2), id(ow2));")
    t = z("    pin: { number: GPIO27, allow_other_uses: true }\n", "    pin: { number: GPIO21, allow_other_uses: true }\n")
    t = z("  - platform: dht\n    id: dht2\n    pin:\n      number: GPIO27\n",
          "  - platform: dht\n    id: dht2\n    pin:\n      number: GPIO21\n")
    t = z("  - platform: ledc\n    pin: GPIO21\n    id: backlight_pwm\n", "  - platform: ledc\n    pin: GPIO27\n    id: backlight_pwm\n")
    # ekran i dotyk na jednej magistrali
    t = w(r"\nspi:\n  - id: spi_lcd\n.*?interface: software\n",
          "\nspi:\n  - id: spi_lcd\n    clk_pin: GPIO14\n    mosi_pin: GPIO13\n    miso_pin:\n      number: GPIO12\n"
          "      ignore_strapping_warning: true\n    interface: spi2\n")
    t = z("    model: ESP32-2432S028-7789   # wymiary i piny; sekwencję startową podmienia ekran.h\n",
          "    model: ST7796\n    cs_pin:\n      number: GPIO15\n      ignore_strapping_warning: true\n"
          "    dc_pin:\n      number: GPIO2\n      ignore_strapping_warning: true\n"
          "    color_order: BGR\n    invert_colors: false\n")
    t = z("    spi_id: spi_dotyk\n", "    spi_id: spi_lcd\n")
    t = z("      x_min: 200\n      x_max: 3750\n      y_min: 240\n      y_max: 3800\n",
          "      x_min: 200\n      x_max: 3800\n      y_min: 200\n      y_max: 3800\n")
    # dotyk: domyślnie tryb 4 (odbicie X i Y), jak w Pogodynce 3,5"
    t = z("            auto c = id(dotyk_tryb).make_call();\n            c.set_index(1);\n",
          "            auto c = id(dotyk_tryb).make_call();\n            c.set_index(3);\n")
    t = z("active_index().value_or(1)", "active_index().value_or(3)", t.count("active_index().value_or(1)"))
    t = z("    initial_option: \"2: XY, odbicie X\"\n", "    initial_option: \"4: XY, odbicie X i Y\"\n")
    # czcionki
    t = z("  buffer_size: 10%\n  rotation: 90\n", "  buffer_size: 10%\n  rotation: 90\n  default_font: montserrat_18\n")
    t = z("  top_layer:\n    widgets:\n",
          "  top_layer:\n    widgets:\n"
          + "".join(f"      - label: {{ hidden: true, text: \"\", text_font: {f} }}\n"
                    for f in ["montserrat_16", "montserrat_18", "montserrat_20", "montserrat_26",
                              "f35_c36", "f35_c48", "f35_c64"]))
    t = z("\nlvgl:\n",
          "\n# 3,5\": duże cyfry (te same znaki co duze_cyfry.h); 2 bity na punkt - oszczędność flash\nfont:\n"
          + "".join("  - file: { type: gfonts, family: Montserrat, weight: 500 }\n"
                    f"    id: f35_c{r}\n    size: {r}\n    bpp: {b}\n    glyphs: \"%+,-.0123456789:°\"\n"
                    for r, b in [(36, 4), (48, 4), (64, 2)])
          + "\nlvgl:\n")
    return t


def ekran_h(t):
    z = lambda s, n: zamien("ekran.h", t, s, n)
    t = z("  void rozpoznaj() {\n", "  void rozpoznaj() {\n#ifdef PLYTKA35R\n    surowe_ = \"ST7796 320x480\";\n    return;\n#endif\n")
    return z("  std::string opis() const { return std::string(EK_TXT[uzyty_]) + \" (\" + TL(skad_) + \")\"; }",
             "  std::string opis() const { return \"ST7796 320x480 (ESP32-3248S035R)\"; }")


def kociol_yaml(t):
    return zamien("kociol.yaml", t, "  buffer_size: 5%   # zamiast 10% - oszczędność RAM\n",
                  "  buffer_size: 4%   # 3,5\": 12 kB (na 2,8\" 8 kB)\n")


def io21(t):  # opisy drugiego złącza czujnika
    return t.replace("IO27", "IO21")


ZMIANY = {
    "pogodynka.yaml": pogodynka_yaml,
    "ekran.h": ekran_h,
    "kociol.yaml": kociol_yaml,
    "ekrany.h": lambda t: io21(P7.ekrany_h(t)),
    "info.h": io21,
    "rekuperacja.h": io21,
}


def main():
    CEL.mkdir(parents=True, exist_ok=True)
    pliki = {p.name: p.read_text(encoding="utf-8-sig")
             for p in [MOD / "pogodynka.yaml", MOD / "kociol.yaml", *MOD.glob("piec*.yaml"), *MOD.glob("jezyk_*.yaml"), *MOD.glob("zdalny*.yaml"), *MOD.glob("podzial*.*"), MOD / "duzy_program.yaml", MOD / "pilot.yaml", *sorted(MOD.glob("*.h"))]}
    for nazwa, f in ZMIANY.items():
        pliki[nazwa] = f(pliki[nazwa])
    for p in [*TU.glob("*.h"), TU.parent / "35" / "plytka35.h"]:
        pliki[p.name] = p.read_text(encoding="utf-8-sig")
    w = re.search(r'^  wersja: "([^"]+)"', pliki["kociol.yaml"], re.M)
    if not w:
        sys.exit("przygotuj35r.py: kociol.yaml: brak 'wersja'")
    wersja = f"{w.group(1)}-{WERSJA}"
    for p in TU.glob("*.yaml"):
        pliki[p.name] = p.read_text(encoding="utf-8-sig").replace("@WERSJA@", wersja)
    for nazwa, tekst in pliki.items():
        (CEL / nazwa).write_text(tekst, encoding="utf-8", newline="\n")
    shutil.copy2(TU / "changelog.txt", CEL / "changelog35r.txt")
    shutil.copytree(MOD / "skladniki", CEL / "skladniki", dirs_exist_ok=True)
    if not (CEL / "secrets.yaml").exists():
        print(f"UWAGA: brak {CEL / 'secrets.yaml'}")
    print(f"Gotowe: {CEL}  (wersja {wersja})")


if __name__ == "__main__":
    main()
