// pv_netlogic.h - Parte indipendente dal WiFi del collegamento di rete (si prova su PC):
//  - guardia contro i riavvii a catena (se l'avvio del WiFi manda in crash la scheda, dopo due tentativi la scheda parte senza WiFi);
//  - sorveglianza della connessione (quando e come riprovare: riconnessione, poi riavvio della radio);
//  - testo JSON dello stato e pagina HTML di controllo.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include <math.h>
#include <atomic>

namespace pvnet {

// ============================ guardia contro i riavvii a catena ============================
// "count" = quanti avvii del WiFi di fila non sono ancora stati confermati stabili. Sta in una memoria che sopravvive ai riavvii per crash
// (RTC_NOINIT) e non e' valida dopo uno spegnimento: in quel caso si riparte da zero.
static const uint32_t GUARD_MAGIC = 0xD65A17C0u;
struct GuardState { uint32_t magic; uint32_t count; };

// crashReset = il riavvio precedente e' stato un panic o un watchdog. Restituisce true se si puo' avviare il WiFi.
static inline bool guardDecide(GuardState& g, bool crashReset) {
  if (g.magic != GUARD_MAGIC) { g.magic = GUARD_MAGIC; g.count = 0; }
  if (!crashReset) g.count = 0;                       // riavvio voluto (caricamento dall'IDE, comando di programmazione, accensione): si riprova
  if (crashReset && g.count >= 2) return false;       // due avvii del WiFi finiti male di seguito: questa volta si parte senza WiFi
  g.count += 1;
  return true;
}
static inline void guardConfirm(GuardState& g) { g.count = 0; }       // il WiFi e' stato collegato e stabile per un po': tutto bene

// ============================ sorveglianza della connessione ============================
enum Action { ACT_NONE = 0, ACT_RECONNECT = 1, ACT_RESTART_RADIO = 2 };
static const uint32_t RECONNECT_AFTER_MS = 12000;       // il core riprova da solo: se dopo 12 s e' ancora giu', si ordina una riconnessione (poi ogni 12 s)
static const uint32_t RESTART_AFTER_MS = 60000;         // dopo 60 s di rete assente si spegne e si riaccende la radio (poi ogni 60 s)

class Watch {
 public:
  void begin(uint32_t now) { downSince_ = now; lastReconnect_ = now; lastRestart_ = now; wasConnected_ = false; }
  Action update(uint32_t now, bool connected) {
    if (connected) {
      if (!wasConnected_) { ++connects_; connectedSince_ = now; if (everConnected_) ++reconnects_; everConnected_ = true; }
      wasConnected_ = true; return ACT_NONE;
    }
    if (wasConnected_) { ++disconnects_; wasConnected_ = false; downSince_ = now; lastReconnect_ = now; lastRestart_ = now; lastDownAt_ = now; return ACT_NONE; }
    const uint32_t down = now - downSince_;
    if (down >= RESTART_AFTER_MS && now - lastRestart_ >= RESTART_AFTER_MS) { lastRestart_ = now; lastReconnect_ = now; ++restarts_; return ACT_RESTART_RADIO; }
    if (down >= RECONNECT_AFTER_MS && now - lastReconnect_ >= RECONNECT_AFTER_MS) { lastReconnect_ = now; return ACT_RECONNECT; }
    return ACT_NONE;
  }
  bool connected() const { return wasConnected_; }
  uint32_t connects() const { return connects_; }
  uint32_t disconnects() const { return disconnects_; }
  uint32_t restarts() const { return restarts_; }
  uint32_t connectedForMs(uint32_t now) const { return wasConnected_ ? now - connectedSince_ : 0; }
  uint32_t downForMs(uint32_t now) const { return wasConnected_ ? 0 : now - downSince_; }     // da quanto la rete manca (dall'avvio, se non si e' mai collegata)
  bool everConnected() const { return everConnected_; }
 private:
  bool wasConnected_ = false, everConnected_ = false;
  uint32_t downSince_ = 0, lastReconnect_ = 0, lastRestart_ = 0, connectedSince_ = 0, lastDownAt_ = 0;
  uint32_t connects_ = 0, disconnects_ = 0, restarts_ = 0, reconnects_ = 0;
};

// ============================ stato in JSON ============================
struct NetStatus {
  char ip[20]; char host[24]; int rssi; uint32_t uptimeS; uint32_t connectedS;
  uint32_t connects, disconnects, restarts;
  int cpu; int xrun; int voices; bool usbMidi; bool seqRunning;
  int slot; char preset[20];
  uint32_t heapFree, psramFree;
  char fw[16];
  char ssid[34]; bool trial;                                // rete in uso, nuove credenziali in prova
  char result[8];                                           // esito dell'ultima configurazione: "", "trying", "ok", "failed"
};

// Scrive la stringa s tra virgolette come testo JSON (escape di virgolette, barre e caratteri di controllo). Restituisce i caratteri scritti.
static inline int jsonString(char* out, size_t n, const char* s) {
  size_t k = 0;
  auto put = [&](char c) { if (k + 1 < n) out[k] = c; ++k; };
  put('"');
  for (; s && *s; ++s) {
    const unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { put('\\'); put((char)c); }
    else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); for (char* p = b; *p; ++p) put(*p); }
    else if (c >= 0x80) put('?');                                       // solo ASCII: i nomi dei preset lo sono
    else put((char)c);
  }
  put('"');
  if (n) out[k < n ? k : n - 1] = 0;
  return (int)k;
}

