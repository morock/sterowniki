// Test "domu z daleka" (firmware/moduly/zdalny.h): adres, odpowiedź Home Assistanta, kiedy pytać.
//   g++ -std=c++17 -DZDALNY_BEZ_SIECI -I narzedzia/zaslepki -o test_zdalny narzedzia/test_zdalny.cpp && ./test_zdalny
#include <cstdio>
#include "../firmware/moduly/zdalny.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
int main() {
  Zdalny z;
  z.wczytaj();
  const std::string id(64, 'a'), dobry = "https://dom.example.com:8443/api/webhook/" + id;
  sprawdz(!z.jest() && !z.pora(100000, true, false, true, true), "bez adresu nie pyta");
  for (const std::string &a : {std::string("http://dom.example.com/api/webhook/x"), std::string("https:///api/webhook/x"), std::string("https://dom.example.com/inne"),
                               std::string("https://a@b.pl/api/webhook/x"), std::string("https://dom.pl/api/webhook/x\r\nHost: zly"), "https://dom.pl/api/webhook/" + std::string(200, 'x'),
                               "https://" + std::string(100, 'd') + "/api/webhook/x"})
    sprawdz(!z.ustaw(a) && !z.jest(), "zly adres odrzucony");
  sprawdz(z.ustaw(dobry) && std::string(z.u.host) == "dom.example.com:8443" && std::string(z.u.sciezka) == "/api/webhook/" + id, "dobry adres");
  Zdalny y;
  y.wczytaj();
  sprawdz(std::string(y.u.sciezka) == z.u.sciezka && y.u.tryb == ZD_AUTO, "adres wraca po restarcie");

  const std::string N = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\n";
  const std::string D = "BOCIEK1;1766606400;1\nO;Salon;21.4 °C\nO;Bardzo dluga nazwa czujnika w salonie;1234567890123456°C\nP;Lampa;1\nP;Noc;2\nW;4000000000;Obiad, juz\nK\n";
  ZdalneDane d{};
  sprawdz(Zdalny::czytaj((N + D).c_str(), d) == Zdalny::OK && d.ile_o == 2 && d.ile_p == 2 && d.wynik == 1, "odpowiedz przeczytana");
  sprawdz(!strcmp(d.o[0].n, "Salon") && !strcmp(d.o[0].w, "21.4 °C") && strlen(d.o[1].n) == 23 && !strcmp(d.o[1].w, "1234567890123456"), "dlugie napisy przyciete, znak stopnia caly");
  sprawdz(d.p[0].stan == 1 && d.p[1].stan == 2 && d.wiad == 4000000000u && !strcmp(d.tekst, "Obiad, juz"), "przyciski i wiadomosc");
  bool uciete = true;
  for (size_t i = 0; i < D.size() - 2; i++) {  // ucięta w dowolnym miejscu: stare dane zostają
    ZdalneDane e = d;
    uciete &= Zdalny::czytaj((N + D.substr(0, i)).c_str(), e) != Zdalny::OK && !memcmp(&e, &d, sizeof(d));
  }
  sprawdz(uciete, "ucieta odpowiedz niczego nie zmienia");
  sprawdz(Zdalny::czytaj(N.c_str(), d) == Zdalny::ODMOWA && Zdalny::czytaj("HTTP/1.1 502 Bad Gateway\r\n\r\nx", d) == Zdalny::ODMOWA, "odlaczony modul i blad serwera");
  for (const char *x : {"", "HTTP/1.1", "HTTP/1.1 200", "abc", "HTTP/1.1 200 OK\r\n\r\n<html>\nK\n"}) sprawdz(Zdalny::czytaj(x, d) == Zdalny::ZLA_ODPOWIEDZ, "smieci");
  std::string duzo = "BOCIEK1;1;0\n";
  for (int i = 0; i < 30; i++) duzo += "O;a;b\nP;c;0\n;\nO\nP;\n";
  sprawdz(Zdalny::czytaj((N + duzo + "K\n").c_str(), d) == Zdalny::OK && d.ile_o == 8 && d.ile_p == 6, "za duzo pozycji: reszta pominieta");

  z.u.co = 1;
  sprawdz(z.pora(100000, true, false, true, false), "poza domem pyta");
  sprawdz(!z.pora(100000, true, true, true, false), "w domu nie pyta");
  sprawdz(z.pora(100000, true, true, true, true), "w domu pyta z otwartego ekranu");
  sprawdz(!z.pora(100000, true, false, false, false) && !z.pora(100000, false, false, true, true), "zgaszony ekran albo brak sieci: nie pyta");
  z.d = d;
  sprawdz(!z.nacisnij(6) && !z.nacisnij(-1) && z.nacisnij(0) && !z.nacisnij(1), "jedno nacisniecie naraz");
  sprawdz(z.pora(100000, true, true, true, false), "nacisniecie idzie od razu");
  z.u.tryb = ZD_WYL;
  sprawdz(!z.pora(100000, true, false, true, true), "wylaczone nie pyta nigdy");
  sprawdz(z.ustaw("") && !z.jest(), "adres skasowany");
  puts("Wszystko dobrze");
}
