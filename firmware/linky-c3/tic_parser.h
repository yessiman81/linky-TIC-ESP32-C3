// =====================================================================
//  tic_parser.h — Décodeur TIC Linky, modes HISTORIQUE et STANDARD
//
//  - Indépendant d'Arduino (testable sur PC avec g++).
//  - Le mode est déduit de chaque ligne : séparateur ESPACE = historique
//    (checksum méthode 1), TABULATION = standard (checksum méthode 2).
//    Seule la vitesse série (1200 / 9600 bauds) dépend donc du mode.
//  - Une trame n'est validée que si TOUTES ses lignes ont un checksum
//    correct : on ne publie jamais un index partiel ou corrompu.
//  - Gère les options Base, HC/HP, EJP, Tempo (historique) et EASF01..10
//    (standard), ainsi que le triphasé et l'injection (SINSTI / EAIT).
// =====================================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>

namespace tic {

enum Mode : uint8_t { MODE_UNKNOWN = 0, MODE_HISTORIQUE = 1, MODE_STANDARD = 2 };

static const uint8_t MAX_INDEX = 10;
static const int32_t ABSENT = -1;

// Couleurs Tempo : 0 = inconnue, 1 = bleu, 2 = blanc, 3 = rouge
enum Couleur : uint8_t { COUL_INCONNUE = 0, COUL_BLEU = 1, COUL_BLANC = 2, COUL_ROUGE = 3 };

struct Data {
  uint8_t  mode;                    // Mode détecté (étiquettes reçues)
  uint8_t  nbPhases;                // 1 ou 3
  uint8_t  couleurJour;             // Tempo
  uint8_t  couleurDemain;           // Tempo
  char     adco[13];                // ADCO / ADSC
  char     optarif[17];             // OPTARIF / NGTF
  char     ptec[17];                // PTEC / LTARF
  int32_t  isousc;                  // A (ISOUSC ou PREF*5)
  int32_t  papp;                    // VA soutirée (PAPP / SINSTS)
  int32_t  sinsti;                  // VA injectée (standard)
  int32_t  iinst[3];                // A (IINST[n] / IRMSn)
  int32_t  urms[3];                 // V (standard)
  int32_t  adps;                    // A dépassement (historique)
  int32_t  pcoup;                   // kVA (standard)
  int32_t  ntarf;                   // n° index en cours (standard)
  int32_t  smaxsn;                  // VA max du jour (standard)
  int32_t  ccasn;                   // W moyenne 10 min (standard)
  int32_t  east;                    // Wh total soutiré (standard)
  int32_t  eait;                    // Wh total injecté (standard)
  int32_t  index[MAX_INDEX];        // Wh par poste tarifaire
  char     indexLabel[MAX_INDEX][8];// étiquette d'origine (HCHC, EASF01…)
  // --- Compléments (toutes les étiquettes Enedis-NOI-CPT_02E et _54E) ---
  int32_t  sinstsPh[3];             // VA soutirée par phase (SINSTS1-3)
  int32_t  smaxsnPh[3];             // VA max du jour par phase (SMAXSN1-3)
  int32_t  smaxsnHier;              // VA max d'hier (SMAXSN-1)
  int32_t  smaxsnPhHier[3];         // VA max d'hier par phase (SMAXSN1-1..3-1)
  int32_t  smaxin, smaxinHier;      // VA injectée max du jour / d'hier (SMAXIN, SMAXIN-1)
  int32_t  ccasnHier;               // W point n-1 de la courbe de charge soutirée (CCASN-1)
  int32_t  ccain, ccainHier;        // W courbe de charge injectée (CCAIN, CCAIN-1)
  int32_t  umoy[3];                 // V tension moyenne (UMOY1-3)
  int32_t  easd[4];                 // Wh index distributeur (EASD01-04)
  int32_t  erq[4];                  // VArh énergie réactive Q1..Q4 (ERQ1-4)
  int32_t  imax[3];                 // A intensité max (IMAX / IMAX1-3, historique)
  int32_t  pmax;                    // W puissance max triphasée (PMAX, historique)
  int32_t  adir[3];                 // A dépassement par phase (ADIR1-3, trames courtes)
  int32_t  ppot;                    // présence des potentiels (PPOT, historique triphasé)
  int32_t  pejp;                    // min de préavis EJP (PEJP)
  int32_t  relais;                  // état des 8 relais virtuels (RELAIS)
  int32_t  njourf, njourfDemain;    // n° du jour calendrier fournisseur (NJOURF, NJOURF+1)
  int32_t  vtic;                    // version de la TIC (VTIC)
  uint32_t stge;                    // registre de statuts (STGE)
  bool     stgeOk;
  char     prm[15];                 // point de référence mesure (PRM)
  char     date[14];                // horodate du compteur (DATE), ex. H081225223518
  char     hhphc[2];                // horaire HP/HC (HHPHC)
  char     msg1[33], msg2[17];      // messages fournisseur / distributeur
  char     pjourfDemain[100];       // profil du lendemain (PJOURF+1)
  char     ppointe[100];            // profil du prochain jour de pointe (PPOINTE)
  // Toute autre étiquette (MOTDETAT, DPM1, FPM1… ou future) est gardée telle quelle
  uint8_t  nbAutres;
  char     autreLbl[12][10];
  char     autreVal[12][34];
};

// ---------------------------------------------------------------------
inline void clear(Data &d) {
  memset(&d, 0, sizeof(d));
  d.nbPhases = 1;
  d.isousc = d.papp = d.sinsti = d.adps = d.pcoup = d.ntarf = ABSENT;
  d.smaxsn = d.ccasn = d.east = d.eait = ABSENT;
  for (uint8_t i = 0; i < 3; i++) d.iinst[i] = d.urms[i] = ABSENT;
  for (uint8_t i = 0; i < MAX_INDEX; i++) d.index[i] = ABSENT;
  for (uint8_t i = 0; i < 3; i++)
    d.sinstsPh[i] = d.smaxsnPh[i] = d.smaxsnPhHier[i] = d.umoy[i] = d.imax[i] = d.adir[i] = ABSENT;
  for (uint8_t i = 0; i < 4; i++) d.easd[i] = d.erq[i] = ABSENT;
  d.smaxsnHier = d.smaxin = d.smaxinHier = d.ccasnHier = d.ccain = d.ccainHier = ABSENT;
  d.pmax = d.ppot = d.pejp = d.relais = d.njourf = d.njourfDemain = d.vtic = ABSENT;
}

// Copie en supprimant les espaces de début/fin
inline void copyTrim(char *dst, size_t dstSize, const char *src) {
  while (*src == ' ') src++;
  size_t n = strlen(src);
  while (n > 0 && src[n - 1] == ' ') n--;
  if (n >= dstSize) n = dstSize - 1;
  memcpy(dst, src, n);
  dst[n] = 0;
}

inline uint8_t couleurDepuisTexte(const char *s) {
  if (!s) return COUL_INCONNUE;
  if (strncmp(s, "BLEU", 4) == 0) return COUL_BLEU;
  if (strncmp(s, "BLAN", 4) == 0) return COUL_BLANC;
  if (strncmp(s, "ROUG", 4) == 0) return COUL_ROUGE;
  return COUL_INCONNUE;
}

inline const char *couleurNom(uint8_t c) {
  switch (c) {
    case COUL_BLEU:  return "bleu";
    case COUL_BLANC: return "blanc";
    case COUL_ROUGE: return "rouge";
    default:         return "inconnue";
  }
}

// =====================================================================
class Parser {
 public:
  Data     cur;          // trame en cours
  Data     last;         // dernière trame complète et valide
  uint16_t okLines = 0;
  uint16_t badLines = 0;
  uint32_t framesOk = 0;
  uint32_t framesCourtes = 0;   // trames courtes de dépassement (historique triphasé)
  uint32_t lignesKoTotal = 0;   // diagnostics : lignes rejetées / acceptées depuis le démarrage
  uint32_t lignesOkTotal = 0;
  uint32_t etiquettesIgnorees = 0; // plus de 12 étiquettes inconnues dans une trame (ne devrait pas arriver)

