#!/usr/bin/env python3
"""Tworzy publiczne wersje wspólnego programu modułów (kocioł / odbiór / akwarium / rekuperacja):
  28   - ESP32-2432S028 "CYD" (ESP32, 2,8" 320x240)              -> bociek-modul28.yaml
  28p  - ta sama płytka jako moduł przenośny: program awaryjny, bateria, Dom z daleka, pilot radia -> bociek-modul28p.yaml
  7    - Sunton ESP32-8048S070C (ESP32-S3, 7" 800x480)          -> bociek-modul7.yaml
  43   - Guition JC4880P443C-I-W (ESP32-P4 + C6, 4,3" 800x480)  -> bociek-panel43.yaml
  35   - Guition JC3248W535C (ESP32-S3, 3,5" 480x320)          -> bociek-panel35.yaml
  35r  - Sunton ESP32-3248S035R (ESP32, 3,5" 480x320)          -> bociek-panel35r.yaml

Kolejno:
  1. przygotuj7.py / przygotuj43.py składa program z plików 2,8" (jak wersja domowa);
     dla 2,8" pliki Pogodynki i kotła kopiuje się wprost (jak przygotuj.ps1),
  2. generuj_pogodynka.py robi z pogodynka.yaml wersję publiczną (bez haseł i sieci,
     Improv Serial, sieć awaryjna "Bociek", aktualizacje ze strony),
  3. tu: kociol.yaml i plik płytki bez danych autora:
     - bez sieci Wi-Fi z secrets.yaml (sieci wpisane na ekranie dalej działają),
     - klucz synchronizacji modułów (podpis poleceń) wpisuje się w module: pole
       "Klucz synchronizacji" w panelu WWW / Home Assistant; pusty = tylko odczyt,
     - liczniki i miasto pierwszego startu domyślne (Warszawa, liczniki od zera),
     - porównanie wersji z dopiskiem płytki (0.27-43.02 < 0.27-43.03) przy aktualizacji.

Użycie: python3 firmware/publiczny/generuj_moduly.py 28|28p|7|43|35|35r [katalog_wyjściowy]
"""
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
PLYTKI = {
    "28": (None, "modul28.yaml", "bociek-modul28.yaml",
           ("modul28", "Modul 2.8"), ("bociek-modul28", "Bociek Modul 2.8"), "bociek.modul28", "modul28-cyd28"),
    "28p": (None, "modul28p.yaml", "bociek-modul28p.yaml",
            ("modul28p", "Modul przenosny"), ("bociek-modul28p", "Bociek Przenosny"), "bociek.modul28p", "modul28p-cyd28"),
    # plytka: (skrypt, plik płytki, nowa nazwa pliku, device_name, friendly_name, projekt, build)
    "7": ("moduly/plytki/7/przygotuj7.py", "pogodynka7.yaml", "bociek-modul7.yaml",
          ("pogodynka7", "Pogodynka 7"), ("bociek-modul7", "Bociek Modul 7"), "bociek.modul7", "modul7-8048s070"),
    "43": ("moduly/plytki/43/przygotuj43.py", "panel43.yaml", "bociek-panel43.yaml",
           ("panel43", "Panel 4.3"), ("bociek-panel43", "Bociek Panel 4.3"), "bociek.panel43", "panel43-jc4880p443"),
    "35": ("moduly/plytki/35/przygotuj35.py", "panel35.yaml", "bociek-panel35.yaml",
           ("panel35", "Panel 3.5"), ("bociek-panel35", "Bociek Panel 3.5"), "bociek.panel35", "panel35-jc3248w535"),
    "35r": ("moduly/plytki/35r/przygotuj35r.py", "panel35r.yaml", "bociek-panel35r.yaml",
            ("panel35r", "Panel 3.5R"), ("bociek-panel35r", "Bociek Panel 3.5R"), "bociek.panel35r", "panel35r-cyd35"),
}
if len(sys.argv) < 2 or sys.argv[1] not in PLYTKI:
    sys.exit("Użycie: generuj_moduly.py 28|28p|7|43|35|35r [katalog_wyjściowy]")
