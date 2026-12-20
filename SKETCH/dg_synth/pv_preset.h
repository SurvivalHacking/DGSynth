// pv_preset.h - Preset e ultimo suono: formato dei dati, interfaccia di memorizzazione, salvataggio automatico.
// Indipendente da hardware: la memorizzazione vera (flash, SD...) implementa pvp::Store (vedi pv_storage_esp.h).
#pragma once
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include "pv_dsp.h"

namespace pvp {

static const int MAX_SLOTS = 99;          // preset 1..99
static const int NAME_LEN = 16;
static const uint32_t MAGIC_V1 = 0x31504744u;   // "DGP1": VOICES era un interruttore a 2 posizioni (MONO/POLY)
static const uint32_t MAGIC_V2 = 0x32504744u;   // "DGP2": VOICES a 4 posizioni (MONO/POLY/UNISON/UNISON+)
static const uint32_t MAGIC_V3 = 0x33504744u;   // "DGP3": VOICES a 3 posizioni (MONO/UNISON/POLY) + effetti; il sequencer (se c'e') ha le ottave a 5 posizioni
static const uint32_t MAGIC = 0x34504744u;      // "DGP4": come la v3, ma le ottave del sequencer hanno 6 posizioni (0 = OFF, la pausa)

struct Preset {
  char name[NAME_LEN + 1];
  float v[pv::P_COUNT];                   // valori normalizzati 0..1, nell'ordine di pv::ParamId
};

// Dove si salvano i preset (e l'ultimo stato). Gli slot vanno da 1 a MAX_SLOTS.
struct Store {
  virtual bool available() = 0;
  virtual bool read(int slot, Preset& p) = 0;       // false = vuoto o danneggiato
  virtual bool write(int slot, const Preset& p) = 0;
  virtual bool readLast(Preset& p, int& slot) = 0;
  virtual bool writeLast(const Preset& p, int slot) = 0;
  // marcatori: piccoli segni persistenti ("e' gia' stato fatto"), per esempio la scrittura iniziale dei preset di fabbrica
  virtual bool hasMarker(int id) { (void)id; return false; }
  virtual bool setMarker(int id) { (void)id; return false; }
  // memoria del modello di synth (SETTINGS -> SYNTH MODEL): ogni modello ha i suoi 99 slot e il suo ultimo suono. 0 = DG-SYNTH
  virtual void setBank(int b) { (void)b; }
  virtual ~Store() {}
};

// ---- formato binario: intestazione, N valori float, checksum. N puo' crescere nelle versioni future:
// un file con meno parametri di quelli attuali si carica comunque (i nuovi prendono il valore predefinito).
static const size_t HDR_SIZE = 4 + 2 + 2 + (NAME_LEN + 4);            // firma, numero parametri, slot, nome
static const int MAX_FILE_PARAMS = 128;
static const size_t MAX_BLOB = HDR_SIZE + MAX_FILE_PARAMS * 4 + 4;

static inline uint32_t fnv(const uint8_t* d, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i) { h ^= d[i]; h *= 16777619u; }
  return h;
}

// Sequencer della versione precedente (firma v3): le ottave avevano 5 posizioni (2..6). Ora ne hanno 6: la posizione 0 e' OFF (pausa) e le
// ottave 2..6 sono le posizioni 1..5. Una sequenza mai modificata (la vecchia melodia predefinita, a 120 BPM) prende la nuova melodia
// predefinita; una modificata conserva note e step e si sposta di una posizione (cosi' suona esattamente com'era).
static inline void migrateSeqV3(Preset& p) {
  static const uint8_t OLD[16] = {48, 55, 60, 63, 62, 58, 55, 53, 51, 48, 48, 48, 48, 48, 48, 48};   // vecchia melodia predefinita
  bool untouched = fabsf(p.v[pv::P_SEQ_TEMPO] - 0.6021f) < 2e-3f && fabsf(p.v[pv::P_SEQ_LEN] - 0.6f) < 1e-3f && p.v[pv::P_SEQ_TRANSPOSE] < 0.5f;
  for (int i = 0; i < 16 && untouched; ++i) {
    if (fabsf(p.v[pv::P_SEQ_OCT0 + i] - (float)((OLD[i] - 36) / 12) / 4.f) > 1e-3f) untouched = false;
    if (fabsf(p.v[pv::P_SEQ_NOTE0 + i] - (float)((OLD[i] - 36) % 12) / 11.f) > 1e-3f) untouched = false;
  }
  if (untouched) {
    for (int id = pv::P_SEQ_TEMPO; id < pv::P_COUNT; ++id) p.v[id] = pv::PARAMS[id].defNorm;
    return;
  }
  for (int i = 0; i < 16; ++i) {
    const int idx = (int)(p.v[pv::P_SEQ_OCT0 + i] * 4.f + 0.5f);
    p.v[pv::P_SEQ_OCT0 + i] = (float)(idx + 1) / 5.f;
  }
}

