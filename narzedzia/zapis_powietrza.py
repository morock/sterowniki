#!/usr/bin/env python3
"""Zapis powietrza w pokoju i pracy rekuperatora co minutę (sam odczyt strony modułu, niczym nie steruje).

  python zapis_powietrza.py ADRES_MODUŁU [plik.csv]

Dopisuje do pliku, więc po restarcie komputera wystarczy uruchomić jeszcze raz. Brak odpowiedzi = puste pole.
"""
import csv, json, os, sys, time, urllib.parse, urllib.request

POLA = [("tryb", "select", "Rekuperacja - tryb"), ("zadane_%", "sensor", "Zadany wydatek"),
        ("nawiew", "sensor", "Nawiew (TSP 60-61)"), ("wywiew", "sensor", "Wywiew (TSP 62-63)"),
        ("cisn_nawiewu", "sensor", "Ciśnienie w kanale nawiewu"), ("cisn_wywiewu", "sensor", "Ciśnienie w kanale wywiewu"),
        ("moc_W", "sensor", "Pobór mocy rekuperatora"), ("CO2_ppm", "sensor", "Pokój - CO2"), ("halas_dB", "sensor", "Pokój - hałas"),
        ("cisnienie_hPa", "sensor", "Pokój - ciśnienie"), ("temp_C", "sensor", "Pokój - temperatura"), ("wilg_%", "sensor", "Pokój - wilgotność")]


def odczyt(adres, rodzaj, nazwa):
    for _ in range(2):
        try:
            u = f"http://{adres}/{rodzaj}/{urllib.parse.quote(nazwa)}"
            v = json.load(urllib.request.urlopen(u, timeout=4)).get("value")
            return "" if v in (None, "NA", "nan") else round(v, 2) if isinstance(v, float) else v
        except Exception:
            time.sleep(0.3)
    return ""


def main():
    adres, plik = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "powietrze.csv"
    nowy = not os.path.exists(plik) or not os.path.getsize(plik)
    while True:
        start = time.time()
        w = [odczyt(adres, r, n) for _, r, n in POLA]
        try:
            with open(plik, "a", newline="", encoding="utf-8-sig" if nowy else "utf-8") as f:
                c = csv.writer(f, delimiter=";")
                if nowy:
                    c.writerow(["czas"] + [p[0] for p in POLA])
                    nowy = False
                c.writerow([time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(start))] + w)
        except OSError as e:  # np. plik otwarty w Excelu: ten wiersz przepada, następny spróbuje znowu
            print("zapis:", e, flush=True)
        time.sleep(max(1, 60 - (time.time() - start)))


if __name__ == "__main__":
    main()