PLYTKA = sys.argv[1]
SKRYPT, PLIK, NOWY, STARA_NAZWA, NAZWA, PROJEKT, BUILD = PLYTKI[PLYTKA]
OUT_DIR = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else ROOT.parent / f"build-modul{PLYTKA}").resolve()
MANIFEST = f"https://morock.github.io/sterowniki/firmware/{BUILD}/manifest.json"

# ustawienia jak w moduly/mobilna1.yaml
PRZENOSNY = """  kociol_plik: piec_brak.yaml   # v0.70: bez sterownika kotła, tylko jego dane (więcej wolnego RAM-u)
  jezyki_plik: jezyk_en.yaml
  zdalny_plik: zdalny.yaml
  podzial_plik: podzial_awaryjny.yaml
  nazwa1: "Dom"
  nazwa2: "Zewnatrz"
  rola: "Odbior"
  ekran_glowny: "3"
  ina219: "1"
  ina_scl: "19"
  bat_sen: "3.2"

packages:
  kociol: !include kociol.yaml
  duzy: !include duzy_program.yaml
  pilot: !include pilot.yaml
  gps: !include gps.yaml
  bme: !include bme.yaml
  licznik: !include licznik.yaml
  can: !include can.yaml
"""


def zamien(tekst, stare, nowe, ile=1):
    n = tekst.count(stare)
    if n != ile:
        sys.exit(f"generuj_moduly.py: oczekiwano {ile} wystąpień, jest {n}:\n{stare}")
    return tekst.replace(stare, nowe)


def uruchom(*arg):
    subprocess.run([sys.executable, *map(str, arg)], check=True)


# 1. program złożony jak w domu (bez secrets.yaml: skrypty go nie kopiują)
if SKRYPT:
    uruchom(ROOT / SKRYPT, OUT_DIR)
else:
    # 2,8": pliki wspólnego programu wprost z firmware/moduly
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for wzor in ("pogodynka.yaml", "kociol.yaml", "piec*.yaml", "jezyk_*.yaml", "zdalny*.yaml", "podzial*.*", "duzy_program.yaml", "pilot.yaml", "gps.yaml", "bme.yaml", "licznik.yaml", "can.yaml", "*.h", "changelog.txt"):
        for f in (ROOT / "moduly").glob(wzor):
            shutil.copy2(f, OUT_DIR / f.name)
    # wersja także tutaj: manifest.py czyta ją z pliku płytki
    import re
    wersja = re.search(r'^  wersja: "([^"]+)"', (OUT_DIR / "kociol.yaml").read_text(encoding="utf-8"), re.M).group(1)
    (OUT_DIR / PLIK).write_text(
        "# Moduł 2,8\" (CYD) - wspólny program; rola przy pierwszym starcie, potem z ustawień\n"
        "substitutions:\n"
        f"  device_name: {STARA_NAZWA[0]}\n  friendly_name: {STARA_NAZWA[1]}\n  wersja: \"{wersja}\"\n"
        + (PRZENOSNY if PLYTKA == "28p" else "\npackages:\n  kociol: !include kociol.yaml\n"), encoding="utf-8")
    if PLYTKA == "28p":
        shutil.copytree(ROOT / "moduly" / "skladniki", OUT_DIR / "skladniki", dirs_exist_ok=True)
        # program awaryjny z tym samym adresem w sieci; składa je razem zloz_przenosny.py
        AW = OUT_DIR / "awaryjny"
        AW.mkdir(exist_ok=True)
        for f in (ROOT / "awaryjny").iterdir():
            if f.suffix in (".h", ".yaml") and (f.suffix == ".h" or f.name in ("awaryjny.yaml", "awaryjny_cyd.yaml", "awaryjny_publiczny.yaml")):
                (AW / f.name).write_text(f.read_text(encoding="utf-8").replace("../moduly/", "../"), encoding="utf-8")
        (AW / "przenosny.yaml").write_text(
            "# WYGENEROWANE przez firmware/publiczny/generuj_moduly.py - nie edytuj ręcznie\n"
            f"substitutions:\n  device_name: {NAZWA[0]}\n  friendly_name: {NAZWA[1]}\n"
            f"  odmiana_plik: awaryjny_publiczny.yaml\n  adres_programu: {MANIFEST}\n"
            "esphome:\n  name_add_mac_suffix: true\n"
            "packages:\n  awaryjny: !include awaryjny.yaml\n", encoding="utf-8")
