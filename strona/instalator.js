// Kreator instalacji Boćka: płytka -> aplikacja -> przycisk ESP Web Tools.
(function () {
  var box = document.getElementById('instalator');
  if (!box) return;
  var lang = document.documentElement.lang === 'en' ? 'en' : 'pl';
  var root = box.dataset.root || '';
  var T = {
    pl: { wkrotce: 'wkrótce', brak: 'Dla tej płytki nie ma jeszcze gotowej aplikacji.', wersja: 'wersja' },
    en: { wkrotce: 'coming soon', brak: 'No app is available for this board yet.', wersja: 'version' }
  }[lang];
  var elPlytki = document.getElementById('wybor-plytki');
  var elAplikacje = document.getElementById('wybor-aplikacji');
  var elWersja = document.getElementById('fw-wersja');
  var elUwaga = document.getElementById('fw-uwaga');
  var przycisk = document.getElementById('instaluj');
  var katalog, plytka, aplikacja;

  function przyciskWyboru(nazwa, opis, aktywny, wybrany, klik) {
    var b = document.createElement('button');
    b.type = 'button';
    b.className = 'choice' + (wybrany ? ' on' : '');
    b.disabled = !aktywny;
    b.setAttribute('aria-pressed', wybrany ? 'true' : 'false');
    b.innerHTML = '<b></b><small></small>';
    b.firstChild.textContent = nazwa;
    b.lastChild.textContent = opis;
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
      elPlytki.appendChild(przyciskWyboru(p[lang], ma ? p.model : T.wkrotce, ma, p.id === plytka,
        function () { plytka = p.id; aplikacja = null; rysuj(); }));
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
    box.classList.toggle('brak', !build);
    elUwaga.textContent = build ? (build['uwaga_' + lang] || katalog.aplikacje[aplikacja]['uwaga_' + lang] || '') : T.brak;
    if (!build) return;
    var manifest = root + build.manifest + '?v=' + (box.dataset.v || 'dev');
    przycisk.setAttribute('manifest', manifest);
    elWersja.textContent = '…';
    fetch(manifest).then(function (r) { return r.ok ? r.json() : Promise.reject(); })
      .then(function (m) { elWersja.textContent = m.version; })
      .catch(function () { elWersja.textContent = T.wkrotce; });
  }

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
