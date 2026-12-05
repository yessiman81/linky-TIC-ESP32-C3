// softrx.h — récepteur TIC logiciel autocalibré (mode standard, 9600 bauds 7E1)
//
// Principe repris du fork TICMeter de Bastien1307 (soft_rx.c, CC BY-NC 4.0), réécrit pour linky-c3 :
// l'étage optocoupleur relâche en retard, chaque niveau haut arrive raccourci (≈ 30 à 80 µs selon
// les composants) et le niveau bas voisin rallongé d'autant. L'UART, qui échantillonne au milieu
// du bit (104 µs), se trompe. Ici on horodate chaque front, on mesure ce retard au début de chaque
// lecture (600 paliers, 0 à 80 µs), on le compense et on arrondit chaque palier à un nombre de bits.
//
// Ce fichier contient la partie indépendante du matériel (testable sur PC) :
//   srx::Runner  : fronts horodatés -> paliers (filtre anti-parasites, fin de caractère au repos)
//   srx::Decoder : paliers -> calibration -> bits -> octets 7E1
// La capture (interruption GPIO) est dans linky-c3.ino.
#pragma once
#include <stdint.h>
#include <string.h>

namespace srx {

static const int32_t  BIT_US_X100   = 10417;  // 9600 bauds
static const int16_t  SKEW_DEFAUT   = 40;     // µs
static const int16_t  SKEW_MAX      = 80;     // plage explorée (le fork : 60)
static const uint16_t CAL_RUNS      = 600;
static const uint16_t CAL_MAX_RUN   = 700;    // µs : au-delà, ligne au repos
static const uint32_t GLITCH_US     = 12;
static const uint32_t IDLE_US       = 3000;
static const uint8_t  MAX_RUN_BITS  = 12;
static const uint16_t SCORE_MIN     = 900;    // ‰ de paliers bien placés pour accepter la calibration

struct Stats {
  uint32_t octets, parite, trame, glitches, courts, debordements;
  int16_t  retard;     // µs compensés
  uint16_t score;      // ‰, dernière calibration
  uint16_t calOk, calKo;
};

// Puits des octets : (octet, parité correcte, contexte)
typedef void (*Sink)(uint8_t c, bool pariteOk, void *ctx);

class Decoder {
 public:
  Stats st{};
  int16_t retardImpose = -1;   // >= 0 : pas de calibration

  void begin(Sink s, void *ctx, int16_t retardInitial) {
    sink = s; sinkCtx = ctx;
    retard = (retardImpose >= 0) ? retardImpose : retardInitial;
    st.retard = retard;
    nouvelleFenetre();
  }
  // Début d'une fenêtre de lecture : la calibration est refaite
  void nouvelleFenetre() { calN = 0; calFaite = false; bit = -1; }
  int16_t retardActuel() const { return retard; }

  void palier(uint8_t niveau, uint32_t dureeUs) {
    if (!calFaite) {
      calDur[calN] = dureeUs > 0xFFFF ? 0xFFFF : (uint16_t)dureeUs;
      calLvl[calN] = niveau;
      if (++calN < CAL_RUNS) return;
      if (retardImpose < 0) calibrer();
      calFaite = true;
      for (uint16_t i = 0; i < calN; i++) decoderPalier(calLvl[i], calDur[i]);
      return;
    }
    decoderPalier(niveau, dureeUs);
  }
  // Ligne au repos assez longtemps : termine le caractère en cours (et la calibration si
  // la fenêtre est trop courte pour 600 paliers : on décode avec le retard courant)
  void repos() {
    if (!calFaite && calN) {
      for (uint16_t i = 0; i < calN; i++) decoderPalier(calLvl[i], calDur[i]);
      calN = 0;
    }
    for (uint8_t i = 0; i < MAX_RUN_BITS; i++) bitRecu(1);
  }