# historia zmian na ekranie Co nowego musi się zgadzać z changelog.txt
subprocess.run([sys.executable, str(ROOT.parent / "narzedzia" / "zmiany.py"), "--sprawdz"], check=True)
# 2. pogodynka.yaml w wersji publicznej
uruchom(ROOT / "publiczny" / "generuj_pogodynka.py", OUT_DIR, OUT_DIR / "pogodynka.yaml", MANIFEST)

# pogodynka.yaml: klucz synchronizacji wpisywany w module, porównanie wersji z dopiskiem płytki
p = OUT_DIR / "pogodynka.yaml"
src = p.read_text(encoding="utf-8")
src = zamien(src, "\ntext:\n", """
text:
  # klucz synchronizacji modułów (podpis poleceń między modułami i do rekuperatora);
  # ten sam w każdym module, co najmniej 32 znaki; pusty = inne moduły tylko pokazuje
  - platform: template
    id: klucz_synchro_txt
    name: "Klucz synchronizacji"
    icon: mdi:key-variant
    entity_category: config
    mode: password
    optimistic: true
    restore_value: true
    min_length: 0
    max_length: 128
    on_value:
      - lambda: 'kolaj::sync_modul.wklejony_klucz(x);'
""")
# v0.57: sieć podana telefonem (strona sieci "Bociek") albo z przeglądarki przez USB trafia też na listę modułu;
# inaczej przestawała działać po dodaniu drugiej na ekranie i nie znał jej program awaryjny
src = zamien(src, '        pogoda::loguj(pogoda::K_OK, TL("Wi-Fi polaczone"), t.is_valid() ? t.timestamp : 0);\n',
             '        pogoda::loguj(pogoda::K_OK, TL("Wi-Fi polaczone"), t.is_valid() ? t.timestamp : 0);\n'
             '        wifi_config_t siec = {};\n'
             '        if (esp_wifi_get_config(WIFI_IF_STA, &siec) == ESP_OK) {\n'
             '          const std::string nazwa((const char *) siec.sta.ssid, strnlen((const char *) siec.sta.ssid, 32));\n'
             '          const std::string haslo((const char *) siec.sta.password, strnlen((const char *) siec.sta.password, 64));\n'
             '          if (kolaj::uklad.nowa_siec(nazwa, haslo)) kolaj::uklad.dodaj_siec(nazwa, haslo);\n'
             '          // v0.58: zapis ESPHome zastępuje przy starcie całą listę jedną siecią; skoro jest na liście, można go skasować.\n'
             '          // Po 15 s, bo Improv (USB) zapisuje sieć dopiero po połączeniu.\n'
             '          App.scheduler.set_timeout(wifi::global_wifi_component, "zapis_sieci", 15000, [nazwa, haslo]() {\n'
             '            kolaj::uklad.skasuj_zapis_esphome(nazwa, haslo, App.get_config_version_hash());\n'
             '          });\n'
             '        }\n')
# aktualizacją zajmuje się nowosci.h: ekran Info, ponawianie nieudanych prób, dopisek płytki w numerze wersji
a = src.index("    on_update_available:\n")
b = src.index("            - update.perform: aktualizacja\n", a) + len("            - update.perform: aktualizacja\n")
src = src[:a] + src[b:]
# v0.78: pierwszego sprawdzenia nie robi ESPHome 10 s po starcie (wtedy RAM-u jest najmniej), tylko nowosci.h w spokojnej chwili
src = zamien(src, "manifest.json\n    update_interval: 6h\n", "manifest.json\n    update_interval: never\n")
if PLYTKA == "28p":
    # Jedno miejsce na program: nową wersję wgrywa program awaryjny. Tu trafia każda droga (ekran, automat, Home Assistant),
    # bo pobieranie zawsze zaczyna się od on_begin; moduł przechodzi tam, zanim cokolwiek skasuje.
    src = zamien(src, "  - platform: http_request\n    id: ota_http\n    on_begin:\n",
                 "  - platform: http_request\n    id: ota_http\n    on_begin:\n"
                 "      - script.execute: { id: tryb_awaryjny_start, powod: 2 }\n")
    src = zamien(src, "http_request:\n  timeout: 30s\n", "http_request:\n  id: polaczenia\n  timeout: 30s\n")
