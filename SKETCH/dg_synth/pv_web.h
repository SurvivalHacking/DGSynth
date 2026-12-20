// pv_web.h - Collegamento alla rete di casa (WiFi sul modulo ESP32-C6, ESP-Hosted su SDIO) e pannello di controllo web.
//
// Tutto gira in un task a bassa priorita' sul core 0, avviato qualche secondo dopo l'accensione: l'audio (core 1) non lo sente.
//  - Pagina "/"      pannello di controllo: tutto lo stato (parametri, effetti, sequencer, preset) in tempo reale, con i controlli
//  - "/state"        JSON dello stato completo (la pagina lo legge ogni 60-160 ms);  "/info" e "/status": pagina e JSON di stato della rete
//  - "/set /load /save /step /seq"  comandi: i parametri vanno dritti al motore, il resto passa da una coda al ciclo di controllo
//  - "/forget"       RESET WIFI: cancella la rete salvata
//  - "/files"        file manager della microSD (pv_fileweb.h)
// La rete si configura SOLO dal display: si tocca il testo di rete accanto al titolo (pv_ui.h, schermata WiFi: elenco delle reti, tastiera, esito).
// Nessun punto di accesso, nessun portale: la scheda e' solo un client della rete di casa. Se non si collega, il sintetizzatore suona lo stesso.
// Il nome e la password della rete stanno nella flash (NVS), non nel firmware: il firmware e' generico. wifi_config.h puo' dare dei valori
// predefiniti. Nuove credenziali si provano per 45 s: se non funzionano si torna a quelle di prima. L'esito "collegata" arriva subito all'indirizzo IP;
// la conferma definitiva (e il salvataggio) dopo 20 s di collegamento stabile.
// Protezioni: se l'avvio del WiFi manda in crash la scheda, al terzo avvio si parte senza WiFi (pv_netlogic.h: guardDecide); l'avvio pulito
// (encoder premuto all'accensione) lo lascia spento. Con PV_WEB_TOKEN in wifi_config.h tutti i comandi chiedono una chiave.
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "esp_wifi.h"
#if __has_include("esp32-hal-hosted.h")
  #include "esp32-hal-hosted.h"                      // versioni del firmware ESP-Hosted: nel core (host) e sul modulo C6 (co-processore)
  #define PV_HAVE_HOSTED_VER 1
#else
  #define PV_HAVE_HOSTED_VER 0
#endif
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_attr.h>
#include "pv_params.h"
#include "pv_netlogic.h"
#include "pv_websafe.h"
#include "pv_device.h"
#include "pv_webui.h"
#if __has_include("wifi_config.h")
#include "wifi_config.h"
#endif
#ifndef PV_WIFI_SSID
#define PV_WIFI_SSID ""
#define PV_WIFI_PASSWORD ""
#endif
#ifndef PV_WIFI_HOSTNAME
#define PV_WIFI_HOSTNAME "dgsynth"
#endif
#ifndef PV_WIFI_START_DELAY_MS
#define PV_WIFI_START_DELAY_MS 6000
#endif
#ifndef PV_WIFI_SET_PINS
#define PV_WIFI_SET_PINS 1
#define PV_WIFI_PIN_CLK 18
#define PV_WIFI_PIN_CMD 19
#define PV_WIFI_PIN_D0 14
#define PV_WIFI_PIN_D1 15
#define PV_WIFI_PIN_D2 16
#define PV_WIFI_PIN_D3 17
#define PV_WIFI_PIN_RST 54
#endif
#ifndef PV_WEB_TOKEN
#define PV_WEB_TOKEN ""
#endif
// PV_WIFI_TX_POWER (facoltativa): se definita (es. WIFI_POWER_11dBm) riduce la potenza di trasmissione, utile se l'alimentazione USB va in crisi nei picchi della radio.
// Se non e' definita non si tocca niente, come nella versione che funzionava.
#ifndef PV_FW_VERSION
#define PV_FW_VERSION "2026.10"
#endif