// Esportazione di un preset come testo (per copiarlo dal monitor seriale): tutti i valori con 9 cifre significative, che per un float si
// rileggono identici. Scrive in out (almeno EXPORT_LINE byte) e restituisce la lunghezza.
static const int EXPORT_LINE = 1600;
static inline int exportValues(const Preset& p, char* out, size_t n) {
  int len = 0;
  for (int i = 0; i < pv::P_COUNT; ++i) {
    const int w = snprintf(out + len, n - (size_t)len, i ? " %.9g" : "%.9g", (double)p.v[i]);
    if (w < 0 || (size_t)w >= n - (size_t)len) break;
    len += w;
  }
  return len;
}

// SysEx di un preset (esportazione via USB-MIDI): F0 7D 'D' 'G' 'S' 01 slot lunghezza-nome nome... numero-valori valori... checksum(2) F7.
// Ogni valore e' un float a 32 bit in 5 byte da 7 bit (i 4 bit alti nell'ultimo); il checksum e' la somma dei byte dal tipo ai valori, modulo 16384,
// in due byte da 7 bit. Uno slot vuoto e' F0 7D 'D' 'G' 'S' 02 slot F7. Scrive in out (almeno SYSEX_MAX byte) e restituisce la lunghezza.
static const int SYSEX_MAX = 8 + NAME_LEN + 1 + MAX_FILE_PARAMS * 5 + 3;
static inline int sysexEncode(const Preset& p, int slot, uint8_t* out) {
  int n = 0;
  out[n++] = 0xF0; out[n++] = 0x7D; out[n++] = 'D'; out[n++] = 'G'; out[n++] = 'S';
  const int sumFrom = n;
  out[n++] = 0x01; out[n++] = (uint8_t)(slot & 0x7F);
  int nl = 0; while (nl < NAME_LEN && p.name[nl]) ++nl;
  out[n++] = (uint8_t)nl;
  for (int i = 0; i < nl; ++i) { const uint8_t c = (uint8_t)p.name[i]; out[n++] = (c >= 32 && c < 127) ? c : '?'; }
  out[n++] = (uint8_t)pv::P_COUNT;
  for (int i = 0; i < pv::P_COUNT; ++i) {
    uint32_t b; memcpy(&b, &p.v[i], 4);
    out[n++] = (uint8_t)(b & 0x7F); out[n++] = (uint8_t)((b >> 7) & 0x7F); out[n++] = (uint8_t)((b >> 14) & 0x7F);
    out[n++] = (uint8_t)((b >> 21) & 0x7F); out[n++] = (uint8_t)((b >> 28) & 0x0F);
  }
  uint32_t sum = 0; for (int i = sumFrom; i < n; ++i) sum += out[i];
  sum &= 0x3FFF; out[n++] = (uint8_t)(sum >> 7); out[n++] = (uint8_t)(sum & 0x7F);
  out[n++] = 0xF7;
  return n;
}
// conferma di ricezione della richiesta: F0 7D 'D' 'G' 'S' 03 F7 (cosi' chi chiede sa subito se la scheda ha capito)
static inline int sysexAck(uint8_t* out) {
  out[0] = 0xF0; out[1] = 0x7D; out[2] = 'D'; out[3] = 'G'; out[4] = 'S'; out[5] = 0x03; out[6] = 0xF7;
  return 7;
}
// testo breve (informazioni di rete): F0 7D 'D' 'G' 'S' 04 lunghezza caratteri... F7 (solo ASCII stampabile, al massimo 60 caratteri)
static inline int sysexText(const char* s, uint8_t* out) {
  int n = 0; out[n++] = 0xF0; out[n++] = 0x7D; out[n++] = 'D'; out[n++] = 'G'; out[n++] = 'S'; out[n++] = 0x04;
  int len = 0; while (s && s[len] && len < 60) ++len;
  out[n++] = (uint8_t)len;
  for (int i = 0; i < len; ++i) { const uint8_t c = (uint8_t)s[i]; out[n++] = (c >= 32 && c < 127) ? c : '?'; }
  out[n++] = 0xF7; return n;
}
static inline int sysexEmpty(int slot, uint8_t* out) {
  out[0] = 0xF0; out[1] = 0x7D; out[2] = 'D'; out[3] = 'G'; out[4] = 'S'; out[5] = 0x02; out[6] = (uint8_t)(slot & 0x7F); out[7] = 0xF7;
  return 8;
}

