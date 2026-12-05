// Test du récepteur logiciel sur des fronts simulés (gen_edges.py) :
//   g++ -std=c++11 -O2 -I../linky-c3 test_softrx.cpp && ./a.out
// Compare avec un UART matériel idéal (échantillon au milieu du bit) et vérifie aussi le filtre
// anti-parasites, la fin de caractère au repos et le comportement sans calibration possible.
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include "tic_parser.h"
#include "softrx.h"

struct Edge { uint32_t t; uint8_t l; };
static std::vector<Edge> charger(const char *f, uint32_t &fin) {
  std::vector<Edge> e; FILE *fp = fopen(f, "r"); char buf[64];
  while (fgets(buf, sizeof buf, fp)) {
    if (buf[0] == 'E') { fin = atoi(buf + 4); break; }
    unsigned t, l; sscanf(buf, "%u %u", &t, &l); e.push_back({t, (uint8_t)l});
  }
  fclose(fp); return e;
}

struct Ctx { tic::Parser p; int trames = 0; };
static void sink(uint8_t c, bool ok, void *x) {
  Ctx *k = (Ctx *)x;
  if (!ok) k->p.parityError();
  if (k->p.feed(c)) k->trames++;
}

// Récepteur logiciel ; tick toutes les 5 ms comme dans le firmware
static int logiciel(const std::vector<Edge> &e, uint32_t fin, int16_t &retard, uint16_t &score, int16_t impose = -1) {
  static srx::Decoder d; srx::Runner r; Ctx k;
  d.st = srx::Stats(); d.retardImpose = impose;
  d.begin(sink, &k, srx::SKEW_DEFAUT); r.dec = &d; r.reset();
  uint32_t prochainTic = 5000; size_t i = 0;
  for (uint32_t now = 0; now <= fin + 10000; now += 5000) {
    while (i < e.size() && e[i].t <= now) { r.front(e[i].t, e[i].l); i++; }
    r.tic(now);
  }
  (void)prochainTic;
  retard = d.st.retard; score = d.st.score;
  return k.trames;
}

// UART idéal : front de start, puis échantillon au milieu de chaque bit
static int uart(const std::vector<Edge> &e, uint32_t fin) {
  auto niveau = [&](double t) { int l = 1; for (auto &x : e) { if (x.t > t) break; l = x.l; } return l; };
  Ctx k; const double tb = 1e6 / 9600; size_t i = 0;
  while (i < e.size()) {
    if (e[i].l != 0) { i++; continue; }
    double s = e[i].t;
    if (niveau(s + tb / 2) != 0) { i++; continue; }
    uint8_t c = 0, un = 0, b[9];
    for (int k2 = 0; k2 < 9; k2++) b[k2] = niveau(s + tb / 2 + (k2 + 1) * tb);
    for (int k2 = 0; k2 < 7; k2++) { c |= b[k2] << k2; un += b[k2]; }
    bool pok = ((un + b[7]) & 1) == 0;
    if (b[8] == 1) { if (!pok) k.p.parityError(); if (k.p.feed(c)) k.trames++; }
    double finCar = s + 9.5 * tb;
    while (i < e.size() && e[i].t < finCar) i++;
  }
  (void)fin; return k.trames;
}

int main() {
  const char *cas[] = {"actuel_K3_s1", "actuel_K6_s1", "actuel_K6_s25", "actuel_K12_s25", "modifie_K6_s1", "modifie_K12_s1"};
  int echecs = 0;
  printf("%-16s | UART idéal | logiciel | retard mesuré | score\n", "cas (3 trames)");
  for (auto c : cas) {
    uint32_t fin = 0; std::string f = std::string("edges/") + c + ".txt";
    auto e = charger(f.c_str(), fin);
    int16_t rt; uint16_t sc;
    int u = uart(e, fin), l = logiciel(e, fin, rt, sc);
    printf("%-16s |   %d / 3    |  %d / 3   |    %3d µs     | %4.1f %%\n", c, u, l, rt, sc / 10.0);
    // la 1re trame peut être partielle (début de fenêtre) : on exige au moins 2 trames
    if (l < 2) echecs++;
  }
  // Parasites de 5 µs ajoutés partout : le résultat ne doit pas changer
  {
    uint32_t fin = 0; auto e = charger("edges/modifie_K6_s1.txt", fin); std::vector<Edge> g;
    for (size_t i = 0; i < e.size(); i++) {
      g.push_back(e[i]);
      if (i % 7 == 3 && i + 1 < e.size() && e[i + 1].t - e[i].t > 30) {
        g.push_back({e[i].t + 15, (uint8_t)(e[i].l ^ 1)}); g.push_back({e[i].t + 20, e[i].l});
      }
    }
    int16_t rt; uint16_t sc; int l = logiciel(g, fin, rt, sc);
    printf("Avec parasites de 5 µs : %d / 3 trames (retard %d µs)\n", l, rt);
    if (l < 2) echecs++;
  }
  // Retard imposé à 0 (= UART idéal) sur le cas lent : doit échouer, preuve que la calibration sert
  {
    uint32_t fin = 0; auto e = charger("edges/actuel_K6_s1.txt", fin);
    int16_t rt; uint16_t sc; int l = logiciel(e, fin, rt, sc, 0);
    printf("Cas lent avec retard imposé à 0 µs : %d / 3 trames (attendu : échec)\n", l);
    if (l >= 2) echecs++;
  }
  printf(echecs ? "\nÉCHEC (%d)\n" : "\nOK\n", echecs);
  return echecs;
}
