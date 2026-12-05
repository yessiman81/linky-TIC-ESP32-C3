// =====================================================================
//  Linky TIC -> MQTT / Home Assistant — version LOLIN C3 Mini (ESP32-C3)
//
//  Carte : Wemos LOLIN C3 Mini v2.1 (ESP32-C3), alimentée par la TIC
//          via supercondensateur 5,5 V + coupure basse tension (UVLO).
//  Core  : arduino-esp32 3.x / 4.x — Carte « LOLIN C3 Mini »,
//          « USB CDC On Boot : Enabled ».
//  Lib   : PubSubClient (Nick O'Leary) >= 2.8
//
//  Différences avec la version ESP8266 :
//   - Plus besoin du cycle en 2 temps : sur ESP32 la radio ne démarre
//     que lorsque le programme lance le Wi-Fi, et au réveil de deep
//     sleep aucune calibration RF n'est refaite. On lit donc la TIC
//     radio coupée puis on allume le Wi-Fi dans le même réveil.
//   - Réveil par minuterie interne : plus de liaison D0-RST.
//   - TIC sur UART1, broche libre (RX = GPIO20 par défaut), USB natif
//     pour la programmation : plus de cavalier à retirer pour flasher.
//   - Puissance d'émission réduite par défaut (antenne céramique de la
//     C3 Mini) : 8,5 dBm, réglable.
//   - Configuration en NVS (Preferences) au lieu de l'EEPROM.
//
//  Accès à la page de configuration :
//   - automatiquement si aucune configuration ;
//   - appui sur BOOT dans les 3 s qui suivent un RESET / une mise sous
//     tension (la LED RGB s'allume en bleu pendant la fenêtre) ;
//   - bouton « Interface web » dans Home Assistant (page sur le réseau
//     local pendant 5 min, adresse publiée dans <prefix>/web).
// =====================================================================

#include <WiFi.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <esp_sleep.h>
#include "tic_parser.h"
#include "softrx.h"
#include "soc/gpio_reg.h"

#define FW_VERSION "2.2.0-c3"

// ----------------------------- Réglages ------------------------------
static const char     AP_PASSWORD[]          = "linkyconfig";  // AP + /update
static const uint8_t  PIN_TIC_RX_DEFAUT      = 20;   // broche « RX » de la C3 Mini
static const uint8_t  PIN_ADC_DEFAUT         = 3;    // J2-7 du PCB rév. 2 = broche « 3 » de la C3 Mini v2.1 (GPIO3, ADC1_CH3)
static const uint8_t  PIN_BOOT               = 9;    // bouton BOOT de la carte
static const float    RAPPORT_DEFAUT         = 3.128f; // 1 MΩ / 470 kΩ -> (1000+470)/470
static const float    SEUIL_DEMARRAGE_V      = 3.60f;   // 3V3 ≥ 3,1 V pendant les pics Wi-Fi (simulation)
static const float    SEUIL_BASSE_V          = 3.40f;
static const float    VCAP_ABSENTE_V         = 3.00f;   // sous l'arrêt UVLO (3,21 V min) : la C3 Mini tourne forcément sur l'USB
static const float    SEUIL_ARRET_WEB_V      = 3.40f;
static const uint32_t SOMMEIL_SANS_TIC_S     = 25;
static const uint32_t SOMMEIL_ECHEC_RESEAU_S = 30;
static const uint32_t TIMEOUT_TIC_HIST_MS    = 5000;
static const uint32_t TIMEOUT_TIC_STD_MS     = 3000;
static const uint32_t TIMEOUT_WIFI_RAPIDE_MS = 3000;
static const uint32_t TIMEOUT_WIFI_MS        = 10000;
static const uint8_t  MQTT_TENTATIVES        = 3;
static const uint32_t DUREE_WEB_MS           = 5UL * 60UL * 1000UL;
static const uint32_t FENETRE_BOOT_MS        = 3000;
// Mode « alimentation USB permanente » (rév. 2.1) : ESP toujours éveillé, envoi rapide
static const uint16_t PERIODE_USB_MIN_S      = 3;    // intervalle mini réglable (s)
static const uint16_t PERIODE_USB_MAX_S      = 120;  // intervalle maxi réglable (s)
static const float    SEUIL_REPLI_USB_V      = 4.30f;  // VCAP qui chute sous 4,3 V = l'USB ne fournit pas → repli
static const uint32_t REESSAI_USB_S          = 600;    // nouvel essai du mode USB toutes les 10 min après un repli
static const uint32_t TIC_PERDUE_MS          = 30000;

#define DBG(...) Serial.printf(__VA_ARGS__)   // USB CDC (rien si non branché)

// ----------------------- Configuration (NVS) -------------------------
static const uint32_t CFG_MAGIC = 0x4C4E4B13;  // "LNK" v3 (C3)
struct Config {
  uint32_t magic;
  char     ssid[33];
  char     pass[65];
  char     mqttHost[65];
  uint16_t mqttPort;
  char     mqttUser[33];
  char     mqttPass[65];
  char     prefix[49];
  uint8_t  ticMode;      // 0 = auto, 1 = historique, 2 = standard
  uint8_t  legacy;       // publie aussi les anciens topics winky/linky/...
  uint8_t  staticIp;
  uint8_t  pinTic;       // GPIO de réception TIC
  uint8_t  pinAdc;       // GPIO de mesure du rail (ADC1 : 0..4)
  uint8_t  ticInvert;    // 1 = signal TIC inversé (montage sans BS170)
  int8_t   txDbm4;       // puissance Wi-Fi en quarts de dBm (34 = 8,5 dBm)
  uint16_t periode;      // secondes entre 2 envois
  uint32_t ip, gw, mask, dns;
  float    rapport;      // rapport du pont diviseur
  // Stockés à part dans la NVS (clés « usb », « pusb ») pour garder la config existante
  uint8_t  alimUsb;      // 1 = alimentation USB permanente : envoi à chaque changement
  uint16_t periodeUsb;   // intervalle minimum entre deux envois (s)
  uint16_t periodeUsbMax;// envoi forcé au moins toutes les ... s, même sans changement
  uint8_t  softRx;       // 1 = récepteur logiciel autocalibré en mode standard (clé « srx »)
  uint8_t  srxRetard;    // 0 = calibration automatique, 1..80 = retard imposé en µs (clé « srxk »)
} cfg;
uint16_t periodeEff = 60;  // période réellement utilisée (cycles ou mode USB)

// ------------------ État conservé pendant le deep sleep --------------
struct Rtc {
  uint32_t magic;
  uint8_t  ticMode;
  uint8_t  ticFails;
  uint8_t  netFails;
  uint8_t  wifiChannel;
  uint8_t  bssid[6];
  uint16_t cycles;
  uint32_t discoveryHash;
  float    vDebut;
  uint16_t usbRepli;   // 0 = essayer le mode USB ; sinon réveils comptés depuis le repli
  int16_t  srxRetard;  // dernier retard calibré (µs), repris au réveil
};
static const uint32_t RTC_MAGIC = 0x52544335;
RTC_DATA_ATTR Rtc rtc;

// ------------------------------- Globals -----------------------------
HardwareSerial TicSerial(1);
WiFiClient espClient;
PubSubClient mqtt(espClient);
WebServer web(80);
HTTPUpdateServer updater;
DNSServer dns;
Preferences prefs;
tic::Parser parser;
tic::Data data;          // dernière trame valide (ce réveil)
bool cfgOk = false;
String cmdRecue;
String deviceId;
String reseauxVisibles;

// ------------------------------- Outils ------------------------------
void cfgDefaults() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.mqttPort = 1883;
  strcpy(cfg.prefix, "winky/linky");   // compatible avec les YAML d'origine
  cfg.legacy = 1;
  cfg.periode = 60;
  cfg.rapport = RAPPORT_DEFAUT;
  cfg.pinTic = PIN_TIC_RX_DEFAUT;
  cfg.pinAdc = PIN_ADC_DEFAUT;
  cfg.txDbm4 = 34;
  cfg.alimUsb = 0;
  cfg.periodeUsb = 5;
  cfg.periodeUsbMax = 120;
  cfg.softRx = 1;
  cfg.srxRetard = 0;
}

bool cfgLoad() {
  prefs.begin("linky", true);
  const size_t base = offsetof(Config, alimUsb);
  size_t n = prefs.getBytes("cfg", &cfg, base);
  uint8_t usb = prefs.getUChar("usb", 0);
  uint16_t pusb = prefs.getUShort("pusb", 5);
  uint16_t pmax = prefs.getUShort("pmax", 120);
  uint8_t srx = prefs.getUChar("srx", 1);
  uint8_t srxk = prefs.getUChar("srxk", 0);
  prefs.end();
  bool ok = (n == base) && cfg.magic == CFG_MAGIC;
  if (!ok) cfgDefaults();
  else {
    cfg.alimUsb = usb;
    cfg.periodeUsb = constrain(pusb, PERIODE_USB_MIN_S, PERIODE_USB_MAX_S);
    cfg.periodeUsbMax = constrain(pmax, cfg.periodeUsb, PERIODE_USB_MAX_S);
    cfg.softRx = srx;
    cfg.srxRetard = min<uint8_t>(srxk, srx::SKEW_MAX);
  }
  return ok && cfg.ssid[0] && cfg.mqttHost[0];
}

void cfgSave() {
  cfg.magic = CFG_MAGIC;
  prefs.begin("linky", false);
  prefs.putBytes("cfg", &cfg, offsetof(Config, alimUsb));
  prefs.putUChar("usb", cfg.alimUsb);
  prefs.putUShort("pusb", cfg.periodeUsb);
  prefs.putUShort("pmax", cfg.periodeUsbMax);
  prefs.putUChar("srx", cfg.softRx);
  prefs.putUChar("srxk", cfg.srxRetard);
  prefs.end();
}

float measureVoltage() {
  uint32_t mv = 0;
  for (uint8_t i = 0; i < 4; i++) mv += analogReadMilliVolts(cfg.pinAdc);
  return (mv / 4.0f) / 1000.0f * cfg.rapport;
}

[[noreturn]] void dormir(uint32_t secondes) {
  DBG("dodo %lus\n", (unsigned long)secondes);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)secondes * 1000000ULL);
  esp_deep_sleep_start();
}

