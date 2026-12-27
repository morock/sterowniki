// Gniazda i podpis HMAC-SHA256 dla gps_wysylka.h. Osobno, żeby test na komputerze mógł użyć tych samych gniazd.
#pragma once
#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <unistd.h>
#ifdef ESP_PLATFORM
#include "esp_random.h"
#include "lwip/sockets.h"
#include "mbedtls/md.h"
#else
#include <netinet/in.h>
#include <random>
#include <sys/socket.h>
#include "test_hmac.h"
#endif

namespace gps {

inline std::string hex(const uint8_t *b, int n) {
  static const char Z[] = "0123456789abcdef";
  std::string t;
  for (int i = 0; i < n; i++) t += Z[b[i] >> 4], t += Z[b[i] & 15];
  return t;
}
inline std::string losowe_hex() {
  uint8_t b[16];
#ifdef ESP_PLATFORM
  esp_fill_random(b, sizeof(b));
#else
  std::random_device r;
  for (auto &x : b) x = r();
#endif
  return hex(b, sizeof(b));
}
inline bool rowne(const std::string &a, const char *b) {
  if (a.empty() || strlen(b) != a.size()) return false;
  uint8_t r = 0;
  for (size_t i = 0; i < a.size(); i++) r |= a[i] ^ b[i];
  return !r;
}

#ifdef ESP_PLATFORM
class Podpis {
 public:
  ~Podpis() { koniec(); }
  void start(const std::string &k) {
    koniec();
    mbedtls_md_init(&m_);
    jest_ = true;
    ok_ = mbedtls_md_setup(&m_, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) == 0 &&
          mbedtls_md_hmac_starts(&m_, (const uint8_t *) k.data(), k.size()) == 0;
  }
  void dodaj(const void *d, size_t n) { ok_ = ok_ && mbedtls_md_hmac_update(&m_, (const uint8_t *) d, n) == 0; }
  std::string wynik() {
    uint8_t b[32];
    const bool ok = ok_ && mbedtls_md_hmac_finish(&m_, b) == 0;
    koniec();
    return ok ? hex(b, 32) : std::string();
  }
  void koniec() {
    if (jest_) mbedtls_md_free(&m_);
    jest_ = ok_ = false;
  }
  static std::string razem(const std::string &k, const std::string &t) {
    Podpis p;
    p.start(k);
    p.dodaj(t.data(), t.size());
    return p.wynik();
  }

 private:
  mbedtls_md_context_t m_;
  bool jest_ = false, ok_ = false;
};
#endif

// nic tu nie czeka: każde wywołanie wraca od razu
class Gniazdo {
 public:
  ~Gniazdo() { zamknij(); }
  void zamknij() {
    if (s_ >= 0) ::close(s_);
    s_ = -1;
  }
  bool rozglos(int port, const std::string &t) {
    if (s_ < 0 && !otworz_(SOCK_DGRAM)) return false;
    int tak = 1;
    ::setsockopt(s_, SOL_SOCKET, SO_BROADCAST, &tak, sizeof(tak));
    sockaddr_in a = adres_("255.255.255.255", port);
#ifndef ESP_PLATFORM
    a = adres_("127.0.0.1", port);
#endif
    return ::sendto(s_, t.data(), t.size(), 0, (sockaddr *) &a, sizeof(a)) == (int) t.size();
  }
  bool odbierz(std::string &t, std::string &ip) {
    char b[160];
    sockaddr_in a = {};
    socklen_t r = sizeof(a);
    const int n = ::recvfrom(s_, b, sizeof(b), 0, (sockaddr *) &a, &r);
    if (n <= 0) return false;
    t.assign(b, n);
    char x[16];
    inet_ntop(AF_INET, &a.sin_addr, x, sizeof(x));
    ip = x;
    return true;
  }
  bool polacz(const std::string &ip, int port) {
    zamknij();
    if (!otworz_(SOCK_STREAM)) return false;
    const sockaddr_in a = adres_(ip.c_str(), port);
    return ::connect(s_, (const sockaddr *) &a, sizeof(a)) == 0 || errno == EINPROGRESS;
  }
  int polaczony() {  // 1 = tak, 0 = jeszcze nie, -1 = nie udało się
    fd_set w;
    FD_ZERO(&w);
    FD_SET(s_, &w);
    timeval t = {0, 0};
    if (::select(s_ + 1, nullptr, &w, nullptr, &t) <= 0) return 0;
    int e = 0;
    socklen_t r = sizeof(e);
    return ::getsockopt(s_, SOL_SOCKET, SO_ERROR, &e, &r) == 0 && !e ? 1 : -1;
  }
  int wyslij(const uint8_t *d, int n) {
#ifdef MSG_NOSIGNAL
    const int r = ::send(s_, d, n, MSG_NOSIGNAL);
#else
    const int r = ::send(s_, d, n, 0);
#endif
    return r >= 0 ? r : zajete_() ? 0 : -1;
  }
  int czytaj(std::string &t) {  // odpowiedź jest krótka i przychodzi w jednym kawałku
    char b[100];
    const int r = ::recv(s_, b, sizeof(b), 0);
    if (r > 0) t.assign(b, r);
    return r > 0 ? r : r == 0 ? -1 : zajete_() ? 0 : -1;
  }

 private:
  int s_ = -1;
  static bool zajete_() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == ENOMEM; }
  bool otworz_(int typ) {
    s_ = ::socket(AF_INET, typ, 0);
    if (s_ < 0) return false;
    return ::fcntl(s_, F_SETFL, ::fcntl(s_, F_GETFL, 0) | O_NONBLOCK) >= 0;
  }
  static sockaddr_in adres_(const char *ip, int port) {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    inet_pton(AF_INET, ip, &a.sin_addr);
    return a;
  }
};

}  // namespace gps
