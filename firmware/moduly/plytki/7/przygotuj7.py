#!/usr/bin/env python3
"""Składa wspólny program (firmware/moduly) w wersji
na płytkę 7" ESP32-8048S070C (ESP32-S3, 8 MB PSRAM, ekran RGB 800x480, dotyk GT911).

Kod programu zostaje ten sam - każda poprawka w 2,8" trafia na 7" przy następnym
uruchomieniu tego skryptu. Zmieniane są tylko miejsca zależne od płytki (dokładne
zamiany tekstu; gdy w 2,8" coś się zmieni, skrypt przerywa i mówi, której zamiany
nie da się zrobić):
  - procesor ESP32-S3 + PSRAM, ustawienia pamięci sprawdzone na Pogodynce 7",
  - ekran RGB (mipi_rgb) zamiast SPI, bez rozpoznawania sterownika; obrót o 180 stopni w sterowniku ekranu,
  - dotyk GT911 na I2C IO19/IO20 (ta sama magistrala co ekspander PCF8575),
  - podświetlenie IO2 (1 kHz), bez diody RGB, głośnika i czujnika światła,
  - DHT / DS18B20 na IO17 i IO18 (jedyne wolne piny), karta SD: CS10 MOSI11 CLK12 MISO13,
  - rysowanie powiększone do 800x480 (plytka7.h, plytka7_cyfry.h).

Użycie:  python przygotuj7.py [katalog_kompilacji]   (domyślnie ~\\dev\\esphome-kociol7)
secrets.yaml w katalogu kompilacji trzeba mieć osobno (nie jest kopiowany ani czytany).
"""
import pathlib
import re
import shutil
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent))
import zamiana  # noqa: E402

TU = pathlib.Path(__file__).resolve().parent
MOD = TU.parents[1]   # firmware/moduly - wspólny program (pogodynka.yaml + kociol.yaml + *.h)
POG = KOC = MOD
CEL = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path.home() / "dev" / "esphome-kociol7").resolve()

# wersja warstwy 7" (dopisywana do wersji wspólnego programu, np. 0.25.7-7.01)
WERSJA_7 = "7.03"


def zamien(nazwa, tekst, stare, nowe, ile=1):
    wynik, n = zamiana.zamien(tekst, stare, nowe, ile)
    if n != ile:
        sys.exit(f"przygotuj7.py: {nazwa}: oczekiwano {ile} wystąpień, jest {n}:\n{stare}")
    return wynik