// scrive in out (almeno MAX_BLOB byte) e restituisce la dimensione
static inline size_t pack(const Preset& p, int slot, uint8_t* out) {
  memset(out, 0, MAX_BLOB);
  const uint32_t magic = MAGIC;
  const uint16_t count = (uint16_t)pv::P_COUNT;
  const int16_t sl = (int16_t)slot;
  memcpy(out, &magic, 4);
  memcpy(out + 4, &count, 2);
  memcpy(out + 6, &sl, 2);
  memcpy(out + 8, p.name, NAME_LEN);
  memcpy(out + HDR_SIZE, p.v, sizeof(float) * pv::P_COUNT);
  const size_t body = HDR_SIZE + sizeof(float) * pv::P_COUNT;
  const uint32_t sum = fnv(out, body);
  memcpy(out + body, &sum, 4);
  return body + 4;
}

static inline bool unpack(const uint8_t* in, size_t n, Preset& p, int& slot) {
  if (n < HDR_SIZE + 4 || n > MAX_BLOB) return false;
  uint32_t magic; uint16_t count; int16_t sl;
  memcpy(&magic, in, 4); memcpy(&count, in + 4, 2); memcpy(&sl, in + 6, 2);
  if ((magic != MAGIC && magic != MAGIC_V3 && magic != MAGIC_V2 && magic != MAGIC_V1) || count == 0 || count > MAX_FILE_PARAMS) return false;
  const size_t body = HDR_SIZE + (size_t)count * 4;
  if (n != body + 4) return false;
  uint32_t sum;
  memcpy(&sum, in + body, 4);
  if (sum != fnv(in, body)) return false;
  memset(&p, 0, sizeof p);
  memcpy(p.name, in + 8, NAME_LEN);
  p.name[NAME_LEN] = 0;
  for (int i = 0; i < pv::P_COUNT; ++i) {
    float x = pv::PARAMS[i].defNorm;                                  // parametro assente nel file: predefinito
    if (i < (int)count) { memcpy(&x, in + HDR_SIZE + (size_t)i * 4, 4); }
    p.v[i] = (x >= 0.f && x <= 1.f) ? x : pv::PARAMS[i].defNorm;      // fuori scala (o NaN): predefinito
  }
  if (magic == MAGIC_V1) {                                             // MONO/POLY a 2 posizioni: 1.0 era POLY (ora l'ultima posizione, sempre 1.0)
    p.v[pv::P_POLY] = (p.v[pv::P_POLY] >= 0.5f) ? 1.f : 0.f;
  } else if (magic == MAGIC_V2) {                                      // 4 posizioni: MONO, POLY, UNISON, UNISON+  ->  MONO, UNISON, POLY
    const int idx = (int)(p.v[pv::P_POLY] * 3.f + 0.5f);
    p.v[pv::P_POLY] = (idx == 0) ? 0.f : (idx == 1 ? 1.f : 0.5f);
  }
  if (count <= (uint16_t)pv::P_AENV_ATTACK) {                         // i file precedenti hanno al massimo 52 parametri (i nuovi 58)                              // preset salvato prima del secondo inviluppo (AMP separato):
    p.v[pv::P_AENV_ATTACK]  = p.v[pv::P_ATTACK];                       // l'inviluppo dell'AMP riceve gli stessi tempi e lo stesso sustain
    p.v[pv::P_AENV_DECAY]   = p.v[pv::P_DECAY];                        // dell'unico inviluppo di prima (che comandava anche l'ampiezza):
    p.v[pv::P_AENV_SUSTAIN] = p.v[pv::P_SUSTAIN];                      // il suono resta identico.
    p.v[pv::P_AENV_RELEASE] = p.v[pv::P_RELEASE];
    p.v[pv::P_AMP_ENV] = (p.v[pv::P_AMP_MODE] >= 0.5f) ? 0.f : 1.f;    // VCA su GATE -> AMP ENV a zero (solo gate); su ENV -> inviluppo pieno
    p.v[pv::P_AMP_LFO] = 0.f;
  }
  if (magic != MAGIC && count > (uint16_t)pv::P_SEQ_TEMPO) migrateSeqV3(p);   // file con il sequencer della versione a 5 posizioni d'ottava
  slot = sl;
  return true;
}

