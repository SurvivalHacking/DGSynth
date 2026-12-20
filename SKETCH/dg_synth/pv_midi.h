// pv_midi.h - Parser MIDI minimale (note on/off, CC, pitch bend, program change, all notes off). Indipendente dal framework.
// CC speciali: 1 mod wheel, 7 volume generale, 85/86 preset precedente/successivo, 120/123 tutte le note spente; CC 20-63 e 70-77 = parametri.
// Si alimenta byte per byte dalla UART a 31250 baud.
#pragma once
#include "pv_dsp.h"

namespace pv {

class MidiParser {
 public:
  typedef void (*ProgramFn)(uint8_t program);
  typedef void (*StepFn)(int direction);          // +1 = preset successivo, -1 = precedente
  typedef void (*DumpFn)();                        // richiesta di esportazione dei preset (CC 119 a 127)
  typedef void (*SysExFn)(const uint8_t* data, size_t len);   // un messaggio SysEx completo, da F0 a F7 compresi
  typedef void (*InfoFn)();                        // richiesta delle informazioni di rete (CC 117 a 127)
  typedef void (*FlashFn)();                       // richiesta di modalita' programmazione (CC 118 con la sequenza segreta)
  typedef bool (*NoteFilterFn)(uint8_t note, bool on);   // true = la nota e' stata assorbita (per esempio dal sequencer) e non va al motore
  explicit MidiParser(Engine& e, uint8_t channel = 0xFF) : eng_(e), channel_(channel) {}  // 0xFF = omni
  void setProgramCallback(ProgramFn f) { onProgram_ = f; }   // chiamata con il numero di programma 0-127
  void setNoteFilter(NoteFilterFn f) { noteFilter_ = f; }
  void setDumpCallback(DumpFn f) { onDump_ = f; }
  void setFlashCallback(FlashFn f) { onFlash_ = f; }
  void setInfoCallback(InfoFn f) { onInfo_ = f; }
  void setSysExCallback(SysExFn f) { onSysEx_ = f; }
  void setPresetStepCallback(StepFn f) { onStep_ = f; }      // CC 85 (precedente) e CC 86 (successivo), valore >= 64 = tasto premuto

  void feed(uint8_t b) {
    if (b >= 0xF8) return;                       // real-time: ignorato (puo' comparire anche dentro un SysEx)
    if (b == 0xF0) {                             // inizio di un SysEx: si raccoglie fino a F7
      sx_[0] = 0xF0; sxLen_ = 1; inSysEx_ = true; status_ = 0; n_ = 0;
      return;
    }
    if (inSysEx_) {
      if (b == 0xF7) {
        inSysEx_ = false;
        sx_[sxLen_++] = 0xF7;
        if (onSysEx_) onSysEx_(sx_, sxLen_);
        return;
      }
      if (!(b & 0x80)) {                         // dato del SysEx (se e' troppo lungo si scarta tutto il messaggio)
        if (sxLen_ < SX_MAX - 1) sx_[sxLen_++] = b; else inSysEx_ = false;
        return;
      }
      inSysEx_ = false;                          // arriva uno status: il SysEx era interrotto, si prosegue normalmente
    }
    if (b & 0x80) {
      status_ = (b >= 0xF0) ? 0 : b;             // system common: ignorato
      n_ = 0;
      return;
    }
    if (!status_) return;
    data_[n_++] = b;
    const uint8_t type = status_ & 0xF0;
    const uint8_t need = (type == 0xC0 || type == 0xD0) ? 1 : 2;
    if (n_ < need) return;
    n_ = 0;                                      // running status: status_ resta valido
    if (channel_ != 0xFF && (status_ & 0x0F) != channel_) return;
    switch (type) {
      case 0x90:
        if (data_[1]) { if (!(noteFilter_ && noteFilter_(data_[0], true))) eng_.noteOn(data_[0], data_[1]); }
        else { if (!(noteFilter_ && noteFilter_(data_[0], false))) eng_.noteOff(data_[0]); }
        break;
      case 0x80: if (!(noteFilter_ && noteFilter_(data_[0], false))) eng_.noteOff(data_[0]); break;
      case 0xB0: handleCC(data_[0], data_[1]); break;
      case 0xC0: if (onProgram_) onProgram_(data_[0]); break;
      case 0xE0: {                               // pitch bend: 14 bit, centro 8192
        const int v = ((int)data_[1] << 7 | (int)data_[0]) - 8192;
        eng_.setPitchBend((float)v * (PV_BEND_RANGE / 8192.f));
        break;
      }
      default: break;                            // aftertouch ecc.: da aggiungere
    }
  }