  Parser() { reset(); clear(last); }

  void reset() {
    clear(cur);
    okLines = badLines = 0;
    inFrame = inLine = overflow = false;
    lineLen = 0;
  }

  // Fournit un octet reçu. Retourne true quand une trame complète et
  // sans erreur vient d'être copiée dans `last`.
  bool feed(uint8_t c) {
    c &= 0x7F;  // 7 bits de données (7E1)
    switch (c) {
      case 0x02:  // STX : début de trame
        clear(cur);
        okLines = badLines = 0;
        inFrame = true;
        inLine = false;
        return false;
      case 0x03:  // ETX : fin de trame
        if (inFrame && badLines == 0 && okLines >= 3 && cur.papp != ABSENT) {
          last = cur;
          framesOk++;
          inFrame = false;
          return true;
        }
        // Trame courte (historique triphasé, dépassement) : ADIR1-3 + IINST1-3, fusionnés dans la
        // dernière trame complète, qui reste ainsi entière
        if (inFrame && badLines == 0 && okLines >= 3 && last.papp != ABSENT &&
            (cur.adir[0] != ABSENT || cur.adir[1] != ABSENT || cur.adir[2] != ABSENT)) {
          for (uint8_t i = 0; i < 3; i++) {
            last.adir[i] = cur.adir[i];
            if (cur.iinst[i] != ABSENT) last.iinst[i] = cur.iinst[i];
          }
          framesCourtes++;
          inFrame = false;
          return true;
        }
        inFrame = false;
        return false;
      case 0x04:  // EOT : trame interrompue par le compteur
        inFrame = false;
        return false;
      case 0x0A:  // LF : début de ligne
        lineLen = 0;
        inLine = true;
        overflow = false;
        return false;
      case 0x0D:  // CR : fin de ligne
        if (inFrame && inLine) {
          if (!overflow && processLine()) { okLines++; lignesOkTotal++; }
          else { badLines++; lignesKoTotal++; }
        }
        inLine = false;
        return false;
      default:
        if (!inLine) return false;
        if (lineLen < sizeof(line) - 1) line[lineLen++] = (char)c;
        else overflow = true;
        return false;
    }
  }

