#!/usr/bin/env python3
"""Składa wspólny program 2,8" (pogodynka.yaml + kociol.yaml + pliki .h) w wersji
na płytkę 3,5" Guition JC3248W535C: ESP32-S3 (16 MB flash, 8 MB PSRAM), ekran IPS 320x480
QSPI (AXS15231), dotyk pojemnościowy, karta SD, wzmacniacz I2S, bateria.

Kod programu zostaje ten sam. Zamiany niezależne od płytki (Radio, przeliczanie ekranu)
są brane z przygotuj43.py i przygotuj7.py, tu jest tylko to, co na 3,5" jest inne:
  - procesor ESP32-S3 + PSRAM octal,
  - ekran QSPI (mipi_spi, JC3248W535): CLK 47, D0-D3 21/48/40/39, CS 45; dotyk I2C 4/8,
  - podświetlenie IO1, dźwięk I2S IO2/42/41 (panel35.yaml), karta SD IO10-IO13,
  - DHT / DS18B20 na IO17 i IO18, przycisk BOOT IO0,
  - rysowanie powiększone do 480x320 (plytka35.h, plytka35_cyfry.h).
Bateria: samo napięcie z dzielnika na IO5 (bateria.h, tryb adc), bez prądu i mAh.

Użycie:  python przygotuj35.py [katalog_kompilacji]   (domyślnie ~\\dev\\esphome-kociol35)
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
CEL = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path.home() / "dev" / "esphome-kociol35").resolve()

# wersja warstwy 3,5" (dopisywana do wersji wspólnego programu, np. 0.31-35.01)
WERSJA_35 = "35.03"


def modul(nazwa, plik):
    s = importlib.util.spec_from_file_location(nazwa, plik)
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


P43 = modul("przygotuj43", TU.parent / "43" / "przygotuj43.py")
P7 = modul("przygotuj7", TU.parent / "7" / "przygotuj7.py")
P43.IO_A, P43.IO_B = 17, 18   # czujniki; miernik INA219 (gdyby był) na tych samych pinach
P43.BAT_SDA, P43.BAT_SCL = 18, 17


def z35(t):
    return t.replace("PLYTKA43", "PLYTKA35").replace("4,3\\\"", "3,5\\\"").replace("4,3\"", "3,5\"")


def zamien(nazwa, tekst, stare, nowe, ile=1):
    wynik, n = zamiana.zamien(tekst, stare, nowe, ile)
    if n != ile:
        sys.exit(f"przygotuj35.py: {nazwa}: oczekiwano {ile} wystąpień, jest {n}:\n{stare}")
    return wynik


def wytnij(nazwa, tekst, wzor, nowe):
    m = re.search(wzor, tekst, re.S)
    if not m:
        sys.exit(f"przygotuj35.py: {nazwa}: nie znaleziono:\n{wzor}")
    return tekst.replace(m.group(0), nowe, 1)


def pogodynka_yaml(t):
    t = z35(P43.pogodynka_yaml(t))
    z = lambda s, n, ile=1: zamien("pogodynka.yaml", t, s, n, ile)
    w = lambda wz, n: wytnij("pogodynka.yaml", t, wz, n)
    # ESP32-S3: program tak duży, że linker nie sięga do stałych; tryb ppa jest tylko na P4
    t = z("    - -DPLYTKA35\n    - -Wl,--wrap=ppa_register_client\n", "    - -DPLYTKA35\n    - -Wa,--text-section-literals\n")
    t = z("    - plytka43.h\n", "    - plytka35.h\n")
    t = z("    - plytka43_cyfry.h\n", "    - plytka35_cyfry.h\n")
    t = w(r"  # 3,5\": duże cyfry 72 / 96[^\n]*\n  - priority: 950\n    then:\n      - lambda: 'pogoda::cyfry7_ustaw[^\n]*\n",
          "  # 3,5\": duże cyfry 64 z czcionki ESPHome (plytka35_cyfry.h)\n  - priority: 950\n    then:\n"
          "      - lambda: 'pogoda::cyfry35_ustaw(id(f35_c64).get_lv_font());'\n")
    t = z("ESP32-2432S028 2.8\\\" 320x240", "JC3248W535C 3.5\\\" 480x320")
    # procesor i pamięć
    t = w(r"\nesp32:\n  variant: esp32p4\n.*?      CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC: y\n",
          "\nesp32:\n  board: esp32-s3-devkitc-1\n  variant: esp32s3\n  flash_size: 16MB\n"
          "  framework:\n    type: esp-idf\n    sdkconfig_options:\n"
          "      # 3,5\": bufory Wi-Fi, sieci i TLS oraz większe przydziały pamięci w PSRAM\n"
          "      CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP: y\n"
          "      CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC: y\n"
          "      CONFIG_SPIRAM_USE_MALLOC: y\n"
          "      CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL: \"4096\"\n"
          "      CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL: \"49152\"\n"
          "      # najniższy próg zaniku zasilania: mniej restartów przy przejściu z USB na baterię\n"
          "      CONFIG_ESP_BROWNOUT_DET_LVL_SEL_0: y\n")
    t = z("      enable_idf_experimental_features: true\n", "")
    t = w(r"\npsram:\n  mode: hex\n.*?  logs:\n    gt911: INFO\n", "\npsram:\n  mode: octal\n  speed: 80MHz\n\nlogger:\n  logs:\n")
    # ekran, dotyk, podświetlenie, przycisk
    t = z("  - platform: ledc\n    pin: GPIO23\n    id: backlight_pwm\n", "  - platform: ledc\n    pin: GPIO1\n    id: backlight_pwm\n")
    t = z("\nexternal_components:\n  - source: { type: local, path: skladniki }\n    components: [mipi_dsi]\n", "")  # tylko 4,3"
    t = w(r"\ndisplay:\n  - platform: mipi_dsi\n.*?    reset_pin: GPIO3\n",
          "\nspi:\n  - id: spi_lcd\n    type: quad\n    interface: spi2   # spi3 = karta SD (dziennik.h)\n"
          "    clk_pin: GPIO47\n    data_pins: [GPIO21, GPIO48, GPIO40, GPIO39]\n"
          "\ndisplay:\n  - platform: mipi_spi\n    model: JC3248W535\n    id: lcd\n    spi_id: spi_lcd\n"
          "    auto_clear_enabled: false\n    update_interval: never\n\n"
          "touchscreen:\n  - platform: axs15231\n    id: dotyk\n    i2c_id: i2c_exp\n    display: lcd\n")
    t = z("      number: GPIO35\n      inverted: true\n", "      number: GPIO0\n      inverted: true\n")
    t = z("GLOSNIK (KODEK ES8311)", "GLOSNIK (WZMACNIACZ I2S)")
    # czcionki
    t = z("  default_font: montserrat_28\n", "  default_font: montserrat_18\n")
    t = w(r"(?:      - label: \{ hidden: true, text: \"\", text_font: \w+ \}\n)+",
          "".join(f"      - label: {{ hidden: true, text: \"\", text_font: {f} }}\n"
                  for f in ["montserrat_16", "montserrat_18", "montserrat_20", "montserrat_26",
                            "montserrat_36", "montserrat_48", "f35_c64"]))
    t = w(r"\n# 3,5\": duże cyfry 72 i 96.*?\nlvgl:\n",
          "\n# 3,5\": duże cyfry 64 (te same znaki co duze_cyfry.h)\nfont:\n"
          "  - file: { type: gfonts, family: Montserrat, weight: 500 }\n"
          "    id: f35_c64\n    size: 64\n    bpp: 4\n    glyphs: \"%+,-.0123456789:°\"\n\nlvgl:\n")
    return t


def ekran_h(t):
    t = z35(P43.ekran_h(t))
    t = zamien("ekran.h", t, "MIPI-DSI 480x800", "QSPI 320x480")
    return zamien("ekran.h", t, "DSI 480x800 ST7701 (JC4880P443)", "QSPI 320x480 AXS15231 (JC3248W535)")


def kociol_yaml(t):
    t = z35(P43.kociol_yaml(t))
    t = zamien("kociol.yaml", t, "    - skrzynka43.h\n", "")  # tylko 4,3"
    t = zamien("kociol.yaml", t, "  sda: GPIO7\n  scl: GPIO8\n", "  sda: GPIO4\n  scl: GPIO8\n")
    return zamien("kociol.yaml", t, "na plytce (kodek ES8311, zlacze SPK)", "na plytce (wzmacniacz I2S, zlacze glosnika)")


def ekrany_h(t):
    return zamien("ekrany.h", z35(P43.ekrany_h(t)), "kodek ES8311, zlacze SPK", "wzmacniacz I2S, zlacze glosnika")


ZMIANY = {
    "pogodynka.yaml": pogodynka_yaml,
    "ekran.h": ekran_h,
    "dziennik.h": P7.dziennik_h,        # karta SD na tych samych pinach co 7"
    "kociol.yaml": kociol_yaml,
    "wejscia.h": P7.wejscia_h,          # wejścia wprost IO17 / IO18
    "urzadzenia.h": P7.urzadzenia_h,
    "bateria.h": lambda t: z35(P43.bateria_h(t)),
    # miekkie_i2c.h bez zmian: ESP32-S3 ma te same rejestry co ESP32, a oryginał oddaje piny I2C dotyku (IO4 / IO8) w całości
    "ekrany.h": ekrany_h,
    "kociol_ui.h": P43.kociol_ui_h,
    "pogoda.h": lambda t: z35(P43.pogoda_h(t)),
}


def main():
    CEL.mkdir(parents=True, exist_ok=True)
    pliki = {p.name: p.read_text(encoding="utf-8-sig")
             for p in [MOD / "pogodynka.yaml", MOD / "kociol.yaml", *MOD.glob("piec*.yaml"), *MOD.glob("jezyk_*.yaml"), *MOD.glob("zdalny*.yaml"), *MOD.glob("podzial*.*"), *sorted(MOD.glob("*.h"))]}
    for nazwa, f in ZMIANY.items():
        pliki[nazwa] = f(pliki[nazwa])
    for p in [*TU.glob("*.h"), TU.parent / "43" / "radio43.h", TU.parent / "43" / "radio43_stacje.h"]:
        pliki[p.name] = p.read_text(encoding="utf-8-sig")
    w = re.search(r'^  wersja: "([^"]+)"', pliki["kociol.yaml"], re.M)
    if not w:
        sys.exit("przygotuj35.py: kociol.yaml: brak 'wersja'")
    wersja = f"{w.group(1)}-{WERSJA_35}"
    for p in TU.glob("*.yaml"):
        pliki[p.name] = p.read_text(encoding="utf-8-sig").replace("@WERSJA@", wersja)
    for nazwa, tekst in pliki.items():
        (CEL / nazwa).write_text(tekst, encoding="utf-8", newline="\n")
    shutil.copy2(TU / "changelog.txt", CEL / "changelog35.txt")
    if not (CEL / "secrets.yaml").exists():
        print(f"UWAGA: brak {CEL / 'secrets.yaml'}")
    print(f"Gotowe: {CEL}  (wersja {wersja})")


if __name__ == "__main__":
    main()