 private:
  void handleCC(uint8_t cc, uint8_t v) {
    if (cc == 118) {                                              // modalita' programmazione da remoto: tre CC 118 di fila con i valori 0x37, 0x6A, 0x15
      static const uint8_t SEQ[3] = {0x37, 0x6A, 0x15};           // (una sequenza voluta: un controller che muove la manopola non puo' farlo per caso)
      if (v == SEQ[flashStep_]) { if (++flashStep_ == 3) { flashStep_ = 0; if (onFlash_) onFlash_(); } }
      else flashStep_ = (v == SEQ[0]) ? 1 : 0;
      return;
    }
    if (cc == 117) { if (v >= 64 && onInfo_) onInfo_(); return; }   // CC 117: chiede le informazioni di rete (non e' un parametro)
    if (cc == 119) { if (v >= 64 && onDump_) onDump_(); return; }   // CC 119: chiede l'esportazione dei preset (non e' un parametro)
    if (cc == 120 || cc == 123) { eng_.allNotesOff(); return; }
    if (cc == 1) { eng_.setParam(P_LFO_PITCH, v / 127.f); return; }   // mod wheel
    if (cc == 7) { const float g = v / 127.f; eng_.setMasterVolume(g * g); return; }   // volume generale: curva quadratica (standard MIDI)
    if (cc == 85 || cc == 86) { if (v >= 64 && onStep_) onStep_(cc == 86 ? +1 : -1); return; }   // preset precedente / successivo
    const int id = paramForCC(cc);
    if (id >= 0) eng_.setParam((ParamId)id, v / 127.f);
  }

  Engine& eng_;
  ProgramFn onProgram_ = nullptr;
  StepFn onStep_ = nullptr;
  NoteFilterFn noteFilter_ = nullptr;
  DumpFn onDump_ = nullptr;
  FlashFn onFlash_ = nullptr;
  InfoFn onInfo_ = nullptr;
  SysExFn onSysEx_ = nullptr;
  static const size_t SX_MAX = 260;
  uint8_t sx_[SX_MAX];
  size_t sxLen_ = 0;
  bool inSysEx_ = false;
  uint8_t flashStep_ = 0;
  uint8_t channel_;
  uint8_t status_ = 0, n_ = 0, data_[2] = {0, 0};
};

// Un pacchetto USB-MIDI (4 byte: intestazione con il tipo, poi fino a 3 byte di messaggio) -> byte al parser, compresi i SysEx
static inline void feedUsbMidiPacket(MidiParser& m, uint8_t header, uint8_t b1, uint8_t b2, uint8_t b3) {
  switch (header & 0x0F) {
    // Anche i system common devono arrivare al parser: cancellano il running status.
    case 0x2: m.feed(b1); m.feed(b2); break;                          // MTC quarter frame / song select
    case 0x3: m.feed(b1); m.feed(b2); m.feed(b3); break;              // song position pointer
    case 0x8: case 0x9: case 0xA: case 0xB: case 0xE: m.feed(b1); m.feed(b2); m.feed(b3); break;
    case 0xC: case 0xD: m.feed(b1); m.feed(b2); break;
    case 0xF: m.feed(b1); break;
    case 0x4: case 0x7: m.feed(b1); m.feed(b2); m.feed(b3); break;       // SysEx: inizio o seguito (3 byte) / fine (3 byte)
    case 0x6: m.feed(b1); m.feed(b2); break;                              // SysEx: fine con 2 byte
    case 0x5: m.feed(b1); break;                                          // SysEx: fine con 1 byte
    default: break;
  }
}

}  // namespace pv
