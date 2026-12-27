// HMAC-SHA256 z OpenSSL do testu na komputerze (moduł używa mbedTLS)
#pragma once
#include <openssl/hmac.h>
#include <string>
namespace gps {
std::string hex(const uint8_t *b, int n);
class Podpis {
 public:
  void start(const std::string &k) { k_ = k, t_.clear(); }
  void dodaj(const void *d, size_t n) { t_.append((const char *) d, n); }
  std::string wynik() {
    uint8_t b[32];
    unsigned n = 32;
    HMAC(EVP_sha256(), k_.data(), k_.size(), (const uint8_t *) t_.data(), t_.size(), b, &n);
    return hex(b, 32);
  }
  void koniec() {}
  static std::string razem(const std::string &k, const std::string &t) {
    Podpis p;
    p.start(k), p.dodaj(t.data(), t.size());
    return p.wynik();
  }
 private:
  std::string k_, t_;
};
}