  // Part des paliers (‰) à moins d'un quart de bit d'un nombre entier de bits, pour un retard c
  uint16_t score(int16_t c) const {
    uint32_t ok = 0, total = 0;
    for (uint16_t i = 0; i < calN; i++) {
      if (calDur[i] > CAL_MAX_RUN) continue;
      int32_t d = (int32_t)calDur[i] * 100 + (calLvl[i] ? c : -c) * 100;
      int32_t n = (d + BIT_US_X100 / 2) / BIT_US_X100;
      int32_t err = d - n * BIT_US_X100;
      total++;
      if (n >= 1 && err <= BIT_US_X100 / 4 && err >= -BIT_US_X100 / 4) ok++;
    }
    return total ? (uint16_t)(ok * 1000 / total) : 0;
  }

 private:
  Sink sink = nullptr;
  void *sinkCtx = nullptr;
  int16_t retard = SKEW_DEFAUT;
  uint16_t calDur[CAL_RUNS];
  uint8_t  calLvl[CAL_RUNS];
  uint16_t calN = 0;
  bool calFaite = false;
  int8_t bit = -1;
  uint8_t octet = 0, uns = 0;
  bool pariteOk = true;

  void calibrer() {
    uint16_t sc[SKEW_MAX + 1], best = 0;
    for (int16_t c = 0; c <= SKEW_MAX; c++) { sc[c] = score(c); if (sc[c] > best) best = sc[c]; }
    int16_t lo = -1, hi = -1;   // milieu du plateau des meilleures valeurs
    for (int16_t c = 0; c <= SKEW_MAX; c++)
      if (sc[c] + 5 >= best) { if (lo < 0) lo = c; hi = c; }
    st.score = best;
    if (best >= SCORE_MIN && lo >= 0) { retard = (lo + hi) / 2; st.calOk++; }
    else st.calKo++;            // signal trop mauvais : on garde le retard précédent
    st.retard = retard;
  }

  void decoderPalier(uint8_t niveau, uint32_t dureeUs) {
    int32_t d = (int32_t)dureeUs + (niveau ? retard : -retard);
    int32_t n = (d * 100 + BIT_US_X100 / 2) / BIT_US_X100;
    if (n < 1) { n = 1; st.courts++; }
    if (n > MAX_RUN_BITS) n = MAX_RUN_BITS;
    for (int32_t i = 0; i < n; i++) bitRecu(niveau);
  }

  void bitRecu(uint8_t b) {
    if (bit < 0) { if (b == 0) { bit = 0; octet = 0; uns = 0; } return; }   // start
    if (bit < 7) { octet |= (uint8_t)(b << bit); uns += b; bit++; return; } // données, LSB d'abord
    if (bit == 7) { pariteOk = ((uns + b) & 1) == 0; if (!pariteOk) st.parite++; bit++; return; }
    if (b == 1) { st.octets++; if (sink) sink(octet, pariteOk, sinkCtx); }  // stop
    else st.trame++;
    bit = -1;
  }
};

// Fronts horodatés -> paliers. Un aller-retour de moins de 12 µs est un parasite : ignoré.
class Runner {
 public:
  Decoder *dec = nullptr;
  void reset() { aPalier = false; attente = false; reposVu = false; }

  // niveau logique (1 = repos) après le front, horodatage en µs
  void front(uint32_t ts, uint8_t niv) {
    if (!aPalier) { aPalier = true; nivPalier = niv; debut = ts; reposVu = false; return; }
    if (attente) {
      if (ts - tsAttente < GLITCH_US && niv == nivPalier) { attente = false; dec->st.glitches++; return; }
      valider();
    }
    if (niv == nivPalier) return;   // front parasite de même niveau
    attente = true; tsAttente = ts;
  }
  // À appeler régulièrement avec l'heure courante
  void tic(uint32_t maintenant) {
    if (attente && maintenant - tsAttente >= GLITCH_US) valider();
    if (aPalier && !attente && nivPalier == 1 && !reposVu && maintenant - debut > IDLE_US) {
      dec->repos(); reposVu = true;
    }
  }

 private:
  bool aPalier = false, attente = false, reposVu = false;
  uint8_t nivPalier = 1;
  uint32_t debut = 0, tsAttente = 0;
  void valider() {
    if (!reposVu) dec->palier(nivPalier, tsAttente - debut);
    nivPalier ^= 1; debut = tsAttente; attente = false; reposVu = false;
  }
};

}  // namespace srx