[[noreturn]] void dormirTensionBasse(float v) {
  long mv = (long)(v * 1000);
  long ms = map(mv, (long)(SEUIL_BASSE_V * 1000), (long)(SEUIL_DEMARRAGE_V * 1000), 180000L, 15000L);
  ms = constrain(ms, 15000L, 180000L);
  dormir(ms / 1000);
}

void led(uint8_t r, uint8_t g, uint8_t b) {
#ifdef RGB_BUILTIN
  rgbLedWrite(RGB_BUILTIN, r, g, b);
#else
  (void)r; (void)g; (void)b;
#endif
}

// ------------------------------ Lecture TIC --------------------------
volatile bool erreurUart = false;
void onErreurUart(hardwareSerial_error_t e) { if (e == UART_PARITY_ERROR || e == UART_FRAME_ERROR) erreurUart = true; }

// ---------------- Réception TIC : UART matériel ou récepteur logiciel ----------------
// Mode historique (1200 bauds) : UART. Mode standard (9600 bauds) : récepteur logiciel autocalibré
// (softrx.h) si cfg.softRx, sinon UART. Les fronts sont horodatés sous interruption.
static const uint16_t SRX_ANNEAU = 2048;               // ≈ 0,2 s de fronts à 9600 bauds
static volatile uint32_t srxTs[SRX_ANNEAU];
static volatile uint8_t  srxNiv[SRX_ANNEAU];
static volatile uint16_t srxTete = 0;
static volatile uint16_t srxQueue = 0;
static volatile uint32_t srxDebord = 0;
static volatile uint8_t  srxPin = 20, srxInv = 0;
srx::Decoder srxDec;
srx::Runner  srxRun;
bool srxActif = false;
bool diagSrx = false;                                  // le récepteur logiciel a servi (diagnostics)
bool ticTrame = false;                                 // une trame valide vient d'être terminée
uint32_t tTrameMs = 0;                                 // millis() de la dernière trame retenue (0 = aucune)
void apprendreNomPoste(const tic::Data &d);
void nouvelleTrame() { data = parser.last; apprendreNomPoste(data); tTrameMs = millis(); if (!tTrameMs) tTrameMs = 1; }
uint32_t ticLignesKo0 = 0;                             // compteur d'erreurs au début de la fenêtre

void IRAM_ATTR srxIsr() {
  uint16_t h = srxTete, n = (h + 1) & (SRX_ANNEAU - 1);
  if (n == srxQueue) { srxDebord = srxDebord + 1; return; }
  srxTs[h] = (uint32_t)esp_timer_get_time();
  srxNiv[h] = ((REG_READ(GPIO_IN_REG) >> srxPin) & 1) ^ srxInv;
  srxTete = n;
}

void srxSink(uint8_t c, bool pariteOk, void *) {
  if (!pariteOk) parser.parityError();
  if (parser.feed(c)) ticTrame = true;
}

void ticFermer() {
  if (srxActif) { detachInterrupt(digitalPinToInterrupt(cfg.pinTic)); srxActif = false; }
  else TicSerial.end();
}

void ticOuvrir(uint8_t mode) {
  ticFermer();
  parser.reset();
  ticTrame = false;
  erreurUart = false;
  ticLignesKo0 = parser.lignesKoTotal;
  const bool hist = (mode == tic::MODE_HISTORIQUE);
  if (!hist && cfg.softRx) {
    srxPin = cfg.pinTic; srxInv = cfg.ticInvert ? 1 : 0;
    srxDec.retardImpose = cfg.srxRetard ? cfg.srxRetard : -1;
    int16_t r0 = (rtc.srxRetard > 0 && rtc.srxRetard <= srx::SKEW_MAX) ? rtc.srxRetard : srx::SKEW_DEFAUT;
    srxDec.begin(srxSink, nullptr, r0);
    srxDec.st.debordements = 0;
    srxRun.dec = &srxDec; srxRun.reset();
    srxQueue = srxTete;
    pinMode(cfg.pinTic, INPUT);
    attachInterrupt(digitalPinToInterrupt(cfg.pinTic), srxIsr, CHANGE);
    srxActif = true;
    diagSrx = true;
    return;
  }
  TicSerial.setRxBufferSize(2048);
  TicSerial.begin(hist ? 1200 : 9600, SERIAL_7E1, cfg.pinTic, -1, cfg.ticInvert != 0);
  TicSerial.onReceiveError(onErreurUart);
}

// Vide ce qui a été reçu dans le décodeur ; vrai si une trame valide s'est terminée
bool ticPomper() {
  ticTrame = false;
  if (srxActif) {
    while (srxQueue != srxTete && !ticTrame) {
      srxRun.front(srxTs[srxQueue], srxNiv[srxQueue]);
      srxQueue = (srxQueue + 1) & (SRX_ANNEAU - 1);
    }
    if (!ticTrame) srxRun.tic((uint32_t)esp_timer_get_time());
    srxDec.st.debordements = srxDebord;
    if (srxDec.st.retard > 0) rtc.srxRetard = srxDec.st.retard;
  } else {
    while (TicSerial.available() && !ticTrame) {
      if (erreurUart) { erreurUart = false; parser.parityError(); }
      if (parser.feed(TicSerial.read())) ticTrame = true;
    }
  }
  return ticTrame;
}

bool lireTicA(uint8_t mode) {
  ticOuvrir(mode);
  const uint32_t t0 = millis(), timeout = (mode == tic::MODE_HISTORIQUE) ? TIMEOUT_TIC_HIST_MS : TIMEOUT_TIC_STD_MS;
  bool ok = false;
  while (!ok && millis() - t0 < timeout) {
    ok = ticPomper() && parser.last.mode == mode;
    delay(1);
  }
  ticFermer();
  return ok;
}

uint8_t lireTic() {
  if (cfg.ticMode) return lireTicA(cfg.ticMode) ? cfg.ticMode : (uint8_t)tic::MODE_UNKNOWN;
  uint8_t premier = rtc.ticMode ? rtc.ticMode : (uint8_t)tic::MODE_HISTORIQUE;
  uint8_t second = (premier == tic::MODE_HISTORIQUE) ? tic::MODE_STANDARD : tic::MODE_HISTORIQUE;
  if (lireTicA(premier)) return premier;
  if (rtc.ticMode && rtc.ticFails < 2) return tic::MODE_UNKNOWN;
  return lireTicA(second) ? second : (uint8_t)tic::MODE_UNKNOWN;
}


// ======================= Page de lecture =========================
void pageRacine();
void pageSave();
extern bool surUSB;
// « / » : tableau des données du compteur, rafraîchi toutes les 3 s par /donnees.json.
// « /config » : page de configuration. En point d'accès sans configuration, « / » = configuration.
String jsonTxt(const char *v) {   // texte sans guillemets ni antislash
  String o;
  for (; *v; v++) {
    if (*v == '"' || *v == '\\' || (uint8_t)*v < 0x20) continue;
    if (*v == ' ' && (o.length() == 0 || o[o.length() - 1] == ' ')) continue;   // espaces en double
    o += *v;
  }
  if (o.length() && o[o.length() - 1] == ' ') o.remove(o.length() - 1);
  return o;
}

const char *nomPoste(const char *l) {
  static const char *const t[][2] = {
    {"BASE", "Base"}, {"HCHC", "Heures creuses"}, {"HCHP", "Heures pleines"},
    {"EJPHN", "EJP heures normales"}, {"EJPHPM", "EJP pointe mobile"},
    {"BBRHCJB", "Tempo bleu HC"}, {"BBRHPJB", "Tempo bleu HP"}, {"BBRHCJW", "Tempo blanc HC"},
    {"BBRHPJW", "Tempo blanc HP"}, {"BBRHCJR", "Tempo rouge HC"}, {"BBRHPJR", "Tempo rouge HP"}};
  for (auto &e : t) if (!strcmp(l, e[0])) return e[1];
  return nullptr;
}

// Codes du mode historique -> texte lisible (le mode standard envoie déjà du texte)
String texteOption(const char *o) {
  if (!strncmp(o, "BASE", 4)) return "Base";
  if (!strncmp(o, "HC", 2)) return "Heures creuses";
  if (!strncmp(o, "EJP", 3)) return "EJP";
  if (!strncmp(o, "BBR", 3)) return "Tempo";
  return jsonTxt(o);
}
String textePeriode(const char *p) {
  static const char *const t[][2] = {
    {"TH..", "Toutes heures"}, {"HC..", "Heures creuses"}, {"HP..", "Heures pleines"},
    {"HN..", "Heures normales"}, {"PM..", "Pointe mobile"},
    {"HCJB", "Heures creuses jour bleu"}, {"HPJB", "Heures pleines jour bleu"},
    {"HCJW", "Heures creuses jour blanc"}, {"HPJW", "Heures pleines jour blanc"},
    {"HCJR", "Heures creuses jour rouge"}, {"HPJR", "Heures pleines jour rouge"}};
  for (auto &e : t) if (!strcmp(p, e[0])) return e[1];
  return jsonTxt(p);
}

// Une ligne du tableau : [désignation, valeur, unité]
void ligne(String &j, const char *nom, const String &val, const char *unite = "") {
  j += F("[\""); j += nom; j += F("\",\""); j += val; j += F("\",\""); j += unite; j += F("\"],");
}
void ligneNum(String &j, const char *nom, long v, const char *unite = "") {
  if (v != tic::ABSENT) ligne(j, nom, String(v), unite);
}

// Noms des index fournisseur appris : quand NTARF = n, LTARF donne le nom de l'index n
RTC_DATA_ATTR char nomPosteAppris[tic::MAX_INDEX][17];
void apprendreNomPoste(const tic::Data &d) {
  if (d.mode == tic::MODE_STANDARD && d.ntarf >= 1 && d.ntarf <= tic::MAX_INDEX && d.ptec[0])
    strncpy(nomPosteAppris[d.ntarf - 1], jsonTxt(d.ptec).c_str(), 16);
}

// Horodate Linky « SAAMMJJhhmmss » (S = H hiver / E été, minuscule = horloge dégradée)
String texteDate(const char *h) {
  if (strlen(h) < 13) return jsonTxt(h);
  char b[80];
  const char sai = h[0];
  snprintf(b, sizeof b, "%.2s/%.2s/20%.2s %.2s:%.2s:%.2s (%s%s)", h + 5, h + 3, h + 1, h + 7, h + 9, h + 11,
           (sai == 'E' || sai == 'e') ? "heure d'été" : "heure d'hiver", (sai >= 'a') ? ", horloge dégradée" : "");
  return b;
}