p.write_text(src, encoding="utf-8")

# 3. kociol.yaml bez danych autora
p = OUT_DIR / "kociol.yaml"
src = p.read_text(encoding="utf-8")
src = zamien(src, "  klucz_synchro: !secret klucz_synchro", '  klucz_synchro: ""')
for i in (1, 2):
    src = zamien(src, f"  wifi{i}_s: !secret wifi_ssid_{i}\n", f'  wifi{i}_s: ""\n')
    src = zamien(src, f"  wifi{i}_h: !secret wifi_password_{i}\n", f'  wifi{i}_h: ""\n')
    src = zamien(src, f'            dodaj("${{wifi{i}_s}}", "${{wifi{i}_h}}", 0);\n', "")
src = zamien(src, "w->init_sta(2 + n);", "w->init_sta(n);")
src = zamien(src, '  pogoda_miasto: !secret pogoda_miasto\n  pogoda_lat: !secret pogoda_lat\n  pogoda_lon: !secret pogoda_lon\n',
             '  pogoda_miasto: ""\n  pogoda_lat: "52.23"\n  pogoda_lon: "21.01"\n')
src = zamien(src, "            kolaj::panel_www.wedlug_ustawien();\n", """            kolaj::panel_www.wedlug_ustawien();
            // aktualizacja ze strony projektu (nowosci.h)
            kolaj::nowosci.sprawdz = [] { id(aktualizacja).status_clear_error(); id(aktualizacja).update(); };
            kolaj::nowosci.instaluj = [] { id(aktualizacja).perform(true); };
            kolaj::nowosci.chwila = []() -> int {
              if (!network::is_connected()) return 0;
              #ifndef BEZ_ZDALNEGO
              if (kolaj::zdalny.zajety()) return 1;
              #endif
              return !kolaj::internet.zajety() && lv_display_get_inactive_time(nullptr) > 15000 ? 2 : 1;
            };
            kolaj::nowosci.blad = []() -> bool { return id(aktualizacja).status_has_error(); };
            kolaj::nowosci.autom = []() -> bool { return id(auto_aktualizacja).state; };
            kolaj::nowosci.start("${wersja}");
            id(aktualizacja).add_on_state_callback([] { 
              auto &info = id(aktualizacja).update_info;
              kolaj::nowosci.stan((int) id(aktualizacja).state, info.latest_version, info.summary);
              #ifdef Z_REK_OT  // lista zmian jest już u nas (nowosci.h); Home Assistant i tak bierze 255 znaków
              if (info.summary.size() > 250) const_cast<std::string &>(info.summary) = info.summary.substr(0, 250);
              #endif
            });
            #ifdef Z_REK_OT
            kolaj::nowosci.zmien_auto = [] { id(auto_aktualizacja).toggle(); };
            #endif
""")
if PLYTKA == "28p":  # program awaryjny też aktualizuje się ze strony (awaryjny_nowy.h)
    src = zamien(src, "    - nowosci.h\n", "    - nowosci.h\n    - awaryjny_nowy.h\n")
    # obrazki do pokazu (narzedzia/pokaz_obrazy.py); na innych płytkach pokaz jest bez nich, bo brakuje miejsca
    src = zamien(src, "    - pokaz.h\n", "    - pokaz_obrazy.h\n    - pokaz.h\n")
    src = zamien(src, '            kolaj::nowosci.start("${wersja}");\n', '            kolaj::nowosci.start("${wersja}");\n'
                 f'            kolaj::aw_nowy.adres = "{MANIFEST.replace("manifest.json", "program-awaryjny.json")}";\n'
                 '            kolaj::aw_nowy.http = id(polaczenia);\n'
                 '            kolaj::aw_nowy.wolno = []() -> bool {\n'
                 '              if (!network::is_connected() || kolaj::Nowosci::czeka_na_prad()) return false;\n'
                 '              return kolaj::AwNowy::brak() || (id(auto_aktualizacja).state && lv_display_get_inactive_time(nullptr) > 60000);\n'
                 '            };\n'
                 '            kolaj::aw_nowy.spokoj = []() -> bool {\n'
                 '              return lv_display_get_inactive_time(nullptr) > 300000 && !kolaj::uklad.dzwoni() && !kolaj::bud_okno && !kolaj::ost_okno &&\n'
                 '                     !kolaj::wiad_okno && !kolaj::pokaz.trwa();\n'
                 '            };\n'
                 '            kolaj::aw_nowy.log = [](const std::string &t) { pogoda::loguj(pogoda::K_INFO, t, kolaj::koc.czas_ok ? kolaj::koc.teraz : 0); };\n'
                 '            kolaj::nowosci.zajete = []() -> bool { return kolaj::aw_nowy.zajety() || kolaj::AwNowy::brak(); };\n'
                 '            kolaj::nowosci.klik_zajete = [] { kolaj::aw_nowy.teraz(); };\n')
    src = zamien(src, "          kolaj::nowosci.tick(millis());\n", "          kolaj::nowosci.tick(millis());\n          kolaj::aw_nowy.tick(millis());\n")
