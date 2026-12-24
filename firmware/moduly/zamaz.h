#pragma once
// Zamazywanie tekstu w pakiecie diagnostycznym (v0.51, pakiet.h): znane nazwy, adresy i wszystko w cudzysłowie.
// Sama logika, test: narzedzia/test_zamaz.cpp
#include <cctype>
#include <string>
#include <vector>

namespace kolaj {

class Zamaz {
 public:
  // Słowo albo nazwa, której nie wolno wypuścić; wielkość liter bez znaczenia
  void dodaj(const std::string &s) {
    if (s.size() < 2) return;
    std::string m = male_(s);
    // najdłuższe najpierw, żeby z "Dom Ani" nie zostało "*** Ani". Bez std::sort: jego szablony nie mieściły się
    // w zasięgu literałów (l32r) w main.cpp
    size_t i = 0;
    for (size_t j = 0; j < slowa_.size(); j++) {
      if (slowa_[j] == m) return;
      if (slowa_[j].size() >= m.size()) i = j + 1;
    }
    slowa_.emplace_back();
    for (size_t j = slowa_.size() - 1; j > i; j--) slowa_[j].swap(slowa_[j - 1]);
    slowa_[i].swap(m);
  }
  std::string zrob(const std::string &t) const {
    std::string x = cudzyslow_(t);
    for (const auto &s : slowa_) x = slowo_(x, s);
    return liczby_(x);
  }

 private:
  static bool znak_(char c) { return isalnum((unsigned char) c) || (unsigned char) c >= 0x80 || c == '_'; }
  static std::string male_(std::string s) {
    for (char &c : s) c = tolower((unsigned char) c);
    return s;
  }
  static std::string slowo_(const std::string &t, const std::string &s) {
    const std::string m = male_(t);
    std::string w;
    size_t od = 0;
    for (size_t i; (i = m.find(s, od)) != std::string::npos;) {
      const size_t k = i + s.size();
      const bool cale = (i == 0 || !znak_(m[i - 1]) || !znak_(s[0])) && (k == m.size() || !znak_(m[k]) || !znak_(s.back()));
      w += t.substr(od, i - od) + (cale ? std::string("***") : t.substr(i, 1));
      od = cale ? k : i + 1;
    }
    return w + t.substr(od);
  }
  static std::string cudzyslow_(const std::string &t) {
    std::string w;
    for (size_t i = 0; i < t.size(); i++) {
      w += t[i];
      if (t[i] != '"') continue;
      const size_t k = t.find('"', i + 1);
      w += "***";
      if (k == std::string::npos) break;  // ucięty wpis: reszta też mogła być nazwą
      w += '"';
      i = k;
    }
    return w;
  }
  // adresy IP, MAC i strony: ciąg z trzema kropkami albo pięcioma dwukropkami między cyframi, http(s)://...
  static std::string liczby_(const std::string &t) {
    std::string w;
    for (size_t i = 0; i < t.size();) {
      if ((t.compare(i, 7, "http://") == 0 || t.compare(i, 8, "https://") == 0)) {
        while (i < t.size() && !isspace((unsigned char) t[i])) i++;
        w += "***";
        continue;
      }
      size_t k = i;
      int kropki = 0, dwuk = 0;
      while (k < t.size() && (isxdigit((unsigned char) t[k]) || t[k] == '.' || t[k] == ':')) kropki += t[k] == '.', dwuk += t[k] == ':', k++;
      if (k == i) {
        w += t[i++];
        continue;
      }
      w += kropki >= 3 || dwuk >= 5 ? std::string("***") : t.substr(i, k - i);
      i = k;
    }
    return w;
  }
  std::vector<std::string> slowa_;
};

}  // namespace kolaj
