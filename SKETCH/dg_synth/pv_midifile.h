// pv_midifile.h - File MIDI: lettura (SMF formato 0, 1 e 2, anche dentro un contenitore RIFF .rmi), riproduzione sul motore, scrittura delle sequenze in MID e CSV, intestazione WAV.
//
// Lettura: tutto il file sta in memoria e diventa un elenco di eventi in millisecondi. Dopo il caricamento la SD non serve piu': la riproduzione non puo' essere disturbata dalla scheda.
// Riproduzione: solo note, pedale (CC 64) e pitch bend. Gli altri CC NON passano: nel parser MIDI dal vivo muovono le manopole del preset e il CC 118 chiede la modalita' programmazione,
// e un file non deve poter fare ne' l'una ne' l'altra cosa.
// Tutti i canali suonano sullo stesso motore (timbro unico). Il pitch bend vale per tutte le voci: si applica solo se il file ha un solo canale melodico.
// Indipendente dall'hardware: si prova su PC.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "pv_dsp.h"

namespace pvmf {

struct Event { uint32_t t; uint8_t st, a, b, c; };         // t: tick durante la lettura, poi millisecondi. st: 0x8n, 0x9n, 0xBn (solo pedale), 0xEn; 0xFF = tempo, 0xFE = fine traccia (solo durante la lettura)

struct Song {
  Event* ev = nullptr;
  uint32_t n = 0, durMs = 0, notes = 0;
  uint16_t chanMask = 0, bpm = 120;
  bool bendOk = false;
  char title[48] = "";
};

enum ParseResult { PR_OK = 0, PR_NOT_MIDI, PR_NO_NOTES, PR_NO_MEMORY };
typedef void* (*AllocFn)(size_t);
typedef void (*FreeFn)(void*);
typedef void (*PumpFn)();                                  // chiamata ogni tanto durante i lavori lunghi (la lettura gira in un task a bassa priorita' e deve lasciare respirare gli altri)

static inline uint32_t be32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static inline uint32_t be16(const uint8_t* p) { return ((uint32_t)p[0] << 8) | p[1]; }

// numero a lunghezza variabile, senza mai uscire dal file
static inline uint32_t vlq(const uint8_t*& p, const uint8_t* e) {
  uint32_t v = 0;
  for (int i = 0; i < 4 && p < e; ++i) { const uint8_t b = *p++; v = (v << 7) | (b & 0x7F); if (!(b & 0x80)) break; }
  return v;
}

// Percorre una traccia e chiama f(tick, st, a, b, c) per ogni evento utile. Restituisce il tick finale. title: il primo nome di traccia, se title non e' nullo.
template <class F>
static uint32_t walkTrack(const uint8_t* p, const uint8_t* e, uint32_t tick, F&& f, char* title, size_t titleSz) {
  uint8_t run = 0;
  while (p < e) {
    tick += vlq(p, e);
    if (p >= e) break;
    uint8_t st = *p;
    if (st & 0x80) ++p;
    else if (run) st = run;
    else { ++p; continue; }                                // dato senza stato: file rovinato, si cerca il prossimo stato
    if (st == 0xFF) {
      if (p >= e) break;
      const uint8_t type = *p++;
      uint32_t len = vlq(p, e);
      if (len > (uint32_t)(e - p)) len = (uint32_t)(e - p);
      if (type == 0x51 && len == 3) f(tick, (uint8_t)0xFF, p[0], p[1], p[2]);
      else if (type == 0x03 && title && !title[0]) {
        size_t k = 0;
        for (uint32_t i = 0; i < len && k + 1 < titleSz; ++i) { const uint8_t c = p[i]; title[k++] = (c >= 32 && c < 127) ? (char)c : ' '; }
        while (k > 0 && title[k - 1] == ' ') --k;
        title[k] = 0;
      }
      p += len; run = 0;
      if (type == 0x2F) break;
      continue;
    }
    if (st == 0xF0 || st == 0xF7) {                        // SysEx: si salta
      uint32_t len = vlq(p, e);
      if (len > (uint32_t)(e - p)) len = (uint32_t)(e - p);
      p += len; run = 0;
      continue;
    }
    if (st > 0xF0) { run = 0; p += st == 0xF2 ? 2 : ((st == 0xF1 || st == 0xF3) ? 1 : 0); if (p > e) p = e; continue; }
    run = st;
    const uint8_t type = st & 0xF0;
    const int need = (type == 0xC0 || type == 0xD0) ? 1 : 2;
    if ((int)(e - p) < need) break;
    const uint8_t d1 = p[0] & 0x7F, d2 = need > 1 ? (p[1] & 0x7F) : 0;
    p += need;
    if (type == 0x90 && d2 > 0) f(tick, st, d1, d2, (uint8_t)0);
    else if (type == 0x90 || type == 0x80) f(tick, (uint8_t)(0x80 | (st & 0x0F)), d1, (uint8_t)0, (uint8_t)0);
    else if (type == 0xB0 && d1 == 64) f(tick, st, d1, d2, (uint8_t)0);
    else if (type == 0xE0) f(tick, st, d1, d2, (uint8_t)0);
  }
  return tick;
}

// A pari tick: prima il tempo, poi i rilasci, poi pedale e bend, infine le note (una nota che finisce e riparte sullo stesso tick non si taglia da sola)
static inline int rankOf(uint8_t st) { if (st == 0xFF) return 0; const uint8_t t = st & 0xF0; return t == 0x80 ? 1 : (t == 0x90 ? 3 : 2); }
static inline bool before(const Event& a, const Event& b) { return a.t != b.t ? a.t < b.t : rankOf(a.st) < rankOf(b.st); }

// Fusione dal basso verso l'alto, stabile. tmp ha n elementi. Restituisce dove sta il risultato (ev o tmp).
static Event* mergeSort(Event* ev, Event* tmp, uint32_t n, PumpFn pump) {
  Event* src = ev; Event* dst = tmp; uint32_t work = 0;
  for (uint32_t w = 1; w < n; w = w * 2) {
    for (uint32_t lo = 0; lo < n; lo += 2 * w) {
      const uint32_t mid = lo + w < n ? lo + w : n, hi = lo + 2 * w < n ? lo + 2 * w : n;
      uint32_t i = lo, j = mid, k = lo;
      while (i < mid && j < hi) dst[k++] = before(src[j], src[i]) ? src[j++] : src[i++];
      while (i < mid) dst[k++] = src[i++];
      while (j < hi) dst[k++] = src[j++];
      work += hi - lo;
      if (work >= 8192) { work = 0; if (pump) pump(); }
    }
    Event* t = src; src = dst; dst = t;
  }
  return src;
}

// Legge il file. In caso di esito PR_OK song.ev e' da liberare con freeFn.
static ParseResult parse(const uint8_t* d, size_t len, Song& s, AllocFn allocFn, FreeFn freeFn, PumpFn pump) {
  s = Song();
  size_t ofs = 0; bool found = false;                      // l'intestazione puo' stare piu' avanti: contenitore RIFF (.rmi)
  for (size_t i = 0; i + 14 <= len && i < 4096; ++i) if (!memcmp(d + i, "MThd", 4)) { ofs = i; found = true; break; }
  if (!found) return PR_NOT_MIDI;
  const uint32_t hdrLen = be32(d + ofs + 4);
  if (hdrLen < 6 || hdrLen > len - ofs - 8) return PR_NOT_MIDI;
  const uint32_t format = be16(d + ofs + 8), division = be16(d + ofs + 12);
  if (format > 2 || division == 0) return PR_NOT_MIDI;
  uint64_t div = division;                                 // tick per semiminima
  const bool smpte = (division & 0x8000) != 0;
  if (smpte) {                                             // tempo assoluto: fotogrammi al secondo x tick per fotogramma, e gli eventi di tempo non contano
    const int fps = -(int8_t)(division >> 8), res = division & 0xFF;
    if (fps <= 0 || res <= 0) return PR_NOT_MIDI;
    div = (uint64_t)fps * (uint64_t)res;
  }
  const uint8_t* const end = d + len;
  const uint8_t* const first = d + ofs + 8 + hdrLen;

  // primo giro: quanti eventi?
  uint32_t count = 0, base = 0; char title[sizeof s.title] = "";
  auto eachTrack = [&](auto&& onEv) {
    const uint8_t* p = first; base = 0; bool nameFromFirst = false;
    while ((size_t)(end - p) >= 8) {
      uint32_t tl = be32(p + 4);
      const bool isTrack = !memcmp(p, "MTrk", 4);
      const uint8_t* body = p + 8;
      if (tl > (uint32_t)(end - body)) tl = (uint32_t)(end - body);
      if (isTrack) {
        const uint32_t last = walkTrack(body, body + tl, base, onEv, nameFromFirst ? nullptr : title, sizeof title);
        onEv(last, (uint8_t)0xFE, (uint8_t)0, (uint8_t)0, (uint8_t)0);  // conserva anche le pause finali
        nameFromFirst = title[0] != 0;
        if (format == 2) base = last;                      // formato 2: le tracce sono brani uno dopo l'altro
      }
      p = body + tl;
    }
  };
  eachTrack([&](uint32_t, uint8_t, uint8_t, uint8_t, uint8_t) { ++count; });
  if (count == 0) return PR_NO_NOTES;
  if (pump) pump();

  // secondo giro: gli eventi
  Event* ev = (Event*)allocFn(count * sizeof(Event));
  Event* tmp = (Event*)allocFn(count * sizeof(Event));
  if (!ev || !tmp) { if (ev) freeFn(ev); if (tmp) freeFn(tmp); return PR_NO_MEMORY; }
  uint32_t w = 0;
  eachTrack([&](uint32_t t, uint8_t st, uint8_t a, uint8_t b, uint8_t c) { if (w < count) { ev[w].t = t; ev[w].st = st; ev[w].a = a; ev[w].b = b; ev[w].c = c; ++w; } });
  if (pump) pump();
  Event* sorted = mergeSort(ev, tmp, w, pump);
  Event* other = sorted == ev ? tmp : ev;
  freeFn(other);

  // terzo giro: da tick a millisecondi, togliendo tempo e marcatori di fine traccia
  uint64_t us = 0, rem = 0, tempo = smpte ? 1000000u : 500000u; uint32_t lastTick = 0, out = 0; bool bpmSet = false;
  for (uint32_t i = 0; i < w; ++i) {
    const Event e = sorted[i];
    rem += (uint64_t)(e.t - lastTick) * tempo;               // il resto della divisione si tiene: troncando a ogni evento, su un file lungo il brano andrebbe via via fuori tempo
    us += rem / div;
    rem %= div;
    lastTick = e.t;
    if (e.st == 0xFF) {
      const uint32_t v = ((uint32_t)e.a << 16) | ((uint32_t)e.b << 8) | e.c;
      if (!smpte && v > 0) { tempo = v; if (!bpmSet) { bpmSet = true; s.bpm = (uint16_t)(60000000u / v); } }
      continue;
    }
    const uint64_t ms64 = us / 1000u;
    const uint32_t ms = ms64 > 0xFFFF0000u ? 0xFFFF0000u : (uint32_t)ms64;   // un file rovinato puo' dare tempi enormi: l'ordine non deve rompersi
    if (ms > s.durMs) s.durMs = ms;
    if (e.st == 0xFE) continue;
    if ((e.st & 0xF0) == 0x90) { ++s.notes; s.chanMask |= (uint16_t)(1u << (e.st & 0x0F)); }
    sorted[out] = e; sorted[out].t = ms; ++out;
    if ((i & 0x3FFF) == 0x3FFF && pump) pump();
  }
  if (s.notes == 0) { freeFn(sorted); s = Song(); return PR_NO_NOTES; }
  s.ev = sorted; s.n = out;
  memcpy(s.title, title, sizeof s.title);
  uint16_t melodic = s.chanMask & (uint16_t)~(1u << 9);
  s.bendOk = melodic != 0 && (melodic & (melodic - 1)) == 0;
  return PR_OK;
}

// ---------------------------------------------------------------------------
// Riproduzione. Tutte le funzioni si chiamano dallo stesso task (quello di controllo).
// ---------------------------------------------------------------------------
class Player {
 public:
  enum { MAX_PER_TICK = 24 };                              // la coda del motore ha 63 posti e si svuota ogni 1,33 ms: mai riempirla, una nota spenta persa resterebbe accesa
  bool drums = false;                                      // canale 10: suona sulla batteria sintetizzata (pv_drums.h), non sul timbro del synth. Di partenza spento
  int speed = 100;                                         // velocita' in percentuale
  typedef void (*DrumFn)(uint8_t note, uint8_t vel);       // un colpo di batteria; (0, 0) = taglia tutto