// Scrive lo stato come oggetto JSON in out (n byte); restituisce la lunghezza (o -1 se non ci sta).
static inline int formatStatus(char* out, size_t n, const NetStatus& s) {
  char ip[48], host[48], pre[96], fw[48], ssid[96], res[24];
  jsonString(res, sizeof res, s.result);
  jsonString(ssid, sizeof ssid, s.ssid);
  jsonString(ip, sizeof ip, s.ip); jsonString(host, sizeof host, s.host); jsonString(pre, sizeof pre, s.preset); jsonString(fw, sizeof fw, s.fw);
  const int w = snprintf(out, n,
    "{\"name\":\"DG-SYNTH\",\"fw\":%s,\"host\":%s,\"ip\":%s,\"ssid\":%s,\"trial\":%s,\"result\":%s,\"rssi\":%d,\"uptime_s\":%u,\"connected_s\":%u,"
    "\"wifi\":{\"connects\":%u,\"disconnects\":%u,\"radio_restarts\":%u},"
    "\"audio\":{\"cpu\":%d,\"xruns\":%d,\"voices\":%d},"
    "\"usb_midi\":%s,\"sequencer\":%s,\"preset\":{\"slot\":%d,\"name\":%s},"
    "\"memory\":{\"heap_free\":%u,\"psram_free\":%u}}",
    fw, host, ip, ssid, s.trial ? "true" : "false", res, s.rssi, (unsigned)s.uptimeS, (unsigned)s.connectedS, (unsigned)s.connects, (unsigned)s.disconnects, (unsigned)s.restarts,
    s.cpu, s.xrun, s.voices, s.usbMidi ? "true" : "false", s.seqRunning ? "true" : "false", s.slot, pre, (unsigned)s.heapFree, (unsigned)s.psramFree);
  return (w < 0 || (size_t)w >= n) ? -1 : w;
}

// ============================ stato completo per la pagina di controllo ============================
struct StateIn {
  const float* v; int nv;                                 // tutti i parametri, normalizzati 0..1, nell'ordine di ParamId
  bool run; int step;                                     // sequencer in corso e step suonato (-1 = nessuno)
  int slot; const char* name; bool dirty;                 // preset corrente e se e' stato modificato
  int cpu, xr, vo; bool usb; int rssi;
  uint32_t up, heap, psram;
  const char* ip; const char* host; const char* fw;
  int id;                                                 // ID della scheda (0-99): nome DG-SYNTH.XX
  int model;                                              // modello di synth (SETTINGS -> SYNTH MODEL): 0 = DG-SYNTH, 1 = PROPHET-5; la pagina mostra il suo pannello
};
// Scrive lo stato come oggetto JSON in out (n byte); restituisce la lunghezza (o -1 se non ci sta).
static inline int formatState(char* out, size_t n, const StateIn& s) {
  size_t k = 0; auto room = [&]() -> size_t { return k < n ? n - k : 0; };
  int w = snprintf(out, n, "{\"v\":["); if (w < 0) return -1; k += (size_t)w;
  for (int i = 0; i < s.nv; ++i) { float x = s.v[i]; if (!(x == x)) x = 0.f; if (x < 0.f) x = 0.f; if (x > 1.f) x = 1.f; w = snprintf(out + k, room(), i ? ",%.4f" : "%.4f", (double)x); if (w < 0 || (size_t)w >= room()) return -1; k += (size_t)w; }
  char nm[64], ip[48], host[48], fw[48];
  jsonString(nm, sizeof nm, s.name ? s.name : ""); jsonString(ip, sizeof ip, s.ip); jsonString(host, sizeof host, s.host); jsonString(fw, sizeof fw, s.fw);
  w = snprintf(out + k, room(), "],\"run\":%d,\"step\":%d,\"slot\":%d,\"name\":%s,\"dirty\":%d,\"cpu\":%d,\"xr\":%d,\"vo\":%d,\"usb\":%d,\"rssi\":%d,\"up\":%u,\"heap\":%u,\"psram\":%u,\"ip\":%s,\"host\":%s,\"fw\":%s,\"id\":%d,\"model\":%d}",
               s.run ? 1 : 0, s.step, s.slot, nm, s.dirty ? 1 : 0, s.cpu, s.xr, s.vo, s.usb ? 1 : 0, s.rssi, (unsigned)s.up, (unsigned)s.heap, (unsigned)s.psram, ip, host, fw, s.id, s.model);
  if (w < 0 || (size_t)w >= room()) return -1;
  return (int)(k + (size_t)w);
}