# ---------------------------------------------------------------------
#  pogodynka.yaml - baza programu
# ---------------------------------------------------------------------
def pogodynka_yaml(t):
    z = lambda s, n, ile=1: zamien("pogodynka.yaml", t, s, n, ile)
    # plytka7.h jako pierwszy (makra przeliczające ekran), cyfry 7" zaraz po duze_cyfry.h
    t = z("  includes:\n    - jezyk.h  # pierwszy: podmienia lv_label_set_text i str_sprintf\n    - jezyk_en.h\n    - ekran.h\n", "  includes:\n    - jezyk.h  # pierwszy: podmienia lv_label_set_text i str_sprintf\n    - jezyk_en.h\n    - plytka7.h\n    - ekran.h\n")
    t = z("    - duze_cyfry.h\n", "    - duze_cyfry.h\n    - plytka7_cyfry.h\n")
    t = z("  build_flags:\n", "  build_flags:\n    - -DPLYTKA7\n    - -Wa,--text-section-literals\n")  # ESP32-S3: program tak duży, że linker nie sięga do stałych (jak na 3,5")
    # bez wgrywania sekwencji startowej SPI i bez MADCTL (ekran RGB nie ma sterownika SPI)
    t = z("          id(lcd).set_init_sequence(sz.init, sz.dlugosc);\n"
          "          id(lcd).set_model(pogoda::EK_TXT[pogoda::wyswietlacz.uzyty()]);\n",
          "          (void) sz;\n")
    t = z("      - lvgl.display.set_rotation: !lambda 'return id(orientacja) ? 270 : 90;'\n"
          "      - lambda: 'pogoda::wyswietlacz.madctl(id(lcd), id(orientacja));'\n",
          "      # 7\": obraz obraca sterownik ekranu przy kopiowaniu, bez dodatkowej pamięci; dotyk odwraca dotyk_zastosuj\n"
          "      - lambda: |-\n"
          "          id(lcd).set_rotation(id(orientacja) ? display::DISPLAY_ROTATION_180_DEGREES : display::DISPLAY_ROTATION_0_DEGREES);\n"
          "          lv_obj_invalidate(lv_screen_active());\n"
          "          lv_obj_invalidate(lv_layer_top());\n"
          "      - script.execute: dotyk_zastosuj\n", 2)
    # duże cyfry 7" gotowe przed budową ekranów LVGL
    t = z("  # przed startem LVGL: obejście alokatora pamięci na ESP32 bez PSRAM (pogoda.h)\n",
          "  # 7\": duże cyfry 72 / 96 z czcionek ESPHome (plytka7_cyfry.h)\n"
          "  - priority: 950\n"
          "    then:\n"
          "      - lambda: 'pogoda::cyfry7_ustaw(id(f7_c72).get_lv_font(), id(f7_c96).get_lv_font());'\n"
          "  # przed startem LVGL: obejście alokatora pamięci na ESP32 bez PSRAM (pogoda.h)\n")
    # drugi czujnik: IO18 zamiast IO27 (na ESP32-S3 IO27 to linia pamięci flash)
    t = z("pogoda::czujniki.ustaw(1, 27, id(dht2), id(ow2));", "pogoda::czujniki.ustaw(1, 18, id(dht2), id(ow2));")
    t = z("    pin: { number: GPIO27, allow_other_uses: true }\n", "    pin: { number: GPIO18, allow_other_uses: true }\n")
    t = z("  - platform: dht\n    id: dht2\n    pin:\n      number: GPIO27\n",
          "  - platform: dht\n    id: dht2\n    pin:\n      number: GPIO18\n")

    # procesor, pamięć
    m = re.search(r"\nesp32:\n  board: esp32dev\n  flash_size: 4MB\n  framework:\n    type: esp-idf\n    sdkconfig_options:\n", t)
    if not m:
        sys.exit("przygotuj7.py: pogodynka.yaml: nie znaleziono bloku esp32 (esp32dev / 4MB)")
    t = t.replace(m.group(0),
                  "\nesp32:\n  board: esp32-s3-devkitc-1\n  variant: esp32s3\n  flash_size: 16MB\n"
                  "  framework:\n    type: esp-idf\n    sdkconfig_options:\n"
                  "      # 7\" (ustawienia z Pogodynki 7\"): bufory Wi-Fi, sieci i TLS mogą być w PSRAM,\n"
                  "      # stabilny obraz RGB (program z PSRAM, większa pamięć podręczna)\n"
                  "      CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP: y\n"
                  "      CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC: y\n"
                  "      # 7.02: BEZ restartu obrazu w każdej klatce. Restart napełnia z PSRAM dwa bounce buffery w\n"
                  "      # przerwaniu VSYNC; przy zajętej PSRAM (duży program) trwa to dłużej niż przerwa między\n"
                  "      # klatkami - obraz był przesunięty w górę, a po lewej skakały kreski. ESP-IDF i tak sam\n"
                  "      # restartuje obraz, gdy zgubi jego fragment. Stara Pogodynka 7\" (mały program) działa z y.\n"
                  "      CONFIG_LCD_RGB_RESTART_IN_VSYNC: n\n"
                  "      # obsługa ekranu działa też w czasie zapisu do flash (historia, ustawienia)\n"
                  "      CONFIG_LCD_RGB_ISR_IRAM_SAFE: y\n"
                  "      CONFIG_SPIRAM_XIP_FROM_PSRAM: y\n"
                  "      # większe przydziały pamięci (historia, napisy, odpowiedzi z sieci) do PSRAM, żeby w\n"
                  "      # szybkiej pamięci wewnętrznej zmieścił się bufor rysowania LVGL\n"
                  "      CONFIG_SPIRAM_USE_MALLOC: y\n"
                  "      CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL: \"256\"\n"
                  "      CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL: \"49152\"\n"
                  "      CONFIG_ESP32S3_DATA_CACHE_64KB: y\n"
                  "      CONFIG_ESP32S3_DATA_CACHE_LINE_64B: y\n", 1)
    t = z("      # każdy bufor to ok. 1,6 kB; przy 32 + 32 nagły ruch w sieci potrafił zabrać prawie cały wolny RAM\n"
          "      CONFIG_ESP_WIFI_DYNAMIC_RX_BUFFER_NUM: \"12\"\n"
          "      CONFIG_ESP_WIFI_DYNAMIC_TX_BUFFER_NUM: \"8\"\n", "")  # tu jest PSRAM
    t = z("\nlogger:\n  logs:\n    xpt2046: INFO\n",
          "\npsram:\n  mode: octal\n  speed: 80MHz\n\nlogger:\n"
          "  # USB płytki 7\" to CH340 na UART0 (nie wbudowany USB ESP32-S3)\n"
          "  hardware_uart: UART0\n  logs:\n    gt911: INFO\n")

    # podświetlenie IO2 (1 kHz - przy wyższej częstotliwości ekran zostaje czarny), bez diody i głośnika
    t = z("  - platform: ledc\n    pin: GPIO21\n    id: backlight_pwm\n",
          "  - platform: ledc\n    pin: GPIO2\n    id: backlight_pwm\n    frequency: 1000Hz\n")
    t = z("  - platform: ledc\n    pin: GPIO4\n    id: led_r\n    inverted: true\n",
          "  - platform: template   # 7\": brak diody RGB\n    id: led_r\n    type: float\n"
          "    write_action:\n      - lambda: 'return;'\n")
    t = z("  - platform: ledc\n    pin: GPIO${io_glosnik}\n    id: glosnik_pwm\n",
          "  - platform: template   # 7\": głośnik jeszcze niepodłączony\n    id: glosnik_pwm\n    type: float\n"
          "    write_action:\n      - lambda: 'return;'\n")
    # SPI ekranu i dotyku niepotrzebne
    m = re.search(r"\nspi:\n  - id: spi_lcd\n.*?interface: software\n", t, re.S)
    if not m:
        sys.exit("przygotuj7.py: pogodynka.yaml: nie znaleziono bloku spi")
    t = t.replace(m.group(0), "\n", 1)
    # ekran i dotyk
    m = re.search(r"\ndisplay:\n  - platform: mipi_spi\n.*?\ntouchscreen:\n  - platform: xpt2046\n.*?      y_max: 3800\n", t, re.S)
    if not m:
        sys.exit("przygotuj7.py: pogodynka.yaml: nie znaleziono bloków display / touchscreen")
    t = t.replace(m.group(0),
                  "\ndisplay:\n  - platform: mipi_rgb\n    model: ESP32-8048S070\n    id: lcd\n"
                  "\n"
                  "touchscreen:\n  - platform: gt911\n    id: dotyk\n    display: lcd\n    reset_pin: GPIO38\n", 1)
    # tryb dotyku: GT911 na 7" zawsze bez zamian (lista trybów zostaje, ale nie działa)
    t = z("          int m = (int) id(dotyk_tryb).active_index().value_or(1);\n",
          "          int m = id(orientacja) ? 3 : 0;  // 7\": GT911 bez zamian osi, po obrocie o 180 stopni obie odbite\n")
    # brak fotorezystora (IO34 nie istnieje jako ADC na ESP32-S3)
    m = re.search(r"  - platform: adc\n    pin: GPIO34\n    id: swiatlo\n.*?      - delta: 0\.01\n", t, re.S)
    if not m:
        sys.exit("przygotuj7.py: pogodynka.yaml: nie znaleziono czujnika światła (adc GPIO34)")
    t = t.replace(m.group(0),
                  "  - platform: template   # 7\": brak fotorezystora - jasność bez czujnika\n"
                  "    id: swiatlo\n    name: \"Czujnik światła\"\n    entity_category: diagnostic\n"
                  "    unit_of_measurement: \"V\"\n    update_interval: never\n    lambda: 'return NAN;'\n", 1)
    # LVGL: bufor w PSRAM (przy mniejszym ESPHome bierze wewnętrzny RAM i brakuje go na Wi-Fi),
    # domyślna czcionka 28 (= 14 na 2,8"), bez obrotu
    # LVGL: mały bufor rysowania w szybkiej pamięci wewnętrznej (4% = 30 kB) - mniej ruchu w PSRAM,
    # z którego czyta ekran RGB (sprawdzone w 7.02 razem z RESTART_IN_VSYNC: n); przy 25% ESPHome brał 192 kB
    # wewnętrznej i brakowało jej na Wi-Fi. Domyślna czcionka 28 (= 14 na 2,8"), bez obrotu.
    t = z("  buffer_size: 10%\n  rotation: 90\n", "  buffer_size: 4%\n  default_font: montserrat_28\n")
    # ukryte napisy włączają czcionki 7" (LVGL dołącza tylko używane)
    t = z("  top_layer:\n    widgets:\n",
          "  top_layer:\n    widgets:\n"
          + "".join(f"      - label: {{ hidden: true, text: \"\", text_font: {f} }}\n"
                    for f in ["montserrat_24", "montserrat_28", "montserrat_32", "montserrat_40",
                              "montserrat_48", "f7_c72", "f7_c96"]))
    # czcionki ESPHome na duże cyfry 7"
    t = z("\nlvgl:\n",
          "\n# 7\": duże cyfry 72 i 96 (te same znaki co duze_cyfry.h)\n"
          "font:\n"
          "  - file: { type: gfonts, family: Montserrat, weight: 500 }\n"
          "    id: f7_c72\n    size: 72\n    bpp: 4\n    glyphs: \"%+,-.0123456789:°\"\n"
          "  - file: { type: gfonts, family: Montserrat, weight: 500 }\n"
          "    id: f7_c96\n    size: 96\n    bpp: 4\n    glyphs: \"%+,-.0123456789:°\"\n"
          "\nlvgl:\n")
    return t