namespace pvweb {

struct Hooks {
  void (*stats)(pvnet::NetStatus&);        // completa lo stato di rete (CPU, voci, preset...): il resto lo mette questo file
  bool (*allow)();                         // false = niente WiFi in questo avvio (avvio pulito)
  float (*getParam)(int id);               // valore normalizzato di un parametro (lettura atomica del motore)
  void (*setParam)(int id, float v);       // imposta un parametro (scrittura atomica nel motore: sicura da questo task)
  void (*state)(pvnet::StateIn& s);        // completa lo stato per il pannello (sequencer, preset, CPU...)
};

RTC_NOINIT_ATTR static pvnet::GuardState gGuard;   // sopravvive ai riavvii per crash, non allo spegnimento
// Ultimo punto raggiunto dal task del WiFi: se la scheda si riavvia, la schermata SYSTEM dice dove si trovava (stessa memoria della guardia)
enum Stage : uint8_t { ST_NONE = 0, ST_START, ST_PINS, ST_MODE, ST_BEGIN, ST_SCAN, ST_SCAN_DONE, ST_CONNECTING, ST_CONNECTED, ST_MDNS, ST_SERVER, ST_RUN, ST_RECONNECT, ST_RADIO_RESTART, ST_NVS, ST_DISCONNECT, ST_N };
static const char* const STAGE_NAMES[ST_N] = {"-", "START", "PINS", "MODE", "BEGIN", "SCAN", "SCAN DONE", "CONNECTING", "CONNECTED", "MDNS", "SERVER", "RUNNING", "RECONNECT", "RADIO RESTART", "NVS", "DISCONNECT"};
static const uint32_t CRUMB_MAGIC = 0xB7EAD001u;
RTC_NOINIT_ATTR static uint32_t gCrumbMagic;
RTC_NOINIT_ATTR static uint8_t gCrumbStage;
static uint8_t gPrevStage = 0;                      // dove si trovava il task del WiFi al riavvio precedente (0 = non noto)
static inline void crumb(uint8_t st) { gCrumbMagic = CRUMB_MAGIC; gCrumbStage = st; }
static const char* lastStageName() { return gPrevStage < ST_N ? STAGE_NAMES[gPrevStage] : "-"; }
static char gScreen[24] = "";                       // testo breve per lo schermo: l'indirizzo IP, oppure lo stato
static Hooks gHooks = {nullptr, nullptr, nullptr, nullptr, nullptr};
static WebServer gServer(80);
static pvnet::Watch gWatch;
static pvnet::CredTrial gTrial;
pvnet::CmdQueue<16> gCmdQ;                          // comandi per il ciclo di controllo (preset, salvataggi, sequencer)

static char gSsid[34] = "", gPass[66] = "";         // credenziali in uso
static char gOldSsid[34] = "", gOldPass[66] = "";   // quelle di prima, durante la prova delle nuove
static char gNewSsid[34] = "", gNewPass[66] = "";   // nuove credenziali arrivate (dalla pagina o dal MIDI), da applicare
static volatile bool gNewCreds = false;
static volatile bool gResetReq = false;             // richiesta di cancellare la rete salvata (dal MIDI o dalla pagina)
static volatile bool gTrialShown = false;
static volatile bool gRunning = false;              // il task del WiFi e' partito (con WIFI SKIP o avvio pulito non parte mai)
static char gResult[8] = "";                        // esito dell'ultima configurazione: "", "trying", "ok", "failed"
struct ScanItem { char ssid[33]; int8_t rssi; bool secured; };
static ScanItem gScanList[14];                      // le reti vicine, per l'elenco sullo schermo
static volatile int gScanN = 0;
static volatile bool gScanBusy = false;
// Nome della scheda sulla rete: dgsynth-XX (XX = ID, menu SETTINGS -> DEVICE ID), cosi' due schede non si scontrano (mDNS: dgsynth-07.local)
static char gHostName[24] = PV_WIFI_HOSTNAME;
static int gDevId = 0;
static void setDeviceId(int id) { gDevId = pvdev::clampId(id); pvdev::hostName(gDevId, gHostName, sizeof gHostName); }
static TaskHandle_t gWebTask = nullptr;            // per leggere quanto stack e' rimasto al task del WiFi (diagnostica)
static uint32_t webStackFree() { return gWebTask ? (uint32_t)uxTaskGetStackHighWaterMark(gWebTask) : 0; }
static uint32_t gHostFw[3] = {0, 0, 0}, gSlaveFw[3] = {0, 0, 0};   // versione ESP-Hosted attesa dal core (host) e quella trovata sul C6 (0.0.0 = il C6 non ha risposto)
static void readFwVersions() {
#if PV_HAVE_HOSTED_VER
  hostedGetHostVersion(&gHostFw[0], &gHostFw[1], &gHostFw[2]);
  hostedGetSlaveVersion(&gSlaveFw[0], &gSlaveFw[1], &gSlaveFw[2]);
#endif
}
static bool fwTooNew() { return pvnet::fwTooNew(gHostFw, gSlaveFw); }
static volatile bool gReady = false;               // l'interfaccia e' pronta: da qui il WiFi puo' partire (prima si sovrapponeva alla memoria e al display)
static volatile uint32_t gHeartbeat = 0;           // ms dell'ultimo giro del task del WiFi (diagnostica del watchdog)
static void setReady() { gReady = true; }
static uint32_t heartbeat() { return gHeartbeat; }
static pvnet::ScanSm gScanSm;                       // ricerca delle reti (asincrona, con ripetizioni): vedi pv_netlogic.h
static bool gScanReconnect = false;                 // durante la ricerca si e' interrotto un tentativo di collegamento: va ripreso
static char gConnIp[20] = "";                       // indirizzo ottenuto dalla rete di casa (vuoto se non collegata)

static const char* screenText() { return gScreen; }
static void setScreen(const char* t) { if (strncmp(gScreen, t, sizeof gScreen) != 0) { char tmp[sizeof gScreen]; strncpy(tmp, t, sizeof tmp - 1); tmp[sizeof tmp - 1] = 0; memcpy(gScreen, tmp, sizeof gScreen); } }

// Informazioni di rete in poche parole (per la pagina dgsynth_receiver.html, che le chiede via MIDI: da remoto lo schermo della scheda non si vede)
static void infoText(char* out, size_t n) {
  if (gConnIp[0]) snprintf(out, n, "ip=%s host=%s.local rssi=%d", gConnIp, gHostName, (int)WiFi.RSSI());
  else if (gScreen[0]) snprintf(out, n, "state=%s", gScreen);
  else snprintf(out, n, "state=OFF");
}

// ---- credenziali nella flash (NVS) ----
static void nvsLoad() {
  Preferences p;
  bool noDefault = false;
  if (p.begin("dgsynth", true)) {
    String s = p.getString("ssid", ""), w = p.getString("pass", ""), ps = p.getString("pssid", ""), pw = p.getString("ppass", "");
    const bool pend = p.getBool("pend", false);
    noDefault = p.getBool("nodef", false);                 // dopo un RESET WIFI i valori predefiniti di wifi_config.h non valgono piu'
    p.end();
    strncpy(gOldSsid, s.c_str(), sizeof gOldSsid - 1); strncpy(gOldPass, w.c_str(), sizeof gOldPass - 1);
    if (pend && ps.length()) { strncpy(gSsid, ps.c_str(), sizeof gSsid - 1); strncpy(gPass, pw.c_str(), sizeof gPass - 1); gTrial.start(millis()); gTrialShown = true; }   // una prova interrotta da uno spegnimento riprende
    else { strncpy(gSsid, gOldSsid, sizeof gSsid - 1); strncpy(gPass, gOldPass, sizeof gPass - 1); }
  }
  if (gSsid[0] == 0 && PV_WIFI_SSID[0] && !noDefault) { strncpy(gSsid, PV_WIFI_SSID, sizeof gSsid - 1); strncpy(gPass, PV_WIFI_PASSWORD, sizeof gPass - 1); }      // valori predefiniti di wifi_config.h
  if (gOldSsid[0] == 0 && PV_WIFI_SSID[0] && !noDefault) { strncpy(gOldSsid, PV_WIFI_SSID, sizeof gOldSsid - 1); strncpy(gOldPass, PV_WIFI_PASSWORD, sizeof gOldPass - 1); }
}
static void nvsSavePending(const char* ssid, const char* pass) { Preferences p; if (p.begin("dgsynth", false)) { p.putString("pssid", ssid); p.putString("ppass", pass); p.putBool("pend", true); p.end(); } }
static void nvsPromote() {                         // le nuove credenziali hanno funzionato: diventano quelle confermate
  Preferences p;
  if (p.begin("dgsynth", false)) { p.putString("ssid", gSsid); p.putString("pass", gPass); p.putBool("pend", false); p.remove("pssid"); p.remove("ppass"); p.end(); }
  strncpy(gOldSsid, gSsid, sizeof gOldSsid - 1); strncpy(gOldPass, gPass, sizeof gOldPass - 1);
}
// RESET WIFI: cancella la rete salvata (anche i valori di wifi_config.h non si usano piu'): la scheda resta senza rete finche' non si sceglie una dal display
static void nvsWipe() { Preferences p; if (p.begin("dgsynth", false)) { p.clear(); p.putBool("nodef", true); p.end(); } }
static void wifiReset() {                                      // parte che gira nel task del WiFi
  nvsWipe();
  gSsid[0] = 0; gPass[0] = 0; gOldSsid[0] = 0; gOldPass[0] = 0; gNewSsid[0] = 0; gNewPass[0] = 0; gNewCreds = false; gResult[0] = 0; gTrialShown = false;
  gTrial = pvnet::CredTrial();
  WiFi.disconnect(false);
  Serial.println("WiFi: rete salvata cancellata");
}
static void nvsClearPending() { Preferences p; if (p.begin("dgsynth", false)) { p.putBool("pend", false); p.remove("pssid"); p.remove("ppass"); p.end(); } }

// Nuove credenziali (dal display o dal MIDI): si accodano e il task del WiFi le prova. Restituisce false se non sono valide.
static bool setCredentials(const char* ssid, const char* pass) {
  if (!ssid || !ssid[0] || strlen(ssid) > 32 || (pass && strlen(pass) > 63)) return false;
  if (gNewCreds) return false;                                                            // una richiesta precedente e' ancora in corso
  strncpy(gNewSsid, ssid, sizeof gNewSsid - 1); gNewSsid[sizeof gNewSsid - 1] = 0;
  strncpy(gNewPass, pass ? pass : "", sizeof gNewPass - 1); gNewPass[sizeof gNewPass - 1] = 0;
  strcpy(gResult, "trying");                                                              // lo schermo e la pagina non devono vedere l'esito del tentativo precedente
  gNewCreds = true;
  return true;
}
// SysEx con le credenziali (dalla pagina dgsynth_receiver.html): true se il messaggio e' valido e accettato
static bool onWifiSysex(const uint8_t* d, size_t n) {
  if (pvnet::isWifiResetSysex(d, n)) { gResetReq = true; return true; }
  char ssid[40], pass[70];
  if (!pvnet::decodeWifiSysex(d, n, ssid, sizeof ssid, pass, sizeof pass)) return false;
  return setCredentials(ssid, pass);
}

// ---- risposte del server ----
static void responseHeaders() {
  gServer.sendHeader("Cache-Control", "no-store");
  gServer.sendHeader("X-Content-Type-Options", "nosniff");
  gServer.sendHeader("Referrer-Policy", "no-referrer");
  gServer.sendHeader("Content-Security-Policy", "frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
}
static bool hostOk() { return pvwebsafe::hostAllowed(gServer.hostHeader().c_str(), WiFi.localIP().toString().c_str(), gHostName); }
static bool needHost() {
  if (hostOk()) return false;
  responseHeaders(); gServer.send(403, "text/plain", "host non consentito"); return true;
}
static bool authed() {
  if (!hostOk()) return false;
  // Gli URL con chiave restano solo per download e audio nativi del browser.
  const String key = gServer.header("X-DG-Token");
  if (pvwebsafe::authorized(PV_WEB_TOKEN, key.c_str())) return true;
  return gServer.uri() == "/fs/get" && pvwebsafe::authorized(PV_WEB_TOKEN, gServer.arg("k").c_str());
}
static bool needAuth() {
  if (needHost()) return true;
  if (authed()) return false;
  responseHeaders();
  gServer.send(PV_WEB_TOKEN[0] ? 401 : 503, "text/plain", PV_WEB_TOKEN[0] ? "chiave richiesta" : "accesso web disabilitato: configura PV_WEB_TOKEN");
  return true;
}
static bool writeOk() { return pvwebsafe::writeAllowed(gServer.method() == HTTP_POST, gServer.header("X-DG").c_str(), gServer.header("Origin").c_str(), gServer.hostHeader().c_str()); }
static bool needWrite() {
  if (needAuth()) return true;
  if (writeOk()) return false;
  responseHeaders(); gServer.send(403, "text/plain", "richiesta non consentita"); return true;
}
static void sendJson(int code, const char* body) { responseHeaders(); gServer.send(code, "application/json", body); }

static void fillStatus(pvnet::NetStatus& s) {
  memset(&s, 0, sizeof s);
  strncpy(s.ip, WiFi.localIP().toString().c_str(), sizeof s.ip - 1);
  strncpy(s.host, gHostName, sizeof s.host - 1);
  strncpy(s.fw, PV_FW_VERSION, sizeof s.fw - 1);
  strncpy(s.ssid, gSsid, sizeof s.ssid - 1);
  s.trial = gTrial.active();
  strncpy(s.result, gResult, sizeof s.result - 1);
  s.rssi = WiFi.RSSI();
  s.uptimeS = millis() / 1000;
  s.connectedS = gWatch.connectedForMs(millis()) / 1000;
  s.connects = gWatch.connects(); s.disconnects = gWatch.disconnects(); s.restarts = gWatch.restarts();
  s.heapFree = ESP.getFreeHeap(); s.psramFree = ESP.getFreePsram();
  s.cpu = -1; s.slot = 0;
  if (gHooks.stats) gHooks.stats(s);
}
static void handleApp() {
  if (needHost()) return;
  responseHeaders();
  gServer.sendHeader("Cache-Control", "no-store");
  gServer.send_P(200, "text/html", PAGE_APP);                                // send_P: la pagina (30 KB) esce direttamente dalla flash, senza copiarla nella memoria
}
static void handleInfo() { if (needHost()) return; responseHeaders(); gServer.send_P(200, "text/html", pvnet::PAGE_HTML); }
static void handleStatus() {
  if (needAuth()) return;
  static pvnet::NetStatus s;
  static char buf[1000];
  fillStatus(s);
  const int n = pvnet::formatStatus(buf, sizeof buf, s);
  if (n < 0) sendJson(500, "{\"error\":\"stato troppo lungo\"}"); else sendJson(200, buf);
}
static void handleState() {
  if (needAuth()) return;
  static pvnet::StateIn s;
  static float v[pv::P_COUNT];
  static char buf[1500];
  memset(&s, 0, sizeof s);
  for (int i = 0; i < pv::P_COUNT; ++i) v[i] = gHooks.getParam ? gHooks.getParam(i) : 0.f;
  s.v = v; s.nv = pv::P_COUNT; s.step = -1; s.name = ""; s.cpu = -1;
  s.ip = ""; s.host = gHostName; s.id = gDevId; s.fw = PV_FW_VERSION; s.rssi = WiFi.RSSI(); s.up = millis() / 1000; s.heap = ESP.getFreeHeap(); s.psram = ESP.getFreePsram();
  if (gHooks.state) gHooks.state(s);
  static char ip[20]; strncpy(ip, WiFi.localIP().toString().c_str(), sizeof ip - 1); s.ip = ip;
  const int n = pvnet::formatState(buf, sizeof buf, s);
  if (n < 0) sendJson(500, "{\"error\":\"stato troppo lungo\"}"); else sendJson(200, buf);
}
// comandi: tutti rispondono {"ok":1} se accettati, 400 se i valori non sono validi, 503 se la coda e' piena
static void handleSet() {
  if (needWrite()) return;
  int id; float v;
  if (!pvnet::parseInt(gServer.arg("p").c_str(), 0, pv::P_COUNT - 1, id) || !pvnet::parseUnit(gServer.arg("v").c_str(), v) || !gHooks.setParam) { sendJson(400, "{\"error\":\"valori non validi\"}"); return; }
  gHooks.setParam(id, v);
  sendJson(200, "{\"ok\":1}");
}
static void pushCmd(pvnet::CmdType t, int a, const char* name) {
  pvnet::Cmd c; memset(&c, 0, sizeof c); c.type = t; c.a = (int16_t)a; if (name) strncpy(c.name, name, sizeof c.name - 1);
  if (gCmdQ.push(c)) sendJson(200, "{\"ok\":1}"); else sendJson(503, "{\"error\":\"occupata\"}");
}
static void handleLoad() { if (needWrite()) return; int s; if (!pvnet::parseInt(gServer.arg("slot").c_str(), 1, pvp::MAX_SLOTS, s)) { sendJson(400, "{\"error\":\"slot non valido\"}"); return; } pushCmd(pvnet::CMD_LOAD, s, nullptr); }
static void handleSave() {
  if (needWrite()) return;
  int s; char nm[20];
  if (!pvnet::parseInt(gServer.arg("slot").c_str(), 1, pvp::MAX_SLOTS, s) || pvnet::sanitizeName(gServer.arg("name").c_str(), nm, sizeof nm) == 0) { sendJson(400, "{\"error\":\"slot o nome non validi\"}"); return; }
  pushCmd(pvnet::CMD_SAVE, s, nm);
}
static void handleStep() { if (needWrite()) return; int d; if (!pvnet::parseInt(gServer.arg("d").c_str(), -1, 1, d) || d == 0) { sendJson(400, "{\"error\":\"direzione non valida\"}"); return; } pushCmd(pvnet::CMD_STEP, d, nullptr); }
static void handleSeq() { if (needWrite()) return; int r; if (!pvnet::parseInt(gServer.arg("run").c_str(), 0, 1, r)) { sendJson(400, "{\"error\":\"valore non valido\"}"); return; } pushCmd(pvnet::CMD_SEQ, r, nullptr); }
// Ricerca delle reti vicine: parte senza bloccare (WiFi.scanNetworks asincrona) e il ciclo del task ne controlla la fine (pvnet::ScanSm)
static void scanStartNow() {
  crumb(ST_SCAN);
  if (WiFi.status() != WL_CONNECTED) {            // non collegata: se sta provando a collegarsi (rete salvata che non risponde) la ricerca non parte; si interrompe il tentativo
    gScanReconnect = true;
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false);
    vTaskDelay(pdMS_TO_TICKS(150));
  }
  WiFi.scanDelete();
  const int r = WiFi.scanNetworks(true, false, false, gScanSm.dwellMs());          // asincrona: 300 ms per canale (poi 500 se riprova)
  if (r == WIFI_SCAN_FAILED) { gScanSm.startFailed(); Serial.println("WiFi: ricerca delle reti non accettata"); }
}
static void scanFinished() {                                    // dopo la ricerca (riuscita o no) si riprende il collegamento che si era interrotto
  crumb(ST_SCAN_DONE);
  if (gScanReconnect) {
    gScanReconnect = false;
    WiFi.setAutoReconnect(true);
    if (gSsid[0] && !gTrial.active()) WiFi.reconnect();
  }
}
static void scanCollect(int n) {                               // raccoglie i risultati: al massimo 14 reti, senza doppioni
  ScanItem tmp[14]; int tn = 0;
  for (int i = 0; i < n && tn < 14; ++i) {
    String ss = WiFi.SSID(i);
    if (ss.length() == 0 || ss.length() > 32) continue;
    bool dup = false;
    for (int j = 0; j < tn; ++j) if (strcmp(tmp[j].ssid, ss.c_str()) == 0) dup = true;
    if (dup) continue;
    strncpy(tmp[tn].ssid, ss.c_str(), 32); tmp[tn].ssid[32] = 0; tmp[tn].rssi = (int8_t)WiFi.RSSI(i); tmp[tn].secured = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN); ++tn;
  }
  WiFi.scanDelete();
  for (int i = 0; i < tn; ++i) gScanList[i] = tmp[i];
  gScanN = tn;
}
static void scanPoll(uint32_t now) {
  const int sc = gScanSm.running ? WiFi.scanComplete() : 0;
  switch (gScanSm.step(now, !gTrial.active() && !gNewCreds, sc)) {
    case pvnet::ScanSm::START: scanStartNow(); break;
    case pvnet::ScanSm::COLLECT: scanCollect(sc); scanFinished(); break;
    case pvnet::ScanSm::FAILED: WiFi.scanDelete(); scanFinished(); Serial.println("WiFi: ricerca delle reti fallita dopo tre tentativi"); break;
    default: break;
  }
  gScanBusy = gScanSm.busy();
}

