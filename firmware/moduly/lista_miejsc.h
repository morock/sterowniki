#pragma once
// Lista o stałej największej długości, która bierze pamięć dopiero na zajęte miejsca (v0.95).
// Miejsca nie znikają i nie zmieniają numeru ani adresu, więc numer i wskaźnik zostają ważne do restartu.
// Numer jeszcze niezajęty pokazuje pusty element. Test: narzedzia/test_lista_miejsc.cpp
#include <new>

namespace kolaj {

template<class T, int N> class ListaMiejsc {
 public:
  template<class U> struct Krok {
    T *const *p;
    U &operator*() const { return **p; }
    Krok &operator++() { return ++p, *this; }
    bool operator!=(const Krok &o) const { return p != o.p; }
  };
  Krok<T> begin() { return {t_}; }
  Krok<T> end() { return {t_ + n_}; }
  Krok<const T> begin() const { return {t_}; }
  Krok<const T> end() const { return {t_ + n_}; }
  int ile() const { return n_; }
  const T &operator[](int i) const {
    static constexpr T PUSTY{};
    return i >= 0 && i < n_ ? *t_[i] : PUSTY;
  }
  T *dodaj() {  // nullptr = brak miejsca albo pamięci
    if (n_ >= N) return nullptr;
    T *x = new (std::nothrow) T();
    if (x) t_[n_] = x, n_ = n_ + 1;
    return x;
  }

 private:
  T *t_[N] = {};
  int n_ = 0;
};

}  // namespace kolaj