// Profil PJOURF+1 / PPOINTE : blocs « HHMMSSSS » -> « 06:00 (4002) · 22:00 (4001) »
String texteProfil(const char *p) {
  String o;
  while (*p) {
    while (*p == ' ') p++;
    if (strlen(p) < 8) break;
    if (strncmp(p, "NONUTILE", 8)) {
      if (o.length()) o += F(" · ");
      char b[20]; snprintf(b, sizeof b, "%.2s:%.2s (%.4s)", p, p + 2, p + 4); o += b;
    }
    p += 8;
  }
  return o.length() ? o : String("aucun changement");
}

void section(String &j, const char *titre) { j += F("[\"#"); j += titre; j += F("\",\"\",\"\"],"); }

String donneesJson() {
  const tic::Data &d = data;
  const bool std_ = d.mode == tic::MODE_STANDARD;
  const bool tri = d.nbPhases == 3;
  const char *const ph[3] = {"1", "2", "3"};
  char n[80];
  String j;
  j.reserve(5200);
  j = F("{\"ok\":"); j += (d.papp != tic::ABSENT) ? F("true") : F("false");
  j += F(",\"age\":"); j += tTrameMs ? (long)((millis() - tTrameMs) / 1000) : -1L;
  j += F(",\"uptime\":"); j += (long)(millis() / 1000);
  j += F(",\"envois\":"); j += (long)rtc.cycles;
  j += F(",\"vcap\":"); j += String(measureVoltage(), 2);
  j += F(",\"alim\":\""); j += surUSB ? F("USB") : F("TIC (supercondensateur)");
  j += F("\",\"fw\":\"" FW_VERSION "\",\"resume\":[");
  // ---------- Résumé ----------
  ligne(j, "Identifiant compteur", jsonTxt(d.adco));
  if (d.prm[0]) ligne(j, "Point de livraison (PRM)", jsonTxt(d.prm));
  ligne(j, "Option tarifaire", std_ ? jsonTxt(d.optarif) : texteOption(d.optarif));
  ligne(j, "Période tarifaire en cours", std_ ? jsonTxt(d.ptec) : textePeriode(d.ptec));
  if (std_ && d.isousc != tic::ABSENT) ligne(j, "Puissance souscrite", String(d.isousc / 5), "kVA");
  else ligneNum(j, "Intensité souscrite", d.isousc, "A");
  ligne(j, "Branchement", tri ? "triphasé" : "monophasé");
  String m = d.papp == tic::ABSENT ? String("inconnu") : String(std_ ? "standard (9600 bauds)" : "historique (1200 bauds)");
  if (d.vtic != tic::ABSENT) { m += F(", version TIC "); m += d.vtic; }
  ligne(j, "Mode TIC", m);
  if (d.date[0]) ligne(j, "Date et heure du compteur", texteDate(d.date));
  j.setCharAt(j.length() - 1, ']');

  // ---------- Tableau ----------
  j += F(",\"lignes\":[");
  section(j, "Puissances");
  ligneNum(j, "Puissance apparente soutirée", d.papp, "VA");
  for (uint8_t p = 0; p < 3; p++) { snprintf(n, sizeof n, "Puissance apparente phase %s", ph[p]); ligneNum(j, n, d.sinstsPh[p], "VA"); }
  ligneNum(j, "Puissance active moyenne (dernier point de courbe)", d.ccasn, "W");
  ligneNum(j, "Puissance active moyenne (point précédent)", d.ccasnHier, "W");
  ligneNum(j, "Puissance max du jour", d.smaxsn, "VA");
  for (uint8_t p = 0; p < 3; p++) { snprintf(n, sizeof n, "Puissance max du jour phase %s", ph[p]); ligneNum(j, n, d.smaxsnPh[p], "VA"); }
  ligneNum(j, "Puissance max d'hier", d.smaxsnHier, "VA");
  for (uint8_t p = 0; p < 3; p++) { snprintf(n, sizeof n, "Puissance max d'hier phase %s", ph[p]); ligneNum(j, n, d.smaxsnPhHier[p], "VA"); }
  ligneNum(j, "Puissance max triphasée atteinte", d.pmax, "W");
  ligneNum(j, "Puissance de coupure", d.pcoup, "kVA");

  section(j, tri ? "Intensités et tensions par phase" : "Intensité et tension");
  for (uint8_t p = 0; p < 3; p++) {
    snprintf(n, sizeof n, tri ? "Intensité phase %s" : "Intensité instantanée", ph[p]); ligneNum(j, n, d.iinst[p], "A");
    snprintf(n, sizeof n, tri ? "Intensité max phase %s" : "Intensité max atteinte", ph[p]); ligneNum(j, n, d.imax[p], "A");
    snprintf(n, sizeof n, tri ? "Tension phase %s" : "Tension", ph[p]); ligneNum(j, n, d.urms[p], "V");
    snprintf(n, sizeof n, tri ? "Tension moyenne phase %s" : "Tension moyenne", ph[p]); ligneNum(j, n, d.umoy[p], "V");
  }
  ligneNum(j, "Dépassement de l'intensité souscrite (ADPS)", d.adps, "A");
  for (uint8_t p = 0; p < 3; p++) { snprintf(n, sizeof n, "Dépassement phase %s (ADIR)", ph[p]); ligneNum(j, n, d.adir[p], "A"); }
  if (d.ppot != tic::ABSENT) {
    String t;
    for (uint8_t p = 0; p < 3; p++) if (d.ppot & (2 << p)) { t += t.length() ? F(", ") : F("phase(s) absente(s) : "); t += ph[p]; }
    ligne(j, "Présence des phases (PPOT)", t.length() ? t : String("toutes présentes"));
  }

  section(j, "Index de consommation");
  long somme = 0; bool aSomme = false;
  for (uint8_t i = 0; i < tic::MAX_INDEX; i++) {
    if (d.index[i] == tic::ABSENT || !d.indexLabel[i][0]) continue;
    if (d.index[i] == 0 && i > 0 && !(std_ && d.ntarf == i + 1)) continue;
    const char *lisible = nomPoste(d.indexLabel[i]);
    if (lisible) snprintf(n, sizeof n, "Index %s", lisible);
    else if (!strncmp(d.indexLabel[i], "EASF", 4)) {
      if (nomPosteAppris[i][0]) snprintf(n, sizeof n, "Index fournisseur %.2s (%.16s)", d.indexLabel[i] + 4, nomPosteAppris[i]);
      else snprintf(n, sizeof n, "Index fournisseur %s", d.indexLabel[i] + 4);
    } else snprintf(n, sizeof n, "Index %s", d.indexLabel[i]);
    if (std_ && d.ntarf == i + 1) strncat(n, " - en cours", sizeof n - strlen(n) - 1);
    ligneNum(j, n, d.index[i], "Wh");
    somme += d.index[i]; aSomme = true;
  }
  if (d.east != tic::ABSENT) ligneNum(j, "Index total soutiré", d.east, "Wh");
  else if (aSomme) ligneNum(j, "Index total (somme des postes)", somme, "Wh");
  for (uint8_t i = 0; i < 4; i++) {
    if (d.easd[i] == tic::ABSENT || (d.easd[i] == 0 && i > 0)) continue;
    snprintf(n, sizeof n, "Index distributeur %02u", i + 1); ligneNum(j, n, d.easd[i], "Wh");
  }

  if (d.eait != tic::ABSENT || d.sinsti != tic::ABSENT || d.ccain != tic::ABSENT) {
    section(j, "Production (injection)");
    ligneNum(j, "Index total injecté", d.eait, "Wh");
    ligneNum(j, "Puissance apparente injectée", d.sinsti, "VA");
    ligneNum(j, "Puissance injectée max du jour", d.smaxin, "VA");
    ligneNum(j, "Puissance injectée max d'hier", d.smaxinHier, "VA");
    ligneNum(j, "Puissance active injectée (dernier point de courbe)", d.ccain, "W");
    ligneNum(j, "Puissance active injectée (point précédent)", d.ccainHier, "W");
  }
  if (d.erq[0] != tic::ABSENT) {
    section(j, "Énergie réactive");
    const char *q[4] = {"Q1", "Q2", "Q3", "Q4"};
    for (uint8_t i = 0; i < 4; i++) { snprintf(n, sizeof n, "Énergie réactive %s", q[i]); ligneNum(j, n, d.erq[i], "VArh"); }
  }

  section(j, "Tarif et calendrier");
  if (std_) ligneNum(j, "N° de l'index en cours", d.ntarf);
  if (d.couleurJour) ligne(j, "Couleur Tempo du jour", tic::couleurNom(d.couleurJour));
  if (d.couleurDemain) ligne(j, "Couleur Tempo demain", tic::couleurNom(d.couleurDemain));
  if (d.hhphc[0]) ligne(j, "Groupe horaire heures creuses (HHPHC)", jsonTxt(d.hhphc));
  ligneNum(j, "Préavis EJP", d.pejp, "min");
  ligneNum(j, "N° du jour calendrier fournisseur", d.njourf);
  ligneNum(j, "N° du jour calendrier de demain", d.njourfDemain);
  if (d.pjourfDemain[0]) ligne(j, "Changements de tarif demain", texteProfil(d.pjourfDemain));
  if (d.ppointe[0]) ligne(j, "Profil du prochain jour de pointe", texteProfil(d.ppointe));
  if (d.relais != tic::ABSENT) {
    String t;
    for (uint8_t r = 0; r < 8; r++) if (d.relais & (1 << r)) { if (t.length()) t += F(", "); t += r + 1; }
    ligne(j, "Relais fermés", t.length() ? t : String("aucun"));
  }

  if (d.stgeOk) {
    section(j, "État du compteur (registre de statuts)");
    const uint32_t g = d.stge;
    static const char *const coupure[] = {"fermé", "ouvert sur surpuissance", "ouvert sur surtension", "ouvert sur délestage",
                                          "ouvert sur ordre CPL ou Euridis", "ouvert sur surchauffe (I > Imax)",
                                          "ouvert sur surchauffe (I < Imax)", "inconnu"};
    static const char *const euridis[] = {"désactivée", "activée sans sécurité", "inconnu", "activée avec sécurité"};
    static const char *const cpl[] = {"New / Unlock", "New / Lock", "Registered", "inconnu"};
    static const char *const pm[] = {"aucun", "PM1", "PM2", "PM3"};
    ligne(j, "Contact sec", (g & 1) ? "ouvert" : "fermé");
    ligne(j, "Organe de coupure", coupure[(g >> 1) & 7]);
    ligne(j, "Cache-bornes distributeur", (g >> 4) & 1 ? "ouvert" : "fermé");
    ligne(j, "Surtension sur une phase", (g >> 6) & 1 ? "oui" : "non");
    ligne(j, "Dépassement de la puissance de référence", (g >> 7) & 1 ? "oui" : "non");
    ligne(j, "Fonctionnement", (g >> 8) & 1 ? "producteur" : "consommateur");
    ligne(j, "Sens de l'énergie active", (g >> 9) & 1 ? "négative (injection)" : "positive (soutirage)");
    ligne(j, "Index fournisseur en cours (statut)", String((long)((g >> 10) & 0xF) + 1));
    ligne(j, "Index distributeur en cours (statut)", String((long)((g >> 14) & 0x3) + 1));
    ligne(j, "Horloge", (g >> 16) & 1 ? "dégradée" : "correcte");
    ligne(j, "Liaison Euridis", euridis[(g >> 19) & 3]);
    ligne(j, "Statut CPL", cpl[(g >> 21) & 3]);
    ligne(j, "Synchronisation CPL", (g >> 23) & 1 ? "synchronisé" : "non synchronisé");
    ligne(j, "Préavis pointe mobile", pm[(g >> 28) & 3]);
    ligne(j, "Pointe mobile en cours", pm[(g >> 30) & 3]);
    char hx[12]; snprintf(hx, sizeof hx, "%08lX", (unsigned long)g);
    ligne(j, "Registre brut (STGE)", hx);
  }
  if (d.msg1[0] || d.msg2[0]) {
    section(j, "Messages");
    if (d.msg1[0]) ligne(j, "Message court", jsonTxt(d.msg1));
    if (d.msg2[0]) ligne(j, "Message ultra-court", jsonTxt(d.msg2));
  }
  if (d.nbAutres) {
    section(j, "Autres étiquettes reçues");
    for (uint8_t i = 0; i < d.nbAutres; i++) {
      const char *l = d.autreLbl[i];
      if (!strncmp(l, "DPM", 3) && l[3]) snprintf(n, sizeof n, "Début de pointe mobile %s (DPM%s)", l + 3, l + 3);
      else if (!strncmp(l, "FPM", 3) && l[3]) snprintf(n, sizeof n, "Fin de pointe mobile %s (FPM%s)", l + 3, l + 3);
      else if (!strcmp(l, "MOTDETAT")) snprintf(n, sizeof n, "Mot d'état (réservé au distributeur)");
      else snprintf(n, sizeof n, "%s", l);
      ligne(j, n, jsonTxt(d.autreVal[i]));
    }
  }
  j.setCharAt(j.length() - 1, ']');

  // ---------- Diagnostic ----------
  j += F(",\"diag\":[");
  ligne(j, "Alimentation du module", String(measureVoltage(), 2), "V");
  ligne(j, "Signal Wi-Fi", String(WiFi.RSSI()), "dBm");
  ligne(j, "Lignes TIC correctes / rejetées", String(parser.lignesOkTotal) + " / " + String(parser.lignesKoTotal));
  if (parser.framesCourtes) ligne(j, "Trames courtes de dépassement reçues", String((long)parser.framesCourtes));
  if (diagSrx) {
    ligne(j, "Récepteur logiciel : retard mesuré", String(srxDec.st.retard), "µs");
    ligne(j, "Récepteur logiciel : qualité", String(srxDec.st.score / 10.0f, 1), "%");
  }
  j.setCharAt(j.length() - 1, ']');
  j += '}';
  return j;
}

