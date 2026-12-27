// Partycja ustawień (NVS) z nazwą modułu i siecią Wi-Fi wpisanymi przed instalacją.
// Powstaje w przeglądarce i trafia do modułu kablem razem z programem: hasło nigdzie nie jest wysyłane.
// Moduł przy pierwszym starcie przenosi te dane do zwykłych ustawień i kasuje je (firmware/moduly/uklad.h, "kolaj_start").
(function (cel) {
  var STRONA = 4096, WPIS = 32;
  var TAB = new Uint32Array(256).map(function (_, n) {
    for (var k = 0; k < 8; k++) n = n & 1 ? 0xEDB88320 ^ (n >>> 1) : n >>> 1;
    return n;
  });
  // jak esp_rom_crc32_le(0xFFFFFFFF, …), którego używa NVS
  function crc(b) {
    var c = 0;
    for (var i = 0; i < b.length; i++) c = TAB[(c ^ b[i]) & 255] ^ (c >>> 8);
    return (c ^ 0xFFFFFFFF) >>> 0;
  }
  function tekst(t) { return new TextEncoder().encode(t); }

  // dane: {klucz: tekst}, wynik: cała partycja (reszta pusta, więc stare ustawienia znikają)
  function partycja(rozmiar, przestrzen, dane) {
    var out = new Uint8Array(rozmiar).fill(0xFF), v = new DataView(out.buffer), nr = 0;
    v.setUint32(0, 0xFFFFFFFE, true);  // strona w użyciu
    v.setUint32(4, 0, true);           // numer strony
    out[8] = 0xFE;                     // wersja 2
    v.setUint32(28, crc(out.subarray(4, 28)), true);
    function wpis(ns, typ, ile, klucz, tresc) {
      var o = 64 + nr * WPIS, k = tekst(klucz), e = out.subarray(o, o + WPIS);
      if (nr + ile > 126) throw new Error('NVS: za duzo danych');
      e[0] = ns; e[1] = typ; e[2] = ile; e[3] = 0xFF;
      e.fill(0, 8, 24); e.set(k, 8);
      tresc(new DataView(out.buffer, o + 24, 8));
      var bez = new Uint8Array(28); bez.set(e.subarray(0, 4)); bez.set(e.subarray(8), 4);
      v.setUint32(o + 4, crc(bez), true);
      for (var i = nr; i < nr + ile; i++) out[32 + (i >> 2)] &= ~(1 << ((i & 3) * 2));  // 10 = zapisany
      nr += ile;
      return o + WPIS;
    }
    wpis(0, 0x01, 1, przestrzen, function (d) { d.setUint8(0, 1); });
    Object.keys(dane).forEach(function (klucz) {
      var b = tekst(dane[klucz] + '\0');
      var o = wpis(1, 0x21, 1 + Math.ceil(b.length / WPIS), klucz, function (d) {
        d.setUint16(0, b.length, true);
        d.setUint32(4, crc(b), true);
      });
      out.set(b, o);
    });
    return out;
  }

  // Miejsce NVS odczytane z tabeli partycji (bajty 0x8000-0x8BFF pliku instalacyjnego); null = nie ma albo zajęte przez program
  function miejsce(tabela, dlugoscPliku) {
    var v = new DataView(tabela);
    for (var o = 0; o + 32 <= Math.min(tabela.byteLength, 0xC00) && v.getUint16(o, true) === 0x50AA; o += 32)
      if (v.getUint8(o + 2) === 1 && v.getUint8(o + 3) === 2) {
        var m = { adres: v.getUint32(o + 4, true), rozmiar: v.getUint32(o + 8, true) };
        return m.adres >= dlugoscPliku ? m : null;
      }
    return null;
  }
  cel.BociekNvs = { partycja: partycja, miejsce: miejsce };
})(typeof window === 'undefined' ? module.exports : window);