// ============================ comandi dalla rete ============================
// La pagina web non tocca mai lo schermo ne' le funzioni dell'interfaccia: mette i comandi in una coda (un solo produttore, il task web, e un solo
// consumatore, il ciclo di controllo) e il ciclo di controllo li esegue come se arrivassero dal MIDI o dall'encoder.
enum CmdType : uint8_t { CMD_NONE = 0, CMD_LOAD = 1, CMD_SAVE = 2, CMD_STEP = 3, CMD_SEQ = 4 };
struct Cmd { CmdType type; int16_t a; char name[20]; };
template <int N> class CmdQueue {
 public:
  bool push(const Cmd& c) { const uint8_t h = head_.load(std::memory_order_relaxed), nx = (uint8_t)((h + 1) % N); if (nx == tail_.load(std::memory_order_acquire)) return false; buf_[h] = c; head_.store(nx, std::memory_order_release); return true; }
  bool pop(Cmd& c) { const uint8_t t = tail_.load(std::memory_order_relaxed); if (t == head_.load(std::memory_order_acquire)) return false; c = buf_[t]; tail_.store((uint8_t)((t + 1) % N), std::memory_order_release); return true; }
 private:
  Cmd buf_[N]; std::atomic<uint8_t> head_{0}, tail_{0};
};

// Controlli dei parametri delle richieste (solo cifre, nei limiti; mai un valore non numerico)
static inline bool parseInt(const char* s, int lo, int hi, int& out) {
  if (!s || !*s) return false;
  int sign = 1, i = 0;
  if (s[0] == '-') { sign = -1; i = 1; }
  if (!s[i]) return false;
  long v = 0;
  for (; s[i]; ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    v = v * 10 + (s[i] - '0');
    if (v > 100000) return false;
  }
  v *= sign;
  if (v < lo || v > hi) return false;
  out = (int)v;
  return true;
}
static inline bool parseUnit(const char* s, float& out) {                // numero tra 0 e 1 (si accetta un piccolo scarto e si riporta nell'intervallo)
  if (!s || !*s) return false;
  char* end = nullptr;
  const double v = strtod(s, &end);
  if (end == s || *end) return false;
  if (!(v == v) || v < -0.01 || v > 1.01) return false;
  out = (float)(v < 0 ? 0 : (v > 1 ? 1 : v));
  return true;
}
// Nome del preset: solo ASCII stampabile, senza spazi in testa e in coda, al massimo n-1 caratteri. Restituisce la lunghezza.
static inline int sanitizeName(const char* in, char* out, size_t n) {
  size_t k = 0;
  if (n == 0) return 0;
  for (; in && *in && k + 1 < n; ++in) {
    const unsigned char c = (unsigned char)*in;
    if (c >= 32 && c < 127) out[k++] = (char)c;
  }
  while (k > 0 && out[k - 1] == ' ') --k;
  size_t a = 0;
  while (a < k && out[a] == ' ') ++a;
  if (a) { memmove(out, out + a, k - a); k -= a; }
  out[k] = 0;
  return (int)k;
}

