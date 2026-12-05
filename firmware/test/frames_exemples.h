// Trames d'exemple couvrant toutes les configurations (étiquettes Enedis-NOI-CPT_02E et _54E).
// Utilisées par test_couverture.cpp et par l'aperçu de la page de lecture.
#pragma once
#include <string>
#include <vector>
#include "tic_parser.h"

namespace ex {
inline std::string H(const std::string &l, const std::string &v) {
  std::string b = l + " " + v; return "\n" + b + " " + tic::Parser::checksum(b.c_str(), b.size()) + "\r"; }
inline std::string S(const std::string &l, const std::string &v, const std::string &h = "") {
  std::string b = l + "\t" + (h.empty() ? "" : h + "\t") + v + "\t";
  return "\n" + b + tic::Parser::checksum(b.c_str(), b.size()) + "\r"; }

struct Exemple { const char *id; const char *titre; std::string trame; std::string courte; };

inline std::vector<Exemple> tous() {
  std::vector<Exemple> v;
  // 1. Historique monophasé, Base
  v.push_back({"hist_base", "Historique mono, Base", "\x02" + H("ADCO", "021728123456") + H("OPTARIF", "BASE") + H("ISOUSC", "30") +
    H("BASE", "012345678") + H("PTEC", "TH..") + H("IINST", "002") + H("IMAX", "090") + H("PAPP", "00390") +
    H("MOTDETAT", "000000") + "\x03", ""});
  // 2. Historique monophasé, heures creuses (avec dépassement ADPS)
  v.push_back({"hist_hc", "Historique mono, HC/HP", "\x02" + H("ADCO", "021728123456") + H("OPTARIF", "HC..") + H("ISOUSC", "45") +
    H("HCHC", "012345678") + H("HCHP", "023456789") + H("PTEC", "HP..") + H("IINST", "046") + H("ADPS", "046") + H("IMAX", "090") +
    H("PAPP", "10620") + H("HHPHC", "A") + H("MOTDETAT", "000000") + "\x03", ""});
  // 3. Historique monophasé, EJP avec préavis
  v.push_back({"hist_ejp", "Historique mono, EJP", "\x02" + H("ADCO", "021728123456") + H("OPTARIF", "EJP.") + H("ISOUSC", "45") +
    H("EJPHN", "012345678") + H("EJPHPM", "000456789") + H("PEJP", "30") + H("PTEC", "HN..") + H("IINST", "012") +
    H("IMAX", "090") + H("PAPP", "02780") + H("MOTDETAT", "000000") + "\x03", ""});
  // 4. Historique triphasé, Tempo, + trame courte de dépassement
  v.push_back({"hist_tri_tempo", "Historique triphasé, Tempo", "\x02" + H("ADCO", "021728123456") + H("OPTARIF", "BBR(") + H("ISOUSC", "30") +
    H("BBRHCJB", "012345678") + H("BBRHPJB", "023456789") + H("BBRHCJW", "001234567") + H("BBRHPJW", "002345678") +
    H("BBRHCJR", "000123456") + H("BBRHPJR", "000234567") + H("PTEC", "HPJW") + H("DEMAIN", "ROUG") +
    H("IINST1", "031") + H("IINST2", "012") + H("IINST3", "022") + H("IMAX1", "060") + H("IMAX2", "060") + H("IMAX3", "060") +
    H("PMAX", "18870") + H("PAPP", "12250") + H("HHPHC", "Y") + H("MOTDETAT", "000000") + H("PPOT", "00") + "\x03",
    "\x02" + H("ADCO", "021728123456") + H("IINST1", "032") + H("IINST2", "012") + H("IINST3", "022") +
    H("ADIR1", "032") + H("ADIR2", "000") + H("ADIR3", "000") + "\x03"});
  // 5. Standard monophasé, heures creuses (toutes les étiquettes du mono)
  v.push_back({"std_hc", "Standard mono, HC/HP", "\x02" + S("ADSC", "041876097412") + S("VTIC", "02") + S("DATE", "", "H251202153012") +
    S("NGTF", "  HEURES CREUSES  ") + S("LTARF", "  HEURES PLEINES  ") + S("EAST", "008016154") +
    S("EASF01", "003906942") + S("EASF02", "004109212") + S("EASF03", "000000000") + S("EASF04", "000000000") + S("EASF05", "000000000") +
    S("EASF06", "000000000") + S("EASF07", "000000000") + S("EASF08", "000000000") + S("EASF09", "000000000") + S("EASF10", "000000000") +
    S("EASD01", "003906942") + S("EASD02", "004109212") + S("EASD03", "000000000") + S("EASD04", "000000000") +
    S("IRMS1", "005") + S("URMS1", "232") + S("PREF", "09") + S("PCOUP", "09") + S("SINSTS", "01107") +
    S("SMAXSN", "05238", "H251202081040") + S("SMAXSN-1", "06012", "H251201193522") +
    S("CCASN", "00862", "H251202153000") + S("CCASN-1", "00744", "H251202150000") + S("UMOY1", "234", "H251202153000") +
    S("STGE", "00D80401") + S("DPM1", "00", " ") + S("FPM1", "00", " ") + S("MSG1", "PAS DE          MESSAGE         ") +
    S("PRM", "21454992660198") + S("RELAIS", "000") + S("NTARF", "02") + S("NJOURF", "00") + S("NJOURF+1", "00") +
    S("PJOURF+1", "00004001 06004002 22004001 NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE") +
    "\x03", ""});
  // 6. Standard triphasé producteur (injection), option Base
  v.push_back({"std_tri_prod", "Standard triphasé producteur", "\x02" + S("ADSC", "041876097412") + S("VTIC", "02") + S("DATE", "", "E250712132045") +
    S("NGTF", "      BASE       ") + S("LTARF", "      BASE       ") + S("EAST", "012345678") + S("EASF01", "012345678") +
    S("EASD01", "012345678") + S("EAIT", "002345678") + S("ERQ1", "000123456") + S("ERQ2", "000023456") + S("ERQ3", "000003456") + S("ERQ4", "000000456") +
    S("IRMS1", "004") + S("IRMS2", "002") + S("IRMS3", "006") + S("URMS1", "236") + S("URMS2", "235") + S("URMS3", "237") +
    S("PREF", "12") + S("PCOUP", "12") + S("SINSTS", "00240") + S("SINSTS1", "00080") + S("SINSTS2", "00060") + S("SINSTS3", "00100") +
    S("SMAXSN", "07420", "E250712081040") + S("SMAXSN1", "02420", "E250712081040") + S("SMAXSN2", "02100", "E250712081040") + S("SMAXSN3", "02900", "E250712081040") +
    S("SMAXSN-1", "08210", "E250711193522") + S("SMAXSN1-1", "02810", "E250711193522") + S("SMAXSN2-1", "02400", "E250711193522") + S("SMAXSN3-1", "03000", "E250711193522") +
    S("SINSTI", "02150") + S("SMAXIN", "05820", "E250712125000") + S("SMAXIN-1", "06010", "E250711131500") +
    S("CCASN", "00230", "E250712130000") + S("CCASN-1", "00310", "E250712123000") + S("CCAIN", "02080", "E250712130000") + S("CCAIN-1", "01950", "E250712123000") +
    S("UMOY1", "235", "E250712130000") + S("UMOY2", "234", "E250712130000") + S("UMOY3", "236", "E250712130000") +
    S("STGE", "00D80300") + S("MSG1", "PAS DE          MESSAGE         ") + S("PRM", "21454992660198") + S("RELAIS", "001") +
    S("NTARF", "01") + S("NJOURF", "00") + S("NJOURF+1", "00") +
    S("PJOURF+1", "00004001 NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE NONUTILE") + "\x03", ""});
  return v;
}
}  // namespace ex
