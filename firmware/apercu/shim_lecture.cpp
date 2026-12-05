// Rendu sur PC de /donnees.json et de la page « Lecture » : le code est extrait du firmware.
#include <string>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include "tic_parser.h"
#include "softrx.h"
#define FW_VERSION "2.2.0-c3"
struct String : std::string {
  String(unsigned long v) : std::string(std::to_string(v)) {}
  String(char c) : std::string(1, c) {}
  String() {}
  String(const char *s) : std::string(s) {}
  String(const std::string &s) : std::string(s) {}
  String(long v) : std::string(std::to_string(v)) {}
  String(int v) : std::string(std::to_string(v)) {}
  String(unsigned v) : std::string(std::to_string(v)) {}
  String(float v, int d) { char b[32]; snprintf(b, sizeof b, "%.*f", d, v); assign(b); }
  String &operator+=(const char *s) { append(s); return *this; }
  String &operator+=(const String &s) { append(s); return *this; }
  String &operator+=(char c) { push_back(c); return *this; }
  String &operator+=(long v) { append(std::to_string(v)); return *this; }
  String &operator+=(int v) { append(std::to_string(v)); return *this; }
  String &operator+=(unsigned v) { append(std::to_string(v)); return *this; }
  void reserve(size_t n) { std::string::reserve(n); }
  void setCharAt(size_t i, char c) { (*this)[i] = c; }
  void remove(size_t i) { erase(i); }
  void toLowerCase() { for (auto &c : *this) c = (char)tolower((unsigned char)c); }
};
String operator+(const String &a, const char *b) { return String(std::string(a) + b); }
String operator+(const String &a, const String &b) { return String(std::string(a) + std::string(b)); }
#define F(x) (x)
String operator+(const char *a, const String &b) { return String(std::string(a) + std::string(b)); }
struct { void sendHeader(const char*, const char*) {} void send(int, const char*, const String&) {} } web;
uint32_t now_ms = 0;
uint32_t millis() { return now_ms; }
struct { int RSSI() { return -67; } } WiFi;
struct { uint16_t cycles = 0; } rtc;
bool surUSB = true, diagSrx = true;
tic::Parser parser; tic::Data data; srx::Decoder srxDec; uint32_t tTrameMs = 0;
float vcap = 4.97f; float measureVoltage() { return vcap; }
#include "lecture_extraite.inc"

#include "frames_exemples.h"
int main(int argc, char **argv) {
  std::string quoi = argc > 1 ? argv[1] : "";
  for (auto &x : ex::tous()) {
    if (quoi != x.id) continue;
    for (unsigned char c : x.trame) parser.feed(c);
    data = parser.last; apprendreNomPoste(data);
    if (quoi == "std_hc") {   // noms appris au fil des trames : HC pendant la nuit (index 1)
      tic::Data nuit = data; nuit.ntarf = 1; strcpy(nuit.ptec, "HEURES CREUSES"); apprendreNomPoste(nuit);
    }
    if (!x.courte.empty()) for (unsigned char c : x.courte) parser.feed(c);
    data = parser.last;
    diagSrx = data.mode == tic::MODE_STANDARD;
  }
  srxDec.st.retard = 33; srxDec.st.score = 998;
  rtc.cycles = 1342; now_ms = 7398000; tTrameMs = now_ms - 2000;
  String j = argc > 2 ? jsonDonnees() : donneesJson();
  fwrite(j.data(), 1, j.size(), stdout);
}