// ============================ credenziali WiFi ============================
// SysEx per impostare la rete dalla pagina dgsynth_receiver.html (via USB-MIDI): F0 7D 'D' 'G' 'S' 10 lunghezza-nome nome... lunghezza-password
// password... checksum(2) F7. Ogni byte del nome e della password e' scritto come due mezzi byte (0..15): qualunque carattere, anche non ASCII, passa.
static const uint8_t SYSEX_WIFI = 0x10;
static inline bool decodeWifiSysex(const uint8_t* d, size_t n, char* ssid, size_t ns, char* pass, size_t np) {
  if (n < 12 || d[0] != 0xF0 || d[n - 1] != 0xF7 || d[1] != 0x7D || d[2] != 'D' || d[3] != 'G' || d[4] != 'S' || d[5] != SYSEX_WIFI) return false;
  size_t p = 6;
  auto field = [&](char* out, size_t cap) -> bool {
    if (p >= n - 1) return false;
    const size_t len = d[p++];
    if (len + 1 > cap || len > 63 || p + len * 2 > n - 3) return false;
    for (size_t i = 0; i < len; ++i) {
      const uint8_t hi = d[p], lo = d[p + 1];
      if (hi > 15 || lo > 15) return false;
      out[i] = (char)((hi << 4) | lo);
      p += 2;
    }
    out[len] = 0;
    return true;
  };
  if (!field(ssid, ns)) return false;
  if (ssid[0] == 0 || strlen(ssid) > 32) return false;
  if (!field(pass, np)) return false;
  if (p + 3 != n) return false;
  uint32_t sum = 0;
  for (size_t i = 5; i < p; ++i) sum += d[i];
  sum &= 0x3FFF;
  return sum == (((uint32_t)d[p] << 7) | d[p + 1]);
}
static inline int encodeWifiSysex(const char* ssid, const char* pass, uint8_t* out) {          // (per i test: la pagina fa lo stesso in JavaScript)
  int n = 0; out[n++] = 0xF0; out[n++] = 0x7D; out[n++] = 'D'; out[n++] = 'G'; out[n++] = 'S'; out[n++] = SYSEX_WIFI;
  for (int f = 0; f < 2; ++f) { const char* t = f ? pass : ssid; const int len = (int)strlen(t); out[n++] = (uint8_t)len; for (int i = 0; i < len; ++i) { out[n++] = ((uint8_t)t[i]) >> 4; out[n++] = ((uint8_t)t[i]) & 15; } }
  uint32_t sum = 0; for (int i = 5; i < n; ++i) sum += out[i]; sum &= 0x3FFF; out[n++] = (uint8_t)(sum >> 7); out[n++] = (uint8_t)(sum & 0x7F); out[n++] = 0xF7; return n;
}

// SysEx per cancellare la rete salvata (pagina dgsynth_receiver.html): F0 7D 'D' 'G' 'S' 11 F7
static const uint8_t SYSEX_WIFI_RESET = 0x11;
static inline bool isWifiResetSysex(const uint8_t* d, size_t n) {
  return n == 7 && d[0] == 0xF0 && d[1] == 0x7D && d[2] == 'D' && d[3] == 'G' && d[4] == 'S' && d[5] == SYSEX_WIFI_RESET && d[6] == 0xF7;
}

// Testo breve accanto al titolo sullo schermo: e' anche il tasto che apre la schermata WiFi, quindi c'e' sempre (anche senza rete: "WIFI SETUP").
static inline void screenLabel(char* out, size_t n, bool conn, const char* ip, bool everConnected, bool hasCreds) {
  if (conn) snprintf(out, n, "%.20s", ip ? ip : "");
  else if (everConnected) snprintf(out, n, "WIFI --");
  else snprintf(out, n, hasCreds ? "WIFI..." : "WIFI SETUP");
}

// Firmware del C6 troppo nuovo per il driver del core (versione principale piu' alta, es. C6 3.0.9 con un core che si aspetta 2.12.3): con questa combinazione il collegamento
// va in crash nel task sdio_process_rx del driver (chiamata a un puntatore nullo). Con una versione sconosciuta (0.0.0: il C6 non ha risposto) non si blocca niente.
static inline bool fwTooNew(const uint32_t host[3], const uint32_t slave[3]) {
  const bool unknown = slave[0] == 0 && slave[1] == 0 && slave[2] == 0;
  return !unknown && slave[0] > host[0];
}