  // À appeler quand l'UART signale une erreur de parité (ou de trame) : la somme de contrôle
  // modulo 64 ne voit pas une inversion du bit 6, la parité si. La trame en cours est rejetée.
  void parityError() { if (inFrame) { badLines++; lignesKoTotal++; } }

  // Exposé pour les tests
  static char checksum(const char *s, size_t n) {
    uint32_t sum = 0;
    for (size_t i = 0; i < n; i++) sum += (uint8_t)s[i];
    return (char)((sum & 0x3F) + 0x20);
  }

 private:
  char    line[128];
  bool    valueOk = true;   // faux si un champ numérique contient autre chose que des chiffres
  uint8_t lineLen = 0;
  bool    inFrame = false, inLine = false, overflow = false;

  // Ligne = ETIQUETTE sep [HORODATE sep] DONNEE sep CHECKSUM
  bool processLine() {
    const uint8_t n = lineLen;
    if (n < 4) return false;
    const char chk = line[n - 1];
    const char sep = line[n - 2];
    if (sep == ' ') {
      // Historique : checksum de l'étiquette au dernier caractère de la donnée
      if (checksum(line, n - 2) != chk) return false;
    } else if (sep == '\t') {
      // Standard : checksum incluant la dernière tabulation
      if (checksum(line, n - 1) != chk) return false;
    } else {
      return false;
    }
    line[n - 2] = 0;

    // Découpage en 2 ou 3 champs
    char *f[3] = {line, nullptr, nullptr};
    uint8_t nf = 1;
    for (char *p = line; *p && nf < 3; p++) {
      if (*p == sep) {
        *p = 0;
        f[nf++] = p + 1;
      }
    }
    if (nf < 2) return false;
    const char *horodate = (nf == 3) ? f[1] : nullptr;
    const char *value = (nf == 3) ? f[2] : f[1];
    valueOk = true;
    if (sep == ' ') handleHistorique(f[0], value);
    else            handleStandard(f[0], value, horodate);
    return valueOk;
  }

  // Chiffres décimaux uniquement (au moins un) ; sinon la ligne est comptée fausse
  int32_t num(const char *v) {
    const char *p = v;
    if (!*p) valueOk = false;
    for (; *p; p++) if (*p < '0' || *p > '9') { valueOk = false; break; }
    return strtol(v, nullptr, 10);
  }

  void texte(char *dst, size_t n, const char *v) { copyTrim(dst, n, v); }
  void phases3() { cur.nbPhases = 3; }
  // Étiquette non traitée : conservée telle quelle (horodate + valeur) pour l'affichage
  void autre(const char *l, const char *h, const char *v) {
    for (uint8_t i = 0; i < cur.nbAutres; i++) if (!strcmp(cur.autreLbl[i], l)) return;
    if (cur.nbAutres >= 12) { etiquettesIgnorees++; return; }
    uint8_t i = cur.nbAutres++;
    strncpy(cur.autreLbl[i], l, sizeof(cur.autreLbl[i]) - 1); cur.autreLbl[i][sizeof(cur.autreLbl[i]) - 1] = 0;
    char b[40];
    snprintf(b, sizeof b, "%s%s%s", h ? h : "", (h && *v) ? " " : "", v);
    copyTrim(cur.autreVal[i], sizeof(cur.autreVal[i]), b);
  }