# ---------------------------------------------------------------------
#  pliki .h Pogodynki
# ---------------------------------------------------------------------
def ekran_h(t):
    z = lambda s, n: zamien("ekran.h", t, s, n)
    # na 7" nie ma sterownika SPI do rozpoznania (te piny to linie obrazu RGB!)
    t = z("  void rozpoznaj() {\n",
          "  void rozpoznaj() {\n#ifdef PLYTKA7\n    surowe_ = \"RGB 800x480\";\n    return;\n#endif\n")
    t = z("  std::string opis() const { return std::string(EK_TXT[uzyty_]) + \" (\" + TL(skad_) + \")\"; }",
          "#ifdef PLYTKA7\n  std::string opis() const { return \"RGB 800x480 (ESP32-8048S070)\"; }\n#else\n"
          "  std::string opis() const { return std::string(EK_TXT[uzyty_]) + \" (\" + TL(skad_) + \")\"; }\n#endif")
    return t


def dziennik_h(t):
    z = lambda s, n: zamien("dziennik.h", t, s, n)
    t = z("      bus.mosi_io_num = 23;\n      bus.miso_io_num = 19;\n      bus.sclk_io_num = 18;\n",
          "      bus.mosi_io_num = 11;  // 7\": karta SD na IO10-IO13\n      bus.miso_io_num = 13;\n"
          "      bus.sclk_io_num = 12;\n")
    t = z("SPI_DMA_CH_AUTO, SPI_DMA_CH2, SPI_DMA_DISABLED", "SPI_DMA_CH_AUTO, SPI_DMA_CH_AUTO, SPI_DMA_DISABLED")
    t = z("    slot.gpio_cs = GPIO_NUM_5;\n", "    slot.gpio_cs = GPIO_NUM_10;\n")
    return t


