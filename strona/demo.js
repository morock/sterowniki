// Demo modułu 2,8": ekran 320x240 do klikania w przeglądarce. Układ i wymiary jak w firmware/moduly/ekrany.h,
// kolory motywów i numer wersji wstawia build.py wprost z programu (demo-dane.js). Dane są zmyślone.
(function () {
  var pudlo = document.getElementById('demo');
  if (!pudlo || !window.BOCIEK) return;
  var EN = document.documentElement.lang === 'en', D = window.BOCIEK;
  var ekran = document.getElementById('demo-ekran'), opis = document.getElementById('demo-opis'), dziennik = document.getElementById('demo-dziennik');
  function L(pl, en) { return EN ? en : pl; }

  // ---------- stan udawanego domu ----------
  var S = {
    motyw: 2, glowny: 'kociol', pod: null, wykres: null, okna: [],
    kg: 18.4, dzis: 0, woda: 53.2, powrot: 41.0, podaje: 0, podano: new Date(Date.now() - 4 * 60000),
    t: { czerpnia: 2.4, wyciag: 21.6, nawiew: 18.9, wyrzut: 5.1 }, naDworze: 2.4, wilg: 46, para: false,
    tryb: 1, przed: 1, wietrz: 0, wietrzS: 0, boost: false, boostWl: true, harm: false, obl: false,
    akw: 25.1
  };
  var PRZEPLYW = [70, 70, 100, 150], TRYBY = ['Auto', 'Bieg 1', 'Bieg 2', 'Bieg 3', 'OFF'];
  var HARM = [[480, 1], [840, 2], [1080, 1], [1200, 4]];
  var DNI = ['nd', 'pn', 'wt', 'sr', 'cz', 'pt', 'sb'], DNI_DL = ['niedziela', 'poniedzialek', 'wtorek', 'sroda', 'czwartek', 'piatek', 'sobota'];
  var MIES = ['stycznia', 'lutego', 'marca', 'kwietnia', 'maja', 'czerwca', 'lipca', 'sierpnia', 'wrzesnia', 'pazdziernika', 'listopada', 'grudnia'];
  function los(n) { var x = Math.sin(n * 127.1 + 3.7) * 43758.5; return x - Math.floor(x); }  // stałe "losowe"
  function dwa(n) { return (n < 10 ? '0' : '') + n; }
  function godz(d) { return dwa(d.getHours()) + ':' + dwa(d.getMinutes()); }
  function st(x) { return x.toFixed(1) + '°'; }
  function dzien(n) { var d = new Date(); d.setDate(d.getDate() - n); return d; }
  function godzKg(n, g) { return (g < 6 || g > 21 ? 0.3 : 0.48) * (0.35 + 1.5 * los(n * 24 + g)) * (los(n * 7 + g * 3) > 0.3 ? 1 : 0.3); }
  function dobaKg(n) { var s = 0; for (var g = 0; g < 24; g++) s += godzKg(n, g); return s; }
  // doba pieca zaczyna się o 5:00
  for (var gd = new Date().getHours(), i0 = 5; i0 <= (gd < 5 ? gd + 24 : gd); i0++) S.dzis += godzKg(0, i0 % 24);
  function przeplyw() { return S.tryb === 4 ? 0 : PRZEPLYW[S.tryb]; }
  function sprawnosc() { return S.tryb === 4 ? null : (S.t.nawiew - S.t.czerpnia) / (S.t.wyciag - S.t.czerpnia) * 100; }
  function maloWegla() { return S.kg < 6; }

  function log(t) {
    var li = document.createElement('li'), c = document.createElement('time');
    c.textContent = godz(new Date());
    li.appendChild(c);
    li.appendChild(document.createTextNode(' ' + t));
    dziennik.insertBefore(li, dziennik.firstChild);
    while (dziennik.children.length > 5) dziennik.removeChild(dziennik.lastChild);
  }
  function ustaw(tryb) { S.tryb = tryb; log(L('Rekuperator: ', 'Ventilation: ') + TRYBY[tryb]); }
  function harmTeraz() {
    var d = new Date(), m = d.getHours() * 60 + d.getMinutes(), i = HARM.length - 1, n = 0;
    HARM.forEach(function (h, k) { if (h[0] <= m) { i = k; n = (k + 1) % HARM.length; } });
    return { tryb: HARM[i][1], nast: HARM[n] };
  }
  function sekunda() {
    // rekuperator: temperatury dochodzą powoli do nowych wartości
    var t = S.t, sp = [0.85, 0.85, 0.8, 0.73, 0][S.tryb], r = t.wyciag - t.czerpnia;
    function ku(k, cel) { t[k] += (cel - t[k]) * 0.12 + (Math.random() - 0.5) * 0.06; }
    ku('czerpnia', S.naDworze);
    ku('wyciag', 21.6);
    ku('nawiew', S.tryb === 4 ? 19 : t.czerpnia + sp * r);
    ku('wyrzut', S.tryb === 4 ? 15 : t.wyciag - sp * r);
    var obl = t.wyrzut < (S.obl ? 1.5 : 1);
    if (obl && !S.obl) ostrzez('Rekuperacja: ryzyko oblodzenia, wyrzut ' + st(t.wyrzut), L('Wyrzut poniżej 1°: ostrzeżenie o oblodzeniu na wszystkich modułach', 'Exhaust below 1°: icing warning on every module'));
    if (!obl && S.obl) log(L('Koniec ryzyka oblodzenia', 'Icing risk is over'));
    S.obl = obl;
    // boost od wilgotności (w module gaśnie po kilku minutach, tu szybciej)
    var cel = S.para ? 78 : 46;
    S.wilg += (cel - S.wilg) * (S.para ? 0.3 : 0.05);
    if (S.para && S.wilg > 76) S.para = false;
    if (S.boostWl && !S.boost && !S.wietrz && S.tryb !== 4 && S.tryb !== 3 && S.wilg >= 70) {
      S.przed = S.tryb; S.boost = true;
      log(L('Wilgotność ' + Math.round(S.wilg) + '%: boost', 'Humidity ' + Math.round(S.wilg) + '%: boost'));
      ustaw(3);
    } else if (S.boost && S.wilg < 65) { S.boost = false; log(L('Koniec boost', 'Boost finished')); ustaw(S.przed); }
    if (S.wietrz && --S.wietrzS <= 0) { S.wietrz = 0; ustaw(S.przed); }
    // kocioł
    var c = Date.now() / 1000 % 24;
    S.podaje = c < 4;
    if (S.podaje) { S.podano = new Date(); S.kg = Math.max(0.2, S.kg - 0.002); S.dzis += 0.002; }
    S.woda += (53.5 - S.woda) * 0.02 + (Math.random() - 0.5) * 0.15;
    S.powrot += (S.woda - 11.5 - S.powrot) * 0.05;
    S.akw += (25.1 - S.akw) * 0.05 + (Math.random() - 0.5) * 0.03;
  }

  // ---------- rysowanie: każdy ekran rysuje się od nowa, a elementy są używane ponownie ----------
  var kursor = new WeakMap(), stan = new WeakMap();
  function N(p, znacznik, styl, tresc, klik) {
    var i = kursor.get(p) || 0, e = p.children[i], s;
    kursor.set(p, i + 1);
    if (!e || e.tagName !== znacznik.toUpperCase()) {
      var n = document.createElement(znacznik);
      if (znacznik === 'button') n.type = 'button';
      if (e) p.replaceChild(n, e); else p.appendChild(n);
      e = n;
      stan.set(e, {});
    }
    kursor.set(e, 0);
    s = stan.get(e);
    if (s.styl !== styl) { e.style.cssText = styl; s.styl = styl; }
    var k = tresc == null ? null : typeof tresc === 'object' ? tresc.html : 't' + tresc;
    if (s.k !== k) {
      if (tresc == null) e.textContent = '';
      else if (typeof tresc === 'object') e.innerHTML = tresc.html;  // tylko własne ikony i wykresy, nigdy cudzy tekst
      else e.textContent = tresc;
      s.k = k;
    }
    s.klik = klik || null;
    return e;
  }
  function sprzataj(p) {
    if (stan.get(p) && stan.get(p).k != null) return;
    while (p.children.length > (kursor.get(p) || 0)) p.removeChild(p.lastElementChild);
    for (var i = 0; i < p.children.length; i++) sprzataj(p.children[i]);
  }
  function K(k) { return 'var(--k' + k + ')'; }
  var plotno = document.createElement('canvas').getContext('2d');
  function szer(t, f) { plotno.font = '500 ' + f + 'px Montserrat'; return plotno.measureText(t).width; }
  function napis(p, x, y, w, f, kolor, t, wyr) {
    return N(p, 'span', 'left:' + x + 'px;top:' + y + 'px;' + (w ? 'width:' + w + 'px;' : '') + 'font-size:' + f + 'px;color:' + K(kolor) + ';' + (wyr ? 'text-align:' + wyr + ';' : ''), t);
  }
  function pole(p, x, y, w, h, klik, kolor) {
    return N(p, klik ? 'button' : 'div', 'left:' + x + 'px;top:' + y + 'px;width:' + w + 'px;height:' + h + 'px;border-radius:8px;background:' + K(kolor || '1E2630') + ';', null, klik);
  }
  function guzik(p, x, y, w, h, t, klik, kolor, f) {
    var b = N(p, 'button', 'left:' + x + 'px;top:' + y + 'px;width:' + w + 'px;height:' + h + 'px;border-radius:6px;background:' + K(kolor || '37474F') +
      ';color:#fff;font-size:' + (f || 14) + 'px;text-align:center;box-shadow:0 2px 0 #0006;' + (klik ? '' : 'opacity:.4;'), t, klik);
    b.disabled = !klik;
    if (typeof t === 'object') b.setAttribute('aria-label', t.opis || ''); else b.removeAttribute('aria-label');
    return b;
  }
  function svg(d, r, okno) { return '<svg width="' + r + '" height="' + r + '" viewBox="' + (okno || '0 0 24 24') + '" fill="currentColor" aria-hidden="true">' + d + '</svg>'; }
  var ZEB = '<path d="M19.4 13c0-.3.1-.7.1-1s0-.7-.1-1l2.1-1.6-2-3.5-2.5 1a7 7 0 0 0-1.7-1L14.9 3.3h-4l-.4 2.6a7 7 0 0 0-1.7 1l-2.5-1-2 3.5L6.4 11c0 .3-.1.7-.1 1s0 .7.1 1l-2.1 1.6 2 3.5 2.5-1a7 7 0 0 0 1.7 1l.4 2.6h4l.4-2.6a7 7 0 0 0 1.7-1l2.5 1 2-3.5zM12.9 15.3a3.3 3.3 0 1 1 0-6.6 3.3 3.3 0 0 1 0 6.6z"/>';
  var IK = {
    sd: svg('<path d="M7 2h10a2 2 0 0 1 2 2v16a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V7l2-2zm2 3v4h1.6V5zm3 0v4h1.6V5zm3 0v4h1.6V5z"/>', 15),
    dom: svg('<path d="M12 3 1.5 12H5v9h5v-6h4v6h5v-9h3.5z"/>', 17),
    wifi: svg('<path d="M12 20.5 15 17a4.5 4.5 0 0 0-6 0zM5.5 13l1.8 2.1a7.2 7.2 0 0 1 9.4 0l1.8-2.1a10 10 0 0 0-13 0zM1.5 8.5l1.9 2.2a13 13 0 0 1 17.2 0l1.9-2.2a16 16 0 0 0-21 0z"/>', 17)
  };
  function obok(s, x, w, y, t, kolor, f) { return napis(s, x, y, w, f || 12, kolor, t); }

  function naglowek(p, nazwa, tryb, zegar) {
    var d = new Date(), w = zegar ? 124 : 230;
    napis(p, 6, 0, w, 14, 'FFFFFF', nazwa);
    napis(p, 6, 15, w, 12, '8AB4F8', 'v' + D.wersja + '  ' + tryb);
    if (zegar) {
      napis(p, 134, 3, 58, 20, 'FFFFFF', godz(d));
      napis(p, 192, 9, 50, 12, '8FD3FF', DNI[d.getDay()] + ' ' + dwa(d.getDate()) + '.' + dwa(d.getMonth() + 1));
    }
    napis(p, 243, 7, 0, 14, '60C060', { html: IK.sd });
    napis(p, 264, 6, 0, 14, '60C060', { html: IK.dom });
    napis(p, 292, 6, 0, 14, '60C060', { html: IK.wifi });
  }
  function kafel(p, x, y, w, h, k) {
    var o = pole(p, x, y, w, h, k.klik), wiele = (k.w || '').indexOf('\n') >= 0, s = h / 2;
    var f = wiele ? 12 : h >= 60 && !/[a-z]/.test(k.w || '') ? 28 : h >= 45 ? 20 : h >= 60 ? 20 : 16;
    napis(o, 5, s - 7.5 - (k.o ? 7 : 0), w - 10, 12, k.kn || '8FD3FF', k.n);
    if (k.o) napis(o, 5, s + 0.5, w - 10, 12, 'C8D0D8', k.o);
    if (k.w) N(o, 'span', 'right:5px;top:' + (wiele ? s - 15 : s - f * 0.61) + 'px;font-size:' + f + 'px;line-height:' + (wiele ? '15px' : '1.22') + ';white-space:pre;text-align:right;color:' + K(k.kw || 'FFFFFF') + ';', k.w);
  }
  // wspólny układ: duża liczba, 1-2 kafelki z lewej, do 5 z prawej, dół i zębatka
  function uklad(p, s, zegar) {
    naglowek(p, s.nazwa, s.tryb, !zegar);
    var b = N(p, 'button', 'left:4px;top:31px;width:158px;height:72px;', null, s.klik);
    var a = szer(s.duze, 48), j = s.jedn ? szer(s.jedn, 20) + 5 : 0, x = Math.max(0, (158 - a - j) / 2);
    napis(b, x, -4, 0, 48, s.kd || 'FFFFFF', s.duze);
    if (s.jedn) napis(b, x + a + 5, 27, 0, 20, s.kd || 'FFFFFF', s.jedn);
    napis(b, 0, 54, 158, szer(s.stan, 14) > 156 ? 12 : 14, s.ks || 'C8D0D8', s.stan, 'center');
    s.l.forEach(function (k, i) { kafel(p, 4, 106 + i * 39, 158, s.l.length === 1 ? 73 : 34, k); });
    var n = s.p.length, h = Math.floor((145 - 4 * (n - 1)) / n);
    s.p.forEach(function (k, i) { kafel(p, 166, 34 + i * (h + 4), 150, h, k); });
    var d = pole(p, 4, 182, 254, 54, s.klikDol);
    if (s.tekst) N(d, 'span', 'left:5px;top:3px;width:244px;font-size:12px;line-height:16px;white-space:pre;overflow:hidden;color:' + K('C8D0D8') + ';', s.tekst);
    else N(d, 'span', 'inset:0;', { html: s.wykres });
    zebatka(p);
  }
  function zebatka(p) { guzik(p, 262, 182, 54, 54, { html: svg(ZEB, 34, '0.9 0 24 24'), opis: 'Menu' }, idz('menu'), '1E88E5'); }
  function idz(gdzie, co) { return function () { S.pod = gdzie; S.wykres = co || null; }; }
  function glowny(co) { return function () { S.glowny = co; S.pod = null; }; }

  function prost(x, y, w, h, k) { return '<rect x="' + x + '" y="' + y + '" width="' + w + '" height="' + h + '" fill="' + K(k) + '"/>'; }
  function doby() {
    var h = '', teraz = new Date().getHours(), mx = 0.9;
    for (var n = 0; n < 3; n++) {
      var x0 = 4 + n * 83, d = dzien(2 - n);
      h += prost(x0, 3, 80, 49, '0E1217') + '<text x="' + (x0 + 4) + '" y="14" font-size="12" fill="' + K(n === 2 ? 'FFD166' : 'C8D0D8') + '">' +
        (n === 2 ? 'dzis' : DNI[d.getDay()] + ' ' + dwa(d.getDate()) + '.' + dwa(d.getMonth() + 1)) + '</text>';
      for (var g = 0; g < 24; g++) {
        var gg = (g + 5) % 24, jest = n < 2 || (gg >= 5 ? gg <= teraz && teraz >= 5 : teraz < 5 ? gg <= teraz : false) || (n === 2 && teraz < 5 && gg >= 5);
        h += prost(x0 + 4 + g * 3, 49, 2, 1, '56606B');
        if (jest) { var s = Math.round(Math.min(1, godzKg(2 - n, gg) / mx) * 32); h += prost(x0 + 4 + g * 3, 49 - s, 2, s, gg < 6 || gg > 21 ? '4FA3FF' : 'FF7A59'); }
      }
    }
    return '<svg width="254" height="54" aria-hidden="true">' + h + '</svg>';
  }
  function seria(kto, ile) {
    var g = { woda: [52, 5, 3], czerpnia: [S.naDworze - 1, 4, 5], nawiew: [18, 1.5, 7], wyciag: [21.5, 0.6, 9], wyrzut: [S.naDworze + 3, 2.5, 11], akw: [25, 0.4, 13] }[kto];
    var t = [], teraz = { woda: S.woda, akw: S.akw }[kto];
    if (teraz == null) teraz = S.t[kto];
    for (var i = 0; i < ile; i++) t.push(g[0] + g[1] * (Math.sin(i / ile * 9 + g[2]) * 0.6 + (los(i + g[2]) - 0.5) * 0.35));
    var roz = teraz - t[ile - 1];
    return t.map(function (v) { return v + roz; });
  }
  function linia(t, w, h, x0, y0) {
    var a = Math.min.apply(0, t), b = Math.max.apply(0, t), r = Math.max(0.5, b - a);
    return '<polyline fill="none" stroke-width="2" stroke-linejoin="round" stroke="' + K('4FA3FF') + '" points="' +
      t.map(function (v, i) { return (x0 + i * w / (t.length - 1)).toFixed(1) + ',' + (y0 + h - (v - a) / r * h).toFixed(1); }).join(' ') + '"/>';
  }

  // ---------- ekrany główne ----------
  function eKociol(p) {
    var malo = maloWegla(), dni = S.kg / 8.5, koniec = new Date(Date.now() + dni * 864e5), pal = S.woda < 53.6 || S.podaje;
    function sp(n) {
      var kg = dobaKg(n), noc = 0;
      for (var g = 0; g < 24; g++) if (g < 6 || g > 21) noc += godzKg(n, g);
      return { n: n === 1 ? 'Wczoraj, ' + DNI[dzien(1).getDay()] : DNI_DL[dzien(n).getDay()].replace(/^./, function (c) { return c.toUpperCase(); }),
        o: 'dz ' + (kg - noc).toFixed(1) + ' noc ' + noc.toFixed(1), w: kg.toFixed(1) + ' kg', klik: idz('spalanie') };
    }
    uklad(p, {
      nazwa: 'Kociol', tryb: 'odczyt', duze: S.kg.toFixed(1), jedn: 'kg', kd: malo ? 'FF5050' : 'FFFFFF', klik: idz('zasyp'),
      stan: malo ? 'DOSYP: zostalo ' + Math.round(dni * 24) + ' h' : 'wystarczy do ' + DNI[koniec.getDay()] + ' ' + dwa(koniec.getHours()) + ':00',
      ks: malo ? 'FF5050' : 'FFFFFF',
      l: [{ n: pal ? 'PALI' : 'PODTRZYMUJE', kn: pal ? 'FF9F80' : '9BE38F', o: 'od 48 min', w: S.podaje ? 'teraz\npodaje' : 'podano\n' + godz(S.podano), kw: 'C8D0D8', klik: idz('spalanie') },
          { n: 'Woda', o: 'powrot ' + st(S.powrot), w: st(S.woda), klik: idz('wykres', 'woda') }],
      p: [{ n: 'Dzis', o: '8% mniej', w: S.dzis.toFixed(1) + ' kg', klik: idz('spalanie') }, sp(1), sp(2),
          { n: 'Pompa CO', o: 'dzis 6 h 12', w: 'pracuje', kw: '9BE38F', klik: idz('wykres', 'woda') }],
      klikDol: idz('spalanie'), wykres: doby()
    });
  }
  function eZegar(p) {
    var d = new Date(), j = dzien(-1), s = sprawnosc();
    uklad(p, {
      nazwa: 'Salon', tryb: 'zegar', duze: godz(d), stan: DNI_DL[d.getDay()] + ', ' + d.getDate() + ' ' + MIES[d.getMonth()], ks: '8FD3FF', klik: null,
      l: [{ n: 'Budzik', w: DNI[j.getDay()] + ' 06:30', kw: 'FFD166' }],
      p: [{ n: 'Salon', o: 'wilg. 44%', w: '22.3°' }, { n: 'Na dworze', o: S.naDworze < -5 ? 'mroz' : 'pochmurno', w: st(S.t.czerpnia) },
          { n: 'Dzis', o: 'pochmurno', w: Math.round(S.naDworze - 3) + ' / ' + Math.round(S.naDworze + 1) + '°' }, { n: 'Jutro', o: 'snieg 40%', w: Math.round(S.naDworze - 4) + ' / ' + Math.round(S.naDworze) + '°' }],
      tekst: 'Piec: ' + (maloWegla() ? 'malo wegla, ' : 'pali, ') + 'woda ' + st(S.woda) + ', ' + S.kg.toFixed(1) + ' kg\nRekuperacja: ' + TRYBY[S.tryb] + (s ? ', odzysk ' + Math.round(s) + '%' : '') + '\nAkwarium: woda ' + st(S.akw),
      klikDol: idz('moduly')
    }, true);
  }
  function eAkwarium(p) {
    var t = seria('akw', 60);
    uklad(p, {
      nazwa: 'Akwarium', tryb: 'odczyt', duze: st(S.akw), stan: 'w normie 24 - 27°', ks: '9BE38F', klik: idz('wykres', 'akw'),
      l: [{ n: 'Max dzis', w: st(Math.max.apply(0, t)) }, { n: 'Min dzis', w: st(Math.min.apply(0, t)) }],
      p: [{ n: 'Filtr', o: '24.6 - 25.2', w: st(S.akw - 0.3) }, { n: 'Pokrywa', o: '25.8 - 31.4', w: '28.7°' }, { n: 'Powietrze', o: 'wilg. 48%', w: '22.4°' }],
      klikDol: idz('wykres', 'akw'), wykres: '<svg width="254" height="54" aria-hidden="true">' + linia(t, 244, 30, 5, 18) + '<text x="6" y="13" font-size="12" fill="' + K('C8D0D8') + '">24 h</text></svg>'
    });
  }
  function eRekuperacja(p) {
    var h = harmTeraz(), t = S.t, sp = sprawnosc(), q = przeplyw(), moc = q ? Math.max(5, 0.63 * q - 14) : 0;
    naglowek(p, 'Rekuperacja', (S.wietrz ? 'wietrzenie ' + S.wietrz : S.boost ? 'boost' : TRYBY[S.tryb]) + (S.harm ? ', o ' + dwa(h.nast[0] / 60 | 0) + ':' + dwa(h.nast[0] % 60) + ' ' + TRYBY[h.nast[1]] : ''), true);
    var X = [[0, 0, 'Czerpnia', '8FD3FF', st(t.czerpnia), 'wilg. 81%', 'czerpnia'], [1, 0, 'Nawiew', '8FD3FF', st(t.nawiew), '17° .. 19°', 'nawiew'],
             [0, 1, 'Wyciag', 'FF9F80', st(t.wyciag), 'wilg. ' + Math.round(S.wilg) + '%', 'wyciag'], [1, 1, 'Wyrzut', 'FF9F80', st(t.wyrzut), Math.round(S.naDworze + 1) + '° .. 6°', 'wyrzut'],
             [2, 0, 'Odzysk', '9BE38F', sp == null ? '--%' : Math.round(sp) + '%', S.obl ? 'OBLODZENIE!' : q + ' m3/h, ' + Math.round(moc) + ' W'], [2, 1, 'Cisnienie', 'C792EA', '1017', 'hPa,  20.8°']];
    X.forEach(function (x, i) {
      var k = pole(p, 4 + x[0] * 105, 31 + x[1] * 67, 101, 63, x[6] && idz('wykres', x[6]));
      napis(k, 5, -2 + 2, 91, 12, x[3], x[2]);
      napis(k, 5, 13, 91, 28, S.obl && (i === 3 || i === 4) ? 'FF5050' : 'FFFFFF', x[4]);
      napis(k, 5, 44, 95, 12, S.obl && i === 4 ? 'FF5050' : i === 2 && S.wilg >= 70 ? 'FFD166' : 'C8D0D8', x[5]);
    });
    function tryb(n) { return function () { S.boost = false; S.wietrz = 0; ustaw(n === 4 && S.tryb === 4 ? S.przed || 1 : n); if (n !== 4) S.przed = n; }; }
    function wietrz(n) {
      return function () {
        if (S.wietrz === n) { S.wietrz = 0; return ustaw(S.przed); }
        if (!S.wietrz && !S.boost) S.przed = S.tryb;
        S.boost = false; S.wietrz = n; S.wietrzS = 3600;
        log(L('Wietrzenie przez godzinę', 'Airing for one hour'));
        ustaw(n);
      };
    }
    function minuty(n) { return S.wietrz === n ? (S.wietrzS / 60 | 0) + ':' + dwa(S.wietrzS % 60) : 'Wietrz ' + n; }
    [['Auto', tryb(0), S.tryb === 0], ['1', tryb(1), S.tryb === 1], ['2', tryb(2), S.tryb === 2], ['3', tryb(3), S.tryb === 3], [S.tryb === 4 ? 'Wlacz' : 'OFF', tryb(4), S.tryb === 4, 'B23A3A'],
     [minuty(2), wietrz(2), S.wietrz === 2], [minuty(3), wietrz(3), S.wietrz === 3], ['Harmon.', idz('harm'), S.harm],
     ['Boost', function () { S.boostWl = !S.boostWl; if (!S.boostWl && S.boost) { S.boost = false; ustaw(S.przed); } }, S.boostWl]].forEach(function (g, i) {
      guzik(p, 4 + i % 5 * 63, 166 + (i / 5 | 0) * 37, 60, 34, g[0], g[1], g[2] ? g[3] || '1E88E5' : '37474F', i < 5 ? 14 : 12);
    });
    guzik(p, 256, 203, 60, 34, { html: svg(ZEB, 24, '0.9 0 24 24'), opis: 'Menu' }, idz('menu'), '1E88E5');
  }
  var GLOWNE = { kociol: eKociol, zegar: eZegar, akwarium: eAkwarium, rekuperacja: eRekuperacja };

  // ---------- ekrany podrzędne ----------
  function podrzedny(p, tytul) {
    guzik(p, 4, 4, 72, 29, '< Wroc', function () { S.pod = S.pod === 'menu' || S.wykres || S.pod === 'zasyp' || S.pod === 'spalanie' || S.pod === 'harm' ? null : 'menu'; S.wykres = null; }, '1E88E5');
    napis(p, 84, 8, 230, 16, 'FFFFFF', tytul);
  }
  function kafelOpis(p, x, y, w, h, n, o, klik, wybrany) {
    var k = pole(p, x, y, w, h, klik, wybrany ? '1E88E5' : '1E2630');
    N(k, 'span', 'left:5px;top:' + (h / 2 - 17) + 'px;width:' + (w - 10) + 'px;font-size:14px;color:' + (wybrany ? '#fff' : K('FFFFFF')) + ';', n);
    N(k, 'span', 'left:5px;top:' + (h / 2 + 1) + 'px;width:' + (w - 10) + 'px;font-size:12px;color:' + (wybrany ? '#fff' : K('C8D0D8')) + ';', o);
  }
  var POD = {
    menu: function (p) {
      podrzedny(p, 'Menu');
      [['Ustawienia'], ['Ekran', idz('ekran')], ['Dzwiek'], ['Info', idz('info')], ['Dziennik'], ['Siec Wi-Fi'], ['Webasto'], ['Gry'], ['Moduly', idz('moduly')]].forEach(function (g, i) {
        guzik(p, 5 + i % 3 * 104, 40 + (i / 3 | 0) * 33, 98, 28, g[0], g[1]);
      });
      napis(p, 6, 140, 300, 12, 'FFD166', 'EKRAN GLOWNY');
      kafelOpis(p, 5, 157, 153, 38, 'Zegar', 'i pogodynka', glowny('zegar'), S.glowny === 'zegar');
      kafelOpis(p, 162, 157, 153, 38, 'Kociol', S.kg.toFixed(1) + ' kg, woda ' + st(S.woda), glowny('kociol'), S.glowny === 'kociol');
      kafelOpis(p, 5, 199, 153, 38, 'Rekuperacja', TRYBY[S.tryb], glowny('rekuperacja'), S.glowny === 'rekuperacja');
      kafelOpis(p, 162, 199, 153, 38, 'Akwarium', 'woda ' + st(S.akw), glowny('akwarium'), S.glowny === 'akwarium');
    },
    moduly: function (p) {
      podrzedny(p, 'Moduly');
      kafelOpis(p, 5, 42, 152, 40, 'Kociol', maloWegla() ? 'Malo wegla: ' + S.kg.toFixed(1) + ' kg' : 'pali, woda ' + st(S.woda), glowny('kociol'), S.glowny === 'kociol');
      kafelOpis(p, 162, 42, 152, 40, 'Rekuperacja', S.obl ? 'ryzyko oblodzenia' : TRYBY[S.tryb], glowny('rekuperacja'), S.glowny === 'rekuperacja');
      kafelOpis(p, 5, 87, 152, 40, 'Akwarium', 'woda ' + st(S.akw), glowny('akwarium'), S.glowny === 'akwarium');
      kafelOpis(p, 162, 87, 152, 40, 'Salon', '22.3°  wilg. 44%', glowny('zegar'), S.glowny === 'zegar');
      napis(p, 6, 134, 300, 12, 'FFD166', 'POZOSTALE');
      var k = pole(p, 5, 152, 309, 48);
      napis(k, 6, 5, 90, 12, 'FFFFFF', 'Sypialnia');
      napis(k, 90, 5, 118, 12, 'C8D0D8', '20.6°  wilg. 47%');
      napis(k, 212, 5, 90, 12, '8FD3FF', 'Zegar');
      napis(k, 6, 26, 90, 12, 'FFFFFF', 'Piwnica');
      napis(k, 90, 26, 118, 12, 'C8D0D8', '11.8°  wilg. 63%');
      napis(k, 212, 26, 90, 12, '8FD3FF', 'Kociol');
    },
    ekran: function (p) {
      podrzedny(p, 'Ekran - motyw');
      D.motywy.forEach(function (n, i) {
        guzik(p, 5 + i % 3 * 104, 44 + (i / 3 | 0) * 38, 100, 32, n, function () { S.motyw = i; motyw(); }, S.motyw === i ? '1E88E5' : '37474F', 12);
      });
    },
    zasyp: function (p) {
      podrzedny(p, 'Zasyp');
      var k = pole(p, 5, 42, 309, 66), w = Math.min(1, S.kg / 60);
      napis(k, 8, 5, 200, 12, '8FD3FF', 'Zasobnik');
      napis(k, 8, 20, 180, 28, maloWegla() ? 'FF5050' : 'FFFFFF', S.kg.toFixed(1) + ' kg');
      napis(k, 180, 28, 122, 12, 'C8D0D8', 'z 60 kg', 'right');
      N(k, 'span', 'left:8px;top:54px;width:293px;height:6px;border-radius:3px;background:' + K('2C3846') + ';', '');
      N(k, 'span', 'left:8px;top:54px;width:' + (293 * w).toFixed(0) + 'px;height:6px;border-radius:3px;background:' + K(maloWegla() ? 'FF5050' : '60C060') + ';', '');
      napis(p, 6, 118, 300, 12, 'FFD166', 'DOSYPANO');
      [5, 15, 25].forEach(function (kg, i) {
        guzik(p, 5 + i * 104, 138, 100, 44, '+ ' + kg + ' kg', S.kg + kg <= 60 && function () {
          var bylo = maloWegla(); S.kg += kg;
          log(L('Zasyp +' + kg + ' kg', 'Refilled +' + kg + ' kg'));
          if (bylo && !maloWegla()) log(L('Koniec ostrzeżenia o węglu', 'Coal warning is over'));
        }, '1E88E5', 16);
      });
      napis(p, 6, 200, 310, 12, 'C8D0D8', 'Starczy na ok. ' + (S.kg / 8.5).toFixed(1) + ' dnia przy 8.5 kg na dobe');
    },
    spalanie: function (p) {
      podrzedny(p, 'Spalanie');
      var h = '', mx = 11;
      for (var i = 6; i >= 0; i--) {
        var kg = i ? dobaKg(i) : S.dzis, x = 12 + (6 - i) * 43, s = Math.min(1, kg / mx) * 100;
        h += prost(x, 130 - s, 30, s, i ? '4FA3FF' : 'FF7A59') + '<text text-anchor="middle" font-size="12" x="' + (x + 15) + '" y="' + (125 - s) + '" fill="' + K('FFFFFF') + '">' + kg.toFixed(1) +
          '</text><text text-anchor="middle" font-size="12" x="' + (x + 15) + '" y="147" fill="' + K(i ? 'C8D0D8' : 'FFD166') + '">' + (i ? DNI[dzien(i).getDay()] : 'dzis') + '</text>';
      }
      var k = pole(p, 5, 42, 309, 154);
      N(k, 'span', 'inset:0;', { html: '<svg width="309" height="154" aria-hidden="true">' + h + '</svg>' });
      napis(p, 6, 206, 310, 12, 'C8D0D8', 'kg na dobe, liczone z obrotow podajnika');
    },
    harm: function (p) {
      podrzedny(p, 'Harmonogram');
      guzik(p, 5, 42, 309, 32, S.harm ? 'Harmonogram: WLACZONY' : 'Harmonogram: wylaczony', function () {
        S.harm = !S.harm;
        if (S.harm) { S.boost = false; S.wietrz = 0; ustaw(harmTeraz().tryb); }
      }, S.harm ? '1E88E5' : '37474F');
      HARM.forEach(function (h, i) {
        var k = pole(p, 5, 84 + i * 37, 309, 32);
        napis(k, 8, 6, 100, 16, 'FFFFFF', dwa(h[0] / 60 | 0) + ':' + dwa(h[0] % 60));
        napis(k, 100, 7, 200, 14, S.harm && harmTeraz().tryb === h[1] && harmTeraz().nast === HARM[(i + 1) % 4] ? 'FFD166' : 'C8D0D8', TRYBY[h[1]]);
      });
    },
    info: function (p) {
      podrzedny(p, 'Informacje');
      var k = pole(p, 5, 42, 309, 190);
      [['Program', 'Bociek 2,8" v' + D.wersja], ['Plytka', 'ESP32-2432S028'], ['Ekran', 'ST7789 (wykryty)'], ['Wi-Fi', 'dobry, -58 dBm'], ['Czujniki', '1x DHT22'], ['Moduly w sieci', '5'], ['Karta SD', '7.4 GB'], ['To jest', 'demo na stronie WWW']].forEach(function (w, i) {
        napis(k, 8, 6 + i * 22, 110, 14, '8A949E', w[0]);
        napis(k, 118, 6 + i * 22, 183, 14, 'FFFFFF', w[1], 'right');
      });
    },
    wykres: function (p) {
      var N_ = { woda: 'Woda', czerpnia: 'Czerpnia', nawiew: 'Nawiew', wyciag: 'Wyciag', wyrzut: 'Wyrzut', akw: 'Akwarium' }, t = seria(S.wykres, 96);
      var a = Math.min.apply(0, t), b = Math.max.apply(0, t), h = '', d = new Date().getHours();
      podrzedny(p, N_[S.wykres] + ' - 24 h');
      var k = pole(p, 5, 42, 309, 160);
      for (var i = 0; i <= 4; i++) {
        h += prost(36, 12 + i * 30, 264, 1, '2C3642') + '<text x="31" y="' + (16 + i * 30) + '" text-anchor="end" font-size="11" fill="' + K('C8D0D8') + '">' + (b - (b - a) * i / 4).toFixed(1) + '</text>' +
          '<text text-anchor="middle" font-size="11" x="' + (44 + i * 62) + '" y="150" fill="' + K('C8D0D8') + '">' + dwa((d + i * 6) % 24) + ':00</text>';
      }
      N(k, 'span', 'inset:0;', { html: '<svg width="309" height="160" aria-hidden="true">' + h + linia(t, 264, 120, 36, 12) + '</svg>' });
      napis(p, 6, 210, 310, 14, 'C8D0D8', 'teraz ' + st(t[95]) + '   min ' + st(a) + '   max ' + st(b));
    }
  };

  // ---------- okna: ostrzeżenie i wiadomość ----------
  function ostrzez(tekst, wpis) { S.okna = S.okna.filter(function (o) { return o.r !== 'ost'; }); S.okna.unshift({ r: 'ost', t: tekst }); log(wpis); }
  function okno(p, o) {
    var ost = o.r === 'ost';
    var w = N(p, 'div', 'left:0;top:0;width:320px;height:240px;box-sizing:border-box;border:4px solid ' + K(ost ? 'FF5050' : '1E88E5') + ';background:' + K('1E2630') + ';', null);
    napis(w, 0, 10, 312, 20, ost ? 'FF5050' : '8FD3FF', ost ? '\u26A0 OSTRZEZENIE' : o.r === 'pyt' ? 'PYTANIE' : 'WIADOMOSC', 'center');
    N(w, 'span', 'left:10px;top:48px;width:290px;font-size:16px;line-height:20px;white-space:normal;color:' + K('FFFFFF') + ';', o.t);
    function zamknij(odp) {
      return function () {
        S.okna.shift();
        log(ost ? L('„Rozumiem”: okno zamknięte na wszystkich modułach', '“Rozumiem” (Got it): closed on every module') : L('Home Assistant dostał odpowiedź: ', 'Home Assistant received the answer: ') + odp);
      };
    }
    if (ost) return guzik(w, 66, 172, 180, 50, 'Rozumiem', zamknij(), '1E88E5', 16);
    var g = o.r === 'pyt' ? [['Tak', '1E88E5'], ['Nie', 'B23A3A'], ['Pozniej', '37474F']] : [['OK', '1E88E5'], ['Pozniej', '37474F']], s = g.length === 3 ? 94 : 144;
    g.forEach(function (x, i) { guzik(w, 9 + i * (s + 6), 172, s, 50, x[0], zamknij(x[0]), x[1], 16); });
  }

  // ---------- całość ----------
  var OPISY = {
    kociol: L('Moduł w salonie pokazuje kocioł z piwnicy: ile węgla zostało i na jak długo starczy. Dotknij dużej liczby, żeby wpisać zasyp, albo kafelka „Woda”, żeby zobaczyć wykres.',
              'A module in the living room shows the boiler from the basement: how much coal is left and for how long. Tap the big number to enter a refill, or the “Woda” (water) tile to see a chart.'),
    zegar: L('Zegar z pogodą i czujnikiem w pokoju. Na dole widać w skrócie, co robią pozostałe moduły: dotknij, żeby je wybrać.',
             'A clock with the weather and the room sensor. The bottom shows what the other modules are doing: tap it to choose one.'),
    rekuperacja: L('Cztery temperatury, odzysk ciepła i biegi. Zmień bieg i patrz, jak zmieniają się temperatury. „Wietrz” włącza wyższy bieg na godzinę.',
                   'Four temperatures, heat recovery and fan speeds. Change the speed and watch the temperatures move. “Wietrz” (air) runs a higher speed for one hour.'),
    akwarium: L('Temperatura wody z zakresem, którego pilnuje moduł. Gdy wyjdzie poza normę, ostrzegą wszystkie ekrany w domu.',
                'Water temperature with the range the module watches. When it leaves the range, every screen at home warns you.'),
    menu: L('Menu pod zębatką. Przygaszone przyciski są w prawdziwym module, ale nie w tym demo.', 'The menu behind the gear. Dimmed buttons exist in the real module but not in this demo.'),
    moduly: L('Moduły same znajdują się w sieci domowej. Każdy może pokazać dane dowolnego innego.', 'Modules find each other on the home network. Each one can show the data of any other.'),
    ekran: L('15 motywów, te same kolory co w module.', '15 themes, the same colours as in the module.'),
    zasyp: L('Po dosypaniu węgla wpisz, ile przybyło. Od tego moduł liczy prognozę.', 'After refilling, enter how much coal you added. The forecast is based on it.'),
    spalanie: L('Spalanie z ostatniego tygodnia, liczone z obrotów podajnika.', 'Coal use over the last week, counted from the feeder turns.'),
    harm: L('Harmonogram sam zmienia biegi o ustalonych godzinach.', 'The schedule changes fan speeds at set times.'),
    info: L('Informacje o module.', 'Information about the module.'),
    wykres: L('Wykres z ostatniej doby. W module są też 3, 7 i 30 dni.', 'The last 24 hours. The module also has 3, 7 and 30 days.')
  };
  function motyw() {
    for (var k in D.kolory) ekran.style.setProperty('--k' + k, '#' + D.kolory[k][S.motyw]);
    ekran.style.background = K('0E1217');
  }
  function rysuj() {
    kursor.set(ekran, 0);
    var s = N(ekran, 'div', 'inset:0;', null);
    (S.pod ? POD[S.pod] : GLOWNE[S.glowny])(s);
    s.inert = S.okna.length > 0;
    if (S.okna.length) okno(ekran, S.okna[0]);
    sprzataj(ekran);
    var o = OPISY[S.pod || S.glowny];
    if (opis.textContent !== o) opis.textContent = o;
    pudlo.querySelectorAll('[data-ekran]').forEach(function (b) { b.setAttribute('aria-pressed', !S.pod && S.glowny === b.dataset.ekran ? 'true' : 'false'); });
  }
  ekran.addEventListener('click', function (e) {
    for (var x = e.target; x && x !== ekran; x = x.parentElement) {
      var s = stan.get(x);
      if (s && s.klik) { s.klik(); rysuj(); return; }
    }
  });
  var SCEN = {
    wegiel: function () { S.kg = 4.2; ostrzez('Kociol: Malo wegla: 4.20 kg', L('Mało węgla: ostrzeżenie na wszystkich modułach', 'Low on coal: a warning on every module')); S.glowny = 'kociol'; S.pod = null; },
    mroz: function () { S.naDworze = S.naDworze < 0 ? 2.4 : -14; S.glowny = 'rekuperacja'; S.pod = null; log(S.naDworze < 0 ? L('Na dworze mróz: -14°', 'Frost outside: -14°') : L('Odwilż: 2,4°', 'Thaw: 2.4°')); },
    kapiel: function () { S.para = true; S.glowny = 'rekuperacja'; S.pod = null; if (S.tryb === 4 || S.tryb === 3) S.tryb = 1; S.wietrz = 0; S.boostWl = true; log(L('Ktoś bierze prysznic, wilgotność rośnie', 'Someone is taking a shower, humidity is rising')); },
    wiadomosc: function () { S.okna.push({ r: 'wiad', t: 'Pranie gotowe' }); log(L('Home Assistant wysłał wiadomość', 'Home Assistant sent a message')); },
    pytanie: function () { S.okna.push({ r: 'pyt', t: 'Brama garazowa jest otwarta od 20 minut. Zamknac?' }); log(L('Home Assistant wysłał pytanie', 'Home Assistant sent a question')); }
  };
  pudlo.addEventListener('click', function (e) {
    var b = e.target.closest('[data-ekran],[data-scen]');
    if (!b) return;
    if (b.dataset.ekran) { S.glowny = b.dataset.ekran; S.pod = null; S.wykres = null; }
    else if (S.okna.length < 3) SCEN[b.dataset.scen]();
    rysuj();
  });
  var ramka = ekran.parentElement;
  function skala() { var s = ramka.clientWidth / 320; ekran.style.transform = 'scale(' + s + ')'; ramka.style.height = 240 * s + 'px'; }
  if (window.ResizeObserver) new ResizeObserver(skala).observe(ramka); else addEventListener('resize', skala);
  skala();
  motyw();
  rysuj();
  if (document.fonts) document.fonts.load('500 14px Montserrat').then(rysuj);
  log(L('Demo uruchomione, wszystko w normie', 'Demo started, all is well'));
  setInterval(function () { sekunda(); if (!document.hidden) rysuj(); }, 1000);
})();
