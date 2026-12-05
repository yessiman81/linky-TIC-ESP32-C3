// Rendu sur PC de la page web du module : le code de pageRacine() est extrait tel quel du firmware.
#include <string>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include "tic_parser.h"
#include "softrx.h"
struct String : std::string {
  String() {}
  String(const char *s) : std::string(s) {}
  String(const std::string &s) : std::string(s) {}
  String(float v, int d) { char b[32]; snprintf(b, sizeof b, "%.*f", d, v); assign(b); }
  String &operator+=(const char *s) { append(s); return *this; }
  String &operator+=(const String &s) { append(s); return *this; }
  String &operator+=(char c) { push_back(c); return *this; }
  String &operator+=(long v) { append(std::to_string(v)); return *this; }
  String &operator+=(int v) { append(std::to_string(v)); return *this; }
  String &operator+=(unsigned v) { append(std::to_string(v)); return *this; }
  String &operator+=(unsigned char v) { append(std::to_string(v)); return *this; }
  String &operator+=(signed char v) { append(std::to_string(v)); return *this; }
  String &operator+=(unsigned short v) { append(std::to_string(v)); return *this; }
  String &operator+=(short v) { append(std::to_string(v)); return *this; }
};
#define F(x) (x)
struct IPAddress { uint32_t v; IPAddress(uint32_t x) : v(x) {}
  String toString() { char b[20]; snprintf(b, sizeof b, "%u.%u.%u.%u", v & 255, (v >> 8) & 255, (v >> 16) & 255, v >> 24); return String(b); } };
struct { void send(int, const char *, const String &h) { fwrite(h.data(), 1, h.size(), stdout); } } web;
tic::Data data;
String reseauxVisibles;
float measureVoltage() { return 4.97f; }
#include "page_extraite.inc"
static uint32_t ip(int a, int b, int c, int d) { return a | (b << 8) | (c << 16) | ((uint32_t)d << 24); }
int main() {
  // Configuration d'exemple
  memset(&cfg, 0, sizeof cfg);
  strcpy(cfg.ssid, "MaBox-2.4G"); strcpy(cfg.mqttHost, "192.168.1.10"); cfg.mqttPort = 1883;
  strcpy(cfg.mqttUser, "mqtt"); strcpy(cfg.prefix, "winky/linky"); cfg.legacy = 1;
  cfg.staticIp = 1; cfg.ip = ip(192,168,1,50); cfg.gw = ip(192,168,1,1); cfg.mask = ip(255,255,255,0); cfg.dns = ip(192,168,1,1);
  cfg.ticMode = 0; cfg.pinTic = 20; cfg.pinAdc = 3; cfg.txDbm4 = 34; cfg.periode = 60; cfg.rapport = 3.128f;
  cfg.alimUsb = 1; cfg.periodeUsb = 5; cfg.periodeUsbMax = 120; cfg.softRx = 1; cfg.srxRetard = 0;
  // Trame standard d'exemple, passée dans le vrai décodeur
  tic::Parser p; FILE *f = fopen("../test/frame_std.bin", "rb"); int c;
  while ((c = fgetc(f)) != EOF) p.feed((uint8_t)c);
  fclose(f); data = p.last;
  reseauxVisibles = "<option value=\"MaBox-2.4G\"><option value=\"Voisin_WiFi\"><option value=\"FreeWifi_secure\">";
  pageRacine();
}