// ---- ricerca delle reti vicine (schermata WiFi sul display): macchina a stati ----
// La ricerca e' asincrona: si avvia, poi a ogni giro si guarda se e' finita. Il core Arduino la dichiara FALLITA da solo dopo 20 volte il tempo massimo per canale (con 150 ms
// erano 3 secondi: sul modulo ESP-Hosted spesso non bastano e la ricerca finiva "senza reti"), e fallisce anche se la scheda sta provando a collegarsi. Qui: tempo per canale
// 300 ms (default del core), al massimo tre tentativi (300, 500, 500 ms) e un tempo limite proprio di 12 secondi; l'esito (n reti, oppure fallita) si ricorda e si mostra.
struct ScanSm {
  enum Act { NONE, START, COLLECT, FAILED };
  bool req = false, running = false;
  uint32_t startedAt = 0;
  uint8_t attempts = 0;
  int lastN = -1;                                             // esito dell'ultima ricerca: >= 0 reti trovate, -1 mai fatta, -2 fallita
  uint32_t dwellMs() const { return attempts == 0 ? 300u : 500u; }
  bool busy() const { return req || running; }
  void request() { if (!running) { req = true; attempts = 0; } }          // se una ricerca e' gia' in corso la richiesta si assorbe: il risultato arriva comunque
  void startFailed() {                                                    // esp_wifi non ha accettato la ricerca
    running = false;
    if (attempts < 2) { ++attempts; req = true; } else lastN = -2;
  }
  // scanComplete: -1 in corso, -2 fallita, >= 0 numero di reti (solo se running). canScan: nessuna prova di collegamento in corso.
  Act step(uint32_t now, bool canScan, int scanComplete) {
    if (running) {
      if (scanComplete == 0 && attempts < 2) {                           // zero reti: sul modulo ESP-Hosted la PRIMA ricerca spesso torna vuota e la seconda trova tutto; si riprova da soli
        running = false; ++attempts; req = true; return NONE;                // (l'elenco di prima resta com'e': non si svuota per una ricerca che e' tornata vuota)
      }
      if (scanComplete >= 0) { running = false; lastN = scanComplete; return COLLECT; }
      if (scanComplete == -2 || now - startedAt > 12000u) {
        running = false;
        if (attempts < 2) { ++attempts; req = true; return NONE; }        // un altro tentativo, con piu' tempo per canale
        lastN = -2; return FAILED;
      }
      return NONE;
    }
    if (req && canScan) { req = false; running = true; startedAt = now; return START; }
    return NONE;
  }
};

// Prova di nuove credenziali: se dopo 20 s di collegamento stabile vanno bene si confermano, se in 45 s non collegano si torna alle vecchie
// (cosi' una password sbagliata non toglie la scheda dalla rete).
enum CredAction { CRED_NONE = 0, CRED_PROMOTE = 1, CRED_REVERT = 2 };
static const uint32_t TRIAL_STABLE_MS = 20000, TRIAL_TIMEOUT_MS = 45000;
class CredTrial {
 public:
  void start(uint32_t now) { active_ = true; since_ = now; }
  bool active() const { return active_; }
  CredAction update(uint32_t now, uint32_t connectedForMs) {
    if (!active_) return CRED_NONE;
    if (connectedForMs >= TRIAL_STABLE_MS) { active_ = false; return CRED_PROMOTE; }
    if (now - since_ >= TRIAL_TIMEOUT_MS) { active_ = false; return CRED_REVERT; }
    return CRED_NONE;
  }
 private:
  bool active_ = false; uint32_t since_ = 0;
};

