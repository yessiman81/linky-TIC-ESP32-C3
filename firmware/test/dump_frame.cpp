#include <cstdio>
#include <string>
#include "tic_parser.h"
using namespace tic;
static std::string stdLine(const std::string &l, const std::string &v, const std::string &h = "") {
  std::string b = l + "\t" + (h.empty() ? "" : h + "\t") + v + "\t";
  return "\n" + b + Parser::checksum(b.c_str(), b.size()) + "\r"; }
int main(){ std::string s="\x02";
  s += stdLine("ADSC","041876097412"); s += stdLine("VTIC","02"); s += stdLine("DATE","","H081225223518");
  s += stdLine("NGTF","     HEURE CREUSE"); s += stdLine("LTARF","  HEURE  PLEINE"); s += stdLine("EAST","008016154");
  s += stdLine("EASF01","003906942"); s += stdLine("EASF02","004109212"); s += stdLine("IRMS1","005");
  s += stdLine("URMS1","232"); s += stdLine("PREF","09"); s += stdLine("PCOUP","09"); s += stdLine("SINSTS","01107");
  s += stdLine("SMAXSN","05238","E081225081040"); s += stdLine("CCASN","00862","H081225223000");
  s += stdLine("STGE","003A0001"); s += stdLine("NTARF","02"); s += "\x03";
  fwrite(s.data(),1,s.size(),stdout); }
