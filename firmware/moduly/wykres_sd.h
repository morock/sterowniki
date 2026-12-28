#pragma once
// =====================================================================
//  Zapis wykresu na kartę SD (v0.61): przycisk z dyskietką w widoku na cały ekran (duzy.h).
//  Zapisuje to, co widać: ten sam czujnik i okres. Plik: wykresy/<co>-RRRR-MM-DD-GGMMSS.csv (średnik, przecinek dziesiętny).
// =====================================================================
#include "ekrany.h"

namespace kolaj {

class WykresCsv {
 public:
  explicit WykresCsv(const std::string &co, const char *naglowek) : naglowek_(std::string("\xEF\xBB\xBF") + naglowek + "\n") {
    char d[24];
    const time_t t = koc.teraz;
    struct tm a;
    localtime_r(&t, &a);
    strftime(d, sizeof(d), "-%Y-%m-%d-%H%M%S", &a);
    const std::string k = std::string(pogoda::SD_KATALOG) + "/wykresy";
    mkdir(pogoda::SD_KATALOG, 0775);
    mkdir(k.c_str(), 0775);
    plik = k + "/";
    for (char c : pogoda::bez_ogonkow(co)) plik += isalnum((uint8_t) c) ? (char) tolower((uint8_t) c) : '_';
    plik += std::string(d) + ".csv";
  }
  static std::string czas(time_t t) {
    char d[24];
    struct tm a;
    localtime_r(&t, &a);
    strftime(d, sizeof(d), "%Y-%m-%d %H:%M", &a);
    return d;
  }
  // godzina "lokalna" z wykresów kotła i akwarium: dni od 1970 * 24 + godzina
  static std::string czas_lok(int32_t g) {
    char d[24];
    const time_t t = (time_t) g * 3600;
    struct tm a;
    gmtime_r(&t, &a);
    strftime(d, sizeof(d), "%Y-%m-%d %H:%M", &a);
    return d;
  }
  WykresCsv &liczba(float v, int po_przecinku) {  // NAN = puste pole
    std::string s = std::isnan(v) ? std::string() : esphome::str_sprintf("%.*f", po_przecinku, v);
    std::replace(s.begin(), s.end(), '.', ',');
    bufor_ += ";" + s;
    return *this;
  }
  WykresCsv &tekst(const std::string &t) {
    bufor_ += t;
    return *this;
  }
  void wiersz() {
    bufor_ += '\n';
    wierszy++;
    if (bufor_.size() > 1200) wypchnij_();
  }
  bool koniec() {
    wypchnij_();
    return ok_ && wierszy;
  }
  std::string plik;
  int wierszy = 0;