  void begin(pv::Engine* e) { eng_ = e; }
  void setDrumFn(DrumFn f) { drumFn_ = f; }
  void setSong(const Song& s) { stop(); song_ = s; }
  const Song& song() const { return song_; }
  bool loaded() const { return song_.ev != nullptr; }
  bool playing() const { return playing_; }
  uint32_t posMs() const { return pos_; }
  bool takeEnded() { const bool e = ended_; ended_ = false; return e; }
  int soundingNotes() const { int n = 0; for (int k = 0; k < 128; ++k) if (count_[k] || held_[k]) ++n; return n; }

  void play(uint32_t now) { if (!song_.ev) return; if (idx_ >= song_.n && pos_ >= song_.durMs) seek(0); playing_ = true; last_ = now; frac_ = 0; }
  void pause() { if (!playing_) return; playing_ = false; releaseAll(); drumsOff(); }
  void stop() { playing_ = false; releaseAll(); drumsOff(); pos_ = 0; idx_ = 0; frac_ = 0; ended_ = false; }
  void seek(uint32_t ms) {
    if (!song_.ev) return;
    releaseAll();
    drumsOff();
    if (ms > song_.durMs) ms = song_.durMs;
    uint32_t lo = 0, hi = song_.n;                         // il primo evento non prima di ms
    while (lo < hi) { const uint32_t m = lo + (hi - lo) / 2; if (song_.ev[m].t < ms) lo = m + 1; else hi = m; }
    idx_ = lo; pos_ = ms; frac_ = 0;
  }
  void setDrums(bool on) { if (on == drums) return; drums = on; if (!on) drumsOff(); }