void pageDonnees() {
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json; charset=utf-8", donneesJson());
}

static const char PAGE_LECTURE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang=fr><meta charset=utf-8>
<meta name=viewport content='width=device-width'><title>Linky - lecture</title><style>
body{font-family:system-ui,sans-serif;margin:0;background:#f4f5f7;color:#222}
nav{background:#fff;border-bottom:1px solid #ddd;padding:10px 16px;display:flex;gap:18px;align-items:center}
nav b{margin-right:auto}nav a{color:#333;text-decoration:none}nav a.on{font-weight:600;color:#0b5ed7}
main{max-width:860px;margin:16px auto;background:#fff;border:1px solid #ddd;border-radius:6px}
h1{font-size:1em;font-weight:500;margin:0;padding:10px 14px;background:#f8f9fa;border-bottom:1px solid #ddd}
section{padding:12px 14px}h2{font-size:1.1em;margin:4px 0 10px}
.res div{margin:3px 0}.res b{font-weight:600}
table{width:100%;border-collapse:collapse;margin-top:12px;table-layout:fixed}th:first-child{width:62%}th:last-child{width:60px}th{text-align:left;background:#f3f4f6;padding:8px}
td{padding:8px;border-top:1px solid #eee}td.v{font-variant-numeric:tabular-nums}td.u{color:#777;width:60px}
.etat{font-size:.85em;color:#555;margin-top:6px}tr.s td{background:#eef2f7;font-weight:600;color:#335;padding:6px 8px}.vieux{color:#b00}
</style><nav><b>Module Linky</b><a class=on href=/>Lecture</a><a href=/config>Configuration</a><a href=/update>Mise à jour</a></nav>
<main><h1>Module Linky (ESP32-C3) - données de téléinformation du compteur</h1><section>
<h2>Données lues sur le Linky</h2><div class=res id=res></div><div class=etat id=etat>Chargement...</div>
<table><thead><tr><th>Désignation<th>Valeur<th></thead><tbody id=t></tbody></table>
<table><thead><tr><th>Diagnostic<th>Valeur<th></thead><tbody id=dg></tbody></table></section></main>
<script>
function h(s){return String(s).replace(/[&<>]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;'}[c]))}
function nb(v){return /^-?(0|[1-9]\d{0,9})$/.test(v)?Number(v).toLocaleString('fr-FR'):/^-?\d+\.\d+$/.test(v)?v.replace('.',','):h(v)}
function duree(s){var j=Math.floor(s/86400);s%=86400;var p=n=>String(n).padStart(2,'0');
 return j+'j '+p(Math.floor(s/3600))+':'+p(Math.floor(s/60)%60)+':'+p(s%60)}
function lignes(id,l){document.getElementById(id).innerHTML=l.map(r=>r[0][0]=='#'?'<tr class=s><td colspan=3>'+h(r[0].slice(1)):'<tr><td>'+h(r[0])+'<td class=v>'+nb(r[1])+'<td class=u>'+h(r[2])).join('')}
function maj(){fetch('/donnees.json',{cache:'no-store'}).then(r=>r.json()).then(d=>{
 document.getElementById('res').innerHTML=d.resume.map(r=>'<div><b>'+h(r[0])+' :</b> '+h(r[1])+(r[2]?' '+h(r[2]):'')+'</div>').join('')
  +'<div><b>Alimentation :</b> '+h(d.alim)+'</div><div><b>Temps de fonctionnement :</b> '+duree(d.uptime)+'</div>';
 lignes('t',d.lignes);lignes('dg',d.diag);
 var e=document.getElementById('etat');
 e.textContent=d.age<0?'Aucune trame reçue pour l\'instant.':'Dernière trame il y a '+d.age+' s - firmware '+d.fw+' - mise à jour toutes les 3 s';
 e.className='etat'+(d.age<0||d.age>30?' vieux':'')}).catch(()=>{document.getElementById('etat').textContent='Module injoignable, nouvel essai...';
 document.getElementById('etat').className='etat vieux'})}
maj();setInterval(maj,3000);
</script></html>)HTML";

void pageLecture() { web.send_P(200, "text/html; charset=utf-8", PAGE_LECTURE); }

// Routes communes (portail et mode USB)
void routesWeb(bool apSansConfig) {
  updater.setup(&web, "/update", "admin", AP_PASSWORD);
  if (apSansConfig) web.on("/", HTTP_GET, pageRacine);
  else web.on("/", HTTP_GET, pageLecture);
  web.on("/lecture", HTTP_GET, pageLecture);
  web.on("/config", HTTP_GET, pageRacine);
  web.on("/donnees.json", HTTP_GET, pageDonnees);
  web.on("/save", HTTP_POST, pageSave);
  web.onNotFound([]() {
    web.sendHeader("Location", "/", true);
    web.send(302, "text/plain", "");
  });
  web.begin();
}

// =========================== Page web ================================
String esc(const char *s) {
  String o;
  for (; *s; s++) {
    if (*s == '<') o += F("&lt;");
    else if (*s == '>') o += F("&gt;");
    else if (*s == '"') o += F("&quot;");
    else if (*s == '&') o += F("&amp;");
    else o += *s;
  }
  return o;
}

String ipStr(uint32_t ip) { return ip ? IPAddress(ip).toString() : String(); }

void champNum(String &h, const char *label, const char *nom, long val, long mn, long mx) {
  h += F("<label>"); h += label; h += F("</label><input name="); h += nom;
  h += F(" type=number min="); h += mn; h += F(" max="); h += mx; h += F(" value="); h += val; h += '>';
}

void pageRacine() {
  String h;
  h.reserve(5000);
  h += F("<!DOCTYPE html><html lang=fr><meta charset=utf-8><meta name=viewport content='width=device-width'>"
         "<title>Module Linky</title><style>body{font-family:sans-serif;max-width:480px;margin:auto;padding:12px}"
         "label{display:block;margin-top:10px;font-weight:600}input,select{width:100%;padding:6px;box-sizing:border-box}"
         "fieldset{margin-top:14px;border:1px solid #ccc;border-radius:6px}button{margin-top:16px;padding:10px;width:100%}"
         ".i{background:#f3f3f3;padding:8px;border-radius:6px;font-size:.9em}</style>");
  h += F("<p><a href=/>&larr; Lecture des données</a></p><h2>Module Linky (C3) - configuration</h2><div class=i>Firmware " FW_VERSION "<br>Alimentation : ");
  h += String(measureVoltage(), 2);
  h += F(" V<br>Dernière trame : ");
  if (data.papp != tic::ABSENT) {
    h += data.mode == tic::MODE_STANDARD ? F("standard") : F("historique");
    h += F(", compteur "); h += esc(data.adco);
    h += F(", "); h += data.papp; h += F(" VA, option "); h += esc(data.optarif);
  } else {
    h += F("aucune");
  }
  h += F("</div><form method=post action=/save>");

  h += F("<fieldset><legend>Wi-Fi</legend><label>Réseau</label><input name=ssid list=r value=\"");
  h += esc(cfg.ssid);
  h += F("\"><datalist id=r>"); h += reseauxVisibles;
  h += F("</datalist><label>Mot de passe (vide = inchangé)</label><input name=pass type=password>"
         "<label><input type=checkbox name=sip style=width:auto");
  if (cfg.staticIp) h += F(" checked");
  h += F("> IP fixe (connexion plus rapide)</label><label>IP / passerelle / masque / DNS</label><input name=ip placeholder=192.168.1.50 value=\"");
  h += ipStr(cfg.ip);
  h += F("\"><input name=gw placeholder=192.168.1.1 value=\""); h += ipStr(cfg.gw);
  h += F("\"><input name=mask placeholder=255.255.255.0 value=\""); h += ipStr(cfg.mask);
  h += F("\"><input name=dns placeholder=192.168.1.1 value=\""); h += ipStr(cfg.dns);
  h += F("\">");
  champNum(h, "Puissance d'émission (quarts de dBm : 34 = 8,5 dBm, 44 = 11 dBm)", "tx", cfg.txDbm4, 8, 78);
  h += F("</fieldset>");

  h += F("<fieldset><legend>MQTT</legend><label>Serveur</label><input name=mh value=\"");
  h += esc(cfg.mqttHost);
  h += F("\">");
  champNum(h, "Port", "mp", cfg.mqttPort, 1, 65535);
  h += F("<label>Utilisateur</label><input name=mu value=\""); h += esc(cfg.mqttUser);
  h += F("\"><label>Mot de passe (vide = inchangé)</label><input name=mw type=password>"
         "<label>Préfixe des topics</label><input name=pf value=\"");
  h += esc(cfg.prefix);
  h += F("\"><label><input type=checkbox name=lg style=width:auto");
  if (cfg.legacy) h += F(" checked");
  h += F("> Publier aussi les anciens topics (YAML d'origine)</label></fieldset>");

  h += F("<fieldset><legend>Compteur et matériel</legend><label>Mode TIC</label><select name=tm>");
  const char *modes[] = {"Automatique (détection)", "Historique (1200 bauds)", "Standard (9600 bauds)"};
  for (uint8_t i = 0; i < 3; i++) {
    h += F("<option value="); h += i;
    if (cfg.ticMode == i) h += F(" selected");
    h += '>'; h += modes[i]; h += F("</option>");
  }
  h += F("</select>");
  champNum(h, "Période d'envoi sur la TIC seule (s, 20 à 3600)", "pe", cfg.periode, 20, 3600);
  h += F("<label><input type=checkbox name=us style=width:auto");
  if (cfg.alimUsb) h += F(" checked");
  h += F("> Alimentation USB 5 V permanente : envoi à chaque changement (repli automatique sur la TIC si l'USB manque)</label>");
  champNum(h, "Sur USB : intervalle minimum entre deux envois (s, 3 à 120)", "pu", cfg.periodeUsb, PERIODE_USB_MIN_S, PERIODE_USB_MAX_S);
  champNum(h, "Sur USB : envoi forcé au moins toutes les (s, 5 à 120)", "px", cfg.periodeUsbMax, 5, PERIODE_USB_MAX_S);
  h += F("<label><input type=checkbox name=sr style=width:auto");
  if (cfg.softRx) h += F(" checked");
  h += F("> Mode standard : récepteur logiciel autocalibré (recommandé, corrige le retard de l'optocoupleur)</label>");
  champNum(h, "Retard imposé au récepteur logiciel (µs, 0 = automatique)", "sk", cfg.srxRetard, 0, srx::SKEW_MAX);
  champNum(h, "GPIO réception TIC", "pt", cfg.pinTic, 0, 21);
  h += F("<label><input type=checkbox name=ti style=width:auto");
  if (cfg.ticInvert) h += F(" checked");
  h += F("> Signal TIC inversé (montage sans transistor Q1)</label>");
  champNum(h, "GPIO mesure tension (ADC 0 à 4)", "pa", cfg.pinAdc, 0, 4);
  h += F("<label>Rapport du pont diviseur</label><input name=ra value=");
  h += String(cfg.rapport, 3);
  h += F("></fieldset><button>Enregistrer et redémarrer</button></form>"
         "<p><a href=/update>Mettre à jour le firmware</a></p></html>");
  web.send(200, "text/html; charset=utf-8", h);
}

void copierArg(const char *nom, char *dst, size_t n, bool videInchange = false) {
  if (!web.hasArg(nom)) return;
  String v = web.arg(nom);
  v.trim();
  if (videInchange && v.length() == 0) return;
  strncpy(dst, v.c_str(), n - 1);
  dst[n - 1] = 0;
}

uint32_t argIp(const char *nom) {
  IPAddress ip;
  return (web.hasArg(nom) && ip.fromString(web.arg(nom))) ? (uint32_t)ip : 0;
}

void pageSave() {
  uint8_t ancienMode = cfg.ticMode;
  copierArg("ssid", cfg.ssid, sizeof(cfg.ssid));
  copierArg("pass", cfg.pass, sizeof(cfg.pass), true);
  copierArg("mh", cfg.mqttHost, sizeof(cfg.mqttHost));
  copierArg("mu", cfg.mqttUser, sizeof(cfg.mqttUser));
  copierArg("mw", cfg.mqttPass, sizeof(cfg.mqttPass), true);
  copierArg("pf", cfg.prefix, sizeof(cfg.prefix));
  cfg.mqttPort = constrain(web.arg("mp").toInt(), 1, 65535);
  cfg.ticMode = constrain(web.arg("tm").toInt(), 0, 2);
  cfg.periode = constrain(web.arg("pe").toInt(), 20, 3600);
  cfg.alimUsb = web.hasArg("us");
  cfg.softRx = web.hasArg("sr");
  if (web.hasArg("sk")) cfg.srxRetard = constrain(web.arg("sk").toInt(), 0, srx::SKEW_MAX);
  if (web.hasArg("pu")) cfg.periodeUsb = constrain(web.arg("pu").toInt(), PERIODE_USB_MIN_S, PERIODE_USB_MAX_S);
  if (web.hasArg("px")) cfg.periodeUsbMax = constrain(web.arg("px").toInt(), 5, PERIODE_USB_MAX_S);
  if (cfg.periodeUsbMax < cfg.periodeUsb) cfg.periodeUsbMax = cfg.periodeUsb;
  cfg.pinTic = constrain(web.arg("pt").toInt(), 0, 21);
  cfg.pinAdc = constrain(web.arg("pa").toInt(), 0, 4);
  cfg.txDbm4 = constrain(web.arg("tx").toInt(), 8, 78);
  float r = web.arg("ra").toFloat();
  if (r > 1.0f && r < 20.0f) cfg.rapport = r;
  cfg.legacy = web.hasArg("lg");
  cfg.ticInvert = web.hasArg("ti");
  cfg.staticIp = web.hasArg("sip");
  cfg.ip = argIp("ip"); cfg.gw = argIp("gw"); cfg.mask = argIp("mask"); cfg.dns = argIp("dns");
  if (!cfg.ip || !cfg.gw || !cfg.mask) cfg.staticIp = 0;
  size_t n = strlen(cfg.prefix);
  while (n && cfg.prefix[n - 1] == '/') cfg.prefix[--n] = 0;
  cfgSave();

  web.send(200, "text/html; charset=utf-8",
           "<meta charset=utf-8><h3>Configuration enregistrée.</h3>Le module redémarre.");
  delay(500);
  if (cfg.ticMode != ancienMode) rtc.ticMode = cfg.ticMode;
  rtc.wifiChannel = 0;
  rtc.discoveryHash = 0;
  rtc.netFails = 0;
  dormir(1);
}

extern bool surUSB;
bool alimExterne();

// Sert la page web. apMode = point d'accès, sinon sur le réseau local.
[[noreturn]] void servirWeb(bool apMode) {
  float v = measureVoltage();
  if (v < SEUIL_DEMARRAGE_V && !alimExterne()) dormirTensionBasse(v);   // USB conseillé pour configurer
  if (apMode) {
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n && i < 15; i++) {
      reseauxVisibles += F("<option value=\"");
      reseauxVisibles += esc(WiFi.SSID(i).c_str());
      reseauxVisibles += F("\">");
    }
    WiFi.scanDelete();
    String ap = "Linky-" + deviceId;
    WiFi.softAP(ap.c_str(), AP_PASSWORD);
    WiFi.setTxPower((wifi_power_t)cfg.txDbm4);
    dns.start(53, "*", WiFi.softAPIP());
    led(0, 0, 8);
  }
  routesWeb(apMode && !cfgOk);
  // Lecture du compteur pendant toute la fenêtre web : la page « Lecture » reste à jour
  uint8_t modeWeb = cfg.ticMode ? cfg.ticMode : (rtc.ticMode ? rtc.ticMode : (uint8_t)tic::MODE_HISTORIQUE);
  ticOuvrir(modeWeb);
  uint32_t tTicWeb = millis();

  const uint32_t t0 = millis();
  uint32_t tV = 0;
  while (millis() - t0 < DUREE_WEB_MS) {
    if (apMode) dns.processNextRequest();
    web.handleClient();
    while (ticPomper()) if (parser.last.mode == modeWeb) { nouvelleTrame(); tTicWeb = millis(); }
    if (!cfg.ticMode && millis() - tTicWeb > TIC_PERDUE_MS) {   // mode auto : on essaie l'autre débit
      modeWeb = (modeWeb == tic::MODE_HISTORIQUE) ? tic::MODE_STANDARD : tic::MODE_HISTORIQUE;
      ticOuvrir(modeWeb); tTicWeb = millis();
    }
    if (millis() - tV > 5000) {
      tV = millis();
      if (!surUSB && measureVoltage() < SEUIL_ARRET_WEB_V) break;
    }
    delay(2);
  }
  web.stop();
  ticFermer();
  led(0, 0, 0);
  dormir(cfgOk ? 1 : 600);
}

// ============================ MQTT ===================================
String topic(const char *suffixe) { return String(cfg.prefix) + '/' + suffixe; }

void onMqtt(char *t, byte *payload, unsigned int len) {
  (void)t;
  cmdRecue = "";
  for (unsigned int i = 0; i < len && i < 32; i++) cmdRecue += (char)payload[i];
}

String lower(const char *s) { String o(s); o.toLowerCase(); return o; }
String nomIndex(uint8_t i) { return "idx_" + lower(data.indexLabel[i]); }

bool indexUtile(uint8_t i) {
  return data.index[i] != tic::ABSENT && data.indexLabel[i][0] && (data.index[i] > 0 || i == 0);
}

void jsonNum(String &j, const char *k, long v) {
  if (v == tic::ABSENT) return;
  j += '"'; j += k; j += F("\":"); j += v; j += ',';
}
void jsonStr(String &j, const char *k, const char *v) {
  if (!v[0]) return;
  j += '"'; j += k; j += F("\":\"");
  for (; *v; v++) if (*v != '"' && *v != '\\') j += *v;
  j += F("\",");
}

// Partie « données du compteur » du JSON d'état (sans tension ni RSSI) : sert aussi à détecter un changement
String jsonDonnees() {
  const tic::Data &d = data;
  String j;
  j.reserve(700);
  j = '{';
  jsonStr(j, "mode", d.mode == tic::MODE_STANDARD ? "standard" : "historique");
  jsonStr(j, "adco", d.adco);
  jsonStr(j, "optarif", d.optarif);
  jsonStr(j, "ptec", d.ptec);
  jsonNum(j, "papp", d.papp);
  jsonNum(j, "sinsti", d.sinsti);
  jsonNum(j, "isousc", d.isousc);
  jsonNum(j, "pcoup", d.pcoup);
  jsonNum(j, "adps", d.adps);
  jsonNum(j, "ntarf", d.ntarf);
  jsonNum(j, "smaxsn", d.smaxsn);
  jsonNum(j, "ccasn", d.ccasn);
  jsonNum(j, "east", d.east);
  jsonNum(j, "eait", d.eait);
  for (uint8_t p = 0; p < 3; p++) {
    char k[8];
    snprintf(k, sizeof(k), "iinst%u", p + 1); jsonNum(j, k, d.iinst[p]);
    snprintf(k, sizeof(k), "urms%u", p + 1);  jsonNum(j, k, d.urms[p]);
  }
  for (uint8_t i = 0; i < tic::MAX_INDEX; i++)
    if (indexUtile(i)) jsonNum(j, nomIndex(i).c_str(), d.index[i]);
  if (d.couleurJour) jsonStr(j, "couleur_jour", tic::couleurNom(d.couleurJour));
  if (d.couleurDemain) jsonStr(j, "couleur_demain", tic::couleurNom(d.couleurDemain));
  // Compléments (absents du JSON s'ils ne sont pas transmis). DATE est exclue : elle change à chaque
  // trame et déclencherait un envoi à chaque fois en mode USB.
  for (uint8_t p = 0; p < 3; p++) {
    char k[16];
    snprintf(k, sizeof(k), "sinsts%u", p + 1);       jsonNum(j, k, d.sinstsPh[p]);
    snprintf(k, sizeof(k), "smaxsn%u", p + 1);       jsonNum(j, k, d.smaxsnPh[p]);
    snprintf(k, sizeof(k), "smaxsn%u_hier", p + 1);  jsonNum(j, k, d.smaxsnPhHier[p]);
    snprintf(k, sizeof(k), "umoy%u", p + 1);         jsonNum(j, k, d.umoy[p]);
    snprintf(k, sizeof(k), "imax%u", p + 1);         jsonNum(j, k, d.imax[p]);
    snprintf(k, sizeof(k), "adir%u", p + 1);         jsonNum(j, k, d.adir[p]);
  }
  for (uint8_t i = 0; i < 4; i++) {
    char k[8];
    snprintf(k, sizeof(k), "easd%02u", i + 1); jsonNum(j, k, d.easd[i]);
    snprintf(k, sizeof(k), "erq%u", i + 1);    jsonNum(j, k, d.erq[i]);
  }
  jsonNum(j, "smaxsn_hier", d.smaxsnHier);
  jsonNum(j, "smaxin", d.smaxin);
  jsonNum(j, "smaxin_hier", d.smaxinHier);
  jsonNum(j, "ccasn_prec", d.ccasnHier);
  jsonNum(j, "ccain", d.ccain);
  jsonNum(j, "ccain_prec", d.ccainHier);
  jsonNum(j, "pmax", d.pmax);
  jsonNum(j, "ppot", d.ppot);
  jsonNum(j, "pejp", d.pejp);
  jsonNum(j, "relais", d.relais);
  jsonNum(j, "njourf", d.njourf);
  jsonNum(j, "njourf_demain", d.njourfDemain);
  jsonStr(j, "prm", d.prm);
  jsonStr(j, "hhphc", d.hhphc);
  jsonStr(j, "msg1", d.msg1);
  if (d.stgeOk) {
    char hx[12]; snprintf(hx, sizeof hx, "%08lX", (unsigned long)d.stge); jsonStr(j, "stge", hx);
    jsonNum(j, "organe_coupure", (d.stge >> 1) & 7);
    jsonNum(j, "depassement_pref", (d.stge >> 7) & 1);
  }
  return j;
}

// Diagnostics de réception, remis à zéro à chaque publication
uint32_t diagKo0 = 0, diagOk0 = 0;
void diagJson(String &j) {
  j += F("\"tic_err\":"); j += parser.lignesKoTotal - diagKo0;
  j += F(",\"tic_ok\":"); j += parser.lignesOkTotal - diagOk0; j += ',';
  diagKo0 = parser.lignesKoTotal; diagOk0 = parser.lignesOkTotal;
  if (diagSrx) {
    j += F("\"rx_retard\":"); j += srxDec.st.retard;
    j += F(",\"rx_score\":"); j += String(srxDec.st.score / 10.0f, 1);
    j += F(",\"rx_parite\":"); j += srxDec.st.parite; j += ',';
    srxDec.st.parite = 0;
  }
}

void publierEtat(float vFin) {
  String j = jsonDonnees();
  diagJson(j);
  j += F("\"vdebut\":"); j += String(rtc.vDebut, 2);
  j += F(",\"vfin\":");  j += String(vFin, 2);
  j += F(",\"rssi\":");  j += WiFi.RSSI();
  j += '}';
  mqtt.publish(topic("state").c_str(), j.c_str(), true);
}

void publierLegacy(float vFin) {
  const tic::Data &d = data;
  auto num = [&](const char *k, long v) {
    if (v != tic::ABSENT) mqtt.publish(topic(k).c_str(), String(v).c_str(), true);
  };
  auto str = [&](const char *k, const char *v) {
    if (v[0]) mqtt.publish(topic(k).c_str(), v, true);
  };
  mqtt.publish(topic("tension_debut").c_str(), String(rtc.vDebut, 2).c_str(), true);
  mqtt.publish(topic("tension_fin").c_str(), String(vFin, 2).c_str(), true);
  num("power", d.papp);
  num("iinst", d.iinst[0]);
  num("isousc", d.isousc);
  str("adco", d.adco);
  str("optarif", d.optarif);
  str("ptec", d.ptec);
  if (d.mode == tic::MODE_HISTORIQUE) {
    num("adps", d.adps == tic::ABSENT ? 0 : d.adps);
    for (uint8_t i = 0; i < tic::MAX_INDEX; i++)
      if (d.index[i] != tic::ABSENT) num(lower(d.indexLabel[i]).c_str(), d.index[i]);
  } else {
    bool base = strstr(d.optarif, "BASE") != nullptr;
    num(base ? "base" : "hchc", d.index[0]);
    if (!base) num("hchp", d.index[1]);
    if (d.isousc != tic::ABSENT && d.iinst[0] != tic::ABSENT)
      num("adps", d.iinst[0] > d.isousc ? d.iinst[0] : 0);
    num("urms1", d.urms[0]);
    num("east", d.east);
    num("smaxsn", d.smaxsn);
    num("ccasn", d.ccasn);
    num("pcoup", d.pcoup);
    num("ntarf", d.ntarf);
  }
}

// --------------------- Home Assistant MQTT Discovery -----------------
void decouverte(const String &cle, const String &nom, const char *unite, const char *classe,
                const char *etatClasse, bool diag) {
  String t = "homeassistant/sensor/linky_" + deviceId + "/" + cle + "/config";
  String p;
  p.reserve(600);
  p = F("{\"name\":\""); p += nom;
  p += F("\",\"uniq_id\":\"linky_"); p += deviceId + "_" + cle;
  p += F("\",\"stat_t\":\""); p += topic("state");
  p += F("\",\"val_tpl\":\"{{ value_json."); p += cle;
  p += F(" }}\",\"exp_aft\":"); p += (uint32_t)max<uint16_t>(periodeEff * 3, 30);
  if (unite) { p += F(",\"unit_of_meas\":\""); p += unite; p += '"'; }
  if (classe) { p += F(",\"dev_cla\":\""); p += classe; p += '"'; }
  if (etatClasse) { p += F(",\"stat_cla\":\""); p += etatClasse; p += '"'; }
  if (diag) p += F(",\"ent_cat\":\"diagnostic\"");
  p += F(",\"dev\":{\"ids\":[\"linky_"); p += deviceId;
  p += F("\"],\"name\":\"Linky\",\"mf\":\"DIY\",\"mdl\":\"Module TIC C3\",\"sw\":\"" FW_VERSION "\"}}");
  mqtt.publish(t.c_str(), p.c_str(), true);
}

void decouverteBouton(const char *cle, const char *nom, const char *payload) {
  String t = "homeassistant/button/linky_" + deviceId + "/" + cle + "/config";
  String p = F("{\"name\":\""); p += nom;
  p += F("\",\"uniq_id\":\"linky_"); p += deviceId + "_" + cle;
  p += F("\",\"cmd_t\":\""); p += topic("cmd");
  p += F("\",\"pl_prs\":\""); p += payload;
  p += F("\",\"ret\":true,\"ent_cat\":\"config\",\"dev\":{\"ids\":[\"linky_");
  p += deviceId;
  p += F("\"]}}");
  mqtt.publish(t.c_str(), p.c_str(), true);
}

uint32_t empreinteDecouverte() {
  const tic::Data &d = data;
  uint32_t h = 2166136261u;  // FNV-1a
  auto mix = [&](const void *p, size_t n) {
    const uint8_t *b = (const uint8_t *)p;
    while (n--) { h ^= *b++; h *= 16777619u; }
  };
  const long champs[] = {d.papp, d.sinsti, d.isousc, d.pcoup, d.east, d.eait, d.smaxsn, d.ccasn,
                         d.iinst[0], d.iinst[1], d.iinst[2], d.urms[0], d.urms[1], d.urms[2]};
  for (long c : champs) { uint8_t pr = c != tic::ABSENT; mix(&pr, 1); }
  const long plus[] = {d.sinstsPh[0], d.smaxsnPh[0], d.umoy[0], d.umoy[1], d.imax[0], d.imax[1], d.adir[0], d.easd[0], d.easd[1],
                       d.erq[0], d.smaxsnHier, d.smaxin, d.ccain, d.pmax, d.pejp, d.relais};
  for (long c : plus) { uint8_t pr = c != tic::ABSENT; mix(&pr, 1); }
  uint8_t tx = (d.prm[0] ? 1 : 0) | (d.msg1[0] ? 2 : 0) | (d.stgeOk ? 4 : 0); mix(&tx, 1);
  for (uint8_t i = 0; i < tic::MAX_INDEX; i++) {
    uint8_t u = indexUtile(i);
    mix(&u, 1);
    mix(d.indexLabel[i], sizeof(d.indexLabel[i]));
  }
  uint8_t c = d.couleurJour != 0;
  mix(&c, 1);
  mix(&d.mode, 1);
  mix(&periodeEff, sizeof(periodeEff));
  uint8_t ds = diagSrx; mix(&ds, 1);
  mix(cfg.prefix, strlen(cfg.prefix));
  return h;
}

void publierDecouverte() {
  const tic::Data &d = data;
  auto si = [&](long v, const char *cle, const String &nom, const char *u, const char *c, const char *s) {
    if (v != tic::ABSENT) decouverte(cle, nom, u, c, s, false);
  };
  si(d.papp, "papp", "Puissance apparente", "VA", "apparent_power", "measurement");
  si(d.sinsti, "sinsti", "Puissance injectée", "VA", "apparent_power", "measurement");
  si(d.isousc, "isousc", "Intensité souscrite", "A", "current", nullptr);
  si(d.pcoup, "pcoup", "Puissance de coupure", "kVA", "apparent_power", nullptr);
  si(d.ccasn, "ccasn", "Puissance active moyenne", "W", "power", "measurement");
  si(d.smaxsn, "smaxsn", "Puissance max du jour", "VA", "apparent_power", "measurement");
  si(d.east, "east", "Énergie soutirée totale", "Wh", "energy", "total_increasing");
  si(d.eait, "eait", "Énergie injectée totale", "Wh", "energy", "total_increasing");
  for (uint8_t p = 0; p < 3; p++) {
    char k[8];
    String suf = d.nbPhases == 3 ? String(" phase ") + (p + 1) : String();
    snprintf(k, sizeof(k), "iinst%u", p + 1);
    si(d.iinst[p], k, "Intensité" + suf, "A", "current", "measurement");
    snprintf(k, sizeof(k), "urms%u", p + 1);
    si(d.urms[p], k, "Tension" + suf, "V", "voltage", "measurement");
  }
  for (uint8_t i = 0; i < tic::MAX_INDEX; i++)
    if (indexUtile(i)) decouverte(nomIndex(i), String("Index ") + d.indexLabel[i], "Wh", "energy", "total_increasing", false);
  for (uint8_t p = 0; p < 3; p++) {
    char k[16];
    String suf = String(" phase ") + (p + 1);
    snprintf(k, sizeof(k), "sinsts%u", p + 1); si(d.sinstsPh[p], k, "Puissance apparente" + suf, "VA", "apparent_power", "measurement");
    snprintf(k, sizeof(k), "smaxsn%u", p + 1); si(d.smaxsnPh[p], k, "Puissance max du jour" + suf, "VA", "apparent_power", "measurement");
    snprintf(k, sizeof(k), "umoy%u", p + 1);   si(d.umoy[p], k, String("Tension moyenne") + (d.nbPhases == 3 ? suf : String()), "V", "voltage", "measurement");
    snprintf(k, sizeof(k), "imax%u", p + 1);   si(d.imax[p], k, String("Intensité max") + (d.nbPhases == 3 ? suf : String()), "A", "current", nullptr);
    snprintf(k, sizeof(k), "adir%u", p + 1);   si(d.adir[p], k, "Dépassement" + suf, "A", "current", "measurement");
  }
  for (uint8_t i = 0; i < 4; i++) {
    char k[8], nm[32];
    snprintf(k, sizeof(k), "easd%02u", i + 1); snprintf(nm, sizeof nm, "Index distributeur %02u", i + 1);
    if (d.easd[i] != tic::ABSENT && (d.easd[i] > 0 || i == 0)) decouverte(k, nm, "Wh", "energy", "total_increasing", false);
    snprintf(k, sizeof(k), "erq%u", i + 1); snprintf(nm, sizeof nm, "Énergie réactive Q%u", i + 1);
    si(d.erq[i], k, nm, "VArh", nullptr, "total_increasing");
  }
  si(d.smaxsnHier, "smaxsn_hier", "Puissance max d'hier", "VA", "apparent_power", nullptr);
  si(d.smaxin, "smaxin", "Puissance injectée max du jour", "VA", "apparent_power", "measurement");
  si(d.smaxinHier, "smaxin_hier", "Puissance injectée max d'hier", "VA", "apparent_power", nullptr);
  si(d.ccain, "ccain", "Puissance active injectée moyenne", "W", "power", "measurement");
  si(d.pmax, "pmax", "Puissance max triphasée", "W", "power", nullptr);
  si(d.pejp, "pejp", "Préavis EJP", "min", nullptr, nullptr);
  si(d.relais, "relais", "Relais (bits)", nullptr, nullptr, nullptr);
  if (d.prm[0]) decouverte("prm", "Point de livraison (PRM)", nullptr, nullptr, nullptr, true);
  if (d.msg1[0]) decouverte("msg1", "Message du fournisseur", nullptr, nullptr, nullptr, false);
  if (d.stgeOk) {
    decouverte("stge", "Registre de statuts", nullptr, nullptr, nullptr, true);
    decouverte("organe_coupure", "Organe de coupure (0 = fermé)", nullptr, nullptr, nullptr, true);
    decouverte("depassement_pref", "Dépassement de puissance", nullptr, nullptr, nullptr, false);
  }
  decouverte("ptec", "Période tarifaire", nullptr, nullptr, nullptr, false);
  decouverte("optarif", "Option tarifaire", nullptr, nullptr, nullptr, true);
  if (d.couleurJour) {
    decouverte("couleur_jour", "Couleur Tempo du jour", nullptr, nullptr, nullptr, false);
    decouverte("couleur_demain", "Couleur Tempo demain", nullptr, nullptr, nullptr, false);
  }
  decouverte("vdebut", "Tension alimentation", "V", "voltage", "measurement", true);
  decouverte("rssi", "Signal Wi-Fi", "dBm", "signal_strength", "measurement", true);
  decouverte("mode", "Mode TIC", nullptr, nullptr, nullptr, true);
  decouverte("tic_err", "Lignes TIC rejetées", nullptr, nullptr, "measurement", true);
  decouverte("tic_ok", "Lignes TIC correctes", nullptr, nullptr, "measurement", true);
  if (diagSrx) {
    decouverte("rx_retard", "Retard du démodulateur", "µs", nullptr, "measurement", true);
    decouverte("rx_score", "Qualité de calibration", "%", nullptr, "measurement", true);
    decouverte("rx_parite", "Erreurs de parité", nullptr, nullptr, "measurement", true);
  }
  decouverteBouton("web", "Interface web (5 min)", "web");
  decouverteBouton("redetect", "Redétecter le mode TIC", "redetect");
}

// ============================ Réseau =================================
// Rév. 2b : l'idéal-diode U6 (LM66100) empêche l'USB de recharger le supercap. Sur l'USB, VCAP peut donc
// être basse alors que l'alimentation est bonne : on ne se rendort pas pour « tension basse ».
bool surUSB = false;
bool alimExterne() {
  if (measureVoltage() < VCAP_ABSENTE_V) return surUSB = true;
  uint32_t t0 = millis();                       // trames SOF de l'hôte USB (≈ 1 ms une fois énuméré)
  while (millis() - t0 < 400) { if (HWCDC::isPlugged()) return surUSB = true; delay(10); }
  return surUSB = false;
}

// Pendant les tentatives Wi-Fi (≈ 90 mA, plus que la TIC ne fournit) : abandon sous 3,50 V
// pour se rendormir avant que l'UVLO ne coupe la carte (sinon redémarrage à froid, RTC perdue).
bool tensionCritique() {
  static uint32_t tDer = 0;
  if (surUSB) return false;
  if (millis() - tDer < 250) return false;
  tDer = millis();
  return measureVoltage() < SEUIL_BASSE_V + 0.10f;   // 3,50 V : le 3V3 reste ≥ 3,0 V pendant les pics
}

bool connecterWifi() {
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_STA);
  if (cfg.staticIp)
    WiFi.config(IPAddress(cfg.ip), IPAddress(cfg.gw), IPAddress(cfg.mask), IPAddress(cfg.dns ? cfg.dns : cfg.gw));

  uint32_t t0 = millis();
  if (rtc.wifiChannel) {
    WiFi.begin(cfg.ssid, cfg.pass, rtc.wifiChannel, rtc.bssid, true);
    WiFi.setTxPower((wifi_power_t)cfg.txDbm4);   // antenne céramique : puissance réduite
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < TIMEOUT_WIFI_RAPIDE_MS && !tensionCritique()) delay(10);
    if (WiFi.status() == WL_CONNECTED) return true;
    WiFi.disconnect();
    rtc.wifiChannel = 0;
  }
  t0 = millis();
  WiFi.begin(cfg.ssid, cfg.pass);
  WiFi.setTxPower((wifi_power_t)cfg.txDbm4);
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < TIMEOUT_WIFI_MS && !tensionCritique()) delay(10);
  return WiFi.status() == WL_CONNECTED;
}

bool connecterMqtt() {
  mqtt.setServer(cfg.mqttHost, cfg.mqttPort);
  mqtt.setBufferSize(2560);   // JSON d'état jusqu'à ≈ 1,8 ko en triphasé producteur
  mqtt.setCallback(onMqtt);
  String id = "linky-" + deviceId;
  for (uint8_t i = 0; i < MQTT_TENTATIVES; i++) {
    bool ok = cfg.mqttUser[0] ? mqtt.connect(id.c_str(), cfg.mqttUser, cfg.mqttPass) : mqtt.connect(id.c_str());
    if (ok) return true;
    delay(300);
  }
  return false;
}

// ============================== Cycle ================================
[[noreturn]] void cycle() {
  periodeEff = cfg.periode;
  // ---- 1. Mesure et lecture TIC, radio éteinte, CPU à 80 MHz ----
  float v = measureVoltage();
  DBG("V=%.2f\n", v);
  if (v <= SEUIL_DEMARRAGE_V && !alimExterne()) dormirTensionBasse(v);
  rtc.vDebut = v;

  uint8_t mode = lireTic();
  if (mode == tic::MODE_UNKNOWN) {
    if (rtc.ticFails < 255) rtc.ticFails++;
    if (rtc.ticFails >= 3) rtc.ticMode = 0;
    dormir(SOMMEIL_SANS_TIC_S);
  }
  rtc.ticFails = 0;
  rtc.ticMode = mode;
  nouvelleTrame();
  rtc.cycles++;

  // ---- 2. Wi-Fi + MQTT ----
  if (!connecterWifi()) {
    if (rtc.netFails < 255) rtc.netFails++;
    dormir(SOMMEIL_ECHEC_RESEAU_S);
  }
  rtc.wifiChannel = WiFi.channel();
  memcpy(rtc.bssid, WiFi.BSSID(), 6);
  if (!connecterMqtt()) {
    if (rtc.netFails < 255) rtc.netFails++;
    dormir(SOMMEIL_ECHEC_RESEAU_S);
  }
  rtc.netFails = 0;

  mqtt.subscribe(topic("cmd").c_str());
  uint32_t t0 = millis();
  while (millis() - t0 < 150 && cmdRecue.length() == 0) { mqtt.loop(); delay(5); }

  uint32_t h = empreinteDecouverte();
  if (h != rtc.discoveryHash) {
    publierDecouverte();
    rtc.discoveryHash = h;
  }
  float vFin = measureVoltage();
  publierEtat(vFin);
  if (cfg.legacy) publierLegacy(vFin);

  bool webDemande = false;
  if (cmdRecue.length()) {
    mqtt.publish(topic("cmd").c_str(), "", true);
    if (cmdRecue == "redetect") { rtc.ticMode = 0; rtc.discoveryHash = 0; }
    if (cmdRecue == "web") {
      webDemande = true;
      String url = "http://" + WiFi.localIP().toString() + "/";
      mqtt.publish(topic("web").c_str(), url.c_str(), false);
    }
  }
  mqtt.loop();
  mqtt.disconnect();
  delay(20);
  if (webDemande) servirWeb(false);

  uint32_t eveilMs = millis();
  uint32_t periodeMs = (uint32_t)cfg.periode * 1000UL;
  dormir(eveilMs + 1000 < periodeMs ? (periodeMs - eveilMs) / 1000 : 1);
}

// ===================== Mode alimentation USB permanente =====================
// L'ESP reste éveillé (Wi-Fi en modem-sleep), l'UART TIC est lue en continu et la dernière
// trame valide est publiée toutes les cfg.periodeUsb secondes.
// Si VCAP chute sous 4,3 V, c'est que la carte tire sur le supercondensateur : l'USB est absent.
// On repasse alors en cycles avec deep sleep, et on réessaie le mode USB toutes les 10 min.
[[noreturn]] void replierSurTic(const char *raison) {
  DBG("repli TIC : %s\n", raison);
  if (mqtt.connected()) { mqtt.publish(topic("alim").c_str(), "tic", true); mqtt.loop(); mqtt.disconnect(); }
  rtc.usbRepli = 1;
  dormir(2);
}

[[noreturn]] void continu() {
  periodeEff = cfg.periodeUsbMax;     // sert à « expire_after » dans Home Assistant
  surUSB = true;
  float v = measureVoltage();
  if (v < SEUIL_REPLI_USB_V && v > VCAP_ABSENTE_V) replierSurTic("VCAP basse au démarrage");
  rtc.vDebut = v;

  uint8_t mode = lireTic();                 // détection, radio coupée
  if (mode == tic::MODE_UNKNOWN) mode = cfg.ticMode ? cfg.ticMode : (uint8_t)tic::MODE_HISTORIQUE;
  else { rtc.ticMode = mode; nouvelleTrame(); }

  setCpuFrequencyMhz(160);
  if (!connecterWifi()) dormir(SOMMEIL_ECHEC_RESEAU_S);   // pas de repli : on réessaie en mode USB
  WiFi.setSleep(true);                       // modem-sleep entre deux balises
  WiFi.setAutoReconnect(true);
  rtc.wifiChannel = WiFi.channel();
  memcpy(rtc.bssid, WiFi.BSSID(), 6);

  ticOuvrir(mode);
  routesWeb(false);                         // pages Lecture / Configuration toujours disponibles sur USB
  bool nouvelle = data.mode != tic::MODE_UNKNOWN;
  uint32_t tTrame = millis(), tPub = 0, tV = 0, tMqtt = 0;
  bool decouverte = false;
  String dernier;                            // données de la dernière publication

  for (;;) {
    // 1. Octets TIC (UART ou récepteur logiciel)
    while (ticPomper()) {
      if (parser.last.mode == mode) { nouvelleTrame(); nouvelle = true; tTrame = millis(); }
    }
    // 2. TIC muette : en mode automatique, on bascule historique <-> standard
    if (millis() - tTrame > TIC_PERDUE_MS) {
      if (!cfg.ticMode) mode = (mode == tic::MODE_HISTORIQUE) ? tic::MODE_STANDARD : tic::MODE_HISTORIQUE;
      ticOuvrir(mode);
      tTrame = millis();
    }
    // 3. Surveillance de l'alimentation (1 fois par seconde)
    if (millis() - tV > 1000) {
      tV = millis();
      v = measureVoltage();
      if (v < SEUIL_REPLI_USB_V && v > VCAP_ABSENTE_V) replierSurTic("USB absent");
    }
    // 4. MQTT (reconnexion toutes les 5 s au plus)
    if (!mqtt.connected() && WiFi.status() == WL_CONNECTED && millis() - tMqtt > 5000) {
      tMqtt = millis();
      if (connecterMqtt()) {
        mqtt.subscribe(topic("cmd").c_str());
        mqtt.publish(topic("alim").c_str(), "usb", true);
        decouverte = false;
      }
    }
    mqtt.loop();
    web.handleClient();
    // 5. Publication : à chaque changement des données (au plus toutes les periodeUsb s),
    //    et au moins toutes les periodeUsbMax s même si rien n'a changé
    const uint32_t depuis = millis() - tPub;
    bool publier = false;
    if (mqtt.connected() && nouvelle && depuis >= (uint32_t)cfg.periodeUsb * 1000UL) {
      nouvelle = false;
      String cur = jsonDonnees();
      if (cur != dernier || tPub == 0 || depuis >= (uint32_t)cfg.periodeUsbMax * 1000UL) { dernier = cur; publier = true; }
    }
    if (publier) {
      tPub = millis();
      uint32_t h = empreinteDecouverte();
      if (!decouverte || h != rtc.discoveryHash) { publierDecouverte(); rtc.discoveryHash = h; decouverte = true; }
      rtc.cycles++;
      publierEtat(v);
      if (cfg.legacy) publierLegacy(v);
    }
    // 6. Commandes
    if (cmdRecue.length()) {
      String c = cmdRecue; cmdRecue = "";
      mqtt.publish(topic("cmd").c_str(), "", true);
      if (c == "redetect") { rtc.ticMode = 0; rtc.discoveryHash = 0; ESP.restart(); }
      if (c == "web") {          // sur USB, les pages sont déjà servies en permanence
        String url = "http://" + WiFi.localIP().toString() + "/";
        mqtt.publish(topic("web").c_str(), url.c_str(), false);
      }
    }
    delay(5);
  }
}

// ============================== setup ================================
void setup() {
  setCpuFrequencyMhz(80);
  Serial.begin(115200);
  cfgOk = cfgLoad();
  deviceId = String((uint32_t)(ESP.getEfuseMac() & 0xFFFFFF), HEX);
  analogSetPinAttenuation(cfg.pinAdc, ADC_11db);

  const bool reveil = esp_reset_reason() == ESP_RST_DEEPSLEEP;
  if (!reveil || rtc.magic != RTC_MAGIC) {
    memset(&rtc, 0, sizeof(rtc));
    rtc.magic = RTC_MAGIC;
  }
  tic::clear(data);

  // Fenêtre BOOT après RESET / mise sous tension -> portail de configuration
  bool portail = !cfgOk;
  if (!reveil && !portail) {
    pinMode(PIN_BOOT, INPUT_PULLUP);
    led(0, 0, 4);
    const uint32_t t0 = millis();
    while (millis() - t0 < FENETRE_BOOT_MS) {
      if (digitalRead(PIN_BOOT) == LOW) { portail = true; break; }
      delay(20);
    }
    led(0, 0, 0);
  }
  if (portail) {
    // Une trame pour afficher l'état du compteur sur la page
    if (lireTic() != tic::MODE_UNKNOWN) nouvelleTrame();
    servirWeb(true);
  }
  if (cfg.alimUsb) {
    if (rtc.usbRepli == 0) continu();
    // En repli sur la TIC : nouvel essai du mode USB toutes les REESSAI_USB_S secondes
    uint32_t n = REESSAI_USB_S / max<uint16_t>(cfg.periode, 1);
    rtc.usbRepli = (rtc.usbRepli >= n) ? 0 : rtc.usbRepli + 1;
  }
  cycle();
}

void loop() {}  // jamais atteint