// ---- per la schermata WiFi sul display (le chiama l'interfaccia) ----
static void scanRequest() { if (gRunning) gScanSm.request(); }
static bool scanBusy() { return gScanSm.busy(); }
static int scanCount() { return gScanN; }
static bool scanGet(int i, char* ssid, int* rssi, bool* secured) {
  if (i < 0 || i >= gScanN) return false;
  strcpy(ssid, gScanList[i].ssid); *rssi = gScanList[i].rssi; *secured = gScanList[i].secured; return true;
}
static bool submitCreds(const char* ssid, const char* pass) { return gRunning && !fwTooNew() && setCredentials(ssid, pass); }       // (con il C6 troppo nuovo il collegamento e' bloccato: andrebbe in crash)
static int resultCode() { return strcmp(gResult, "trying") == 0 ? 1 : (strcmp(gResult, "ok") == 0 ? 2 : (strcmp(gResult, "failed") == 0 ? 3 : 0)); }
static void requestReset() { nvsWipe(); gResetReq = true; }          // la flash si cancella subito (anche se il task del WiFi non gira); il resto lo fa il task
static void infoShort(char* out, size_t n) {
  char sc[24];                                                  // esito dell'ultima ricerca delle reti
  if (gScanSm.busy()) snprintf(sc, sizeof sc, "SCANNING");
  else if (gScanSm.lastN >= 0) snprintf(sc, sizeof sc, "SCAN: %d FOUND", gScanSm.lastN);
  else if (gScanSm.lastN == -2) snprintf(sc, sizeof sc, "SCAN FAILED");
  else sc[0] = 0;
  if (!gRunning) snprintf(out, n, "WIFI OFF (CRASH PROTECTION OR CLEAN START)");
  else if (fwTooNew()) snprintf(out, n, "C6 FW %u.%u.%u TOO NEW (CORE %u.%u.%u): CONNECT OFF", (unsigned)gSlaveFw[0], (unsigned)gSlaveFw[1], (unsigned)gSlaveFw[2], (unsigned)gHostFw[0], (unsigned)gHostFw[1], (unsigned)gHostFw[2]);
  else if (gConnIp[0]) snprintf(out, n, "CONNECTED %s  %s", gConnIp, sc);
  else if (gSsid[0]) snprintf(out, n, "NOT CONNECTED: %.18s  %s", gSsid, sc);
  else snprintf(out, n, "NO NETWORK SAVED  %s", sc);
}
// righe di diagnostica per la schermata SYSTEM
static void diagLine(int i, char* out, size_t n) {
  switch (i) {
    case 0: snprintf(out, n, "WIFI: %s", gConnIp[0] ? gConnIp : (gRunning ? (gSsid[0] ? "NOT CONNECTED" : "NO NETWORK SAVED") : "OFF (CRASH PROTECTION OR CLEAN START)")); break;
    case 1: snprintf(out, n, "WIFI STAGE AT LAST RESET: %s", lastStageName()); break;
    case 2: snprintf(out, n, "WIFI CRASHES %u OF 2  CONNECTS %u  DROPS %u  RESTARTS %u", (unsigned)gGuard.count, (unsigned)gWatch.connects(), (unsigned)gWatch.disconnects(), (unsigned)gWatch.restarts()); break;
    case 3: {                                                      // versione del firmware del modulo C6: se e' piu' vecchia di quella che il core si aspetta il collegamento puo' andare in crash
      const bool none = gSlaveFw[0] == 0 && gSlaveFw[1] == 0 && gSlaveFw[2] == 0;
      const uint32_t h = (gHostFw[0] << 20) | (gHostFw[1] << 10) | gHostFw[2], sl = (gSlaveFw[0] << 20) | (gSlaveFw[1] << 10) | gSlaveFw[2];
      const char* v = !PV_HAVE_HOSTED_VER ? "N/A" : (none ? "NO ANSWER FROM THE C6" : (sl < h ? "OLDER THAN THE CORE: UPDATE IT" : (sl > h ? "TOO NEW: FLASH THE C6 WITH THE CORE VERSION" : "OK")));
      snprintf(out, n, "C6 FIRMWARE %u.%u.%u  CORE WANTS %u.%u.%u  %s", (unsigned)gSlaveFw[0], (unsigned)gSlaveFw[1], (unsigned)gSlaveFw[2], (unsigned)gHostFw[0], (unsigned)gHostFw[1], (unsigned)gHostFw[2], v);
      break; }
    default: out[0] = 0; break;
  }
}
static void handleForget() {
  if (needWrite()) return;
  wifiReset();
  sendJson(200, "{\"ok\":1}");
}

}  // namespace pvweb
#include "pv_fileweb.h"                                      // file manager della SD: usa il server e le risposte qui sopra
namespace pvweb {

static void routes() {
  fmRoutes();
  gServer.on("/", HTTP_GET, handleApp); gServer.on("/info", HTTP_GET, handleInfo);
  gServer.on("/status", HTTP_GET, handleStatus); gServer.on("/state", HTTP_GET, handleState);
  gServer.on("/set", HTTP_POST, handleSet); gServer.on("/load", HTTP_POST, handleLoad); gServer.on("/save", HTTP_POST, handleSave); gServer.on("/step", HTTP_POST, handleStep); gServer.on("/seq", HTTP_POST, handleSeq);
  gServer.on("/forget", HTTP_POST, handleForget);
  gServer.onNotFound([]() { gServer.send(404, "text/plain", "non trovato"); });
}

static void wifiBegin() {
  crumb(ST_MODE);
  WiFi.setHostname(gHostName);
  WiFi.mode(WIFI_STA);
#ifdef PV_WIFI_TX_POWER
  WiFi.setTxPower(PV_WIFI_TX_POWER);              // meno corrente nei picchi di trasmissione
#endif
  WiFi.setSleep(false);                         // niente risparmio energetico del modem: collegamento piu' stabile e risposte piu' pronte
  WiFi.setAutoReconnect(true);
  readFwVersions();                               // PRIMA di collegarsi: se il firmware del C6 e' troppo nuovo per il core il collegamento va in crash
#ifdef PV_WIFI_STATIC_IP
  WiFi.config(IPAddress(PV_WIFI_STATIC_IP), IPAddress(PV_WIFI_GATEWAY), IPAddress(PV_WIFI_SUBNET), IPAddress(PV_WIFI_DNS));
#endif
  if (gSsid[0] && !fwTooNew()) { crumb(ST_BEGIN); WiFi.begin(gSsid, gPass); crumb(ST_CONNECTING); }
}
static void webTask(void*) {
  while (!gReady) { gHeartbeat = millis(); vTaskDelay(pdMS_TO_TICKS(100)); }        // si aspetta che l'interfaccia sia pronta
  vTaskDelay(pdMS_TO_TICKS(PV_WIFI_START_DELAY_MS));
  if (gHooks.allow && !gHooks.allow()) { Serial.println("WiFi: spento (avvio pulito)"); pvsd::hostReady(); vTaskDelete(nullptr); return; }
  const esp_reset_reason_t rr = esp_reset_reason();
  const bool crash = (rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT);
  if (!pvnet::guardDecide(gGuard, crash)) {
    Serial.println("WiFi: SALTATO. Gli ultimi due avvii con il WiFi sono finiti in un crash: la scheda parte senza WiFi. Si riprova dopo un riavvio normale.");
    setScreen("WIFI SKIP");
    pvsd::hostReady();
    vTaskDelete(nullptr); return;
  }
  crumb(ST_START);
  nvsLoad();
  if (crash && gTrial.active()) {                                  // una prova di rete interrotta da un crash non si ripete a ogni avvio
    nvsClearPending(); gTrial = pvnet::CredTrial(); gTrialShown = false; strcpy(gResult, "failed");
    strncpy(gSsid, gOldSsid, sizeof gSsid - 1); strncpy(gPass, gOldPass, sizeof gPass - 1);
    Serial.println("WiFi: la prova della rete nuova e' finita in un crash: annullata");
  }
  Serial.printf("WiFi: avvio (rete \"%s\"%s, tentativo %u dall'ultima volta stabile)\n", gSsid[0] ? gSsid : "(nessuna)", gTrial.active() ? ", in prova" : "", (unsigned)gGuard.count);
#if PV_WIFI_SET_PINS
  crumb(ST_PINS);
  WiFi.setPins(PV_WIFI_PIN_CLK, PV_WIFI_PIN_CMD, PV_WIFI_PIN_D0, PV_WIFI_PIN_D1, PV_WIFI_PIN_D2, PV_WIFI_PIN_D3, PV_WIFI_PIN_RST);
#endif
  WiFi.persistent(false);                       // le credenziali le gestiamo noi (NVS), non il core
  setScreen(gSsid[0] ? "WIFI..." : "WIFI SETUP");
  gRunning = true;
  wifiBegin();
  pvsd::hostReady();                              // ESP-Hosted e' partito: ora si puo' montare la SD (stesso controller, altro slot: vedi pv_sd_esp.h)
  gWatch.begin(millis());
  bool serverUp = false, mdnsUp = false, guardConfirmed = false;
  uint32_t seenConnects = 0, lastPoll = 0;
  for (;;) {
    gHeartbeat = millis();
    const uint32_t now = millis();
    if (now - lastPoll >= 250 || !serverUp) {
      lastPoll = now;
      if (gResetReq) { gResetReq = false; wifiReset(); guardConfirmed = false; }
      scanPoll(now);                                  // ricerca delle reti chiesta dallo schermo: avvio, controllo, esito
      // nuove credenziali arrivate: si salvano come "in prova" e si prova a collegarsi
      if (gNewCreds) {
        strncpy(gOldSsid, gSsid, sizeof gOldSsid - 1); strncpy(gOldPass, gPass, sizeof gOldPass - 1);
        // (la scrittura in flash delle credenziali "in prova" non si fa piu' qui: avveniva proprio mentre il C6 stava cominciando a collegarsi; le credenziali si salvano solo
        //  quando la rete ha funzionato per 20 s: nvsPromote. Se la scheda si riavvia durante la prova, resta la rete di prima.)
        if (gScanSm.running) { esp_wifi_scan_stop(); WiFi.scanDelete(); gScanSm.running = false; vTaskDelay(pdMS_TO_TICKS(300)); }   // una ricerca ancora in corso non deve sovrapporsi al collegamento
        gScanSm.req = false;
        WiFi.setAutoReconnect(false);                  // durante la prova i tentativi li decide questo task (watch): niente ricollegamenti automatici del core a ogni rifiuto della rete
        strncpy(gSsid, gNewSsid, sizeof gSsid - 1); strncpy(gPass, gNewPass, sizeof gPass - 1);
        gNewCreds = false; gTrial.start(now); guardConfirmed = false; strcpy(gResult, "trying");
        Serial.printf("WiFi: nuova rete \"%s\": prova in corso\n", gSsid);
        if (WiFi.status() == WL_CONNECTED) { crumb(ST_DISCONNECT); WiFi.disconnect(false); vTaskDelay(pdMS_TO_TICKS(200)); }     // si lascia la rete di prima solo se si e' collegati (come all'avvio: un solo begin)
        crumb(ST_BEGIN); WiFi.begin(gSsid, gPass); crumb(ST_CONNECTING); setScreen("WIFI...");
      }
      const bool conn = (WiFi.status() == WL_CONNECTED);
      const pvnet::Action a = gWatch.update(now, conn);
      if (gSsid[0]) {
        if (a == pvnet::ACT_RECONNECT) { Serial.println("WiFi: rete assente, riprovo la connessione"); crumb(ST_RECONNECT); WiFi.reconnect(); crumb(ST_CONNECTING); }
        else if (a == pvnet::ACT_RESTART_RADIO) {
          // Spegnere la radio spegne tutto il controller SDMMC, anche per la SD: prima si smonta. Se e' in corso una lunga esportazione si riprova soltanto a collegarsi.
          if (pvsd::suspend(5000)) {
            Serial.println("WiFi: rete assente da un minuto, riavvio la radio"); crumb(ST_RADIO_RESTART);
            WiFi.disconnect(true); vTaskDelay(pdMS_TO_TICKS(300)); WiFi.mode(WIFI_OFF); vTaskDelay(pdMS_TO_TICKS(700)); wifiBegin();
            pvsd::resume();
          } else { crumb(ST_RECONNECT); WiFi.reconnect(); crumb(ST_CONNECTING); }
        }
      }
      // prova delle nuove credenziali: confermate dopo 20 s stabili, altrimenti si torna a quelle di prima
      const pvnet::CredAction ca = gTrial.update(now, gWatch.connectedForMs(now));
      if (ca == pvnet::CRED_PROMOTE) { WiFi.setAutoReconnect(true); nvsPromote(); gTrialShown = false; strcpy(gResult, "ok"); Serial.printf("WiFi: la rete \"%s\" funziona: confermata\n", gSsid); }
      else if (ca == pvnet::CRED_REVERT) {
        WiFi.setAutoReconnect(true);
        gTrialShown = false; strcpy(gResult, "failed");                     // (niente scritture in flash: non e' stato salvato niente)
        Serial.printf("WiFi: la rete \"%s\" non funziona: torno a \"%s\"\n", gSsid, gOldSsid[0] ? gOldSsid : "(nessuna)");
        strncpy(gSsid, gOldSsid, sizeof gSsid - 1); strncpy(gPass, gOldPass, sizeof gPass - 1);
        WiFi.disconnect(false); vTaskDelay(pdMS_TO_TICKS(200)); if (gSsid[0]) WiFi.begin(gSsid, gPass);
      }
      if (conn) {
        if (gWatch.connects() != seenConnects) {                                      // appena (ri)collegato
          seenConnects = gWatch.connects(); crumb(ST_CONNECTED);
          Serial.printf("WiFi: collegato a \"%s\", indirizzo %s, segnale %d dBm\n", gSsid, WiFi.localIP().toString().c_str(), WiFi.RSSI());
          if (mdnsUp) { MDNS.end(); mdnsUp = false; }
          if (serverUp) { gServer.close(); serverUp = false; }
        }
        if (!guardConfirmed && gWatch.connectedForMs(now) >= 20000) { guardConfirmed = true; pvnet::guardConfirm(gGuard); Serial.println("WiFi: stabile da 20 s"); }
        if (!mdnsUp) { crumb(ST_MDNS); mdnsUp = MDNS.begin(gHostName); if (mdnsUp) MDNS.addService("http", "tcp", 80); crumb(ST_RUN); }
      }
      if (conn) strncpy(gConnIp, WiFi.localIP().toString().c_str(), sizeof gConnIp - 1); else gConnIp[0] = 0;
      if (gTrial.active() && conn && gWatch.connectedForMs(now) >= 2000 && strcmp(gResult, "trying") == 0) strcpy(gResult, "ok");   // collegata con un indirizzo: lo schermo puo' dirlo subito
      {                                                                       // testo accanto al titolo (e tasto che apre la schermata WiFi)
        char t[24];
        pvnet::screenLabel(t, sizeof t, conn, gConnIp, gWatch.everConnected(), gSsid[0] != 0);
        setScreen(t);
      }
      if (conn && !serverUp) { crumb(ST_SERVER); routes(); gServer.begin(); serverUp = true; crumb(ST_RUN); }
    }
    if (serverUp) gServer.handleClient();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// Avvia il task del WiFi (ritorna subito)
static void begin(const Hooks& h) {
  gHooks = h;
  gPrevStage = (gCrumbMagic == CRUMB_MAGIC && gCrumbStage < ST_N) ? gCrumbStage : 0;     // dove era arrivato il task del WiFi prima del riavvio
  crumb(ST_NONE);
  xTaskCreatePinnedToCore(webTask, "web", 16384, nullptr, 1, &gWebTask, 0);   // 16 KB: il file manager usa nomi lunghi e la SD nello stack di questo task
}

}  // namespace pvweb