  void setIndex(uint8_t slot, const char *label, const char *value) {
    if (slot >= MAX_INDEX) return;
    cur.index[slot] = num(value);
    strncpy(cur.indexLabel[slot], label, sizeof(cur.indexLabel[slot]) - 1);
    cur.indexLabel[slot][sizeof(cur.indexLabel[slot]) - 1] = 0;
  }

  void handleHistorique(const char *l, const char *v) {
    cur.mode = MODE_HISTORIQUE;
    static const char *const idx[] = {
        // ordre = numéro de poste
        "BASE", "HCHC", "HCHP", "EJPHN", "EJPHPM",
        "BBRHCJB", "BBRHPJB", "BBRHCJW", "BBRHPJW", "BBRHCJR", "BBRHPJR"};
    static const uint8_t slot[] = {0, 0, 1, 0, 1, 0, 1, 2, 3, 4, 5};
    for (uint8_t i = 0; i < sizeof(slot); i++) {
      if (strcmp(l, idx[i]) == 0) { setIndex(slot[i], l, v); return; }
    }
    if      (!strcmp(l, "ADCO"))    copyTrim(cur.adco, sizeof(cur.adco), v);
    else if (!strcmp(l, "OPTARIF")) copyTrim(cur.optarif, sizeof(cur.optarif), v);
    else if (!strcmp(l, "PTEC")) {
      copyTrim(cur.ptec, sizeof(cur.ptec), v);
      // Tempo : HPJB / HCJW / HPJR…
      if (strlen(cur.ptec) >= 4 && cur.ptec[2] == 'J') {
        char c = cur.ptec[3];
        cur.couleurJour = c == 'B' ? COUL_BLEU : c == 'W' ? COUL_BLANC : c == 'R' ? COUL_ROUGE : 0;
      }
    }
    else if (!strcmp(l, "DEMAIN"))  cur.couleurDemain = couleurDepuisTexte(v);
    else if (!strcmp(l, "ISOUSC"))  cur.isousc = num(v);
    else if (!strcmp(l, "PAPP"))    cur.papp = num(v);
    else if (!strcmp(l, "IINST") || !strcmp(l, "IINST1")) cur.iinst[0] = num(v);
    else if (!strcmp(l, "IINST2"))  { cur.iinst[1] = num(v); cur.nbPhases = 3; }
    else if (!strcmp(l, "IINST3"))  { cur.iinst[2] = num(v); cur.nbPhases = 3; }
    else if (!strcmp(l, "ADPS"))    cur.adps = num(v);
    else if (!strcmp(l, "IMAX") || !strcmp(l, "IMAX1")) cur.imax[0] = num(v);
    else if (!strcmp(l, "IMAX2"))   { cur.imax[1] = num(v); phases3(); }
    else if (!strcmp(l, "IMAX3"))   { cur.imax[2] = num(v); phases3(); }
    else if (!strncmp(l, "ADIR", 4) && l[4] >= '1' && l[4] <= '3' && !l[5]) { cur.adir[l[4] - '1'] = num(v); phases3(); }
    else if (!strcmp(l, "PMAX"))    { cur.pmax = num(v); phases3(); }
    else if (!strcmp(l, "PPOT"))    { cur.ppot = num(v); phases3(); }
    else if (!strcmp(l, "PEJP"))    cur.pejp = num(v);
    else if (!strcmp(l, "HHPHC"))   texte(cur.hhphc, sizeof(cur.hhphc), v);
    else autre(l, nullptr, v);      // MOTDETAT et étiquettes inconnues
  }