// ---- collegamento con il motore ----
static inline void capture(const pv::Engine& e, Preset& p) {
  for (int i = 0; i < pv::P_COUNT; ++i) p.v[i] = e.getParam((pv::ParamId)i);
}
// I volumi OUT e SPK non sono "del suono" ma dell'impianto: richiamare un preset non li cambia
// (cosi' un preset non puo' alzare di colpo l'altoparlante); tornano invece com'erano con l'ultimo stato.
static inline bool isGlobal(int id) { return id == pv::P_VOLUME || id == pv::P_SPK_VOLUME; }
static inline void apply(pv::Engine& e, const Preset& p, bool includeGlobals = false) {
  for (int i = 0; i < pv::P_COUNT; ++i)
    if (includeGlobals || !isGlobal(i)) e.setParam((pv::ParamId)i, p.v[i]);
}
static inline void defaults(Preset& p, const char* name) {
  memset(&p, 0, sizeof p);
  strncpy(p.name, name, NAME_LEN);
  for (int i = 0; i < pv::P_COUNT; ++i) p.v[i] = pv::PARAMS[i].defNorm;
}
static inline bool sameValues(const float* a, const float* b) {     // ignora i volumi globali
  for (int i = 0; i < pv::P_COUNT; ++i) if (!isGlobal(i) && fabsf(a[i] - b[i]) > 1e-3f) return false;
  return true;
}

// ---- salvataggio automatico dell'ultimo suono ----
// Si chiama spesso con i valori correnti: dice di salvare solo quando qualcosa e' cambiato, il valore e' fermo
// da almeno holdMs e il synth e' a riposo (nessuna nota), cosi' una scrittura in flash non disturba chi suona.
// La scrittura in flash blocca per qualche decina di ms l'accesso alla memoria esterna (e il pannello puo' avere un
// lampo): per questo si aspetta un po' di piu' prima di scrivere.
struct AutoSaver {
  uint32_t hash = 0, savedHash = 0, changedAt = 0;
  uint32_t holdMs = 6000;
  bool primed = false;

  static uint32_t hashOf(const float* v, int n, int slot) {
    uint32_t h = 2166136261u ^ (uint32_t)slot;
    for (int i = 0; i < n; ++i) { h ^= (uint32_t)(int)(v[i] * 1000.f + 0.5f); h *= 16777619u; }
    return h;
  }
  void prime(const float* v, int n, int slot) { hash = savedHash = hashOf(v, n, slot); primed = true; }
  bool tick(uint32_t now, const float* v, int n, int slot, bool idle) {
    uint32_t h = hashOf(v, n, slot);
    if (!primed) { prime(v, n, slot); return false; }
    if (h != hash) { hash = h; changedAt = now; }
    return hash != savedHash && now - changedAt >= holdMs && idle;
  }
  void saved(bool success = true) { if (success) savedHash = hash; }  // una scrittura fallita resta da ritentare
};

}  // namespace pvp
