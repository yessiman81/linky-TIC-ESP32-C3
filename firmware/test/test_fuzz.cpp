// Fuzzing du décodeur TIC : g++ -std=c++11 -O2 -I../linky-c3 test_fuzz.cpp && ./a.out
// Injecte des erreurs de transmission réalistes et compte les trames acceptées avec une valeur fausse.
#include <cstdio>
#include <cstring>
#include <string>
#include <random>
#include "tic_parser.h"
using namespace tic;

static std::string histLine(const std::string &l, const std::string &v) {
  std::string b = l + " " + v; return "\n" + b + " " + Parser::checksum(b.c_str(), b.size()) + "\r"; }
static std::string stdLine(const std::string &l, const std::string &v, const std::string &h = "") {
  std::string b = l + "\t" + (h.empty() ? "" : h + "\t") + v + "\t";
  return "\n" + b + Parser::checksum(b.c_str(), b.size()) + "\r"; }

static std::string frameHist() {
  std::string h = "\x02";
  h += histLine("ADCO", "021728123456"); h += histLine("OPTARIF", "HC..");
  h += histLine("ISOUSC", "45");          h += histLine("HCHC", "012345678");
  h += histLine("HCHP", "023456789");     h += histLine("PTEC", "HP..");
  h += histLine("IINST", "003");          h += histLine("IMAX", "090");
  h += histLine("PAPP", "00750");         h += histLine("HHPHC", "A");
  h += histLine("MOTDETAT", "000000");    return h + "\x03";
}
static std::string frameStd() {
  std::string s = "\x02";
  s += stdLine("ADSC", "041876097412");   s += stdLine("VTIC", "02");
  s += stdLine("DATE", "", "H081225223518"); s += stdLine("NGTF", "     HEURE CREUSE");
  s += stdLine("LTARF", "  HEURE  PLEINE"); s += stdLine("EAST", "008016154");
  s += stdLine("EASF01", "003906942");    s += stdLine("EASF02", "004109212");
  s += stdLine("IRMS1", "005");           s += stdLine("URMS1", "232");
  s += stdLine("PREF", "09");             s += stdLine("PCOUP", "09");
  s += stdLine("SINSTS", "01107");        s += stdLine("SMAXSN", "05238", "E081225081040");
  s += stdLine("CCASN", "00862", "H081225223000"); s += stdLine("UMOY1", "234", "H081225223000");
  s += stdLine("STGE", "003A0001");       s += stdLine("NTARF", "02");
  s += stdLine("NJOURF", "00");           s += stdLine("NJOURF+1", "00");
  s += stdLine("PJOURF+1", "00008001 NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE");
  return s + "\x03";
}

// Compare les champs utiles à la référence ; retourne vrai si une valeur publiée est fausse
static bool wrong(const Data &d, const Data &ref) {
  if (d.papp != ref.papp && d.papp != ABSENT) return true;
  for (int i = 0; i < MAX_INDEX; i++) if (d.index[i] != ABSENT && d.index[i] != ref.index[i]) return true;
  if (d.east != ABSENT && d.east != ref.east) return true;
  for (int i = 0; i < 3; i++) if (d.iinst[i] != ABSENT && d.iinst[i] != ref.iinst[i]) return true;
  if (d.isousc != ABSENT && d.isousc != ref.isousc) return true;
  return false;
}

struct Stat { long trames = 0, acceptees = 0, fausses = 0; };

// mode : 0 = 1 bit inversé (bits 0..6), 1 = bit 6 seulement (non vu par la somme modulo 64),
//        2 = octet aléatoire, 3 = rafale de 2 à 6 octets, 4 = octet perdu, 5 = parité vérifiée (bit inversé + octet rejeté)
static Stat fuzz(const std::string &frame, int mode, long n, std::mt19937 &rng) {
  Parser ref; for (unsigned char c : frame) ref.feed(c);
  Data R = ref.last; Stat s;
  for (long k = 0; k < n; k++) {
    std::string f = frame;
    size_t pos = 1 + rng() % (f.size() - 2);
    if (mode == 0 || mode == 5) f[pos] ^= (1 << (rng() % 7));
    else if (mode == 1) f[pos] ^= 0x40;
    else if (mode == 2) f[pos] = (char)(rng() % 128);
    else if (mode == 3) { size_t L = 2 + rng() % 5; for (size_t i = 0; i < L && pos + i < f.size() - 1; i++) f[pos + i] = (char)(rng() % 128); }
    else if (mode == 4) f.erase(pos, 1);
    Parser p; bool got = false;
    std::string flux = frame + f + frame.substr(0, frame.size() / 2);   // trame correcte avant, partielle après
    p.feed(0x02); for (unsigned char c : frame) p.feed(c);
    uint32_t base = p.framesOk;
    for (size_t i = 0; i < f.size(); i++) {
      unsigned char c = f[i];
      if (mode == 5 && i == pos) p.parityError();                     // erreur de parité signalée par l UART
      got |= p.feed(c);
    }
    s.trames++;
    if (p.framesOk > base) { s.acceptees++; if (wrong(p.last, R)) s.fausses++; }
  }
  return s;
}

int main() {
  std::mt19937 rng(12345);
  const char *nm[] = {"1 bit inversé (bits 0 à 6)", "bit 6 inversé (multiple de 64)", "octet remplacé au hasard",
                      "rafale de 2 à 6 octets", "octet perdu", "1 bit inversé + contrôle de parité"};
  int bad = 0;
  for (int t = 0; t < 2; t++) {
    std::string fr = t ? frameStd() : frameHist();
    printf("\n== Trame %s (%zu octets) ==\n", t ? "standard" : "historique", fr.size());
    for (int m = 0; m < 6; m++) {
      Stat s = fuzz(fr, m, 200000, rng);
      printf("  %-36s : %6.2f %% acceptées, %7.4f %% acceptées avec une valeur FAUSSE\n", nm[m],
             100.0 * s.acceptees / s.trames, 100.0 * s.fausses / s.trames);
      if (m == 5 && s.fausses) bad++;
    }
  }
  // Robustesse : flux aléatoire pur (aucun plantage, aucune trame acceptée)
  Parser p; long acc = 0;
  for (long i = 0; i < 20000000; i++) acc += p.feed((uint8_t)(rng() & 0xFF));
  printf("\nFlux aléatoire 20 Mo : %ld trame(s) acceptée(s)\n", acc);
  // Lignes trop longues (débordement du tampon de 128 octets)
  Parser q; std::string longue = "\x02\n" + std::string(500, 'A') + " X\r\x03" + frameHist();
  for (unsigned char c : longue) q.feed(c);
  printf("Ligne de 500 octets puis trame valide : %s\n", q.framesOk == 1 ? "OK (trame suivante acceptée, pas de débordement mémoire)" : "ÉCHEC");
  return bad;
}
