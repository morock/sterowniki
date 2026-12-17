"""Robi duze_cyfry.h: czcionki Montserrat 36 i 28 z LVGL tylko ze znakami potrzebnymi do pomiarów.
Użycie: python narzedzia_czcionka.py <katalog src/font biblioteki LVGL>
Piksele, szerokości i odstępy między parami znaków są przepisane bez zmian.
"""
import re, sys
CYFRY = " %+,-.0123456789:°"
ZESTAW = {48: CYFRY, 36: CYFRY, 28: CYFRY + "\uf013"}  # 28: także zębatka (LV_SYMBOL_SETTINGS) na przycisk Menu
def liczby(t): return [int(x, 0) for x in re.findall(r'-?0x[0-9a-fA-F]+|-?\d+', re.sub(r'/\*.*?\*/', '', t, flags=re.S))]
def tab(src, nazwa): return re.search(re.escape(nazwa) + r'\[\] = \{(.*?)\n\};', src, re.S).group(1)
wy = ['''// Plik zrobiony przez narzedzia_czcionka.py - nie zmieniać ręcznie.
// Montserrat Medium (licencja OFL) z biblioteki LVGL, tylko znaki: ''' + CYFRY.strip() + ''' (28 także zębatka)
#pragma once
#include "lvgl.h"

namespace pogoda {
''']
for r in (48, 36, 28):
    ZNAKI = ZESTAW[r]
    s = open(f'{sys.argv[1]}/lv_font_montserrat_{r}.c', encoding='utf8').read()
    bit = liczby(tab(s, 'glyph_bitmap')); pola = ('bitmap_index', 'adv_w', 'box_w', 'box_h', 'ofs_x', 'ofs_y')
    dsc = [tuple(int(re.search(rf'\.{p} = (-?\d+)', g).group(1)) for p in pola) for g in re.findall(r'\{\.bitmap_index.*?\}', tab(s, 'glyph_dsc'))]
    lista = liczby(tab(s, 'unicode_list_1'))
    nr = {c: 1 + ord(c) - 32 if ord(c) < 127 else 96 + lista.index(ord(c) - 176) for c in ZNAKI}
    L, R, V = (liczby(tab(s, n)) for n in ('kern_left_class_mapping', 'kern_right_class_mapping', 'kern_class_values'))
    rc = int(re.search(r'right_class_cnt\s*=\s*(\d+)', s).group(1))
    pole = lambda n: re.search(rf'\.{n} = (-?\d+)', s).group(1)
    zn = sorted(ZNAKI, key=ord); bajty = []; d = ['{0, 0, 0, 0, 0, 0}']
    for c in zn:
        i, adv, w, h, x, y = dsc[nr[c]]; n = (w * h + 1) // 2  # 4 bity na piksel
        assert n == 0 or i + n <= len(bit)
        d.append(f'{{{len(bajty)}, {adv}, {w}, {h}, {x}, {y}}}'); bajty += bit[i:i + n]
    kern = [V[(L[nr[a]] - 1) * rc + R[nr[b]] - 1] if L[nr[a]] and R[nr[b]] else 0 for a in zn for b in zn]
    n = len(zn); kl = ', '.join(str(i) for i in range(n + 1))
    def wiersze(t, ile=24): return ',\n    '.join(', '.join(map(str, t[i:i + ile])) for i in range(0, len(t), ile))
    wy.append(f'''inline const uint8_t c{r}_bitmapy[] = {{
    {wiersze(bajty)}}};
inline const lv_font_fmt_txt_glyph_dsc_t c{r}_znaki[] = {{
    {wiersze(d, 4)}}};
inline const uint16_t c{r}_kody[] = {{{', '.join(str(ord(c) - 32) for c in zn)}}};
inline const lv_font_fmt_txt_cmap_t c{r}_mapa[] = {{{{.range_start = 32, .range_length = {ord(zn[-1]) - 31}, .glyph_id_start = 1,
    .unicode_list = c{r}_kody, .glyph_id_ofs_list = nullptr, .list_length = {n}, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}}}};
inline const uint8_t c{r}_klasy[] = {{{kl}}};
inline const int8_t c{r}_odstepy[] = {{
    {wiersze(kern)}}};
inline const lv_font_fmt_txt_kern_classes_t c{r}_kern = {{.class_pair_values = c{r}_odstepy, .left_class_mapping = c{r}_klasy,
    .right_class_mapping = c{r}_klasy, .left_class_cnt = {n}, .right_class_cnt = {n}}};
inline const lv_font_fmt_txt_dsc_t c{r}_dsc = {{.glyph_bitmap = c{r}_bitmapy, .glyph_dsc = c{r}_znaki, .cmaps = c{r}_mapa,
    .kern_dsc = &c{r}_kern, .kern_scale = {pole('kern_scale')}, .cmap_num = 1, .bpp = 4, .kern_classes = 1, .bitmap_format = 0}};
// znaki spoza listy rysuje zwykła, mniejsza czcionka
inline constexpr lv_font_t cyfry_{r} = [] {{
  lv_font_t f{{}};
  f.get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt;
  f.get_glyph_bitmap = lv_font_get_bitmap_fmt_txt;
  f.line_height = {pole('line_height')};
  f.base_line = {pole('base_line')};
  f.underline_position = {pole('underline_position')};
  f.underline_thickness = {pole('underline_thickness')};
  f.static_bitmap = 1;
  f.dsc = &c{r}_dsc;
  f.fallback = &lv_font_montserrat_14;
  return f;
}}();
''')
    print(r, 'znaków', n, 'bajtów', len(bajty) + 8 * (n + 1) + len(kern), 'niezerowe odstępy', sum(k != 0 for k in kern))
wy.append('}  // namespace pogoda\n')
open('duze_cyfry.h', 'w', encoding='utf8', newline='\n').write('\n'.join(wy))