  void tick(uint32_t now) {
    if (!playing_) return;
    uint32_t d = now - last_;
    last_ = now;
    if (d > 250) d = 250;                                  // dopo un blocco lungo non si rincorre: il brano riprende da dove era
    frac_ += d * (uint32_t)speed;
    pos_ += frac_ / 100u;
    frac_ %= 100u;
    int budget = MAX_PER_TICK;
    while (idx_ < song_.n && song_.ev[idx_].t <= pos_ && budget-- > 0) dispatch(song_.ev[idx_++]);
    if (idx_ >= song_.n && pos_ >= song_.durMs) { releaseAll(); playing_ = false; ended_ = true; pos_ = song_.durMs; }
  }

 private:
  void dispatch(const Event& e) {
    const uint8_t type = e.st & 0xF0, ch = e.st & 0x0F;
    if (ch == 9) {                                         // batteria: solo i colpi. Non tocca le note, il pedale e il pitch bend del synth
      if (drums && type == 0x90 && drumFn_) drumFn_(e.a, e.b);
      return;
    }
    switch (type) {
      case 0x90:
        if (e.a > 127) return;
        if (count_[e.a] || held_[e.a]) eng_->noteOff(e.a);  // stessa nota gia' in corso (altro canale, o tenuta dal pedale): riparte
        held_[e.a] = false;
        if (count_[e.a] < 255) ++count_[e.a];
        eng_->noteOn(e.a, e.b);
        break;
      case 0x80:
        if (e.a > 127 || !count_[e.a]) return;
        if (--count_[e.a] == 0) { if (pedal_) held_[e.a] = true; else eng_->noteOff(e.a); }
        break;
      case 0xB0: {
        const bool on = e.b >= 64;
        if (on == pedal_) return;
        pedal_ = on;
        if (!on) for (int k = 0; k < 128; ++k) if (held_[k]) { held_[k] = false; if (!count_[k]) eng_->noteOff((uint8_t)k); }
        break;
      }
      case 0xE0:
        if (song_.bendOk) {
          const int v = ((int)e.b << 7 | (int)e.a) - 8192;
          eng_->setPitchBend((float)v * (PV_BEND_RANGE / 8192.f));
          bent_ = v != 0;
        }
        break;
      default: break;
    }
  }
  void releaseAll() {
    for (int k = 0; k < 128; ++k) { if (count_[k] || held_[k]) eng_->noteOff((uint8_t)k); count_[k] = 0; held_[k] = false; }
    pedal_ = false;
    if (bent_) { eng_->setPitchBend(0.f); bent_ = false; }
  }
  void drumsOff() { if (drumFn_) drumFn_(0, 0); }
  pv::Engine* eng_ = nullptr;
  DrumFn drumFn_ = nullptr;
  Song song_;
  bool playing_ = false, ended_ = false, pedal_ = false, bent_ = false;
  uint32_t idx_ = 0, pos_ = 0, last_ = 0, frac_ = 0;
  uint8_t count_[128] = {};
  bool held_[128] = {};
};

// ---------------------------------------------------------------------------
// Esportazione della sequenza
// ---------------------------------------------------------------------------
struct SeqSnap { int len = 0; int note[16]; uint32_t stepMs = 125; char name[20] = ""; };   // note: nota MIDI, -1 = pausa
static const uint8_t SEQ_VELOCITY = 100;                   // quella che usa il sequencer (pv_seq.h)
static const int SMF_PPQ = 96, SMF_STEP = 24;              // ogni passo e' una semicroma
static inline int smfGate() { return (SMF_STEP * 6 + 5) / 10; }   // il 60% del passo (GATE in pv_seq.h)
// Spazio sufficiente per ogni file: 8 giri, 16 passi, ogni passo al piu' 2 eventi da 5 byte
static const size_t SMF_MAX = 128 + 8 * 16 * 10;
static const size_t CSV_MAX = 256 + 8 * 16 * 48;

static inline size_t putVlq(uint8_t* o, uint32_t v) {
  uint8_t t[4]; int n = 0;
  do { t[n++] = v & 0x7F; v >>= 7; } while (v && n < 4);
  size_t k = 0;
  while (n > 0) { --n; o[k++] = (uint8_t)(t[n] | (n ? 0x80 : 0)); }
  return k;
}
// File MIDI formato 0. loops = quante volte ripetere la sequenza. out: almeno SMF_MAX byte. Restituisce i byte scritti.
static size_t writeSmf(const SeqSnap& s, int loops, uint8_t* out) {
  size_t n = 0;
  memcpy(out, "MThd", 4); n += 4;
  const uint8_t hdr[10] = {0, 0, 0, 6, 0, 0, 0, 1, (uint8_t)(SMF_PPQ >> 8), (uint8_t)(SMF_PPQ & 0xFF)};
  memcpy(out + n, hdr, 10); n += 10;
  memcpy(out + n, "MTrk", 4); n += 4;
  const size_t lenAt = n; n += 4;
  const size_t tb = n;
  const size_t nameLen = strnlen(s.name, sizeof s.name);
  out[n++] = 0; out[n++] = 0xFF; out[n++] = 0x03; out[n++] = (uint8_t)nameLen;
  memcpy(out + n, s.name, nameLen); n += nameLen;
  const uint32_t tempo = s.stepMs * 4u * 1000u;            // microsecondi per semiminima: 4 passi. Lo stesso passo arrotondato del sequencer
  out[n++] = 0; out[n++] = 0xFF; out[n++] = 0x51; out[n++] = 3;
  out[n++] = (uint8_t)(tempo >> 16); out[n++] = (uint8_t)(tempo >> 8); out[n++] = (uint8_t)tempo;
  uint32_t delta = 0;
  const int gate = smfGate();
  for (int l = 0; l < loops; ++l)
    for (int i = 0; i < s.len; ++i) {
      if (s.note[i] < 0) { delta += SMF_STEP; continue; }
      n += putVlq(out + n, delta);
      out[n++] = 0x90; out[n++] = (uint8_t)s.note[i]; out[n++] = SEQ_VELOCITY;
      n += putVlq(out + n, (uint32_t)gate);
      out[n++] = 0x80; out[n++] = (uint8_t)s.note[i]; out[n++] = 0;
      delta = (uint32_t)(SMF_STEP - gate);
    }
  n += putVlq(out + n, delta);                             // la fine della traccia cade alla fine dell'ultimo passo: il file si puo' ripetere a tempo
  out[n++] = 0xFF; out[n++] = 0x2F; out[n++] = 0;
  const uint32_t tl = (uint32_t)(n - tb);
  out[lenAt] = (uint8_t)(tl >> 24); out[lenAt + 1] = (uint8_t)(tl >> 16); out[lenAt + 2] = (uint8_t)(tl >> 8); out[lenAt + 3] = (uint8_t)tl;
  return n;
}
// Testo CSV (si apre con un foglio di calcolo). out: almeno CSV_MAX byte. Restituisce i byte scritti.
static size_t writeCsv(const SeqSnap& s, int loops, char* out) {
  static const char* const PC[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  size_t n = 0;
  const uint32_t bpm = s.stepMs ? 15000u / s.stepMs : 0;
  n += (size_t)snprintf(out + n, CSV_MAX - n, "# DG-SYNTH sequence,%s,steps,%d,step_ms,%u,bpm,%u\r\n", s.name, s.len, (unsigned)s.stepMs, (unsigned)bpm);
  n += (size_t)snprintf(out + n, CSV_MAX - n, "loop,step,start_ms,gate_ms,midi,note,velocity\r\n");
  uint32_t gate = s.stepMs * 6u / 10u;
  if (gate < 15) gate = 15;
  if (gate >= s.stepMs) gate = s.stepMs > 1 ? s.stepMs - 1 : 1;
  uint32_t t = 0;
  for (int l = 0; l < loops; ++l)
    for (int i = 0; i < s.len; ++i, t += s.stepMs) {
      if (s.note[i] < 0) n += (size_t)snprintf(out + n, CSV_MAX - n, "%d,%d,%u,,,REST,\r\n", l + 1, i + 1, (unsigned)t);
      else n += (size_t)snprintf(out + n, CSV_MAX - n, "%d,%d,%u,%u,%d,%s%d,%d\r\n", l + 1, i + 1, (unsigned)t, (unsigned)gate, s.note[i], PC[s.note[i] % 12], s.note[i] / 12 - 1, (int)SEQ_VELOCITY);
    }
  return n;
}
static inline void put32le(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
// Intestazione WAV da 44 byte: PCM 16 bit stereo
static inline void wavHeader(uint8_t* o, uint32_t sampleRate, uint32_t dataBytes) {
  memcpy(o, "RIFF", 4); put32le(o + 4, 36 + dataBytes); memcpy(o + 8, "WAVEfmt ", 8); put32le(o + 16, 16);
  o[20] = 1; o[21] = 0; o[22] = 2; o[23] = 0;
  put32le(o + 24, sampleRate); put32le(o + 28, sampleRate * 4u);
  o[32] = 4; o[33] = 0; o[34] = 16; o[35] = 0;
  memcpy(o + 36, "data", 4); put32le(o + 40, dataBytes);
}

}  // namespace pvmf
