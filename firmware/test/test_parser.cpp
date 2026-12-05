// Tests du décodeur TIC sur PC :  g++ -std=c++11 -Wall -I../linky-c3 test_parser.cpp && ./a.out
#include <cstdio>
#include <string>
#include <vector>
#include <cstdlib>
#include "tic_parser.h"

using namespace tic;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("ÉCHEC ligne %d : %s\n", __LINE__, #c); fails++; } } while (0)

// Ligne historique : LF label SP value SP chk CR  (checksum méthode 1)
static std::string histLine(const std::string &l, const std::string &v) {
  std::string body = l + " " + v;
  return std::string("\n") + body + " " + Parser::checksum(body.c_str(), body.size()) + "\r";
}
// Ligne standard : LF label HT [horodate HT] value HT chk CR (checksum méthode 2)
static std::string stdLine(const std::string &l, const std::string &v, const std::string &h = "") {
  std::string body = l + "\t" + (h.empty() ? "" : h + "\t") + v + "\t";
  return std::string("\n") + body + Parser::checksum(body.c_str(), body.size()) + "\r";
}
static bool feedAll(Parser &p, const std::string &s) {
  bool got = false;
  for (unsigned char c : s) got |= p.feed(c | ((rand() & 1) ? 0x80 : 0));  // bit de parité aléatoire
  return got;
}

int main() {
  // ---------- Historique HC/HP monophasé ----------
  std::string h = "\x02";
  h += histLine("ADCO", "021728123456");
  h += histLine("OPTARIF", "HC..");
  h += histLine("ISOUSC", "45");
  h += histLine("HCHC", "012345678");
  h += histLine("HCHP", "023456789");
  h += histLine("PTEC", "HP..");
  h += histLine("IINST", "003");
  h += histLine("IMAX", "090");
  h += histLine("PAPP", "00750");
  h += histLine("HHPHC", "A");
  h += histLine("MOTDETAT", "000000");
  h += "\x03";
  {
    Parser p;
    CHECK(!feedAll(p, "garbage\x03\x02xx"));            // début de flux au milieu d'une trame
    CHECK(feedAll(p, h));
    CHECK(p.last.mode == MODE_HISTORIQUE);
    CHECK(!strcmp(p.last.adco, "021728123456"));
    CHECK(!strcmp(p.last.optarif, "HC.."));
    CHECK(p.last.isousc == 45);
    CHECK(p.last.index[0] == 12345678 && !strcmp(p.last.indexLabel[0], "HCHC"));
    CHECK(p.last.index[1] == 23456789 && !strcmp(p.last.indexLabel[1], "HCHP"));
    CHECK(p.last.index[2] == ABSENT);
    CHECK(p.last.papp == 750);
    CHECK(p.last.iinst[0] == 3 && p.last.nbPhases == 1);
  }
  // ---------- Trame avec une ligne corrompue : rejetée ----------
  {
    Parser p;
    std::string bad = h;
    size_t pos = bad.find("023456789");
    bad[pos + 3] = '9';                                  // index HCHP altéré
    CHECK(!feedAll(p, bad));
    CHECK(p.last.papp == ABSENT);                        // rien publié
    CHECK(feedAll(p, h));                                // trame suivante OK
  }
  // ---------- Historique Tempo ----------
  {
    std::string t = "\x02";
    t += histLine("ADCO", "021728123456");
    t += histLine("OPTARIF", "BBR(");
    t += histLine("ISOUSC", "45");
    t += histLine("BBRHCJB", "001000000");
    t += histLine("BBRHPJB", "002000000");
    t += histLine("BBRHCJW", "000300000");
    t += histLine("BBRHPJW", "000400000");
    t += histLine("BBRHCJR", "000050000");
    t += histLine("BBRHPJR", "000060000");
    t += histLine("PTEC", "HPJW");
    t += histLine("DEMAIN", "ROUG");
    t += histLine("IINST", "005");
    t += histLine("PAPP", "01200");
    t += "\x03";
    Parser p;
    CHECK(feedAll(p, t));
    CHECK(p.last.index[5] == 60000 && !strcmp(p.last.indexLabel[5], "BBRHPJR"));
    CHECK(p.last.couleurJour == COUL_BLANC);
    CHECK(p.last.couleurDemain == COUL_ROUGE);
  }
  // ---------- Standard HC/HP ----------
  std::string s = "\x02";
  s += stdLine("ADSC", "041876097467");
  s += stdLine("VTIC", "02");
  s += stdLine("DATE", "", "H081225223518");
  s += stdLine("NGTF", "H PLEINE/CREUSE ");
  s += stdLine("LTARF", " HEURE  PLEINE  ");
  s += stdLine("EAST", "000123456");
  s += stdLine("EASF01", "000050000");
  s += stdLine("EASF02", "000073456");
  for (int i = 3; i <= 10; i++) { char l[8]; snprintf(l, 8, "EASF%02d", i); s += stdLine(l, "000000000"); }
  s += stdLine("EAIT", "000004321");
  s += stdLine("IRMS1", "004");
  s += stdLine("URMS1", "232");
  s += stdLine("PREF", "09");
  s += stdLine("PCOUP", "09");
  s += stdLine("SINSTS", "00920");
  s += stdLine("SINSTI", "00000");
  s += stdLine("SMAXSN", "05120", "H081225081512");
  s += stdLine("CCASN", "00400", "H081225223000");
  s += stdLine("UMOY1", "231", "H081225223000");
  s += stdLine("STGE", "0A3A0001");
  s += stdLine("NTARF", "02");
  s += stdLine("MSG1", "PAS DE          MESSAGE         ");
  s += "\x03";
  {
    Parser p;
    CHECK(feedAll(p, s));
    CHECK(p.last.mode == MODE_STANDARD);
    CHECK(!strcmp(p.last.adco, "041876097467"));
    CHECK(!strcmp(p.last.optarif, "H PLEINE/CREUSE"));
    CHECK(!strcmp(p.last.ptec, "HEURE  PLEINE"));
    CHECK(p.last.east == 123456 && p.last.eait == 4321);
    CHECK(p.last.index[0] == 50000 && p.last.index[1] == 73456 && p.last.index[9] == 0);
    CHECK(p.last.isousc == 45 && p.last.pcoup == 9);
    CHECK(p.last.papp == 920 && p.last.sinsti == 0);
    CHECK(p.last.urms[0] == 232 && p.last.iinst[0] == 4);
    CHECK(p.last.smaxsn == 5120 && p.last.ccasn == 400 && p.last.ntarf == 2);
    CHECK(p.last.couleurJour == 2 && p.last.couleurDemain == 2);  // 0x0A >> 0 : bits 24-25 = 2, 26-27 = 2
  }
  // ---------- Flux lu à la mauvaise vitesse : octets aléatoires ----------
  {
    Parser p;
    std::string junk;
    for (int i = 0; i < 20000; i++) junk += (char)(rand() & 0xFF);
    CHECK(!feedAll(p, junk));
  }
  // ---------- Ligne trop longue : rejet sans débordement ----------
  {
    Parser p;
    std::string lg = "\x02" + histLine("ADCO", std::string(300, '1')) + h.substr(1);
    CHECK(!feedAll(p, lg));   // trame contenant la ligne trop longue : rejetée
    CHECK(feedAll(p, h) && p.framesOk == 1);
  }
  // ---------- Bit 6 inversé dans un index ('0' -> 'p') : somme inchangée, rejet par la validation ----------
  {
    Parser p;
    std::string bad = h;
    size_t pos = bad.find("012345678") + 3;      // HCHC
    bad[pos] ^= 0x40;
    CHECK(!feedAll(p, bad));
    CHECK(feedAll(p, h) && p.last.index[0] == 12345678);
  }
  // ---------- Erreur de parité signalée par l'UART : trame rejetée ----------
  {
    Parser p;
    bool got = false;
    for (size_t i = 0; i < h.size(); i++) { if (i == h.size() / 2) p.parityError(); got |= p.feed(h[i]); }
    CHECK(!got);
    CHECK(feedAll(p, h));
  }

  printf(fails ? "%d test(s) en échec\n" : "Tous les tests passent\n", fails);
  return fails ? 1 : 0;
}
