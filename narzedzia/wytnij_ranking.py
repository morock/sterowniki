"""Wycina z firmware/moduly/synchro.h kod wspólnego rankingu dla narzedzia/test_ranking.cpp (test sprawdza to, co idzie na płytkę)."""
import re
s = open('firmware/moduly/synchro.h', encoding='utf-8').read()


def blok(poczatek):
    i = s.index(poczatek)
    return s[i:s.index('\n  }\n', i) + 5]


print(re.search(r'enum SyncTyp.*?};', s).group())
print(s[s.index('struct SyncNaglowek {'):s.index('};', s.index('struct SyncNaglowek {')) + 2])
odb = blok('  void odbierz_(uint32_t ms) {')
# z rozdzielni zostają tylko gałęzie rankingu, filtr nagłówka jest nietknięty
i = odb.index('      if (h.typ >= S_OBECNY) {')
g = re.search(r'if \(h\.typ == S_WYNIK \|\|.*?\n        }', odb, re.S).group()
odb = odb[:i] + '      ' + g + '\n    }\n  }\n'
kod = ''
for m in (blok('  void wyniki_gier_(uint32_t ms) {'), blok('  void wynik_gry_('), odb):
    m = re.sub(r'//[^\n]*', '', m)
    kod += m
print('#define METODY_RANKINGU ' + ' \\\n'.join(kod.splitlines()))