# strona WWW zawsze włączona: tam ustawia się klucz, hasło i zdalny dostęp (Ustawienia -> RAM)
src = zamien(src, '  ram_wyl: "0"', '  ram_wyl: "16"')
src = zamien(src, '  koc_razem_kg: "505.9"', '  koc_razem_kg: "0.0"')
if PLYTKA == "28p":  # v0.95: 2 bufory Wi-Fi mniej na stałe = 3,2 kB RAM; reszta jest przydzielana na chwilę
    p28 = OUT_DIR / "pogodynka.yaml"
    p28.write_text(zamien(p28.read_text(encoding="utf-8"), 'CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM: "6"', 'CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM: "4"'), encoding="utf-8")
src = zamien(src, '  koc_razem_imp: "24092"', '  koc_razem_imp: "0"')
src = zamien(src, "    name: esptool.kociol28\n", f"    name: {PROJEKT}\n")
src = zamien(src, '            sync_modul.klucz = "${klucz_synchro}";\n',
             "            sync_modul.wklejony_klucz(id(klucz_synchro_txt).state);\n"
             "            #ifdef Z_REK_OT\n"
             "            klucz_www.zapisz = [](const std::string &k) {  // zapis od razu, żeby restart go nie zgubił\n"
             "              id(klucz_synchro_txt).make_call().set_value(k).perform();\n"
             "              global_preferences->sync();\n"
             "            };\n"
             "            #endif\n")
# v0.69: moduły z tym samym programem ze strony muszą mieć w sieci modułów różne nazwy
src = zamien(src, '            sync_modul.nazwa = "${device_name}";\n',
             "            sync_modul.nazwa = Uklad::nazwa_w_sieci(std::string(App.get_name().c_str()));\n")
p.write_text(src, encoding="utf-8")

# plik płytki: nazwa urządzenia
p = OUT_DIR / PLIK
src = p.read_text(encoding="utf-8")
src = zamien(src, f"  device_name: {STARA_NAZWA[0]}\n  friendly_name: {STARA_NAZWA[1]}\n",
             f"  device_name: {NAZWA[0]}\n  friendly_name: {NAZWA[1]}\n")
if PLYTKA in ("28", "35r"):  # v0.58: main.cpp za duży dla ESP32 ("l32r: literal target out of range")
    src = zamien(src, "\npackages:\n", "\npackages:\n  duzy: !include duzy_program.yaml\n")
    shutil.copy2(ROOT / "moduly" / "duzy_program.yaml", OUT_DIR / "duzy_program.yaml")
    shutil.copytree(ROOT / "moduly" / "skladniki", OUT_DIR / "skladniki", dirs_exist_ok=True)
p.unlink()
(OUT_DIR / NOWY).write_text(
    "# WYGENEROWANE przez firmware/publiczny/generuj_moduly.py - nie edytuj ręcznie\n" + src, encoding="utf-8")

for y in OUT_DIR.glob("*.yaml"):
    if "!secret" in y.read_text(encoding="utf-8"):
        sys.exit(f"generuj_moduly.py: w {y.name} zostało odwołanie !secret")
print(f"Zapisano {OUT_DIR / NOWY}")
