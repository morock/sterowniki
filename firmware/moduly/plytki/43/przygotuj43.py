#!/usr/bin/env python3
"""Składa wspólny program 2,8" (pogodynka.yaml + kociol.yaml + pliki .h) w wersji
na płytkę 4,3" Guition JC4880P443C-I-W:
  ESP32-P4 (16 MB flash, 32 MB PSRAM) + ESP32-C6 jako Wi-Fi/BT (esp_hosted przez SDIO),
  ekran IPS 480x800 MIPI-DSI (ST7701), dotyk pojemnościowy GT911.

Kod programu zostaje ten sam - każda poprawka w 2,8" trafia na 4,3" przy następnym
uruchomieniu tego skryptu. Zmieniane są tylko miejsca zależne od płytki (dokładne
zamiany tekstu; gdy w 2,8" coś się zmieni, skrypt przerywa i mówi, której zamiany
nie da się zrobić):
  - procesor ESP32-P4 + PSRAM, Wi-Fi przez ESP32-C6 (esp32_hosted, SDIO IO14-IO19, reset IO54),
  - ekran MIPI-DSI (mipi_dsi, model JC4880P443, zasilanie DSI z LDO 3) zamiast SPI,
    bez rozpoznawania sterownika; obrót 90 / 270 robi LVGL (jak na 2,8"),
  - dotyk GT911 na I2C IO7 / IO8 (ta sama magistrala co ekspander PCF8575 i kodek audio),
  - podświetlenie IO23, bez diody RGB, buzzera PWM i fotorezystora,
  - głośnik: melodie RTTTL przez kodek ES8311 (dźwięk i odtwarzacz w panel43.yaml),
    Menu -> Radio: radio internetowe i MP3 z karty (radio43.h, radio43_stacje.h),
  - DHT / DS18B20 i miernik baterii na IO32 / IO33, przycisk BOOT IO35,
  - karta SD (gniazdo TF) w trybie SPI: CLK IO43, MOSI IO44, MISO IO39, CS IO42, zasilanie LDO 4,
  - rysowanie powiększone do 800x480 (plytka43.h, plytka43_cyfry.h - jak na 7").

Źródło: domyślnie pliki z repozytorium (firmware/moduly,
jak przygotuj7.py). Można też podać katalog z płaskim zestawem plików wspólnego programu
(pogodynka.yaml, kociol.yaml, *.h), np. ~\\dev\\esphome-mobilna1 z wersją przed wysłaniem do repo.

Użycie:  python przygotuj43.py [katalog_kompilacji] [katalog_zrodla]
         (domyślnie ~\\dev\\esphome-kociol43 i pliki z repozytorium)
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
DOM = pathlib.Path.home() / "dev"
CEL = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else DOM / "esphome-kociol43").resolve()
# bez argumentu: firmware/moduly (wspólny program)
ZRODLA = ([pathlib.Path(sys.argv[2]).resolve()] if len(sys.argv) > 2
          else [TU.parents[1]])
ZRODLO = ZRODLA[-1]

# wersja warstwy 4,3" (dopisywana do wersji wspólnego programu, np. 0.27-43.01)
WERSJA_43 = "43.07"

# piny złącza na czujniki (DHT22 / DS18B20)
IO_A, IO_B = 32, 33
# miernik baterii INA219 / INA3221: złącze nr 9 (4 piny), osobno od czujników
BAT_SDA, BAT_SCL = 26, 27


def zamien(nazwa, tekst, stare, nowe, ile=1):
    wynik, n = zamiana.zamien(tekst, stare, nowe, ile)
    if n != ile:
        sys.exit(f"przygotuj43.py: {nazwa}: oczekiwano {ile} wystąpień, jest {n}:\n{stare}")
    return wynik


def wytnij(nazwa, tekst, wzor, nowe):
    m = re.search(wzor, tekst, re.S)
    if not m:
        sys.exit(f"przygotuj43.py: {nazwa}: nie znaleziono:\n{wzor}")
    return tekst.replace(m.group(0), nowe, 1)


# ---------------------------------------------------------------------
#  pogodynka.yaml - baza programu
# ---------------------------------------------------------------------
def pogodynka_yaml(t):
    z = lambda s, n, ile=1: zamien("pogodynka.yaml", t, s, n, ile)
    w = lambda wz, n: wytnij("pogodynka.yaml", t, wz, n)
    # plytka43.h jako pierwszy (makra przeliczające ekran), cyfry 4,3" zaraz po duze_cyfry.h
    t = z("  includes:\n    - jezyk.h  # pierwszy: podmienia lv_label_set_text i str_sprintf\n    - jezyk_en.h\n    - ekran.h\n", "  includes:\n    - jezyk.h  # pierwszy: podmienia lv_label_set_text i str_sprintf\n    - jezyk_en.h\n    - plytka43.h\n    - ekran.h\n")
    t = z("    - duze_cyfry.h\n", "    - duze_cyfry.h\n    - plytka43_cyfry.h\n")
    t = z("  build_flags:\n", "  build_flags:\n    - -DPLYTKA43\n    - -Wl,--wrap=ppa_register_client\n")  # skrzynka43.h: obrót ekranu bez PPA
    # bez sekwencji startowej SPI (ekran DSI ma własną w modelu JC4880P443)
    t = z("          id(lcd).set_init_sequence(sz.init, sz.dlugosc);\n"
          "          id(lcd).set_model(pogoda::EK_TXT[pogoda::wyswietlacz.uzyty()]);\n",
          "          (void) sz;\n")
    # obrót 90 / 270 zostaje (LVGL), MADCTL tylko dla ekranów SPI
    t = z("      - lambda: 'pogoda::wyswietlacz.madctl(id(lcd), id(orientacja));'\n", "", 2)
    # duże cyfry 4,3" gotowe przed budową ekranów LVGL
    t = z("  # przed startem LVGL: obejście alokatora pamięci na ESP32 bez PSRAM (pogoda.h)\n",
          "  # 4,3\": duże cyfry 72 / 96 z czcionek ESPHome (plytka43_cyfry.h)\n"
          "  - priority: 950\n"
          "    then:\n"
          "      - lambda: 'pogoda::cyfry7_ustaw(id(f7_c72).get_lv_font(), id(f7_c96).get_lv_font());'\n"
          "  # przed startem LVGL: obejście alokatora pamięci na ESP32 bez PSRAM (pogoda.h)\n")
    # drugi czujnik: IO33 zamiast IO27
    t = z("pogoda::czujniki.ustaw(1, 27, id(dht2), id(ow2));", f"pogoda::czujniki.ustaw(1, {IO_B}, id(dht2), id(ow2));")
    t = z("    pin: { number: GPIO27, allow_other_uses: true }\n", f"    pin: {{ number: GPIO{IO_B}, allow_other_uses: true }}\n")
    t = z("  - platform: dht\n    id: dht2\n    pin:\n      number: GPIO27\n",
          f"  - platform: dht\n    id: dht2\n    pin:\n      number: GPIO{IO_B}\n")
    # przycisk BOOT: IO35 na ESP32-P4
    t = z("      number: GPIO0\n      inverted: true\n", "      number: GPIO35\n      inverted: true\n")

    # procesor, pamięć, Wi-Fi przez ESP32-C6
    t = w(r"\nesp32:\n  board: esp32dev\n  flash_size: 4MB\n  framework:\n    type: esp-idf\n    sdkconfig_options:\n",
          "\nesp32:\n  variant: esp32p4\n  flash_size: 16MB\n"
          "  # płytki JC4880P443C z ESP32-P4 rewizji poniżej v3.0 (próbki inżynierskie)\n"
          "  engineering_sample: ${p4_es}\n"
          "  # ESP32-C6 (Wi-Fi) ma do 5 s na odpowiedź, tyle samo co domyślny strażnik pętli - bez zapasu moduł się restartuje\n"
          "  watchdog_timeout: 15s\n"
          "  framework:\n    type: esp-idf\n    sdkconfig_options:\n"
          "      # 4,3\": bufory Wi-Fi, sieci i TLS mogą być w PSRAM\n"
          "      CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP: y\n"
          "      CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC: y\n")
    t = z("      CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM: \"6\"\n", "")
    t = w(r"      # każdy bufor to ok\. 1,6 kB;[^\n]*\n      CONFIG_ESP_WIFI_DYNAMIC_RX_BUFFER_NUM: \"12\"\n"
          r"      CONFIG_ESP_WIFI_DYNAMIC_TX_BUFFER_NUM: \"8\"\n", "")  # tu jest PSRAM
    t = z("    advanced:\n      # karta SD: ESPHome domyślnie wycina",
          "    advanced:\n      enable_idf_experimental_features: true\n      # karta SD: ESPHome domyślnie wycina")
    t = z("\nlogger:\n  logs:\n    xpt2046: INFO\n",
          "\npsram:\n  mode: hex\n  speed: 200MHz\n\n"
          "# ESP32-C6 na płytce = Wi-Fi / Bluetooth dla ESP32-P4 (SDIO)\n"
          "esp32_hosted:\n  variant: ESP32C6\n  reset_pin: GPIO54\n"
          "  clk_pin: GPIO18\n  cmd_pin: GPIO19\n"
          "  d0_pin: GPIO14\n  d1_pin: GPIO15\n  d2_pin: GPIO16\n  d3_pin: GPIO17\n\n"
          "# zasilanie: LDO 3 = fizyczna warstwa DSI ekranu, LDO 4 = gniazdo karty SD (TF_VCC)\n"
          "esp_ldo:\n  - channel: 3\n    voltage: 2.5V\n  - channel: 4\n    voltage: passthrough   # 3,3 V\n\n"
          "logger:\n"
          "  # USB płytki to wbudowany USB-Serial/JTAG ESP32-P4\n"
          "  hardware_uart: USB_SERIAL_JTAG\n  logs:\n    gt911: INFO\n")

    # podświetlenie IO23, bez diody RGB i buzzera PWM
    t = z("  - platform: ledc\n    pin: GPIO21\n    id: backlight_pwm\n",
          "  - platform: ledc\n    pin: GPIO23\n    id: backlight_pwm\n")
    for kol in ("r", "g", "b"):
        t = w(rf"  - platform: ledc\n    pin: GPIO\d+\n    id: led_{kol}\n    inverted: true\n",
              f"  - platform: template   # 4,3\": brak diody RGB\n    id: led_{kol}\n    type: float\n"
              "    write_action:\n      - lambda: 'return;'\n")
    t = z("  - platform: ledc\n    pin: GPIO${io_glosnik}\n    id: glosnik_pwm\n",
          "  - platform: template   # 4,3\": nieużywane - melodie grają przez kodek ES8311 (panel43.yaml)\n"
          "    id: glosnik_pwm\n    type: float\n    write_action:\n      - lambda: 'return;'\n")
    # melodie RTTTL przez mikser i kodek ES8311 (głośnik I2S w panel43.yaml)
    t = z("rtttl:\n  id: glosnik\n  output: glosnik_pwm\n", "rtttl:\n  id: glosnik\n  speaker: glosnik_melodie\n")
    t = z("\"GLOSNIK / BUZZER (IO26)\"", "\"GLOSNIK (KODEK ES8311)\"")
    # karta SD: nazwy plików MP3 w UTF-8 (polskie litery)
    t = z("      CONFIG_FATFS_MAX_LFN: \"255\"\n",
          "      CONFIG_FATFS_MAX_LFN: \"255\"\n      CONFIG_FATFS_API_ENCODING_UTF_8: y\n")
    # SPI ekranu i dotyku niepotrzebne
    t = w(r"\nspi:\n  - id: spi_lcd\n.*?interface: software\n", "\n")
    # ekran i dotyk
    t = w(r"\ndisplay:\n  - platform: mipi_spi\n.*?\ntouchscreen:\n  - platform: xpt2046\n.*?      y_max: 3800\n",
          "\nexternal_components:\n  - source: { type: local, path: skladniki }\n    components: [mipi_dsi]\n"
          "\ndisplay:\n  - platform: mipi_dsi\n    model: JC4880P443\n    id: lcd\n"
          "    auto_clear_enabled: false\n    update_interval: never\n\n"
          "touchscreen:\n  - platform: gt911\n    id: dotyk\n    i2c_id: i2c_exp\n    display: lcd\n    reset_pin: GPIO3\n")
    # tryb dotyku: GT911 zawsze bez zamian (obrót przelicza LVGL)
    t = z("          int m = (int) id(dotyk_tryb).active_index().value_or(1);\n",
          "          int m = 0;  // 4,3\": GT911 bez zamian osi\n")
    # brak fotorezystora
    t = w(r"  - platform: adc\n    pin: GPIO34\n    id: swiatlo\n.*?      - delta: 0\.01\n",
          "  - platform: template   # 4,3\": brak fotorezystora - jasność bez czujnika\n"
          "    id: swiatlo\n    name: \"Czujnik światła\"\n    entity_category: diagnostic\n"
          "    unit_of_measurement: \"V\"\n    update_interval: never\n    lambda: 'return NAN;'\n")
    # LVGL: bufor w PSRAM, domyślna czcionka 28 (= 14 na 2,8"); obrót 90 zostaje
    t = z("  buffer_size: 10%\n  rotation: 90\n", "  buffer_size: 25%\n  rotation: 90\n  default_font: montserrat_28\n")
    # ukryte napisy włączają czcionki 4,3" (LVGL dołącza tylko używane)
    t = z("  top_layer:\n    widgets:\n",
          "  top_layer:\n    widgets:\n"
          + "".join(f"      - label: {{ hidden: true, text: \"\", text_font: {f} }}\n"
                    for f in ["montserrat_24", "montserrat_28", "montserrat_32", "montserrat_40",
                              "montserrat_48", "f7_c72", "f7_c96"]))
    # czcionki ESPHome na duże cyfry 4,3"
    t = z("\nlvgl:\n",
          "\n# 4,3\": duże cyfry 72 i 96 (te same znaki co duze_cyfry.h)\n"
          "font:\n"
          "  - file: { type: gfonts, family: Montserrat, weight: 500 }\n"
          "    id: f7_c72\n    size: 72\n    bpp: 4\n    glyphs: \"%+,-.0123456789:°\"\n"
          "  - file: { type: gfonts, family: Montserrat, weight: 500 }\n"
          "    id: f7_c96\n    size: 96\n    bpp: 4\n    glyphs: \"%+,-.0123456789:°\"\n"
          "\nlvgl:\n")
    return t


# ---------------------------------------------------------------------
#  pliki .h
# ---------------------------------------------------------------------
def ekran_h(t):
    z = lambda s, n, ile=1: zamien("ekran.h", t, s, n, ile)
    # na 4,3" nie ma sterownika SPI do rozpoznania
    t = z("  void rozpoznaj() {\n",
          "  void rozpoznaj() {\n#ifdef PLYTKA43\n    surowe_ = \"MIPI-DSI 480x800\";\n    return;\n#endif\n")
    t = z("  std::string opis() const { return std::string(EK_TXT[uzyty_]) + \" (\" + TL(skad_) + \")\"; }",
          "#ifdef PLYTKA43\n  std::string opis() const { return \"DSI 480x800 ST7701 (JC4880P443)\"; }\n#else\n"
          "  std::string opis() const { return std::string(EK_TXT[uzyty_]) + \" (\" + TL(skad_) + \")\"; }\n#endif")
    # rejestry GPIO ESP32 (tylko w nieużywanym rozpoznawaniu) -> funkcje sterownika (ESP32-P4 ma inne rejestry)
    t = z("      GPIO.out_w1ts = 1UL << CLK;\n", "      gpio_set_level(CLK, 1);\n", 2)
    t = z("      GPIO.out_w1tc = 1UL << CLK;\n", "      gpio_set_level(CLK, 0);\n", 2)
    return t


def dziennik_h(t):
    z = lambda s, n: zamien("dziennik.h", t, s, n)
    # gniazdo TF w trybie SPI: CLK = SD_CLK IO43, MOSI = SD_CMD IO44, MISO = SD_D0 IO39, CS = SD_D3 IO42
    t = z("      bus.mosi_io_num = 23;\n      bus.miso_io_num = 19;\n      bus.sclk_io_num = 18;\n",
          "      bus.mosi_io_num = 44;  // 4,3\": gniazdo TF (SDMMC) w trybie SPI\n      bus.miso_io_num = 39;\n"
          "      bus.sclk_io_num = 43;\n")
    t = z("SPI_DMA_CH_AUTO, SPI_DMA_CH2, SPI_DMA_DISABLED", "SPI_DMA_CH_AUTO, SPI_DMA_CH_AUTO, SPI_DMA_DISABLED")
    t = z("    slot.gpio_cs = GPIO_NUM_5;\n", "    slot.gpio_cs = GPIO_NUM_42;\n")
    return t


def kociol_yaml(t):
    z = lambda s, n: zamien("kociol.yaml", t, s, n)
    # ekspander PCF8575 na magistrali dotyku (IO7 / IO8); IO16 / IO17 to na P4 linie SDIO do ESP32-C6
    t = z("i2c:\n  id: i2c_exp\n  sda: GPIO16\n  scl: GPIO17\n",
          "i2c:\n  id: i2c_exp\n  sda: GPIO7\n  scl: GPIO8\n")
    # radio i MP3 z karty (radio43.h, radio43_stacje.h)
    t = z("    - rek_http.h\n", "    - rek_http.h\n    - radio43_stacje.h\n    - radio43.h\n    - skrzynka43.h\n")
    t = z("            case A_GRY: otworz(E_GRY); return;\n",
          "            case A_RADIO: otworz(E_RADIO); return;\n            case A_GRY: otworz(E_GRY); return;\n")
    t = z("\"zlacze SPEAK, sygnal IO26\"", "\"na plytce (kodek ES8311, zlacze SPK)\"")
    return t


def kociol_ui_h(t):
    z = lambda s, n: zamien("kociol_ui.h", t, s, n)
    t = z("E_SIECWYK = 44 };", "E_SIECWYK = 44, E_RADIO = 43 };")
    t = z("  A_UST_REK, A_REK_HIST_CZYSC,", "  A_RADIO, A_UST_REK, A_REK_HIST_CZYSC,")
    return t


def pogoda_h(t):
    z = lambda s, n: zamien("pogoda.h", t, s, n)
    # 4,3": melodia przez kodek - amplituda zamiast wypełnienia PWM, z poprawką na głośność radia (radio43.h)
    t = z("inline float glosnosc_pwm(float v) {\n",
          "#ifdef PLYTKA43\ninline float (*glosnosc43)(float a) = nullptr;\n#endif\ninline float glosnosc_pwm(float v) {\n")
    t = z("  return asinf(a) / 3.14159265f;\n",
          "#ifdef PLYTKA43\n  return glosnosc43 ? glosnosc43(a) : a;\n#endif\n  return asinf(a) / 3.14159265f;\n")
    return t


def wejscia_h(t):
    z = lambda s, n, ile=1: zamien("wejscia.h", t, s, n, ile)
    # wejścia "wprost": IO32 / IO33 zamiast IO16 / IO17, IO35 to przycisk BOOT
    t = t.replace("GPIO_NUM_16", f"GPIO_NUM_{IO_A}").replace("GPIO_NUM_17", f"GPIO_NUM_{IO_B}")
    t = z("    wejscie_gpio_(GPIO_NUM_35, false);\n", "")
    t = z("    if (w == WEJ_IO35) return gpio_get_level(GPIO_NUM_35);\n", "")
    return t


def urzadzenia_h(t):
    z = lambda s, n: zamien("urzadzenia.h", t, s, n)
    # IO19 / IO23 to na P4 SDIO i podświetlenie - szukamy I2C na pinach czujników i na złączu miernika
    t = z("    piny[ile++] = 23;\n    piny[ile++] = 19;\n", f"    piny[ile++] = {BAT_SDA};\n    piny[ile++] = {BAT_SCL};\n")
    return t


def bateria_h(t):
    z = lambda s, n, ile=1: zamien("bateria.h", t, s, n, ile)
    # miernik baterii: SDA IO26, SCL IO27 (zamiast IO23 / IO22 lub IO19)
    t = z("  int pin_scl = 22; ", f"  int pin_scl = {BAT_SCL}; ")
    t = z("  int sda = 23, scl = 22;", f"  int sda = {BAT_SDA}, scl = {BAT_SCL};")
    t = z("    if (d == 23 || c == 23) pin_scl = d == 23 ? c : d;", f"    pin_scl = d == {BAT_SDA} ? c : d;")
    t = z("    if (para_(23, pin_scl) || para_(pin_scl, 23)) return true;\n",
          f"    if (para_({BAT_SDA}, pin_scl) || para_(pin_scl, {BAT_SDA})) return true;\n")
    # 4,3": bez drugiego pinu SCL i bez złącza CN1
    t = z("    const int inny = pin_scl == 22 ? 19 : 22;\n", "")
    t = z("    if (wolny_(inny) && (para_(23, inny) || para_(inny, 23))) return true;\n", "")
    t = z("    const int a = pogoda::czujniki.io(1), b = pogoda::czujniki.io(0);\n", "")
    t = z("    if (a > 0 && b > 0 && wolny_(a) && wolny_(b) && (para_(a, b) || para_(b, a))) return true;\n", "")
    return t


def miekkie_i2c_h(t):
    z = lambda s, n, ile=1: zamien("miekkie_i2c.h", t, s, n, ile)
    t = z('#include "driver/gpio.h"\n', '#include "driver/gpio.h"\n#ifdef PLYTKA43\n#include "esp_private/gpio.h"\n#endif\n')
    # programowe I2C: ESP32-P4 ma inne rejestry GPIO - zwykłe funkcje sterownika (piny tylko dla miernika i czujników)
    stare = re.search(r"  static void wez_\(int p, Pin &z\) \{\n.*?  bool sda\(\) const \{ return GPIO\.in >> sda_ & 1; \}\n", t, re.S)
    if not stare:
        sys.exit("przygotuj43.py: miekkie_i2c.h: nie znaleziono wez_ / oddaj_ / poziom_ / sda()")
    t = t.replace(stare.group(0),
                  "#ifdef PLYTKA43\n"
                  "  static void wez_(int p, Pin &z) {\n"
                  "    z = {0, 0, 0, false, (bool) gpio_get_level((gpio_num_t) p)};\n"
                  "    gpio_func_sel((gpio_num_t) p, PIN_FUNC_GPIO);  // IO26 / IO27: odłącza też wbudowane USB\n"
                  "    gpio_set_level((gpio_num_t) p, 1);\n"
                  "    gpio_set_direction((gpio_num_t) p, GPIO_MODE_INPUT_OUTPUT_OD);\n"
                  "    gpio_set_pull_mode((gpio_num_t) p, GPIO_PULLUP_ONLY);\n"
                  "  }\n"
                  "  static void oddaj_(int p, const Pin &z) {\n"
                  "    gpio_set_direction((gpio_num_t) p, GPIO_MODE_INPUT);\n"
                  "    gpio_set_level((gpio_num_t) p, z.out);\n"
                  "  }\n"
                  "  static void poziom_(int p, bool v) {\n"
                  "    gpio_set_level((gpio_num_t) p, v);\n"
                  "    esphome::delayMicroseconds(3);\n"
                  "  }\n"
                  "  bool sda() const { return gpio_get_level((gpio_num_t) sda_); }\n"
                  "#else\n" + stare.group(0) + "#endif\n", 1)
    return t


def ekrany_h(t):
    z = lambda s, n: zamien("ekrany.h", t, s, n)
    # szerokość tekstu w jednostkach ekranu 320x240 (porównania i położenia są w tych jednostkach)
    t = z("    x += lv_font_get_glyph_width(f, z, 0);\n  }\n  return x;\n",
          "    x += lv_font_get_glyph_width(f, z, 0);\n  }\n  return p7::lx(x);\n")
    t = z("INA219 albo INA3221: SDA do IO23, SCL do IO%d", f"INA219 albo INA3221: SDA do IO{BAT_SDA}, SCL do IO%d")
    # ekran Radio (radio43.h): Menu -> Radio
    t = z("#include \"rek_http.h\"\n", "#include \"rek_http.h\"\n#include \"radio43.h\"\n")
    t = z("{\"Wygas ekran\", A_EKRAN_WYLACZ, 0}};", "{\"Wygas ekran\", A_EKRAN_WYLACZ, 0}, {\"Radio\", A_RADIO, 0}};")
    t = z("    case E_GRY: gry.buduj(lista); return \"Gry\";\n",
          "    case E_RADIO: radio43.buduj(lista); return \"Radio\";\n    case E_GRY: gry.buduj(lista); return \"Gry\";\n")
    t = z("    case E_GRY: gry.odswiez(); break;\n",
          "    case E_RADIO: radio43.odswiez(); break;\n    case E_GRY: gry.odswiez(); break;\n")
    t = z("case E_GRY: case E_DOM: case E_ZDALNY: return E_MENU;", "case E_GRY: case E_DOM: case E_ZDALNY: case E_RADIO: return E_MENU;")
    # podłączenia: głośnik na kodeku
    t = z("  const std::string gl = \"IO\" + std::to_string(kui.io_glosnik);\n", "  const std::string gl = \"Glosnik\";\n")
    t = z("\"glosnik na zlaczu SPEAK\\nmodul nie wie, czy jest podlaczony\"", "\"kodek ES8311, zlacze SPK\\nradio i MP3: Menu - Radio\"")
    return t


def wps_h(t):
    z = lambda s, n: zamien("wps.h", t, s, n)
    # Wi-Fi przez ESP32-C6 (esp_hosted) nie ma WPS - parowanie kończy się od razu jako nieudane
    t = z("      if (e == ESP_OK) e = esp_wifi_wps_enable(&c);\n      if (e == ESP_OK) e = esp_wifi_wps_start(0);\n",
          "#ifdef PLYTKA43\n      (void) c;\n      if (e == ESP_OK) e = ESP_ERR_NOT_SUPPORTED;  // 4,3\": brak WPS w esp_hosted\n#else\n"
          "      if (e == ESP_OK) e = esp_wifi_wps_enable(&c);\n      if (e == ESP_OK) e = esp_wifi_wps_start(0);\n#endif\n")
    t = z("    esp_wifi_wps_disable();\n", "#ifndef PLYTKA43\n    esp_wifi_wps_disable();\n#endif\n")
    return t


ZMIANY = {
    "pogodynka.yaml": pogodynka_yaml,
    "wps.h": wps_h,
    "ekran.h": ekran_h,
    "dziennik.h": dziennik_h,
    "kociol.yaml": kociol_yaml,
    "wejscia.h": wejscia_h,
    "urzadzenia.h": urzadzenia_h,
    "bateria.h": bateria_h,
    "miekkie_i2c.h": miekkie_i2c_h,
    "ekrany.h": ekrany_h,
    "kociol_ui.h": kociol_ui_h,
    "pogoda.h": pogoda_h,
}


def ekran_dsi(cel):
    """Kopia sterownika mipi_dsi z ESPHome, który nie czeka na ekran bez końca (zawieszał cały program)."""
    s = importlib.util.find_spec("esphome")
    if not s:
        sys.exit("przygotuj43.py: uruchom tym Pythonem, w którym jest ESPHome")
    skad = pathlib.Path(s.submodule_search_locations[0]) / "components" / "mipi_dsi"
    dokad = cel / "skladniki" / "mipi_dsi"
    shutil.rmtree(dokad, ignore_errors=True)
    shutil.copytree(skad, dokad, ignore=shutil.ignore_patterns("__pycache__"))
    p = dokad / "mipi_dsi.cpp"
    t = p.read_text(encoding="utf-8")
    stare = "xSemaphoreTake(this->io_lock_, portMAX_DELAY);"
    if t.count(stare) != 2:
        sys.exit("przygotuj43.py: mipi_dsi.cpp: inna wersja ESPHome, sprawdź oczekiwanie na ekran")
    # po błędzie sterownik nie da znać, że skończył, więc nie ma na co czekać
    t = t.replace(stare, "if (err == ESP_OK && xSemaphoreTake(this->io_lock_, pdMS_TO_TICKS(1000)) != pdTRUE)\n"
                         "      ESP_LOGE(TAG, \"Ekran nie potwierdzil rysowania w 1 s\");")
    p.write_text(t, encoding="utf-8", newline="\n")


def main():
    CEL.mkdir(parents=True, exist_ok=True)
    pliki = {}
    for z in ZRODLA:
        for p in [z / "pogodynka.yaml", z / "kociol.yaml", *z.glob("piec*.yaml"), *z.glob("jezyk_*.yaml"), *z.glob("zdalny*.yaml"), *z.glob("podzial*.*"), *sorted(z.glob("*.h"))]:
            if p.exists():
                pliki[p.name] = p.read_text(encoding="utf-8-sig")
    if "kociol.yaml" not in pliki or "pogodynka.yaml" not in pliki:
        sys.exit(f"przygotuj43.py: w {', '.join(map(str, ZRODLA))} brak kociol.yaml / pogodynka.yaml")
    for nazwa, f in ZMIANY.items():
        pliki[nazwa] = f(pliki[nazwa])
    for p in TU.glob("*.h"):
        pliki[p.name] = p.read_text(encoding="utf-8-sig")
    # plik urządzenia: wersja wspólnego programu + warstwa 4,3"
    w = re.search(r'^  wersja: "([^"]+)"', pliki["kociol.yaml"], re.M)
    if not w:
        sys.exit("przygotuj43.py: kociol.yaml: brak 'wersja'")
    for p in TU.glob("*.yaml"):
        pliki[p.name] = p.read_text(encoding="utf-8-sig").replace("@WERSJA@", f"{w.group(1)}-{WERSJA_43}")
    for nazwa, tekst in pliki.items():
        (CEL / nazwa).write_text(tekst, encoding="utf-8", newline="\n")
    shutil.copy2(TU / "changelog.txt", CEL / "changelog43.txt")
    ekran_dsi(CEL)
    if not (CEL / "secrets.yaml").exists():
        print(f"UWAGA: brak {CEL / 'secrets.yaml'}")
    print(f"Gotowe: {CEL}  (wersja {w.group(1)}-{WERSJA_43}, źródło {', '.join(map(str, ZRODLA))})")


if __name__ == "__main__":
    main()