# ---------------------------------------------------------------------
#  pliki wspólnego programu (kociol28)
# ---------------------------------------------------------------------
def kociol_yaml(t):
    z = lambda s, n: zamien("kociol.yaml", t, s, n)
    # ekspander PCF8575 na magistrali dotyku (IO19 / IO20); IO16 / IO17 to na 7" linie obrazu
    t = z("i2c:\n  id: i2c_exp\n  sda: GPIO16\n  scl: GPIO17\n", "i2c:\n  id: i2c_exp\n  sda: GPIO19\n  scl: GPIO20\n")
    return t


def wejscia_h(t):
    z = lambda s, n, ile=1: zamien("wejscia.h", t, s, n, ile)
    # wejścia "wprost": IO17 / IO18 zamiast IO16 / IO17, IO35 nie istnieje (pamięć PSRAM)
    t = t.replace("GPIO_NUM_17", "@18@").replace("GPIO_NUM_16", "@17@")
    t = t.replace("@18@", "GPIO_NUM_18").replace("@17@", "GPIO_NUM_17")
    t = z("    wejscie_gpio_(GPIO_NUM_35, false);\n", "")
    t = z("    if (w == WEJ_IO35) return gpio_get_level(GPIO_NUM_35);\n", "")
    return t


def urzadzenia_h(t):
    z = lambda s, n: zamien("urzadzenia.h", t, s, n)
    # na 7" IO23 nie istnieje, a IO19 to dotyk - szukamy I2C tylko na pinach czujników
    t = z("    piny[ile++] = 23;\n    piny[ile++] = 19;\n", "")
    return t