 private:
  void wypchnij_() {
    if (ok_ && !bufor_.empty()) ok_ = pogoda::sd.dopisz(plik, bufor_, naglowek_.c_str());
    bufor_.clear();
  }
  std::string naglowek_, bufor_;
  bool ok_ = true;
};

inline bool wykres_csv_historia(std::string &plik, int &wierszy) {
  const auto &s = pogoda::sz;
  const bool ds = s.czujnik >= pogoda::DS_PIERWSZY;
  pogoda::Zakres z = pogoda::zakres(s.okres, koc.teraz);
  if (z.godzin <= pogoda::GODZIN) z.punkty = z.godzin;  // na ekranie 7 dni to punkt co 2 godziny, w pliku każda
  std::vector<int32_t> w(z.punkty * 4, LV_CHART_POINT_NONE);
  int32_t *p = w.data(), lo, hi;
  const int n = z.punkty;
  bool jest = pogoda::historia.wykres(s.czujnik, z, false, p, p + n, lo, hi);
  if (!ds) jest |= pogoda::historia.wykres(s.czujnik, z, true, p + 2 * n, p + 3 * n, lo, hi);
  if (!jest) return true;
  WykresCsv c(pogoda::NAZWY[s.czujnik], ds ? "czas;temp_min_C;temp_max_C" : "czas;temp_min_C;temp_max_C;wilg_min_proc;wilg_max_proc");
  for (int i = 0; i < n; i++) {
    auto v = [&](int k) { return p[k * n + i] == LV_CHART_POINT_NONE ? NAN : p[k * n + i] / 10.0f; };
    if (std::isnan(v(0)) && std::isnan(v(2))) continue;
    c.tekst(WykresCsv::czas((time_t) (z.start + i * (z.godzin / n)) * 3600)).liczba(v(0), 1).liczba(v(1), 1);
    if (!ds) c.liczba(v(2), 0).liczba(v(3), 0);
    c.wiersz();
  }
  plik = c.plik;
  const bool ok = c.koniec();
  wierszy = c.wierszy;
  return ok;
}
inline bool wykres_csv_punkty(std::string &plik, int &wierszy) {  // bateria i zasięg Wi-Fi
  const bool siec = kui.otwarty == E_SIECWYK;
  bat_widok();
  if (!wyk_widok.ile) return true;
  #ifdef Z_BME
  if (wyk_cis()) {
    WykresCsv c("cisnienie", "czas;cisnienie_hPa");
    for (int i = 0; i < wyk_widok.ile; i++) {
      if (!wyk_widok.b[i]) continue;
      c.tekst(WykresCsv::czas(koc.teraz - (time_t) (wyk_widok.ile - 1 - i) * wyk_widok.krok * 600)).liczba(wyk_widok.a[i] / 10.0f, 1);
      c.wiersz();
    }
    plik = c.plik;
    const bool ok = c.koniec();
    wierszy = c.wierszy;
    return ok;
  }
  #endif
  WykresCsv c(siec ? "wifi" : "bateria", siec ? "czas;zasieg_dBm;rozlaczenie" : "czas;napiecie_V;procent");
  for (int i = 0; i < wyk_widok.ile; i++) {
    const uint8_t b = wyk_widok.b[i];
    if (!b && (siec || !wyk_widok.a[i])) continue;
    c.tekst(WykresCsv::czas(koc.teraz - (time_t) (wyk_widok.ile - 1 - i) * wyk_widok.krok * 600));
    if (siec) c.liczba(Zasieg::dbm(b), 0).liczba(b >> 7, 0);
    else c.liczba(wyk_widok.a[i] ? wyk_widok.a[i] / 1000.0f : NAN, 3).liczba(b ? b - 1 : NAN, 0);
    c.wiersz();
  }
  plik = c.plik;
  const bool ok = c.koniec();
  wierszy = c.wierszy;
  return ok;
}
inline bool wykres_csv_slupki(std::string &plik, int &wierszy) {  // kocioł, akwarium, rekuperacja
  const Wykres &w = wyk();
  if (w.ile <= 0) return true;
  const char *n = w.akw ? wyk_cisnienie() ? kui.akw_cz > REK_CIS ? "czas;Pa_m3h" : "czas;cisnienie_hPa" : "czas;temperatura_C" : w.temp ? "czas;woda_C;powrot_C;pompa_min" : "czas;dzien_kg;noc_kg";
  WykresCsv c(w.akw ? punkt(kui.akw_cz).nazwa : w.temp ? "kociol temperatury" : "kociol wegiel", n);
  for (int i = 0; i < w.ile; i++) {
    const Slupek &s = w.s[i];
    if (w.temp ? !s.jest_w && !s.jest_p : !s.jest) continue;
    c.tekst(WykresCsv::czas_lok(w.od + i * w.krok));
    if (w.akw) c.liczba(s.woda, 1);
    else if (w.temp) c.liczba(s.jest_w ? s.woda : NAN, 1).liczba(s.jest_p ? s.powrot : NAN, 1).liczba(s.pompa / 60.0f, 0);
    else c.liczba(s.dzien, 2).liczba(s.noc, 2);
    c.wiersz();
  }
  plik = c.plik;
  const bool ok = c.koniec();
  wierszy = c.wierszy;
  return ok;
}
// zapis tego, co teraz widać na cały ekran; zwraca tekst dla użytkownika
inline std::string wykres_na_karte(bool &udane) {
  udane = false;
  if (!koc.czas_ok) return TL("Czekam na godzine, sprobuj za chwile");
  if (!pogoda::sd.zamontuj()) return TL("Brak karty SD");
  std::string plik;
  int n = 0;
  const bool ok = pogoda::sz.chart ? wykres_csv_historia(plik, n) : kui.otwarty == E_BATWYKRES || kui.otwarty == E_SIECWYK || wyk_cis() ? wykres_csv_punkty(plik, n) : wykres_csv_slupki(plik, n);
  if (!ok) return TL("Nie udalo sie zapisac na karcie");
  if (!n) return TL("Brak danych w tym okresie");
  udane = true;
  return TL("Zapisano na karcie SD:\n") + plik.substr(4);
}

}  // namespace kolaj
