// Kreator instalacji Boćka: płytka -> aplikacja -> przycisk ESP Web Tools.
(function () {
  var box = document.getElementById('instalator');
  if (!box) return;
  var lang = document.documentElement.lang === 'en' ? 'en' : 'pl';
  var root = box.dataset.root || '';
  var T = {
    pl: { wkrotce: 'wkrótce', brak: 'Dla tej płytki nie ma jeszcze gotowej aplikacji.', wersja: 'wersja',
          prep: '3. Podłącz czujniki', pin: 'Co gdzie podłączyć na tej płytce →', strona: 'plytki.html',
          bez: 'Na start nic nie musisz podłączać: wystarczy kabel USB.', schemat: 'Schemat podłączenia płytki ',
          tylkoTest: '(na razie tylko wersja testowa)' },
    en: { wkrotce: 'coming soon', brak: 'No app is available for this board yet.', wersja: 'version',
          prep: '3. Connect the sensors', pin: 'What goes where on this board →', strona: 'boards.html',
          bez: 'You do not need to connect anything to start: a USB cable is enough.', schemat: 'Wiring diagram of the board ',
          tylkoTest: '(testing version only for now)' }
  }[lang];
  var elPlytki = document.getElementById('wybor-plytki');
  var elAplikacje = document.getElementById('wybor-aplikacji');
  var elWersja = document.getElementById('fw-wersja');
  var elUwaga = document.getElementById('fw-uwaga');
  var przycisk = document.getElementById('instaluj');
  var elPrep = document.getElementById('fw-prep');
  var elTestowa = document.getElementById('kanal-testowy');
  var katalog, plytka, aplikacja, nrRysowania = 0;

  function przyciskWyboru(nazwa, opis, aktywny, wybrany, klik, img) {
    var b = document.createElement('button');
    b.type = 'button';
    b.className = 'choice' + (wybrany ? ' on' : '') + (img ? ' z-foto' : '');
    b.disabled = !aktywny;
    b.setAttribute('aria-pressed', wybrany ? 'true' : 'false');
    b.innerHTML = (img ? '<img alt="" loading="lazy">' : '') + '<b></b><small></small>';
    if (img) b.firstChild.src = root + img;
    b.querySelector('b').textContent = nazwa;
    b.querySelector('small').textContent = opis;
    b.addEventListener('click', klik);
    return b;
  }

  function buildyDla(p) {
    return katalog.buildy.filter(function (b) { return b.plytka === p; });
  }

  function rysuj() {
    elPlytki.innerHTML = '';
    katalog.plytki.forEach(function (p) {
      var ma = buildyDla(p.id).length > 0;
      elPlytki.appendChild(przyciskWyboru(p[lang], ma ? (p['model_' + lang] || p.model) : T.wkrotce, ma, p.id === plytka,
        function () { plytka = p.id; aplikacja = null; rysuj(); }, p.img));
    });
    elAplikacje.innerHTML = '';
    var buildy = buildyDla(plytka);
    if (!aplikacja && buildy.length) aplikacja = buildy[0].aplikacja;
    buildy.forEach(function (b) {
      var a = katalog.aplikacje[b.aplikacja];
      elAplikacje.appendChild(przyciskWyboru(a[lang], '', true, b.aplikacja === aplikacja,
        function () { aplikacja = b.aplikacja; rysuj(); }));
    });
    var build = buildy.filter(function (b) { return b.aplikacja === aplikacja; })[0];
    rysujPrep(build);
    box.classList.toggle('brak', !build);
    elUwaga.textContent = build ? (build['uwaga_' + lang] || katalog.aplikacje[aplikacja]['uwaga_' + lang] || '') : T.brak;
    if (!build) return;
    // kanał testowy: te same ścieżki pod beta/ (budowane z każdej zmiany w main).
    // Aplikacja dodana po ostatnim wydaniu stabilnym ma tylko wersję testową: wtedy ją.
    var wybrana = !!(elTestowa && elTestowa.checked);
    var nr = ++nrRysowania;
    function adres(beta) { return root + (beta ? 'beta/' : '') + build.manifest + '?v=' + (box.dataset.v || 'dev'); }
    function pobierz(beta) {
      return fetch(adres(beta)).then(function (r) { return r.ok ? r.json() : Promise.reject(); })
        .then(function (m) { return { m: m, beta: beta }; });
    }
    przycisk.setAttribute('manifest', adres(wybrana));
    elWersja.textContent = '…';
    (wybrana ? pobierz(true) : pobierz(false).catch(function () { return pobierz(true); }))
      .then(function (w) {
        if (nr !== nrRysowania) return;
        przycisk.setAttribute('manifest', adres(w.beta));
        elWersja.textContent = w.m.version + (w.beta && !wybrana ? ' ' + T.tylkoTest : '');
      })
      .catch(function () { if (nr === nrRysowania) elWersja.textContent = T.wkrotce; });
  }

  // Panel „Podłącz czujniki”: schemat płytki (jeśli jest) i link do rozpiski pinów
  function rysujPrep(build) {
    if (!elPrep) return;
    var p = katalog.plytki.filter(function (x) { return x.id === plytka; })[0];
    elPrep.hidden = !build || !p;
    if (elPrep.hidden) return;
    elPrep.innerHTML = '<p class="install-label"></p>';
    elPrep.firstChild.textContent = T.prep;
    if (p.pinout) {
      var svg = root + 'img/pinout-' + p.pinout + (lang === 'en' ? '-en' : '') + '.svg';
      var a = document.createElement('a');
      a.href = svg; a.className = 'prep-schemat';
      a.innerHTML = '<img loading="lazy">';
      a.firstChild.src = svg; a.firstChild.alt = T.schemat + p[lang];
      elPrep.appendChild(a);
    }
    var t = document.createElement('p');
    t.className = 'small';
    t.textContent = T.bez + ' ';
    if (p.pin) {
      var l = document.createElement('a');
      l.href = T.strona + '#pin-' + p.pin; l.textContent = T.pin;
      t.appendChild(l);
    }
    elPrep.appendChild(t);
  }
  // licznik instalacji (gdy na stronie jest GoatCounter): ile osób kliknęło „Zainstaluj”
  przycisk.addEventListener('click', function () {
    if (window.goatcounter && window.goatcounter.count) {
      window.goatcounter.count({ path: 'instalacja/' + plytka + '/' + aplikacja +
        (elTestowa && elTestowa.checked ? '/beta' : ''), title: 'Instalacja', event: true });
    }
  }, true);

  if (elTestowa) elTestowa.addEventListener('change', function () { if (katalog) rysuj(); });

  fetch(root + 'katalog.json?v=' + (box.dataset.v || 'dev'))
    .then(function (r) { return r.json(); })
    .then(function (k) {
      katalog = k;
      var pierwsza = k.plytki.filter(function (p) { return buildyDla(p.id).length; })[0];
      plytka = pierwsza ? pierwsza.id : k.plytki[0].id;
      // Gotowy wybór z adresu, np. instalacja.html?plytka=jc3248w535&aplikacja=radio
      var q = new URLSearchParams(location.search);
      if (buildyDla(q.get('plytka')).length) {
        plytka = q.get('plytka');
        if (buildyDla(plytka).some(function (b) { return b.aplikacja === q.get('aplikacja'); })) aplikacja = q.get('aplikacja');
      }
      rysuj();
    });
})();