def ekrany_h(t):
    z = lambda s, n: zamien("ekrany.h", t, s, n)
    # szerokość tekstu w jednostkach ekranu 320x240 (porównania i położenia są w tych jednostkach)
    t = z("    x += lv_font_get_glyph_width(f, z, 0);\n  }\n  return x;\n",
          "    x += lv_font_get_glyph_width(f, z, 0);\n  }\n  return p7::lx(x);\n")
    return t


ZMIANY = {
    "pogodynka.yaml": pogodynka_yaml,
    "ekran.h": ekran_h,
    "dziennik.h": dziennik_h,
    "kociol.yaml": kociol_yaml,
    "wejscia.h": wejscia_h,
    "urzadzenia.h": urzadzenia_h,
    "ekrany.h": ekrany_h,
}


def main():
    CEL.mkdir(parents=True, exist_ok=True)
    pliki = {}
    for p in [MOD / "pogodynka.yaml", MOD / "kociol.yaml", *MOD.glob("piec*.yaml"), *MOD.glob("jezyk_*.yaml"), *MOD.glob("zdalny*.yaml"), *MOD.glob("podzial*.*"), *sorted(MOD.glob("*.h"))]:
        pliki[p.name] = p.read_text(encoding="utf-8")
    for nazwa, f in ZMIANY.items():
        pliki[nazwa] = f(pliki[nazwa])
    for p in TU.glob("*.h"):
        pliki[p.name] = p.read_text(encoding="utf-8")
    # plik urządzenia: wersja wspólnego programu + warstwa 7"
    w = re.search(r'^  wersja: "([^"]+)"', pliki["kociol.yaml"], re.M)
    if not w:
        sys.exit("przygotuj7.py: kociol.yaml: brak 'wersja'")
    for p in TU.glob("*.yaml"):
        pliki[p.name] = p.read_text(encoding="utf-8").replace("@WERSJA@", f"{w.group(1)}-{WERSJA_7}")
    for nazwa, tekst in pliki.items():
        (CEL / nazwa).write_text(tekst, encoding="utf-8", newline="\n")
    shutil.copy2(TU / "changelog.txt", CEL / "changelog7.txt")
    if not (CEL / "secrets.yaml").exists():
        print(f"UWAGA: brak {CEL / 'secrets.yaml'}")
    print(f"Gotowe: {CEL}  (wersja {w.group(1)}-{WERSJA_7})")


if __name__ == "__main__":
    main()