  void handleStandard(const char *l, const char *v, const char *h) {
    cur.mode = MODE_STANDARD;
    if (!strncmp(l, "EASF", 4) && strlen(l) == 6) {
      int n = atoi(l + 4);
      if (n >= 1 && n <= MAX_INDEX) setIndex((uint8_t)(n - 1), l, v);
      return;
    }
    if (!strncmp(l, "EASD", 4) && strlen(l) == 6) {
      int n = atoi(l + 4);
      if (n >= 1 && n <= 4) { cur.easd[n - 1] = num(v); return; }
    }
    // Étiquettes à numéro de phase : SINSTS1, SMAXSN2, SMAXSN3-1, UMOY1, ERQ4…
    auto ph = [&](const char *pre, int32_t *tab, uint8_t nmax, const char *suf) -> bool {
      size_t k = strlen(pre);
      if (strncmp(l, pre, k) || l[k] < '1' || l[k] > (char)('0' + nmax) || strcmp(l + k + 1, suf)) return false;
      tab[l[k] - '1'] = num(v);
      if (nmax == 3 && l[k] > '1') phases3();
      return true;
    };
    if (ph("SINSTS", cur.sinstsPh, 3, "") || ph("SMAXSN", cur.smaxsnPh, 3, "") ||
        ph("SMAXSN", cur.smaxsnPhHier, 3, "-1") || ph("UMOY", cur.umoy, 3, "") || ph("ERQ", cur.erq, 4, "")) return;
    if      (!strcmp(l, "ADSC"))   copyTrim(cur.adco, sizeof(cur.adco), v);
    else if (!strcmp(l, "NGTF"))   copyTrim(cur.optarif, sizeof(cur.optarif), v);
    else if (!strcmp(l, "LTARF"))  copyTrim(cur.ptec, sizeof(cur.ptec), v);
    else if (!strcmp(l, "EAST"))   cur.east = num(v);
    else if (!strcmp(l, "EAIT"))   cur.eait = num(v);
    else if (!strcmp(l, "SINSTS")) cur.papp = num(v);
    else if (!strcmp(l, "SINSTI")) cur.sinsti = num(v);
    else if (!strcmp(l, "IRMS1"))  cur.iinst[0] = num(v);
    else if (!strcmp(l, "IRMS2"))  { cur.iinst[1] = num(v); cur.nbPhases = 3; }
    else if (!strcmp(l, "IRMS3"))  { cur.iinst[2] = num(v); cur.nbPhases = 3; }
    else if (!strcmp(l, "URMS1"))  cur.urms[0] = num(v);
    else if (!strcmp(l, "URMS2"))  cur.urms[1] = num(v);
    else if (!strcmp(l, "URMS3"))  cur.urms[2] = num(v);
    else if (!strcmp(l, "PREF"))   cur.isousc = num(v) * 5;  // kVA -> A (convention Enedis)
    else if (!strcmp(l, "PCOUP"))  cur.pcoup = num(v);
    else if (!strcmp(l, "NTARF"))  cur.ntarf = num(v);
    else if (!strcmp(l, "SMAXSN")) cur.smaxsn = num(v);
    else if (!strcmp(l, "SMAXSN-1")) cur.smaxsnHier = num(v);
    else if (!strcmp(l, "SMAXIN")) cur.smaxin = num(v);
    else if (!strcmp(l, "SMAXIN-1")) cur.smaxinHier = num(v);
    else if (!strcmp(l, "CCASN"))  cur.ccasn = num(v);
    else if (!strcmp(l, "CCASN-1")) cur.ccasnHier = num(v);
    else if (!strcmp(l, "CCAIN"))  cur.ccain = num(v);
    else if (!strcmp(l, "CCAIN-1")) cur.ccainHier = num(v);
    else if (!strcmp(l, "VTIC"))   cur.vtic = num(v);
    else if (!strcmp(l, "DATE"))   texte(cur.date, sizeof(cur.date), h ? h : v);
    else if (!strcmp(l, "PRM"))    { num(v); texte(cur.prm, sizeof(cur.prm), v); }
    else if (!strcmp(l, "RELAIS")) cur.relais = num(v);
    else if (!strcmp(l, "NJOURF")) cur.njourf = num(v);
    else if (!strcmp(l, "NJOURF+1")) cur.njourfDemain = num(v);
    else if (!strcmp(l, "MSG1"))   texte(cur.msg1, sizeof(cur.msg1), v);
    else if (!strcmp(l, "MSG2"))   texte(cur.msg2, sizeof(cur.msg2), v);
    else if (!strcmp(l, "PJOURF+1")) texte(cur.pjourfDemain, sizeof(cur.pjourfDemain), v);
    else if (!strcmp(l, "PPOINTE")) texte(cur.ppointe, sizeof(cur.ppointe), v);
    else if (!strcmp(l, "STGE")) {
      // Registre de statuts : bits 24-25 couleur du jour, 26-27 couleur demain
      for (const char *p = v; *p; p++) if (!isxdigit((unsigned char)*p)) valueOk = false;
      uint32_t s = strtoul(v, nullptr, 16);
      cur.couleurJour = (s >> 24) & 0x03;
      cur.couleurDemain = (s >> 26) & 0x03;
      cur.stge = s;
      cur.stgeOk = true;
    }
    else autre(l, h, v);            // DPM1-3, FPM1-3 et étiquettes inconnues
  }
};

}  // namespace tic
