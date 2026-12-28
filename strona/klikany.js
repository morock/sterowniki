// Prawdziwe ekrany modułu zebrane w emulatorze (narzedzia/pokaz_www/zbierz.py): obraz, miejsca do dotknięcia i dokąd prowadzą.
// klikany/<język>/ekrany.json: o = obraz, nr = numer ekranu w programie, r = skąd przyszedł, g/d = lista w górę/w dół, k = [x1, y1, x2, y2, cel, napis]
(function () {
  var pudlo = document.getElementById('klikany');
  if (!pudlo) return;
  var EN = document.documentElement.lang === 'en', KAT = 'klikany/' + (EN ? 'en' : 'pl') + '/';
  if (EN) KAT = '../' + KAT;
  var obraz = pudlo.querySelector('img'), warstwa = pudlo.querySelector('.klikany-pola'), info = document.getElementById('klikany-info');
  var gora = pudlo.querySelector('[data-ruch="g"]'), dol = pudlo.querySelector('[data-ruch="d"]'), dom = pudlo.querySelector('[data-ruch="dom"]');
  var skroty = document.getElementById('klikany-skroty');
  var E = [], teraz = 0;

  // przełącznik po dotknięciu to osobny obraz tego samego ekranu: klawiszy, których skrypt tam nie sprawdzał, szukamy u poprzednika
  function cel(n, i) {
    var p = E[n].k[i], c = p[4];
    for (var ile = 0; c < 0 && ile < 6 && E[n].r >= 0 && E[E[n].r].nr === E[n].nr; ile++) {
      n = E[n].r;
      for (var j = 0; j < E[n].k.length; j++) {
        var q = E[n].k[j];
        if (q[0] === p[0] && q[1] === p[1] && q[2] === p[2] && q[3] === p[3]) c = Math.max(c, q[4]);
      }
    }
    // „Wróć” na ekranie, którego skrypt nie zdążył sprawdzić: do ostatniego innego ekranu
    if (c < 0 && /Wroc|Back/.test(p[5])) for (var nr = E[n].nr, m = E[n].r; m >= 0; m = E[m].r) if (E[m].nr !== nr) return m;
    return c;
  }
  function ruch(k) {
    var n = teraz, c = E[n][k];
    while (c < 0 && E[n].r >= 0 && E[E[n].r].nr === E[n].nr && E[E[n].r].k.length === E[n].k.length) n = E[n].r, c = E[n][k];
    return c;
  }
  function napis(t) { return t.replace(/[\uE000-\uF8FF]/g, '').replace(/\s+/g, ' ').trim(); }
  function pokaz(n, bezInfo) {
    teraz = n;
    obraz.src = KAT + E[n].o + '.png';
    if (!bezInfo) info.textContent = '';
    warstwa.textContent = '';
    E[n].k.forEach(function (p, i) {
      var b = document.createElement(p[5] === 0 ? 'span' : 'button'), c = p[5] === 0 ? -1 : cel(n, i);
      b.style.left = p[0] / 3.2 + '%';
      b.style.top = p[1] / 2.4 + '%';
      b.style.width = (p[2] - p[0] + 1) / 3.2 + '%';
      b.style.height = (p[3] - p[1] + 1) / 2.4 + '%';
      if (p[5] !== 0) {
        b.type = 'button';
        b.setAttribute('aria-label', napis(p[5]) || (EN ? 'Button' : 'Klawisz'));
        b.onclick = function () {
          if (c >= 0) return pokaz(c);
          info.textContent = EN ? 'This button needs a real module.' : 'Ten klawisz działa dopiero na prawdziwym module.';
        };
      }
      warstwa.appendChild(b);
    });
    gora.disabled = ruch('g') < 0;
    dol.disabled = ruch('d') < 0;
    // następne obrazy z wyprzedzeniem, żeby ekran zmieniał się od razu
    E[n].k.forEach(function (p, i) { if (p[5] !== 0 && cel(n, i) >= 0) new Image().src = KAT + E[cel(n, i)].o + '.png'; });
  }
  function przewin(k) { var c = ruch(k); if (c >= 0) pokaz(c); }
  gora.onclick = function () { przewin('g'); };
  dol.onclick = function () { przewin('d'); };
  dom.onclick = function () { pokaz(0); };
  var kolko = 0;
  pudlo.querySelector('.klikany-ekran').addEventListener('wheel', function (e) {
    var k = e.deltaY > 0 ? 'd' : 'g';
    if (!E.length || ruch(k) < 0) return;
    e.preventDefault();
    if (Date.now() - kolko < 250) return;
    kolko = Date.now();
    przewin(k);
  }, { passive: false });
  skroty.addEventListener('click', function (e) {
    var b = e.target.closest('[data-nr]');
    if (!b) return;
    for (var i = 0; i < E.length; i++) if (E[i].nr === +b.dataset.nr) return pokaz(i);
  });
  fetch(KAT + 'ekrany.json').then(function (r) { if (!r.ok) throw r.status; return r.json(); }).then(function (d) {
    E = d;
    [].forEach.call(skroty.querySelectorAll('[data-nr]'), function (b) { b.hidden = !E.some(function (e) { return e.nr === +b.dataset.nr; }); });
    pokaz(0);
  }).catch(function () { info.textContent = EN ? 'The screens could not be loaded.' : 'Nie udało się wczytać ekranów.'; });
})();