// ============================ pagina web (fase 0: stato) ============================
static const char PAGE_HTML[] = R"HTMLPAGE(<!DOCTYPE html>
<html lang="it"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>DG-SYNTH</title>
<style>
:root{--bg:#f6f5f1;--fg:#1b1b1a;--mut:#6a6a64;--card:#fff;--line:#d9d7cf;--acc:#b86a00;--ok:#1f7a3a;--bad:#b3261e;color-scheme:light}
@media(prefers-color-scheme:dark){:root{--bg:#16161a;--fg:#ecebe6;--mut:#9a9a92;--card:#202026;--line:#34343c;--acc:#f0a030;--ok:#5fc27a;--bad:#ff7b72;color-scheme:dark}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.5 system-ui,-apple-system,"Segoe UI",sans-serif}
main{max-width:720px;margin:0 auto;padding:26px 16px 50px}h1{font-size:22px;margin:0 0 2px}h1 span{color:var(--acc)}
.sub{color:var(--mut);margin:0 0 18px}.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px 16px;margin-bottom:14px}
.card h2{margin:0 0 8px;font-size:12px;text-transform:uppercase;letter-spacing:.08em;color:var(--mut)}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px}.k{color:var(--mut);font-size:12px}.v{font-size:18px;font-weight:600}
.ok{color:var(--ok)}.bad{color:var(--bad)}code{background:var(--bg);padding:1px 5px;border-radius:4px}
</style></head><body><main>
<h1>DG-SYNTH <span>·</span> in rete</h1><p class="sub" id="line">collegamento in corso...</p>
<div class="card"><h2>Rete</h2><div class="grid">
<div><div class="k">Indirizzo</div><div class="v" id="ip">-</div></div><div><div class="k">Segnale</div><div class="v" id="rssi">-</div></div>
<div><div class="k">Collegato da</div><div class="v" id="conn">-</div></div><div><div class="k">Riconnessioni</div><div class="v" id="rec">-</div></div></div></div>
<div class="card"><h2>Sintetizzatore</h2><div class="grid">
<div><div class="k">Preset</div><div class="v" id="preset">-</div></div><div><div class="k">CPU audio</div><div class="v" id="cpu">-</div></div>
<div><div class="k">Buchi audio</div><div class="v" id="xr">-</div></div><div><div class="k">Voci</div><div class="v" id="voices">-</div></div>
<div><div class="k">Sequencer</div><div class="v" id="seq">-</div></div><div><div class="k">USB MIDI</div><div class="v" id="usb">-</div></div>
<div><div class="k">Memoria libera</div><div class="v" id="mem">-</div></div><div><div class="k">Acceso da</div><div class="v" id="up">-</div></div></div></div>
<p class="sub">Dati in tempo reale da <code>/status</code>. I controlli a distanza arrivano nella prossima versione.</p>
</main><script>
function fmt(s){s=Math.floor(s);var h=Math.floor(s/3600),m=Math.floor(s%3600/60);return h?h+" h "+m+" min":m?m+" min "+(s%60)+" s":s+" s"}
function set(id,t,c){var e=document.getElementById(id);if(e){e.textContent=t;if(c!==undefined)e.className="v "+c}}
function show(d){
  set("ip",d.ip);set("rssi",d.rssi+" dBm",d.rssi>-70?"ok":d.rssi>-80?"":"bad");set("conn",fmt(d.connected_s));set("rec",d.wifi.disconnects+" cadute, "+d.wifi.radio_restarts+" riavvii radio");
  set("preset",(d.preset.slot<10?"0":"")+d.preset.slot+" "+d.preset.name);set("cpu",d.audio.cpu+" %");set("xr",String(d.audio.xruns),d.audio.xruns>0?"bad":"ok");set("voices",String(d.audio.voices));
  set("seq",d.sequencer?"in corso":"fermo");set("usb",d.usb_midi?"collegato":"no");set("mem",Math.round(d.memory.heap_free/1024)+" KB + "+Math.round(d.memory.psram_free/1048576*10)/10+" MB");set("up",fmt(d.uptime_s));
  document.getElementById("line").textContent=d.host+".local \u00b7 firmware "+d.fw;
}
var statusPrompted=false;
async function poll(){try{var key='';try{key=sessionStorage.getItem('dgs_token')||''}catch(e){}var run=()=>fetch('/status',{headers:{'X-DG-Token':key}});var r=await run();if(r.status===401&&!statusPrompted){statusPrompted=true;key=prompt('Chiave di accesso del dispositivo:')||'';if(key){try{sessionStorage.setItem('dgs_token',key)}catch(e){}r=await run()}}if(!r.ok)throw new Error(r.status===503?'Accesso web disabilitato: configura PV_WEB_TOKEN':'accesso non riuscito');show(await r.json());document.getElementById('line').className='sub'}catch(e){document.getElementById('line').textContent=e.message||'nessuna risposta dalla scheda...';document.getElementById('line').className='sub bad'}}
poll();setInterval(poll,1500);
</script></body></html>
)HTMLPAGE";

}  // namespace pvnet
