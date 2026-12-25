// Kreator obudowy: płytka + dodatki + montaż -> pasujące pliki STL z obudowy.json.
(function () {
  var box = document.getElementById('kreator-obudow');
  if (!box) return;
  var lang = document.documentElement.lang === 'en' ? 'en' : 'pl', root = box.dataset.root || '';
  var T = {
    pl: { bateria: 'Akumulator', glosnik: 'Głośnik', i2c: 'Czujniki I²C', przekaznik: 'Moduł przekaźników',
          sciana: 'Na ścianę', biurko: 'Na biurko', mobilna: 'Mobilna, light', szyna: 'Na szynę DIN', pasuje: 'Pasujące obudowy',
          brak: 'Do tego zestawu nie ma jeszcze gotowej obudowy.', zestaw: 'Twój zestaw', bez: 'bez dodatków',
          test: 'Jeszcze nietestowana w praktyce', wym: 'Wymiary', ok: 'Wydrukowana i sprawdzona', lic: 'Licencja', brakuje: 'Nie mieści', inny: 'Jest za to wersja' },
    en: { bateria: 'Battery', glosnik: 'Speaker', i2c: 'I²C sensors', przekaznik: 'Relay module',
          sciana: 'On a wall', biurko: 'On a desk', mobilna: 'Portable, light', szyna: 'On a DIN rail', pasuje: 'Matching cases',
          brak: 'There is no ready case for this set yet.', zestaw: 'Your set', bez: 'no extras',
          test: 'Not tested in practice yet', wym: 'Size', ok: 'Printed and checked', lic: 'Licence', brakuje: 'Does not fit', inny: 'Available for' }
  }[lang];
  var DODATKI = ['bateria', 'glosnik', 'i2c', 'przekaznik'], MONTAZ = ['sciana', 'biurko', 'mobilna', 'szyna'];
  var plytki, obudowy, plytka, montaz = 'sciana', dodatki = {};

  function el(znacznik, tekst, klasa) {
    var e = document.createElement(znacznik);
    if (tekst) e.textContent = tekst;
    if (klasa) e.className = klasa;
    return e;
  }
  function wybor(gdzie, nazwa, opis, on, klik, img) {
    var b = el('button', '', 'choice' + (on ? ' on' : '') + (img ? ' z-foto' : ''));
    b.type = 'button';
    b.setAttribute('aria-pressed', on ? 'true' : 'false');
    if (img) { var i = el('img'); i.alt = ''; i.loading = 'lazy'; i.src = root + img; b.appendChild(i); }
    b.appendChild(el('b', nazwa));
    b.appendChild(el('small', opis));
    b.addEventListener('click', function () { klik(); rysuj(); });
    document.getElementById(gdzie).appendChild(b);
  }
  function rysuj() {
    ['ob-plytki', 'ob-dodatki', 'ob-montaz', 'ob-wynik'].forEach(function (i) { document.getElementById(i).textContent = ''; });
    plytki.forEach(function (p) {
      wybor('ob-plytki', p[lang], p['model_' + lang] || p.model, p.id === plytka, function () { plytka = p.id; }, p.img);
    });
    DODATKI.forEach(function (d) { wybor('ob-dodatki', T[d], '', dodatki[d], function () { dodatki[d] = !dodatki[d]; }); });
    MONTAZ.forEach(function (m) { wybor('ob-montaz', T[m], '', m === montaz, function () { montaz = m; }); });
    wynik();
  }
  function wynik() {
    var w = document.getElementById('ob-wynik'), chce = DODATKI.filter(function (d) { return dodatki[d]; });
    var p = plytki.filter(function (x) { return x.id === plytka; })[0];
    w.appendChild(el('h2', T.zestaw, 'h3'));
    w.appendChild(el('p', [p[lang], chce.map(function (d) { return T[d]; }).join(', ') || T.bez, T[montaz]].join(' · ')));
    // najpierw te, które mieszczą wszystko
    var lista = obudowy.filter(function (o) { return o.plytki.indexOf(plytka) >= 0 && o.montaz.indexOf(montaz) >= 0; })
      .map(function (o) { return { o: o, brak: chce.filter(function (d) { return o.miesci.indexOf(d) < 0; }) }; })
      .sort(function (a, b) { return a.brak.length - b.brak.length; });
    if (!lista.length) {
      var inne = MONTAZ.filter(function (m) { return obudowy.some(function (o) { return o.plytki.indexOf(plytka) >= 0 && o.montaz.indexOf(m) >= 0; }); });
      w.appendChild(el('p', T.brak + (inne.length ? ' ' + T.inny + ': ' + inne.map(function (m) { return T[m]; }).join(', ') + '.' : ''), 'install-uwaga'));
      return;
    }
    w.appendChild(el('h2', T.pasuje, 'h3'));
    lista.forEach(function (x) { w.appendChild(karta(x.o, x.brak, 'h3')); });
  }
  function karta(o, brak, nag) {
    var k = el('article', '', 'board');
    if (o.img) { var i = el('img', '', 'board-img'); i.src = root + o.img; i.alt = o[lang]; i.loading = 'lazy'; k.appendChild(i); }
    if (!brak) k.appendChild(el('p', o.plytki.map(function (id) { return plytki.filter(function (p) { return p.id === id; })[0][lang]; }).join(', '), 'board-model'));
    k.appendChild(el(nag, o[lang], 'h3'));
    k.appendChild(el('p', o.sprawdzona ? T.ok : T.test, 'small'));
    if (brak && brak.length) k.appendChild(el('p', T.brakuje + ': ' + brak.map(function (d) { return T[d]; }).join(', '), 'install-uwaga'));
    if (o.wymiary) k.appendChild(el('p', T.wym + ': ' + (lang === 'en' ? o.wymiary.replace(/,/g, '.') : o.wymiary), 'small'));
    if (o['uwaga_' + lang]) k.appendChild(el('p', o['uwaga_' + lang]));
    o.pliki.forEach(function (f) {
      var a = el('a', f.split('/').pop(), 'btn'); a.href = root + f; a.setAttribute('download', ''); a.style.margin = '0 8px 8px 0'; k.appendChild(a);
    });
    k.appendChild(el('p', T.lic + ': ' + o.licencja + (o.autor ? ' · ' + o.autor : ''), 'small'));
    return k;
  }
  Promise.all(['katalog.json', 'obudowy.json'].map(function (f) {
    return fetch(root + f).then(function (r) { return r.json(); });
  })).then(function (d) {
    plytki = d[0].plytki.concat(d[1].plytki_dodatkowe || []); obudowy = d[1].obudowy;
    obudowy.forEach(function (o) { document.getElementById('ob-wszystkie').appendChild(karta(o, null, 'h3')); });
    var z = new URLSearchParams(location.search).get('plytka');
    plytka = plytki.some(function (p) { return p.id === z; }) ? z : 'cyd28';
    rysuj();
  });
})();
