// Lista stacji radiowych wspólna dla radia (plytki/43/radio43.h) i pilota do radia (pilot.h).
// Tylko strumienie MP3 (dekoder ESPHome nie obsługuje AAC ani HLS).
#pragma once
#include <array>

namespace radio {

enum Zrodlo { Z_ICY = 0, Z_RMF = 1, Z_EUROZET = 2 };

// Kategorie: numer jest zapisany w module, więc nowe tylko na końcu; kolejność na ekranie daje KOLEJNOSC_KAT
inline const char *const KATEGORIE[] = {"Pop", "Rock", "Dance", "Disco polo", "Złote lata",
                                        "Spokojne", "Informacje", "Regionalne", "Elektronika", "Święta", "Morock"};
inline constexpr int LICZBA_KAT = sizeof(KATEGORIE) / sizeof(KATEGORIE[0]);
inline const int KOLEJNOSC_KAT[] = {9, 10, 0, 1, 2, 3, 4, 5, 6, 7, 8};
static_assert(sizeof(KOLEJNOSC_KAT) / sizeof(int) == LICZBA_KAT);

struct Stacja {
  const char *nazwa;
  const char *url;
  int kat;
  Zrodlo zrodlo;
  const char *klucz;  // RMF: "radio5", Eurozet: "radiozet"
};

inline const Stacja STACJE[] = {
    // Pop
    {"RMF FM", "http://31.192.216.8/rmf_fm", 0, Z_RMF, "radio5"},
    {"Radio ZET", "http://zet-net-01.cdn.eurozet.pl:8400/", 0, Z_EUROZET, "radiozet"},
    {"RMF MAXX", "https://rs103-krk-cyfronet.rmfstream.pl/rmf_maxxx", 0, Z_RMF, "radio6"},
    {"Eska Warszawa", "https://waw.ic.smcdn.pl/2380-1.mp3", 0, Z_ICY, ""},
    {"VOX FM", "http://ic2.smcdn.pl/3990-1.mp3", 0, Z_ICY, ""},
    {"Super FM", "http://stream.super.fm:8000/superfm.mp3", 0, Z_ICY, ""},
    {"ZET Same Hity", "https://zt.cdn.eurozet.pl/ZETHIT.mp3", 0, Z_ICY, ""},
    {"Meloradio", "https://ml02.cdn.eurozet.pl/mel-wro.mp3", 0, Z_ICY, ""},
    // Rock
    {"RMF Polski Rock", "http://195.150.20.9/rmf_polski_rock", 1, Z_ICY, ""},
    {"RMF Classic Rock", "https://rs201-krk.rmfstream.pl/rmf_classic_rock", 1, Z_ICY, ""},
    {"Antyradio", "https://an.cdn.eurozet.pl/ant-web.mp3", 1, Z_EUROZET, "antyradio"},
    {"Antyradio Made in Poland", "https://an04.cdn.eurozet.pl/ANTPOL.mp3", 1, Z_ICY, ""},
    {"Eska Rock", "http://n04-eu3.rcs.revma.com/1nnezw8qz7zuv", 1, Z_ICY, ""},
    {"ZET Pop Rock", "https://zt.cdn.eurozet.pl/ZETPRK.mp3", 1, Z_ICY, ""},
    {"Rockserwis.fm", "http://stream9.nadaje.com:8002/live", 1, Z_ICY, ""},
    {"Radio Afera", "http://radio.afera.com.pl/afera128.mp3", 1, Z_ICY, ""},
    // Dance
    {"RMF Dance", "https://rs202-krk.rmfstream.pl/rmf_dance", 2, Z_ICY, ""},
    {"RMF 4 Dance & RnB", "https://rs6-krk2.rmfstream.pl/rmf_4", 2, Z_ICY, ""},
    {"Planeta FM", "http://pl01.cdn.eurozet.pl/pla-net.mp3", 2, Z_ICY, ""},
    {"ZET Dance", "http://pl01.cdn.eurozet.pl/ZETDAN.mp3", 2, Z_ICY, ""},
    {"Radioparty House", "http://house.radioparty.pl:8010/", 2, Z_ICY, ""},
    {"Energy 2000", "http://energy2000.radioparty.pl:8005/", 2, Z_ICY, ""},
    // Disco polo
    {"RMF Disco Polo", "https://rs101-krk-cyfronet.rmfstream.pl/rmf_disco_polo", 3, Z_ICY, ""},
    {"Disco Party Disco Polo", "https://s1.slotex.pl/shoutcast/7432/stream?sid=1", 3, Z_ICY, ""},
    // Złote lata
    {"Złote Przeboje", "https://radiostream.pl/tuba8904-1.mp3", 4, Z_ICY, ""},
    {"RMF Gold", "https://rs102-krk-cyfronet.rmfstream.pl/rmf_gold", 4, Z_RMF, "radio15"},
    {"RMF 80s Disco", "https://rs102-krk-cyfronet.rmfstream.pl/rmf_80s_disco", 4, Z_RMF, "radio109"},
    {"ZET 90s", "https://zt02.cdn.eurozet.pl/ZET090.mp3", 4, Z_ICY, ""},
    {"ZET 2000", "https://zt04.cdn.eurozet.pl/ZET200.mp3", 4, Z_ICY, ""},
    {"Radio Plus", "https://pl02.cdn.eurozet.pl/plu-waw.mp3", 4, Z_ICY, ""},
    // Spokojne
    {"RMF Classic", "http://rmfstream1.interia.pl:8000/rmf_classic", 5, Z_RMF, "radio7"},
    {"RMF Muzyka Klasyczna", "https://rs101-krk-cyfronet.rmfstream.pl/rmf_muzyka_klasyczna", 5, Z_RMF, "radio86"},
    {"RMF Muzyka Filmowa", "http://31.192.216.4/rmf_muzyka_filmowa", 5, Z_ICY, ""},
    {"Chillizet", "https://ch.cdn.eurozet.pl/chi-net.mp3", 5, Z_ICY, ""},
    {"Chilli ZET Deep", "http://ch02.cdn.eurozet.pl/CHIDEP.mp3", 5, Z_ICY, ""},
    {"Chillout Radio", "http://panel.nadaje.com:9004/", 5, Z_ICY, ""},
    {"Jazzkultura", "http://stream.radio.co/s1136b59f3/listen", 5, Z_ICY, ""},
    {"Smooth Jazz", "https://bcast.vigormultimedia.com:48888/sjcompl320mp3", 5, Z_ICY, ""},
    // Informacje
    {"TOK FM", "http://stream30.radiostream.pl/tuba10-1.mp3", 6, Z_ICY, ""},
    {"RMF24", "http://rmfstream1.interia.pl/rmf_24", 6, Z_RMF, "radio190"},
    {"Nowy Świat", "https://stream.rcs.revma.com/ypqt40u0x1zuv", 6, Z_ICY, ""},
    {"Radio Wnet", "http://audio.radiownet.pl:8000/stream", 6, Z_ICY, ""},
    // Regionalne
    {"Radio Kraków", "http://stream3.nadaje.com:9116/radiokrakow", 7, Z_ICY, ""},
    {"Radio Gdańsk", "http://stream.task.gda.pl:8000/rg1", 7, Z_ICY, ""},
    {"Radio Szczecin", "http://stream4.nadaje.com:11986/prs", 7, Z_ICY, ""},
    {"Radio Wrocław", "http://stream4.nadaje.com:9240/prw", 7, Z_ICY, ""},
    {"Radio Katowice", "http://stream4.nadaje.com:9212/radiokatowice", 7, Z_ICY, ""},
    {"Radio Lublin", "https://streaming.radio.lublin.pl:8843/128k", 7, Z_ICY, ""},
    {"Radio Poznań", "http://stream4.nadaje.com:8578/poznan", 7, Z_ICY, ""},
    // Elektronika (techno, dubstep, drum & bass, trance, ambient) - na końcu listy,
    // żeby numery wcześniejszych stacji (i zapisane ulubione) się nie zmieniły
    {"Sunshine Live Techno", "http://stream.sunshine-live.de/techno/mp3-192/stream.sunshine-live.de/", 8, Z_ICY, ""},
    {"Techno.FM", "http://stream.techno.fm/radio.mp3", 8, Z_ICY, ""},
    {"Disco Party Club", "https://s3.slotex.pl/shoutcast/7354/stream", 8, Z_ICY, ""},
    {"SomaFM Dub Step Beyond", "https://ice4.somafm.com/dubstep-128-mp3", 8, Z_ICY, ""},
    {"UK Bass Radio", "https://www.ukbassradio.com/stream", 8, Z_ICY, ""},
    {"Bassdrive (drum & bass)", "http://chi2.bassdrive.net/", 8, Z_ICY, ""},
    {"Sunshine Live Drum & Bass", "http://stream.sunshine-live.de/dnb/mp3-192/stream.sunshine-live.de/", 8, Z_ICY, ""},
    {"RauteMusik Trance", "https://trance-high.rautemusik.fm/", 8, Z_ICY, ""},
    {"Frisky (progressive)", "http://stream2.friskyradio.com/frisky_mp3_hi", 8, Z_ICY, ""},
    {"SomaFM DEF CON", "https://ice4.somafm.com/defcon-128-mp3", 8, Z_ICY, ""},
    {"SomaFM Beat Blender", "https://ice4.somafm.com/beatblender-128-mp3", 8, Z_ICY, ""},
    {"SomaFM Groove Salad", "https://ice4.somafm.com/groovesalad-128-mp3", 8, Z_ICY, ""},
    // Święta: najpierw polskie, potem zagraniczne według popularności (radio-browser.info, 23.12.2026)
    {"RMF Święta", "https://rs202-krk.rmfstream.pl/rmf_swieta", 9, Z_ICY, ""},
    {"RMF Top 30 Święta", "https://rs202-krk.rmfstream.pl/rmf_top_30_swieta", 9, Z_ICY, ""},
    {"RMF Kolędy", "https://rs202-krk.rmfstream.pl/rmf_koledy", 9, Z_ICY, ""},
    {"Radio ZET na Święta", "https://zt06.cdn.eurozet.pl/ZETSWI.mp3", 9, Z_ICY, ""},
    {"Chilli ZET Christmas", "https://ch03.cdn.eurozet.pl/CHISWI.mp3", 9, Z_ICY, ""},
    {"Christmas Hits Radio (NL)", "https://stream06.dotpoint.nl:8006/stream", 9, Z_ICY, ""},
    {"Regenbogen Christmas Hits (DE)", "https://stream.regenbogen.de/christmas/mp3-128/radiobrowser", 9, Z_ICY, ""},
    {"Sky Radio Christmas (NL)", "https://29043.live.streamtheworld.com/SRGSTR08.mp3", 9, Z_ICY, ""},
    {"Heart Xmas (UK)", "http://media-ice.musicradio.com/HeartXmasMP3", 9, Z_ICY, ""},
    {"Classical Christmas FM", "https://christmasfm.cdnstream1.com/2550_128.mp3", 9, Z_ICY, ""},
    {"SomaFM Christmas Lounge (US)", "https://ice4.somafm.com/christmas-256-mp3", 9, Z_ICY, ""},
    {"Antenne Bayern Weihnachten (DE)", "http://mp3channels.webradio.antenne.de/weihnachts-hits", 9, Z_ICY, ""},
    {"181.FM Christmas Classics (US)", "https://listen.181fm.com/181-xtraditional_128k.mp3", 9, Z_ICY, ""},
    {"Smooth Christmas (UK)", "https://media-ice.musicradio.com/SmoothXmasMP3", 9, Z_ICY, ""},
    {"80s80s Christmas (DE)", "http://streams.80s80s.de/christmas/mp3-192/streams.80s80s.de/", 9, Z_ICY, ""},
    {"Christmas Hits 1 (FR)", "https://hits1christmas-audiomediaradio.radioca.st/christmas", 9, Z_ICY, ""},
    {"Christmas Soul & Jazz", "https://radio.g-tunes.app/christmas.mp3", 9, Z_ICY, ""},
    {"Christmas FM (Irlandia)", "https://christmasfm.cdnstream1.com/2547_128.mp3", 9, Z_ICY, ""},
    {"Christmas Movie Hits", "https://0nlineradio.radioho.st/0r-christmas-movie-hits/mp3-192", 9, Z_ICY, ""},
    {"Classic FM Christmas (UK)", "https://media-ssl.musicradio.com/ClassicFMXmasMP3", 9, Z_ICY, ""},
    {"Christmas Piano", "https://stream.epic-piano.com/christmas-piano", 9, Z_ICY, ""},
    // Morock: od dance i techno przez dubstep i trance do ambientu i klasyki
    {"Sunshine Live", "http://stream.sunshine-live.de/live/mp3-192/stream.sunshine-live.de/", 10, Z_ICY, ""},
    {"Melodic House & Techno", "https://stream.technolovers.fm/melodic-house-techno", 10, Z_ICY, ""},
    {"Dance Wave!", "https://dancewave.online/dance.mp3", 10, Z_ICY, ""},
    {"Intense Radio Dance", "https://secure.live-streams.nl/main", 10, Z_ICY, ""},
    {"SLAM! (NL)", "http://stream.slam.nl/slam", 10, Z_ICY, ""},
    {"Heart Dance (UK)", "https://media-ssl.musicradio.com/HeartDanceMP3", 10, Z_ICY, ""},
    {"Top 100 DJ Charts", "https://breakz-high.rautemusik.fm/", 10, Z_ICY, ""},
    {"TechnoBase.FM", "https://listener3.mp3.tb-group.fm/tb.mp3", 10, Z_ICY, ""},
    {"Sunshine Live Techno", "http://stream.sunshine-live.de/techno/mp3-192/stream.sunshine-live.de/", 10, Z_ICY, ""},
    {"SomaFM Dub Step Beyond", "https://ice4.somafm.com/dubstep-128-mp3", 10, Z_ICY, ""},
    {"UK Bass Radio", "https://www.ukbassradio.com/stream", 10, Z_ICY, ""},
    {"SomaFM DEF CON", "https://ice4.somafm.com/defcon-128-mp3", 10, Z_ICY, ""},
    {"1.FM Amsterdam Trance", "http://strm112.1.fm/atr_mobile_mp3", 10, Z_ICY, ""},
    {"RauteMusik Trance", "https://trance-high.rautemusik.fm/", 10, Z_ICY, ""},
    {"Frisky (progressive)", "http://stream2.friskyradio.com/frisky_mp3_hi", 10, Z_ICY, ""},
    {"1.FM Deep House", "http://strm112.1.fm/deephouse_mobile_mp3", 10, Z_ICY, ""},
    {"Ibiza Global Radio", "http://ibizaglobalradio.streaming-pro.com:8024/", 10, Z_ICY, ""},
    {"Anon.FM (elektronika)", "https://icecast.anon.fm/radio", 10, Z_ICY, ""},
    {"SomaFM Groove Salad", "https://ice4.somafm.com/groovesalad-128-mp3", 10, Z_ICY, ""},
    {"1.FM Ambient Psychill", "http://strm112.1.fm/ambientpsy_mobile_mp3", 10, Z_ICY, ""},
    {"Chillout Piano", "https://stream.epic-piano.com/chillout-piano", 10, Z_ICY, ""},
    {"Beautiful Instrumentals", "http://s3.voscast.com:10038/", 10, Z_ICY, ""},
    {"Klassik Radio (DE)", "https://live.streams.klassikradio.de/klassikradio-deutschland/stream/mp3", 10, Z_ICY, ""},
    {"Classic FM (UK)", "http://media-ice.musicradio.com/ClassicFMMP3", 10, Z_ICY, ""},
};
inline constexpr int LICZBA = sizeof(STACJE) / sizeof(STACJE[0]);
// numery stacji w kolejności na ekranie (kategorie wg KOLEJNOSC_KAT)
inline const std::array<int, LICZBA> KOLEJNOSC = [] {
  std::array<int, LICZBA> k{};
  int n = 0;
  for (int kat : KOLEJNOSC_KAT)
    for (int i = 0; i < LICZBA; i++)
      if (STACJE[i].kat == kat) k[n++] = i;
  return k;
}();

inline int popraw(int i) {
  if (i < 0) return LICZBA - 1;
  if (i >= LICZBA) return 0;
  return i;
}

}  // namespace radio
