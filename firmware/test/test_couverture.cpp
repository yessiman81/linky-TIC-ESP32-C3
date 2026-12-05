// Couverture des étiquettes TIC : g++ -std=c++11 -I../linky-c3 test_couverture.cpp && ./a.out
// Chaque trame d'exemple (frames_exemples.h) doit être acceptée, sans étiquette perdue, et chaque
// étiquette doit soit remplir un champ, soit apparaître dans « autres ».
#include <cstdio>
#include <cstring>
#include <set>
#include "frames_exemples.h"

static int echecs = 0;
#define CHECK(c) do { if (!(c)) { printf("  ÉCHEC ligne %d : %s\n", __LINE__, #c); echecs++; } } while (0)

static std::set<std::string> etiquettes(const std::string &t) {
  std::set<std::string> e;
  size_t a = 0;
  while ((a = t.find('\n', a)) != std::string::npos) {
    size_t b = t.find_first_of(" \t", a + 1);
    e.insert(t.substr(a + 1, b - a - 1)); a = b;
  }
  return e;
}

int main() {
  // Étiquettes traitées par un champ dédié (doivent toutes avoir rempli quelque chose)
  for (auto &x : ex::tous()) {
    tic::Parser p;
    int n = 0;
    for (unsigned char c : x.trame) n += p.feed(c);
    printf("%-30s : trame %s, %u lignes, autres = ", x.titre, n == 1 ? "acceptée" : "REJETÉE", p.lignesOkTotal);
    const uint32_t lignesTrame = p.lignesOkTotal;
    const tic::Data &d = p.last;
    for (uint8_t i = 0; i < d.nbAutres; i++) printf("%s=\"%s\" ", d.autreLbl[i], d.autreVal[i]);
    printf("\n");
    CHECK(n == 1);
    CHECK(p.lignesKoTotal == 0);
    CHECK(p.etiquettesIgnorees == 0);
    // Seules étiquettes autorisées dans « autres » : réservées distributeur ou pointe mobile
    for (uint8_t i = 0; i < d.nbAutres; i++) {
      std::string l = d.autreLbl[i];
      CHECK(l == "MOTDETAT" || l.compare(0, 3, "DPM") == 0 || l.compare(0, 3, "FPM") == 0);
    }
    std::string id = x.id;
    if (id == "hist_base") { CHECK(d.index[0] == 12345678); CHECK(d.imax[0] == 90); CHECK(d.nbPhases == 1); }
    if (id == "hist_hc") { CHECK(d.index[0] == 12345678 && d.index[1] == 23456789); CHECK(d.adps == 46); CHECK(!strcmp(d.hhphc, "A")); }
    if (id == "hist_ejp") { CHECK(d.pejp == 30); CHECK(d.index[1] == 456789); }
    if (id == "hist_tri_tempo") {
      CHECK(d.nbPhases == 3); CHECK(d.iinst[2] == 22); CHECK(d.imax[1] == 60); CHECK(d.pmax == 18870); CHECK(d.ppot == 0);
      CHECK(d.couleurJour == tic::COUL_BLANC && d.couleurDemain == tic::COUL_ROUGE); CHECK(d.index[5] == 234567);
      // trame courte de dépassement : fusionnée dans la dernière trame complète
      int m = 0; for (unsigned char c : x.courte) m += p.feed(c);
      CHECK(m == 1); CHECK(p.last.adir[0] == 32 && p.last.iinst[0] == 32); CHECK(p.last.papp == 12250); CHECK(p.framesCourtes == 1);
    }
    if (id == "std_hc") {
      CHECK(d.vtic == 2); CHECK(!strcmp(d.date, "H251202153012")); CHECK(!strcmp(d.prm, "21454992660198"));
      CHECK(d.easd[1] == 4109212); CHECK(d.smaxsnHier == 6012); CHECK(d.ccasnHier == 744); CHECK(d.umoy[0] == 234);
      CHECK(d.stgeOk && d.stge == 0x00D80401); CHECK(d.relais == 0); CHECK(d.njourfDemain == 0);
      CHECK(!strncmp(d.pjourfDemain, "00004001 06004002", 17)); CHECK(!strcmp(d.msg1, "PAS DE          MESSAGE"));
      CHECK(d.ntarf == 2); CHECK(d.index[9] == 0); CHECK(d.nbPhases == 1);
    }
    if (id == "std_tri_prod") {
      CHECK(d.nbPhases == 3); CHECK(d.sinstsPh[2] == 100); CHECK(d.smaxsnPh[0] == 2420); CHECK(d.smaxsnPhHier[2] == 3000);
      CHECK(d.sinsti == 2150); CHECK(d.smaxin == 5820 && d.smaxinHier == 6010); CHECK(d.ccain == 2080 && d.ccainHier == 1950);
      CHECK(d.eait == 2345678); CHECK(d.erq[3] == 456); CHECK(d.urms[2] == 237 && d.umoy[1] == 234); CHECK(d.relais == 1);
    }
    // Toutes les étiquettes de la trame ont été lues sans erreur
    CHECK(etiquettes(x.trame).size() == lignesTrame);
  }
  printf(echecs ? "\n%d ÉCHEC(S)\n" : "\nCouverture OK : toutes les étiquettes sont décodées ou conservées\n", echecs);
  return echecs != 0;
}
