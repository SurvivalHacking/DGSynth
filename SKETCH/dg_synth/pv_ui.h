// pv_ui.h - Pannello di DG-SYNTH (layout stile Polivoks Mini a due oscillatori), indipendente da hardware.
//
// Sfondo nero, scritte bianche, etichette in inglese. Interazione:
//   * il TOCCO seleziona un controllo (anello ambra), suona la tastiera a schermo e usa i tasti della barra preset;
//   * l'ENCODER fisico ha due modi, che si alternano premendo il suo pulsante (pressione breve):
//       - REG (regolazione, e' il modo di partenza): girando cambia il valore del controllo selezionato.
//         Manopole: 1% per scatto, con accelerazione se giri veloce. Selettori e interruttori: una posizione per scatto.
//         Sull'elemento PRESET girando si scorrono i preset salvati.
//       - SEL (selezione): girando si passa in sequenza da un controllo all'altro di tutta la pagina (con giro completo),
//         fino ai tasti PRESET, SAVE ed EFFECTS (o RETURN nella pagina effetti): si puo' fare tutto senza il touch.
//         Premendo su SAVE / EFFECTS / RETURN si apre la funzione; su un controllo si torna in REG per regolarlo.
//       - pressione lunga (0,7 s) in REG: riporta il controllo al valore iniziale.
//     Il modo si vede dalla riga di stato (REG in ambra, SEL in bianco) e dal colore dell'anello di selezione.
//     Il tocco seleziona sempre in REG; su un interruttore a due posizioni il tocco lo commuta anche.
//   * Sul pannello c'e' un solo tasto EFFECTS (con quattro spie R E F C che si accendono per gli effetti attivi): porta
//     alla pagina effetti (riverbero, eco, flanger, chorus) con le loro regolazioni; RETURN riporta al pannello.
//   * BARRA PRESET (sopra la tastiera): < e > scorrono i preset salvati, SAVE apre la finestra di salvataggio
//     con nome (tastiera a video) e scelta dello slot 1..99; un asterisco indica che il suono e' stato modificato.
//   * all'avvio il suono torna com'era l'ultima volta (pvp::Store, vedi pv_storage_esp.h).
//
// Uso:   pvui::begin(&engine, &store);            // ripristina l'ultimo suono e disegna tutto; poi pvg::flushAll()
//        pvui::pointer(down, x, y, millis());     // coordinate LOGICHE del tocco
//        pvui::encoder(scatti, millis());         // scatti con segno dall'encoder
//        pvui::encoderButton(premuto, millis());  // stato del pulsante dell'encoder
//        pvui::poll();                            // ogni ~30 ms: ridisegna selezione e controlli cambiati (encoder, tocco, MIDI CC) e fa flush.
//                                                 // Le modifiche si raccolgono: girando veloce si ridisegna solo il risultato, non ogni scatto.
//        pvui::presetProgram(n);                  // richiamo preset da MIDI Program Change (0-127 -> slot 1-99)
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "pv_gfx.h"
#include "pv_dsp.h"
#include "pv_preset.h"
#include "pv_seq.h"
#include "pv_scope.h"
#include "pv_ctl.h"
#include "pv_meter.h"
#include "pv_keys.h"
#include "pv_player.h"
#include "pv_drumst.h"
#include "pv_greenkey.h"
#include "pv_font_tiny.h"

// PV_DIAG 1 abilita la diagnostica: toccando il titolo si cambia modo (D0..D4) e accanto al titolo compaiono i contatori T E B K Z.
// Di norma e' spenta: il titolo non reagisce a un tocco breve e non si rischia di congelare lo schermo per sbaglio.
#ifndef PV_DIAG
#define PV_DIAG 0
#endif
// Tenendo premuto il titolo DG-SYNTH per 3 secondi si chiede la "modalita' programmazione" (vedi lo sketch)
// Oscilloscopio accanto al titolo (solo sul display, non nel pannello web). 0 = spento. Con la diagnostica (PV_DIAG) non c'e': quell'area e' dell'etichetta.
#ifndef PV_SCOPE
#define PV_SCOPE 1
#endif
#ifndef PV_SCOPE_MS
#define PV_SCOPE_MS 30                  // intervallo minimo tra due quadri (il display si aggiorna ogni 30 ms)
#endif
#ifndef PV_FLASH_HOLD_MS
#define PV_FLASH_HOLD_MS 3000
#endif
// Il touch capacitivo vicino al bordo del pannello puo' perdere il contatto per un istante: un'interruzione piu' breve di questa
// non azzera il conteggio dei 3 secondi
#ifndef PV_FLASH_GAP_MS
#define PV_FLASH_GAP_MS 400
#endif

namespace pvui {
using namespace pvg;
using pv::ParamId;

// ---- palette: nero, bianco, ambra per la selezione ----
static constexpr uint16_t C_BG    = rgb(0x00, 0x00, 0x00);
static constexpr uint16_t C_TEXT  = rgb(0xF2, 0xF2, 0xF2);
static constexpr uint16_t C_LINE  = rgb(0x9A, 0x9A, 0x9A);   // cornici e tacche
static constexpr uint16_t C_KNOB  = rgb(0x2A, 0x2A, 0x2A);
static constexpr uint16_t C_KNOB2 = rgb(0x8C, 0x8C, 0x8C);
static constexpr uint16_t C_WHITE = rgb(0xF6, 0xF6, 0xF6);
static constexpr uint16_t C_RED   = rgb(0xD0, 0x20, 0x18);
static constexpr uint16_t C_AMBER = rgb(0xFF, 0xB0, 0x20);
static constexpr uint16_t C_KEYDN = rgb(0xFF, 0x9A, 0x30);
static constexpr uint16_t C_BEZEL = rgb(0x30, 0x30, 0x30);
static constexpr uint16_t C_KBLK  = rgb(0x12, 0x12, 0x12);
// Colore della manopola FISICA di ciascun controller (1, 2, 3, 4): verde, bianco, rosso, giallo. Il controllo assegnato si colora cosi' anche sul display.
// Se le manopole sono montate in un altro ordine basta scambiare i valori qui.
static constexpr uint16_t CTL_COLOR[pvctl::N] = {rgb(0x20, 0xC0, 0x40), rgb(0xF6, 0xF6, 0xF6), rgb(0xD8, 0x20, 0x18), rgb(0xFF, 0xD8, 0x20)};

struct Rect { int x, y, w, h; };
static inline bool inRect(const Rect& r, int px, int py) { return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h; }

// ---- configurazione WiFi sul display: funzioni di rete (le fornisce lo sketch) e stato della schermata ----
struct WifiHooks {
  void (*scan)();                                              // avvia una nuova ricerca delle reti (la esegue un altro task)
  bool (*scanBusy)();                                          // ricerca in corso
  int (*scanCount)();                                          // reti trovate
  bool (*scanGet)(int i, char* ssid, int* rssi, bool* secured);   // la rete i (ssid: almeno 33 byte)
  bool (*connect)(const char* ssid, const char* pass);         // avvia la prova del collegamento; false se i dati non sono validi
  int (*result)();                                             // 0 niente, 1 prova in corso, 2 collegata, 3 non riuscita
  void (*info)(char* out, size_t n);                           // indirizzo IP o stato, in poche parole
  void (*forget)();                                            // cancella la rete salvata
};
static const WifiHooks* wifiHooks = nullptr;
static void setWifiHooks(const WifiHooks* h) { wifiHooks = h; }
enum { WS_OFF = 0, WS_LIST, WS_TEXT, WS_WAIT };                // spenta, elenco delle reti, scrittura (password o nome), attesa dell'esito
struct WifiUi {
  uint8_t state = WS_OFF;
  bool editSsid = false, shift = false, lock = false, sym = false, show = false, touch = false, forgetArmed = false, msgBad = false, lastBusy = false;
  int top = 0, pressed = -1, lastCount = -1, waitResult = 0, phase = 0;
  char ssid[34] = "", pass[66] = "", msg[56] = "";
  uint32_t shiftAt = 0, forgetAt = 0, waitAt = 0, nextTick = 0, doneAt = 0;
};
static WifiUi wifiUi;
static void wifiDraw();
struct Pointer { bool down = false; };                         // stato del tocco (un dito)
static Pointer ts;
#if PV_SCOPE && !PV_DIAG
static constexpr bool SCOPE_ON = true;
#else
static constexpr bool SCOPE_ON = false;
#endif
static pvscope::Scope scopeSt;                                 // ultimo quadro dell'oscilloscopio
static uint32_t scopeAt = 0;
// ---- lingua del menu SETTINGS e delle schermate che apre (WiFi compresa). Il font e' solo ASCII: niente lettere accentate, si scrive GIU' ----
static bool langIt = false;                                    // SETTINGS -> LANGUAGE: dato di sistema nella NVS
static inline const char* tr(const char* en, const char* it) { return langIt ? it : en; }
// ---- menu SETTINGS: funzioni dello sketch e stato ----
struct MenuHooks {
  int (*sysLine)(int i, char* out, size_t n);                  // riga i della schermata SYSTEM; ritorna 0 quando le righe sono finite
  void (*factoryReset)();                                      // riscrive i 99 preset di fabbrica
  int (*getId)();                                              // ID della scheda (0-99) salvato nella flash
  bool (*saveId)(int id);                                      // salva l'ID nella flash (false se non ci riesce)
  void (*restart)();                                           // riavvia la scheda (per annunciarsi al computer con il nome nuovo)
  bool (*saveCtl)(const int16_t* assign);                      // salva l'assegnazione dei 4 controller (dati di sistema, non dei preset)
  bool (*ctlInfo)(int k, char* out, size_t n);                 // pin del controller k, o perche' non e' attivo; true se e' attivo
};
static const MenuHooks* menuHooks = nullptr;
static void setMenuHooks(const MenuHooks* h) { menuHooks = h; }
enum { MN_OFF = 0, MN_MAIN, MN_SYSTEM, MN_ID, MN_CTL, MN_CTLPICK };
struct MenuUi {
  uint8_t state = MN_OFF; bool touch = false; int pressed = -1; int armed = -1; uint32_t armedAt = 0, sysAt = 0; int idVal = 0, idOrig = 0;
  int ctlK = 0, ctlTop = 0; bool ctlSaveBad = false; bool ctlAct[4] = {false, false, false, false}; char ctlVal[4][28] = {"", "", "", ""};   // schermate dei controller
  uint32_t openAt = 0;                                        // istante di apertura del menu (per ignorare i primi tocchi)
  int ctlSel = 0; bool ctlReg = false, ctlDirty = false;          // ctlSel: 0-3 controller, 4 = BACK; ctlReg: modifica del parametro con l'encoder; ctlDirty: cambiato e non ancora salvato
  int top = 0, dragY = 0; bool dragOk = false, dragged = false;   // elenco principale che scorre: prima riga visibile e trascinamento col dito
};
static MenuUi menuUi;
static bool presetsOpen = false;                              // la schermata con tutti i preset e' aperta
static inline bool overlayActive() { return wifiUi.state != WS_OFF || menuUi.state != MN_OFF || presetsOpen; }     // una schermata a tutto campo e' aperta: il pannello non va ridisegnato
static void menuDraw();
static void ctlSaveIfDirty();
static int16_t ctlParam[pvctl::N] = {pvctl::NONE, pvctl::NONE, pvctl::NONE, pvctl::NONE};   // parametro assegnato a ciascun controller (lo legge anche drawWidget per il colore)

enum Kind : uint8_t { K_KNOB, K_SELECT, K_SWITCH };

struct Widget {
  ParamId id;
  uint8_t page;            // 0 = pannello principale, 1 = pagina effetti, 2 = pagina sequencer, 3 = pagina METERS
  uint8_t style;           // 0 = controllo normale (cella da 124 px), 1 = compatto (cella da 62 px: step del sequencer), 2 = pannello PROPHET-5
  Kind kind;
  int16_t cx, top, cw;     // centro orizzontale, bordo alto della sezione, larghezza cella
  const char* label;
  const char* sec;         // titolo della sezione (per la riga di stato)
  float lastDrawn;
  uint8_t glyph, btnMode, above;   // solo PROPHET-5 (stile 2): simbolo della forma d'onda, tasto speciale (UNISON, KEYBOARD), scritta sopra il tasto
  int8_t p5btn;            // PROPHET-5: 1 = si disegna come tasto quadrato con LED, 0 = manopola
};

static pv::Engine* eng = nullptr;
static pvp::Store* store = nullptr;

static pvs::Sequencer seq;      // il sequencer (pv_seq.h): lo guidano l'interfaccia e il ciclo di controllo
static Widget widgets[128];
static int nWidgets = 0;
static int sel = 0;                // controllo selezionato (indice in widgets[], della pagina corrente)
static int shownSel = -1;          // elemento col ring attualmente DISEGNATO (si aggiorna ogni ciclo di poll(), non a ogni scatto)
static bool shownMode = false;     // modo REG/SEL attualmente disegnato
static int curPage = 0;            // 0 = pannello, 1 = effetti, 2 = sequencer, 3 = METERS (volumi e VU meter: swipe a sinistra dal pannello), 4 = KEYS (tastiera e pentagramma: swipe a destra), 5 = MIDI PLAYER (swipe verso il basso), 6 = DRUM STATION (swipe verso l'alto)
static int selPage[7] = {0, 0, 0, 0, 0, 0, 0}; // controllo selezionato in ciascuna pagina
static bool selMode = true;        // false = REG (l'encoder regola, giallo), true = SEL (l'encoder seleziona, bianco). All'accensione: SEL
// ---- scorrimento (slew) dei valori continui comandati dall'encoder ----
// Girando veloce l'encoder fa passi grandi (fino al 4% per scatto): applicati di colpo darebbero un gradino udibile a ogni
// scatto. Il valore voluto (target) si aggiorna subito e si vede subito sullo schermo, ma al motore ci si arriva in modo
// progressivo: slewTick(), chiamata ogni ~2 ms, avvicina il valore reale al target di una frazione ogni volta.
static float slewTgt[pv::P_COUNT];
static float slewLast[pv::P_COUNT];     // ultimo valore scritto da noi: se cambia da fuori (MIDI CC) lo scorrimento si abbandona
static bool slewOn[pv::P_COUNT];

// elementi selezionabili con l'encoder che non sono manopole (il loro numero e' fuori dall'intervallo di widgets[])
static const int IT_PRESET = 1000, IT_SAVE = 1001, IT_FX = 1002, IT_RET = 1003, IT_SEQ = 1004, IT_EDIT = 1005, IT_SEQ2 = 1006;     // SEQ = start/stop sul pannello, EDIT = apre la pagina sequencer, SEQ2 = start/stop nella pagina sequencer

static inline uint16_t ringColor() { return selMode ? C_WHITE : C_AMBER; }

// il valore "dell'interfaccia": il target se c'e' uno scorrimento in corso, altrimenti quello del motore
static inline float uiValue(int id) { return slewOn[id] ? slewTgt[id] : eng->getParam((ParamId)id); }

// Da chiamare ogni ~2 ms: avvicina i valori reali dei parametri ai valori voluti. Cosi' un giro veloce dell'encoder
// diventa una rampa continua e non una scala di gradini.
static void slewTick() {
  for (int id = 0; id < pv::P_COUNT; ++id) {
    if (!slewOn[id]) continue;
    float cur = eng->getParam((ParamId)id);
    if (cur != slewLast[id]) { slewOn[id] = false; continue; }       // cambiato da fuori (MIDI CC, preset): si abbandona
    const float d = slewTgt[id] - cur;
    if (fabsf(d) < 2e-4f) { cur = slewTgt[id]; slewOn[id] = false; }
    else {
      // avvicinamento esponenziale: rapido per i piccoli spostamenti (precisione, tau ~ 14 ms), piu' lento quando il valore
      // voluto e' lontano, cioe' girando veloce (tau ~ 33 ms): cosi' i passi grandi dell'encoder non lasciano scalini
      float step = d * (fabsf(d) < 0.015f ? 0.14f : 0.06f);
      if (step > 0.004f) step = 0.004f;                           // ...ma con velocita' massima (tutta la corsa in ~1 s):
      if (step < -0.004f) step = -0.004f;                         // i passi veloci dell'encoder diventano una rampa, non scalini
      cur += step;
    }
    eng->setParam((ParamId)id, cur);
    slewLast[id] = eng->getParam((ParamId)id);
  }
}
// applica subito tutti i valori voluti (prima di salvare un preset, nei test)
static void slewFinish() {
  for (int id = 0; id < pv::P_COUNT; ++id) if (slewOn[id]) { eng->setParam((ParamId)id, slewTgt[id]); slewOn[id] = false; }
}
// abbandona gli scorrimenti in corso (si sta per caricare un preset)
static void slewCancel() { for (int id = 0; id < pv::P_COUNT; ++id) slewOn[id] = false; }


// ---- diagnostica (si cambia toccando il titolo DG-SYNTH): serve a capire da dove vengono i disturbi mentre si usa il pannello ----
//   D0 normale | D1 NO DRAW: lo schermo non riceve aggiornamenti | D2 NO ENC: l'encoder si legge ma e' ignorato
//   D3 NO TOUCH: il touch e' ignorato | D4 ENC OFF: la lettura dell'encoder e' spenta del tutto (nessun campione, nessun interrupt)
// In ogni modo si contano i tocchi (T), gli scatti dell'encoder (E) e le transizioni grezze dei suoi contatti (B, rimbalzi e disturbi
// compresi: un encoder pulito ne fa 4 per scatto; se B sale a migliaia, o sale senza toccare la manopola, il cablaggio e' rumoroso) e i
// clic che il rilevatore trova nel segnale DIGITALE in uscita (K) e le interruzioni del suono (Z, uscita che crolla di colpo mentre una
// nota e' tenuta): se si sente un disturbo e K e Z restano 0, il disturbo nasce dopo il
// processore (elettronica, alimentazione, cablaggio); se K sale insieme al disturbo, lo genera il firmware.
// I contatori ripartono da zero a ogni cambio di modo, cosi' ogni prova si legge da sola.
static int diagMode = 0;
static int diagTouch = 0, diagEnc = 0;
static uint32_t diagRaw = 0, diagRawBase = 0;      // transizioni grezze dei contatti dell'encoder (lo scrive lo sketch); la base si azzera a ogni cambio di modo
static uint32_t diagClk = 0, diagClkBase = 0;      // clic rilevati nel segnale digitale in uscita (lo scrive lo sketch)
static uint32_t diagDrop = 0, diagDropBase = 0;    // interruzioni del segnale digitale (uscita che crolla mentre una nota e' tenuta)
static bool diagDown = false;           // fronte di salita del tocco, per contarlo
static bool titleDown = false;          // il dito e' sul titolo (o c'e' stato da meno di PV_FLASH_GAP_MS)
static uint32_t titleDownAt = 0;        // quando e' iniziata la pressione sul titolo
static uint32_t titleSeenAt = 0;        // ultimo istante in cui il dito e' stato visto sul titolo
static bool holdBarShown = false;       // l'indicatore di avanzamento e' disegnato
static bool flashReq = false;           // richiesta di modalita' programmazione (tenere premuto il titolo)
static bool diagDirty = false;          // i contatori sono cambiati: va ridisegnata l'etichetta
static const Rect R_TITLE = {6, 418, 96, 26};
static const Rect R_SCOPE = {124, 417, 174, 26};               // oscilloscopio: a destra del titolo (DG-SYNTH.XX, 11 caratteri = 110 px), nella stessa riga
static const Rect R_MENU = {0, 416, 300, 64};                   // angolo in basso a sinistra (titolo, testo di rete, riga di stato): tenuto premuto 3 secondi apre il menu SETTINGS

// ---- stato dei preset ----
static int curSlot = 1;                        // slot corrente 1..99
static char curName[pvp::NAME_LEN + 1] = "";   // nome mostrato ("" = slot vuoto)
static pvp::Preset loaded;                     // copia del preset caricato, per capire se e' stato modificato
static bool loadedValid = false;
static bool lastDirtyDrawn = false;

// ---- nomi delle posizioni dei selettori ----
static const char* const OPT_RANGE[] = {"32'", "16'", "8'", "4'"};
static const char* const OPT_WAVE[]  = {"TRI", "SAW", "PWM"};
static const char* const OPT_SUB[]   = {"OFF", "-1", "-2", "-2P"};
static const char* const OPT_LFOW[]  = {"TRI", "S/H", "UP", "DWN"};              // S/H = sample and hold (valori casuali)
static const char* const OPT_FMODE[] = {"MOOG", "MOOG", "BP"};               // (il modo del filtro non e' piu' sul pannello)
static const char* const OPT_POLY[]  = {"MONO", "UNISON", "POLY"};
static const char* const OPT_ONOFF[] = {"OFF", "ON"};
static const char* const OPT_PING[]  = {"NORMAL", "PING-PONG"};
static const char* const OPT_OCT[]   = {"OFF", "2", "3", "4", "5", "6"};                                        // OFF = pausa; poi le ottave Do2..Si6 (nota MIDI 36 = Do2)
static const char* const OPT_NOTE[]  = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char* const OPT_LEN[]   = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};

static const char* const* optionsFor(ParamId id) {
  switch (id) {
    case pv::P_OSC1_RANGE: case pv::P_OSC2_RANGE: return OPT_RANGE;
    case pv::P_OSC1_WAVE:  case pv::P_OSC2_WAVE:  return OPT_WAVE;
    case pv::P_SUB:       return OPT_SUB;
    case pv::P_LFO_WAVE:  return OPT_LFOW;
    case pv::P_FILT_MODE: return OPT_FMODE;
    case pv::P_POLY:      return OPT_POLY;
    case pv::P_REV_ON: case pv::P_ECHO_ON: case pv::P_FLG_ON: case pv::P_CHO_ON: return OPT_ONOFF;
    case pv::P_ECHO_PING: return OPT_PING;
    case pv::P_SEQ_LEN:   return OPT_LEN;
    case pv::P_SEQ_TRANSPOSE: return OPT_ONOFF;
    case pv::P_SYNC:      return OPT_ONOFF;
    default:
      if (id >= pv::P_SEQ_OCT0 && id < pv::P_SEQ_OCT0 + 16) return OPT_OCT;
      if (id >= pv::P_SEQ_NOTE0 && id < pv::P_SEQ_NOTE0 + 16) return OPT_NOTE;
      if (pv::PARAMS[id].curve == pv::C_STEP && pv::PARAMS[id].steps == 2) return OPT_ONOFF;   // i tasti del PROPHET-5
      return nullptr;
  }
}

// Valore fisico leggibile (Hz, ms, semitoni...) per la riga di stato
static void physText(ParamId id, float n, char* out, size_t sz) {
  float v = pv::mapParam(id, n);
  switch (id) {
    case pv::P_CUTOFF:    if (v >= 1000.f) snprintf(out, sz, "%.2f kHz", v / 1000.f); else snprintf(out, sz, "%.0f Hz", v); break;
    case pv::P_LFO_RATE:  snprintf(out, sz, "%.2f Hz", v); break;
    case pv::P_SEQ_TEMPO: snprintf(out, sz, "%.0f BPM", v); break;
    case pv::P_ATTACK: case pv::P_DECAY: case pv::P_RELEASE: case pv::P_AENV_ATTACK: case pv::P_AENV_DECAY: case pv::P_AENV_RELEASE:
      if (v < 1.f) snprintf(out, sz, "%.0f ms", v * 1000.f); else snprintf(out, sz, "%.2f s", v); break;
    case pv::P_GLIDE:
      if (n < 0.01f) snprintf(out, sz, "OFF"); else if (v < 1.f) snprintf(out, sz, "%.0f ms", v * 1000.f); else snprintf(out, sz, "%.2f s", v); break;
    case pv::P_OSC2_TUNE: snprintf(out, sz, "%+.2f st", v); break;
    case pv::P_MASTER_TUNE: snprintf(out, sz, "%+.0f ct", v); break;
    case pv::P_LFO_PITCH: snprintf(out, sz, "%.1f st", v); break;
    case pv::P_CROSSMOD:  snprintf(out, sz, "%.1f st", v * 12.f); break;
    case pv::P_FILT_ENV:  snprintf(out, sz, "%+.1f oct", v); break;
    case pv::P_FILT_LFO:  snprintf(out, sz, "%.1f oct", v); break;
    case pv::P_PW:        snprintf(out, sz, "%.0f %%", (0.05f + 0.9f * v) * 100.f); break;
    case pv::P_RES: case pv::P_SUSTAIN: case pv::P_AENV_SUSTAIN: case pv::P_PWM_DEPTH: case pv::P_AMP_ENV: case pv::P_AMP_LFO: case pv::P_KBD_TRK:
    case pv::P_MIX_OSC1: case pv::P_MIX_OSC2: case pv::P_MIX_SUB: case pv::P_MIX_NOISE: case pv::P_VOLUME: case pv::P_SPK_VOLUME:
      snprintf(out, sz, "%.0f %%", v * 100.f); break;
    case pv::P_ECHO_MIX:
      if (v < 0.005f) snprintf(out, sz, "DRY ONLY");
      else if (v > 0.995f) snprintf(out, sz, "ECHO ONLY");
      else snprintf(out, sz, "%.0f%% ECHO", v * 100.f);
      break;
    case pv::P_REV_SIZE: case pv::P_REV_DAMP: case pv::P_REV_MIX: case pv::P_FLG_DEPTH: case pv::P_FLG_MIX:
    case pv::P_CHO_DEPTH: case pv::P_CHO_MIX:
      snprintf(out, sz, "%.0f %%", v * 100.f); break;
    case pv::P_ECHO_TIME: snprintf(out, sz, "%.0f ms", v * 1000.f); break;
    case pv::P_ECHO_FB:   snprintf(out, sz, "%.0f %%", v * 100.f); break;
    case pv::P_ECHO_TONE: if (v >= 1000.f) snprintf(out, sz, "%.1f kHz", v / 1000.f); else snprintf(out, sz, "%.0f Hz", v); break;
    case pv::P_FLG_RATE: case pv::P_CHO_RATE: snprintf(out, sz, "%.2f Hz", v); break;
    case pv::P_FLG_FB:    snprintf(out, sz, "%+.0f %%", v * 100.f); break;
    default: out[0] = 0; break;
  }
}

// ---- layout: tre file di sezioni, nell'ordine del pannello Elta ----
struct Item { ParamId id; const char* label; };
struct Section { const char* title; uint8_t n; Item it[5]; };

// Tre file, da sinistra a destra:
//   in alto:    OSC 1 | OSC 2 | SUB / PWM | PITCH
//   al centro:  DEMO | LFO | FILTER | FILTER MOD | FILTER ENVELOPE
//   in basso:   MIXER | VOLUME | AMP MOD | AMP ENVELOPE      (AMP ENVELOPE sta sotto FILTER ENVELOPE, stessa x e stessa larghezza)
static const Section ROW1[] = {
  {"OSC 1", 2, {{pv::P_OSC1_RANGE, "RANGE"}, {pv::P_OSC1_WAVE, "WAVE"}}},
  {"OSC 2", 3, {{pv::P_OSC2_RANGE, "RANGE"}, {pv::P_OSC2_WAVE, "WAVE"}, {pv::P_OSC2_TUNE, "TUNE"}}},
  {"SUB / PWM", 3, {{pv::P_SUB, "SUB"}, {pv::P_PW, "WIDTH"}, {pv::P_PWM_DEPTH, "PWM"}}},
  {"PITCH", 5, {{pv::P_GLIDE, "GLIDE"}, {pv::P_MASTER_TUNE, "TUNE"}, {pv::P_LFO_PITCH, "MOD"}, {pv::P_CROSSMOD, "XMOD"}, {pv::P_POLY, "VOICES"}}},
};
static const Section ROW2A[] = {   // dopo il tasto DEMO
  {"LFO", 2, {{pv::P_LFO_WAVE, "WAVE"}, {pv::P_LFO_RATE, "RATE"}}},
  {"FILTER", 2, {{pv::P_CUTOFF, "CUTOFF"}, {pv::P_RES, "RESO"}}},                         // il filtro e' uno solo (MOOG): niente piu' selettore del modo
  {"FILTER MOD", 3, {{pv::P_FILT_ENV, "ENV"}, {pv::P_FILT_LFO, "LFO"}, {pv::P_KBD_TRK, "KBD TRK"}}},   // ENV = quantita' dell'inviluppo del FILTRO; KBD TRK = keyboard tracking
};
static const Section ROW2B[] = {
  {"FILTER ENVELOPE", 4, {{pv::P_ATTACK, "ATK"}, {pv::P_DECAY, "DEC"}, {pv::P_SUSTAIN, "SUS"}, {pv::P_RELEASE, "REL"}}},
};
static const Section ROW3A[] = {
  {"MIXER", 4, {{pv::P_MIX_OSC1, "OSC1"}, {pv::P_MIX_OSC2, "OSC2"}, {pv::P_MIX_SUB, "SUB"}, {pv::P_MIX_NOISE, "NOISE"}}},
  {"VOLUME", 2, {{pv::P_VOLUME, "OUT"}, {pv::P_SPK_VOLUME, "SPK"}}},
  {"AMP MOD", 2, {{pv::P_AMP_ENV, "ENV"}, {pv::P_AMP_LFO, "LFO"}}},                      // ENV = quantita' dell'inviluppo dell'AMP
};
static const Section ROW3B[] = {
  {"AMP ENVELOPE", 4, {{pv::P_AENV_ATTACK, "ATK"}, {pv::P_AENV_DECAY, "DEC"}, {pv::P_AENV_SUSTAIN, "SUS"}, {pv::P_AENV_RELEASE, "REL"}}},
};

// ---- PROPHET-5 (SETTINGS -> SYNTH MODEL): il suo pannello, con la disposizione dell'originale ----
// Tre file di sezioni, come sullo strumento (le stesse posizioni relative, ridotte allo schermo):
//   in alto:    POLY-MOD | OSCILLATOR A | MIXER  | FILTER (cutoff, resonance, envelope amount, keyboard) | MASTER TUNE, A440
//   al centro:  LFO      | OSCILLATOR B          | FILTER (attack, decay, sustain, release)               | AMPLIFIER
//   in basso:   WHEEL-MOD | GLIDE RATE, UNISON | PROGRAMMER (preset, record, factory, -/+, display, program 1-8) | RELEASE, OUTPUT, SPEAKER
// Manopole nere con scala, tasti quadrati con il LED rosso, scritte bianche, fianchi di legno. Le scritte su due righe hanno '|'.
enum { P5_KNOB_I = 0, P5_BTN_I = 1 };
enum { P5G_NONE = 0, P5G_SAW, P5G_TRI, P5G_SQR };                  // simbolo disegnato sopra i tasti delle forme d'onda
enum { P5M_NONE = 0, P5M_UNISON, P5M_KBD };                       // tasti su parametri non a due posizioni: UNISON (P_POLY), KEYBOARD 1/2-FULL (P_KBD_TRK)
struct P5Item { ParamId id; const char* label; uint8_t kind, glyph, mode, above; };   // above = scritta sopra il tasto (come sull'originale)
static const int P5_RA = 4, P5_RB = 142, P5_RC = 280, P5_ROW_H = 134;   // le tre file; sotto (da 416) resta la barra del DG-SYNTH
static const P5Item P5_POLY[] = {
  {pv::P_PM_FENV, "FILT|ENV", P5_KNOB_I, 0, 0, 0}, {pv::P_CROSSMOD, "OSC B", P5_KNOB_I, 0, 0, 0},
  {pv::P_PM_FREQA, "FREQ A", P5_BTN_I, 0, 0, 1}, {pv::P_PM_PWA, "PW A", P5_BTN_I, 0, 0, 1}, {pv::P_PM_FILT, "FILTER", P5_BTN_I, 0, 0, 1}};
static const P5Item P5_OSCA[] = {
  {pv::P_OSC1_RANGE, "FREQUENCY", P5_KNOB_I, 0, 0, 0}, {pv::P_A_SAW, "SAW", P5_BTN_I, P5G_SAW, 0, 0}, {pv::P_A_SQR, "SQUARE", P5_BTN_I, P5G_SQR, 0, 0},
  {pv::P_PW, "PULSE|WIDTH", P5_KNOB_I, 0, 0, 0}, {pv::P_SYNC, "SYNC", P5_BTN_I, 0, 0, 0}};
static const P5Item P5_MIX[] = {{pv::P_MIX_OSC1, "OSC A", P5_KNOB_I, 0, 0, 0}, {pv::P_MIX_OSC2, "OSC B", P5_KNOB_I, 0, 0, 0}, {pv::P_MIX_NOISE, "NOISE", P5_KNOB_I, 0, 0, 0}};
static const P5Item P5_FILT1[] = {
  {pv::P_CUTOFF, "CUTOFF", P5_KNOB_I, 0, 0, 0}, {pv::P_RES, "RESONANCE", P5_KNOB_I, 0, 0, 0}, {pv::P_FILT_ENV, "ENVELOPE|AMOUNT", P5_KNOB_I, 0, 0, 0},
  {pv::P_KBD_TRK, "KEYBOARD", P5_BTN_I, 0, P5M_KBD, 0}};
static const P5Item P5_FILT2[] = {{pv::P_ATTACK, "ATTACK", P5_KNOB_I, 0, 0, 0}, {pv::P_DECAY, "DECAY", P5_KNOB_I, 0, 0, 0}, {pv::P_SUSTAIN, "SUSTAIN", P5_KNOB_I, 0, 0, 0}, {pv::P_RELEASE, "RELEASE", P5_KNOB_I, 0, 0, 0}};
static const P5Item P5_TUNE[] = {{pv::P_MASTER_TUNE, "MASTER|TUNE", P5_KNOB_I, 0, 0, 0}};
static const P5Item P5_LFO[] = {
  {pv::P_LFO_AMT, "INITIAL|AMOUNT", P5_KNOB_I, 0, 0, 0}, {pv::P_LFO_RATE, "FREQUENCY", P5_KNOB_I, 0, 0, 0},
  {pv::P_LFO_SAW, "SAW", P5_BTN_I, P5G_SAW, 0, 0}, {pv::P_LFO_TRI, "TRIANGLE", P5_BTN_I, P5G_TRI, 0, 0}, {pv::P_LFO_SQR, "SQUARE", P5_BTN_I, P5G_SQR, 0, 0}};
static const P5Item P5_OSCB[] = {
  {pv::P_OSC2_RANGE, "FREQUENCY", P5_KNOB_I, 0, 0, 0}, {pv::P_OSC2_TUNE, "FINE", P5_KNOB_I, 0, 0, 0},
  {pv::P_B_SAW, "SAW", P5_BTN_I, P5G_SAW, 0, 0}, {pv::P_B_TRI, "TRIANGLE", P5_BTN_I, P5G_TRI, 0, 0}, {pv::P_B_SQR, "SQUARE", P5_BTN_I, P5G_SQR, 0, 0},
  {pv::P_PW_B, "PULSE|WIDTH", P5_KNOB_I, 0, 0, 0}, {pv::P_B_LOFREQ, "LO|FREQ", P5_BTN_I, 0, 0, 0}, {pv::P_B_KBD, "KEY|BOARD", P5_BTN_I, 0, 0, 0}};
static const P5Item P5_AMP[] = {{pv::P_AENV_ATTACK, "ATTACK", P5_KNOB_I, 0, 0, 0}, {pv::P_AENV_DECAY, "DECAY", P5_KNOB_I, 0, 0, 0}, {pv::P_AENV_SUSTAIN, "SUSTAIN", P5_KNOB_I, 0, 0, 0}, {pv::P_AENV_RELEASE, "RELEASE", P5_KNOB_I, 0, 0, 0}};
static const P5Item P5_WHEEL[] = {
  {pv::P_WM_MIX, "SOURCE|MIX", P5_KNOB_I, 0, 0, 0}, {pv::P_WM_FREQA, "FREQ|A", P5_BTN_I, 0, 0, 1}, {pv::P_WM_FREQB, "FREQ|B", P5_BTN_I, 0, 0, 1},
  {pv::P_WM_PWA, "PW|A", P5_BTN_I, 0, 0, 1}, {pv::P_WM_PWB, "PW|B", P5_BTN_I, 0, 0, 1}, {pv::P_WM_FILT, "FILTER", P5_BTN_I, 0, 0, 1}};
static const P5Item P5_GLIDE[] = {{pv::P_GLIDE, "GLIDE|RATE", P5_KNOB_I, 0, 0, 0}, {pv::P_POLY, "UNISON", P5_BTN_I, 0, P5M_UNISON, 0}};
static const P5Item P5_VOL[] = {{pv::P_REL_ON, "RELEASE", P5_BTN_I, 0, 0, 0}, {pv::P_VOLUME, "OUT", P5_KNOB_I, 0, 0, 0}, {pv::P_SPK_VOLUME, "SPK", P5_KNOB_I, 0, 0, 0}};   // i due volumi separati: uscita (OUT) e altoparlante (SPK)
struct P5Deco { int16_t x0, x1, y; const char* t; };                 // scritta di gruppo con le linee ai lati, come "SHAPE" e "DESTINATION" sull'originale
static P5Deco p5Deco[12];
static int nP5Deco = 0;
// Tasti che non sono parametri: la sezione PROGRAMMER (con il display) e START/STOP del sequencer (al posto di A440, su richiesta dell'utente)
enum { PK_PRESET = 0, PK_RECORD, PK_FACTORY, PK_DEC, PK_INC, PK_DISPLAY, PK_P1, PK_P8 = PK_P1 + 7, PK_START, PK_EDIT, PK_N };   // PK_EDIT: sotto START, apre la pagina SEQUENCER
static const char* const PK_LABEL[PK_N] = {"PRESET", "RECORD", "FACTORY", "GROUP|SELECT", "BANK|SELECT", "PROGRAM", "1", "2", "3", "4", "5", "6", "7", "8", "START|STOP", "SEQ EDIT"};
static const int P5_EDIT_Y = 98, P5_EDIT_W = 36, P5_EDIT_H = 20;   // tasto SEQ EDIT: dalla cima della fila (sotto la scritta START/STOP), larghezza e altezza
struct P5Key { int16_t cx, top; };
static P5Key p5Keys[PK_N];
static int p5KeySig[PK_N];
static const int P5_DISP_W = 56;
static const int P5_GKEY_Y = 10, P5_GKEY_H = 59;                   // il tasto verde START/STOP: alto dalla cima della fila e altezza (come sul pannello del DG-SYNTH)
// Modello di synth scelto in SETTINGS (dato di sistema nella NVS, non del preset): 0 = DG-SYNTH (Polivoks), 1 = PROPHET-5
static int synthModel = 0;
static const int MODEL_N = 2;
static const char* const MODEL_NAME[MODEL_N] = {"DG-SYNTH", "PROPHET-5"};
static inline bool themeP5(int page) { return synthModel == 1 && page == 0; }
static constexpr uint16_t P5_WHITE = rgb(0xEC, 0xEC, 0xEA), P5_GREY = rgb(0x8A, 0x8A, 0x8A), P5_KNOB = rgb(0x10, 0x10, 0x10), P5_RIM = rgb(0x5A, 0x5A, 0x5C);
static constexpr uint16_t P5_BTN = rgb(0x26, 0x26, 0x28), P5_BTN_EDGE = rgb(0xB8, 0xB8, 0xB8), P5_SEG_OFF = rgb(0x30, 0x06, 0x04);
static constexpr uint16_t P5_WOOD = rgb(0x6A, 0x38, 0x1C), P5_WOOD2 = rgb(0x8E, 0x52, 0x2C), P5_LED = rgb(0xFF, 0x2A, 0x1A), P5_LED_OFF = rgb(0x4A, 0x10, 0x0C);

static const int SEC_H = 124;
static const int ROW_TOP[3] = {14, 152, 290};
static const int PADX = 6, GAP = 4, MARGIN = 6;

struct Frame { int x, y, w, h; const char* title; };
static Frame frames[16];
static int nFrames = 0;
static Frame fxFrames[4];

// Pagina effetti: quattro colonne (riverbero, eco, flanger, chorus), controlli su due colonne di celle
struct FxSection { const char* title; uint8_t n; Item it[6]; };
static const FxSection FXSEC[4] = {
  {"REVERB",  4, {{pv::P_REV_ON, "POWER"}, {pv::P_REV_SIZE, "SIZE"}, {pv::P_REV_DAMP, "DAMP"}, {pv::P_REV_MIX, "MIX"}}},
  {"ECHO",    6, {{pv::P_ECHO_ON, "POWER"}, {pv::P_ECHO_TIME, "TIME"}, {pv::P_ECHO_FB, "FEEDBACK"}, {pv::P_ECHO_TONE, "TONE"}, {pv::P_ECHO_MIX, "DRY/ECHO"}, {pv::P_ECHO_PING, "MODE"}}},
  {"FLANGER", 5, {{pv::P_FLG_ON, "POWER"}, {pv::P_FLG_RATE, "RATE"}, {pv::P_FLG_DEPTH, "DEPTH"}, {pv::P_FLG_FB, "FEEDBACK"}, {pv::P_FLG_MIX, "MIX"}}},
  {"CHORUS",  4, {{pv::P_CHO_ON, "POWER"}, {pv::P_CHO_RATE, "RATE"}, {pv::P_CHO_DEPTH, "DEPTH"}, {pv::P_CHO_MIX, "MIX"}}},
};
static const int FX_TOP = 62, FX_ROW_H = 124;
static const Rect R_RET = {648, 10, 144, 40};                            // tasto RETURN della pagina effetti
static const Rect R_FX = {304, 420, 92, 28};                             // tasto EFFECTS sul pannello (in basso, a sinistra della barra preset)
static const int SEQ_W = 90;                                              // larghezza della sezione SEQUENCER (primo elemento della fila centrale)
static Rect R_SEQBTN = {0, 0, 0, 0}, R_EDIT = {0, 0, 0, 0};              // start/stop e EDIT nella sezione SEQUENCER (si calcolano in begin())

// ---- pagina SEQUENCER: 16 colonne (LED, ottava, nota, nome) e, sotto, velocita' / lunghezza / transpose / start-stop ----
static const int SQ_X0 = 56, SQ_W = 46;                                  // le colonne occupano x = 56..792; sulla sinistra le etichette delle righe
static const int SQ_FRAME_Y = 14, SQ_FRAME_H = 216;
static const int SQ_LED_Y = 38, SQ_NUM_Y = 52, SQ_OCT_TOP = 70, SQ_NOTE_TOP = 134, SQ_NAME_Y = 200, SQ_CELL_H = 62, SQ_CTL_TOP = 262;
static const Rect R_RET2 = {620, SQ_CTL_TOP + 34, 170, 56};              // RETURN della pagina sequencer
static const Rect R_SEQ2BTN = {352, SQ_CTL_TOP + 6, 102, 112};           // start/stop della pagina sequencer
static Frame seqFrames[8];
static int nSeqFrames = 0;

// crea la cornice e i controlli di una sezione con l'angolo sinistro in x; restituisce la larghezza
static int placeSection(const Section& sec, int x, int rowTop, int cw) {
  const int w = sec.n * cw + 2 * PADX;
  frames[nFrames++] = {x, rowTop, w, SEC_H, sec.title};
  for (int i = 0; i < sec.n; ++i) {
    Widget& wd = widgets[nWidgets++];
    wd.id = sec.it[i].id;
    const pv::ParamDef& d = pv::PARAMS[wd.id];
    wd.kind = (d.curve == pv::C_STEP) ? (d.steps == 2 ? K_SWITCH : K_SELECT) : K_KNOB;
    wd.cx = (int16_t)(x + PADX + i * cw + cw / 2);
    wd.top = (int16_t)rowTop;
    wd.cw = (int16_t)cw;
    wd.label = sec.it[i].label;
    wd.sec = sec.title;
    wd.page = 0;
    wd.style = 0;
    wd.lastDrawn = -1.f;
  }
  return w;
}

// sezioni una dopo l'altra a partire da x0, con lo spazio GAP; restituisce la x successiva
static int addRow(const Section* secs, int ns, int rowTop, int cw, int x0 = MARGIN) {
  int x = x0;
  for (int s = 0; s < ns; ++s) x += placeSection(secs[s], x, rowTop, cw) + GAP;
  return x;
}

// come addRow ma l'ultima sezione finisce esattamente in x1: gli spazi tra le sezioni si distribuiscono
static void addRowFit(const Section* secs, int ns, int rowTop, int cw, int x0, int x1) {
  int total = 0;
  for (int s = 0; s < ns; ++s) total += secs[s].n * cw + 2 * PADX;
  const int gaps = ns > 1 ? ns - 1 : 1;
  int space = (x1 - x0) - total;
  int base = space / gaps, rem = space % gaps;
  if (base < 2) { base = 2; rem = 0; }
  int x = x0;
  for (int s = 0; s < ns; ++s) x += placeSection(secs[s], x, rowTop, cw) + base + (s < rem ? 1 : 0);
}

static void addFxPage() {
  for (int c = 0; c < 4; ++c) {
    const FxSection& sec = FXSEC[c];
    const int x0 = 8 + c * 198;
    const int rows = (sec.n + 1) / 2;
    fxFrames[c] = {x0, FX_TOP, 192, rows * FX_ROW_H, sec.title};
    for (int i = 0; i < sec.n; ++i) {
      Widget& wd = widgets[nWidgets++];
      wd.id = sec.it[i].id;
      const pv::ParamDef& d = pv::PARAMS[wd.id];
      wd.kind = (d.curve == pv::C_STEP) ? (d.steps == 2 ? K_SWITCH : K_SELECT) : K_KNOB;
      wd.cx = (int16_t)(x0 + 50 + (i % 2) * 92);
      wd.top = (int16_t)(FX_TOP + (i / 2) * FX_ROW_H);
      wd.cw = 92;
      wd.label = sec.it[i].label;
      wd.sec = sec.title;
      wd.page = 1;
      wd.style = 0;
      wd.lastDrawn = -1.f;
    }
  }
}

// ---- pagina sequencer: i controlli ----
static char stepSec[16][8];                                      // "STEP 1" ... "STEP 16" (titolo di sezione per la riga di stato)
static void addSeqPage() {
  nSeqFrames = 0;
  seqFrames[nSeqFrames++] = {6, SQ_FRAME_Y, 788, SQ_FRAME_H, "SEQUENCE"};
  for (int c = 0; c < 16; ++c) {                                 // colonna per colonna: ottava e nota dello stesso step sono vicini anche nella selezione con l'encoder
    snprintf(stepSec[c], sizeof stepSec[c], "STEP %d", c + 1);
    for (int r = 0; r < 2; ++r) {
      Widget& wd = widgets[nWidgets++];
      wd.id = (ParamId)((r == 0 ? pv::P_SEQ_OCT0 : pv::P_SEQ_NOTE0) + c);
      wd.kind = K_SELECT;
      wd.cx = (int16_t)(SQ_X0 + c * SQ_W + SQ_W / 2);
      wd.top = (int16_t)(r == 0 ? SQ_OCT_TOP : SQ_NOTE_TOP);
      wd.cw = SQ_W;
      wd.label = r == 0 ? "OCT" : "NOTE";
      wd.sec = stepSec[c];
      wd.page = 2; wd.style = 1; wd.lastDrawn = -1.f;
    }
  }
  struct Ctl { const char* title; const char* label; ParamId id; Kind kind; };
  static const Ctl CTL[3] = {{"SPEED", "TEMPO", pv::P_SEQ_TEMPO, K_KNOB}, {"LENGTH", "STEPS", pv::P_SEQ_LEN, K_SELECT}, {"TRANSPOSE", "BY KEY", pv::P_SEQ_TRANSPOSE, K_SWITCH}};
  for (int i = 0; i < 3; ++i) {
    const int x = 6 + i * 114;
    seqFrames[nSeqFrames++] = {x, SQ_CTL_TOP, 110, SEC_H, CTL[i].title};
    Widget& wd = widgets[nWidgets++];
    wd.id = CTL[i].id; wd.kind = CTL[i].kind; wd.cx = (int16_t)(x + 55); wd.top = (int16_t)SQ_CTL_TOP; wd.cw = 98;
    wd.label = CTL[i].label; wd.sec = CTL[i].title; wd.page = 2; wd.style = 0; wd.lastDrawn = -1.f;
  }
  seqFrames[nSeqFrames++] = {6 + 3 * 114, SQ_CTL_TOP, 110, SEC_H, "TRANSPORT"};
}

// ---- pulsanti ----
static void drawButton(const Rect& r, const char* label, uint16_t fill, uint16_t border, uint16_t txt,
                       const PvFont& f = pv_font_small) {
  roundRect(r.x, r.y, r.w, r.h, 5, 0, fill);
  roundRect(r.x, r.y, r.w, r.h, 5, 1.2f, border);
  text(r.x + r.w / 2, r.y + (r.h - f.h) / 2, label, f, txt, AL_CENTER);
}

// ---- barra preset, in basso a destra di EFFECTS: < nome > SAVE ----
// pulsanti grandi (altezza 56, larghezza 58 e 84) per premerli senza mirare; il nome si restringe a 176 px
static const Rect R_PREV = {400, 420, 58, 56}, R_NAME = {464, 420, 176, 56}, R_NEXT = {646, 420, 58, 56}, R_SAVE = {710, 420, 84, 56};

// Il tasto rosso di SAVE (pv_greenkey.h): il LED e' spento a riposo, si accende un attimo alla pressione (tocco o pulsante dell'encoder) e il tasto rientra
static const uint32_t SAVE_LED_MS = 180;                     // il lampo minimo: con un tocco veloce la finestra di salvataggio aspetta, altrimenti il LED non si farebbe vedere
static bool saveLit = false;
static uint32_t saveLitAt = 0, saveOpenAt = 0;               // saveOpenAt: quando aprire la finestra (0 = niente in attesa)
static void drawSaveKey() {
  pvkey::drawH(R_SAVE.x, R_SAVE.y, R_SAVE.w, R_SAVE.h, saveLit, C_BG, "SAVE", pv_font_small);
  pvkey::ledH(R_SAVE.x, R_SAVE.y, R_SAVE.w, R_SAVE.h, saveLit, saveLit);
  if (shownSel == IT_SAVE) roundRect(R_SAVE.x - 2, R_SAVE.y - 2, R_SAVE.w + 4, R_SAVE.h + 4, 6, 2.6f, ringColor());
}

static bool presetDirty() {
  if (!loadedValid || !eng) return true;
  float cur[pv::P_COUNT];
  for (int i = 0; i < pv::P_COUNT; ++i) cur[i] = uiValue(i);
  return !pvp::sameValues(loaded.v, cur);
}

static void drawPresetBar() {
  if (overlayActive()) return;
  bool dirty = presetDirty();
  lastDirtyDrawn = dirty;
  if (curPage != 0) return;                                   // la barra esiste solo sul pannello principale
  fillRect(R_PREV.x - 1, R_PREV.y - 4, 401, R_PREV.h + 8, C_BG);          // la barra preset da x = 399 (le spie di EFFECTS arrivano a 398) fino al bordo dello schermo (l'anello di selezione di SAVE esce di 3 px)
  drawButton(R_PREV, "<", C_KNOB, C_KNOB2, C_TEXT, pv_font_big);
  roundRect(R_NAME.x, R_NAME.y, R_NAME.w, R_NAME.h, 5, 1.2f, C_LINE);
  char b[48];
  snprintf(b, sizeof b, "%02d %s%s", curSlot, curName[0] ? curName : "<EMPTY>", dirty ? "*" : "");
  const PvFont& nf = (textWidth(pv_font_big, b) <= R_NAME.w - 12) ? pv_font_big : pv_font_small;   // nome grande, piccolo solo se non ci sta
  text(R_NAME.x + 8, R_NAME.y + (R_NAME.h - nf.h) / 2, b, nf, dirty ? C_AMBER : C_TEXT);
  drawButton(R_NEXT, ">", C_KNOB, C_KNOB2, C_TEXT, pv_font_big);
  drawSaveKey();
  if (shownSel == IT_PRESET) roundRect(R_NAME.x - 2, R_NAME.y - 2, R_NAME.w + 4, R_NAME.h + 4, 6, 2.6f, ringColor());
}

// ---- stato in basso a sinistra: titolo, controllo selezionato, stato di sistema ----

static char devName[16] = "DG-SYNTH";          // nome della scheda (DG-SYNTH.XX): e' il titolo del pannello
static char netText[24] = "";                 // indirizzo IP (o stato del WiFi) mostrato accanto al titolo
static int statusCpu = -1;
static int statusUsb = -1;       // -1 non usato, 0 non collegato, 1 collegato
static int statusExt = -1;       // -1 disattivato, 0 errore, 1 ok
static int statusVoices = 0;     // limite di voci in POLY e UNISON (0 = non mostrare)
static int statusXr = -1;        // blocchi audio arrivati in ritardo (-1 = non mostrare)
static int statusLoop10 = -1;    // durata massima del ciclo audio, in decimi di millisecondo
static char warnText[32] = "";   // avviso breve accanto al titolo

// Selezione corrente: nome della sezione, controllo, valore e valore fisico (Hz, ms, %...)
static void selectedLine(char* line, size_t sz) {
  const char* tag = selMode ? "SEL" : "REG";
  if (sel >= 1000) {                                          // elementi che non sono manopole
    if (sel == IT_PRESET) snprintf(line, sz, "%s PRESET %02d %s", tag, curSlot, curName[0] ? curName : "<EMPTY>");
    else if (sel == IT_SAVE) snprintf(line, sz, "%s SAVE PRESET  PUSH=OPEN", tag);
    else if (sel == IT_FX) snprintf(line, sz, "%s EFFECTS  PUSH=OPEN", tag);
    else if (sel == IT_SEQ || sel == IT_SEQ2) snprintf(line, sz, "%s SEQUENCER %s  PUSH=%s", tag, seq.running() ? "RUNNING" : "STOPPED", seq.running() ? "STOP" : "START");
    else if (sel == IT_EDIT) snprintf(line, sz, "%s SEQUENCER EDIT  PUSH=OPEN", tag);
    else snprintf(line, sz, "%s RETURN  PUSH=BACK", tag);
    return;
  }
  const Widget& w = widgets[sel];
  const pv::ParamDef& d = pv::PARAMS[w.id];
  float n = uiValue(w.id);
  char val[24], phys[24];
  if (d.curve == pv::C_STEP) {
    int idx = (int)(n * (float)(d.steps - 1) + 0.5f);
    snprintf(val, sizeof val, "%s", optionsFor(w.id)[idx]);
    phys[0] = 0;
  } else {
    snprintf(val, sizeof val, "%.1f", n * 6.f);
    physText(w.id, n, phys, sizeof phys);
  }
  snprintf(line, sz, "%s %s %s  %s  %s", tag, w.sec, w.label, val, phys);
  for (char* c = line; *c; ++c) if (*c == '|') *c = ' ';             // (etichette del PROPHET-5 su due righe)
}

// bit 0..3 = riverbero, eco, flanger, chorus accesi
static int fxMask() {
  if (!eng) return 0;
  int m = 0;
  if (eng->getParam(pv::P_REV_ON) > 0.5f) m |= 1;
  if (eng->getParam(pv::P_ECHO_ON) > 0.5f) m |= 2;
  if (eng->getParam(pv::P_FLG_ON) > 0.5f) m |= 4;
  if (eng->getParam(pv::P_CHO_ON) > 0.5f) m |= 8;
  return m;
}
static int lastFxMaskDrawn = -1;

// Tasto EFFECTS e quattro spie (R = riverbero, E = eco, F = flanger, C = chorus): ambra = effetto attivo
static void drawFxButton() {
  const int m = fxMask();
  lastFxMaskDrawn = m;
  fillRect(R_FX.x - 2, R_FX.y - 2, 97, 54, C_BG);                       // x da 302 a 398: non tocca il tasto < della barra preset (da 399)
  drawButton(R_FX, "EFFECTS", C_KNOB, m ? C_AMBER : C_KNOB2, m ? C_AMBER : C_TEXT);
  if (shownSel == IT_FX) roundRect(R_FX.x - 2, R_FX.y - 2, R_FX.w + 4, R_FX.h + 4, 6, 2.6f, ringColor());
  static const char* const L[4] = {"R", "E", "F", "C"};
  for (int i = 0; i < 4; ++i) {
    const Rect r = {R_FX.x + i * 24, 452, 22, 18};
    const bool on = (m >> i) & 1;
    roundRect(r.x, r.y, r.w, r.h, 3, 0, on ? C_AMBER : C_KNOB);
    if (!on) roundRect(r.x, r.y, r.w, r.h, 3, 1.f, C_KNOB2);
    text(r.x + r.w / 2, r.y + (r.h - pv_font_small.h) / 2, L[i], pv_font_small, on ? C_BG : C_LINE, AL_CENTER);
  }
}

static void drawDiagLabel() {
  diagDirty = false;
#if !PV_DIAG
  return;                                                     // senza diagnostica non c'e' etichetta: l'area accanto al titolo e' del testo di rete
#endif
  if (curPage != 0) return;
  fillRect(MARGIN + 116, 424, 176, 18, C_BG);
  char b[40];
  const uint32_t raw = diagRaw - diagRawBase, clk = diagClk - diagClkBase, drp = diagDrop - diagDropBase;
  snprintf(b, sizeof b, "D%d T%d E%d B%u K%u Z%u", diagMode, diagTouch > 99 ? 99 : diagTouch, diagEnc > 999 ? 999 : diagEnc,
           (unsigned)(raw > 9999u ? 9999u : raw), (unsigned)(clk > 999u ? 999u : clk), (unsigned)(drp > 999u ? 999u : drp));
  if (strlen(b) > 20)                                         // troppo lungo per lo spazio accanto al titolo: forma compatta
    snprintf(b, sizeof b, "D%d B%u K%u Z%u", diagMode, (unsigned)(raw > 99999u ? 99999u : raw), (unsigned)(clk > 999u ? 999u : clk), (unsigned)(drp > 999u ? 999u : drp));
  text(MARGIN + 118, 427, b, pv_font_small, diagMode ? C_AMBER : C_LINE);
}

// ---- oscilloscopio ----
static const uint16_t C_TRACE = rgb(0xFF, 0xB0, 0x20);
static void drawScopeBox() {
  const Rect b = R_SCOPE;
  fillRect(b.x, b.y, b.w, b.h, C_BG);
  roundRect(b.x, b.y, b.w, b.h, 4, 1.0f, C_BEZEL);
  const int ix = b.x + 2, iw = b.w - 4, cy = b.y + b.h / 2, amp = b.h / 2 - 3;
  for (int x = ix; x < ix + iw; x += 3) put(x, cy, C_BEZEL);          // linea centrale puntinata
  if (scopeSt.w == iw && !scopeSt.silent) {
    for (int x = 0; x < iw; ++x) {                                    // per ogni colonna: tratto verticale tra minimo e massimo (la traccia e' continua)
      int y0 = cy - (int)lroundf(scopeSt.hi[x] * (float)amp), y1 = cy - (int)lroundf(scopeSt.lo[x] * (float)amp);
      if (y0 > y1) { const int t = y0; y0 = y1; y1 = t; }
      for (int y = y0; y <= y1; ++y) put(ix + x, y, C_TRACE);
    }
  } else {
    for (int x = ix; x < ix + iw; ++x) put(x, cy, rgb(0x70, 0x4C, 0x10));       // senza segnale: linea piatta, spenta
  }
  dirty(b.x, b.y, b.w, b.h);
}
static void scopeFrame() {                                         // nuovo quadro dall'anello dei campioni (se la copia e' valida)
  if (pvscope::render(scopeSt, R_SCOPE.w - 4)) drawScopeBox();
}

struct Dialog { bool active; int slot; char name[pvp::NAME_LEN + 1]; int len; int down; bool failed; };     // finestra di salvataggio (qui perche' la guarda drawStatus)
static Dialog dlg = {false, 1, "", 0, 0, false};

static void drawStatus() {
  if (overlayActive() || dlg.active || curPage >= 4) return;  // (dlg: la finestra SAVE e' a tutto schermo. Nelle pagine KEYS e MIDI PLAYER quella parte di schermo e' occupata)
  if (curPage != 0) {                                         // pagina effetti e sequencer: solo la riga del controllo selezionato
    fillRect(MARGIN, 440, 640, 40, C_BG);
    if (nWidgets > 0 && eng) {
      char line[64];
      selectedLine(line, sizeof line);
      text(MARGIN + 2, 446, line, pv_font_small, ringColor());
    }
    text(MARGIN + 2, 462, "TOUCH = SELECT/TOGGLE   ENCODER = VALUE or MOVE   PUSH = REG/SEL   HOLD = RESET", pv_font_small, C_LINE);
    return;
  }
  fillRect(MARGIN, 418, 294, 62, C_BG);                       // il blocco di stato arriva fino al tasto EFFECTS
  text(MARGIN + 2, 420, devName, pv_font_big, C_AMBER);
  const int infoX = SCOPE_ON ? MARGIN + 2 : MARGIN + 118, infoY = SCOPE_ON ? 462 : 427;      // con l'oscilloscopio il testo di rete (o l'avviso) passa sulla riga sotto la riga di stato
  if (warnText[0]) text(infoX, infoY, warnText, pv_font_small, C_RED);
  else {
    drawDiagLabel();
#if !PV_DIAG                                                    // (con la diagnostica quell'area e' occupata dall'etichetta D n T n E n ...)
    if (netText[0]) text(infoX, infoY, netText, pv_font_small, strncmp(netText, "WIFI", 4) == 0 ? C_LINE : C_TEXT);
#endif
  }
  if (nWidgets > 0 && eng) {
    char line[64];
    selectedLine(line, sizeof line);
    text(MARGIN + 2, SCOPE_ON ? 446 : 445, line, pv_font_small, ringColor());
  }
  if (SCOPE_ON) drawScopeBox();                                 // l'oscilloscopio e' nel blocco: si ridisegna con l'ultimo quadro
#if PV_DIAG                                                    // la riga CPU / USB / I2S / voci / ritardi audio si vede solo con la diagnostica
  char b[64], c1[16] = "", c2[16] = "", c3[16] = "", c4[12] = "";
  if (statusCpu >= 0) snprintf(c1, sizeof c1, "CPU %d%%", statusCpu);
  if (statusUsb >= 0) snprintf(c2, sizeof c2, "USB %s", statusUsb ? "OK" : "--");
  if (statusExt >= 0) snprintf(c3, sizeof c3, "I2S %s", statusExt ? "OK" : "ERR");
  if (statusVoices > 0) snprintf(c4, sizeof c4, "V%d", statusVoices);
  char c5[20] = "";
  if (statusXr >= 0) snprintf(c5, sizeof c5, "XR%d L%d.%d", statusXr > 99 ? 99 : statusXr, statusLoop10 / 10, statusLoop10 % 10);
  snprintf(b, sizeof b, "%s %s %s %s %s", c1, c2, c3, c4, c5);
  text(MARGIN + 2, 461, b, pv_font_small, statusXr > 0 ? C_RED : C_LINE);
#endif
}
// cpu in %, usb -1/0/1, ext -1/0/1, voci massime in POLY: ridisegna solo se qualcosa e' cambiato
// xr: quanti blocchi audio sono arrivati quasi in ritardo (buco udibile), loop10: massimo intervallo tra due blocchi in 0,1 ms
static void setSystem(int cpu, int usb, int ext, int voices, int xr = -1, int loop10 = -1) {
  if (cpu == statusCpu && usb == statusUsb && ext == statusExt && voices == statusVoices && xr == statusXr && loop10 == statusLoop10) return;
  statusCpu = cpu; statusUsb = usb; statusExt = ext; statusVoices = voices; statusXr = xr; statusLoop10 = loop10;
  drawStatus();
}
// testo di rete accanto al titolo (indirizzo IP, "WIFI...", "WIFI --"): si ridisegna solo se cambia
// Nome della scheda (DG-SYNTH.XX), titolo del pannello
static void setDeviceName(const char* n) {
  if (strncmp(devName, n, sizeof devName) == 0) return;
  strncpy(devName, n, sizeof devName - 1); devName[sizeof devName - 1] = 0;
  if (eng && curPage == 0) drawStatus();
}
static void setNetText(const char* t) {
  if (strncmp(netText, t, sizeof netText) == 0) return;
  strncpy(netText, t, sizeof netText - 1); netText[sizeof netText - 1] = 0;
  if (curPage == 0) drawStatus();
}
static void setWarning(const char* w) { strncpy(warnText, w, sizeof warnText - 1); warnText[sizeof warnText - 1] = 0; }
static void clearWarning() { warnText[0] = 0; drawStatus(); }
static void showWarning(const char* w) { setWarning(w); if (curPage == 0) drawStatus(); }          // imposta l'avviso e lo ridisegna subito

// ---- disegno di un controllo ----
static constexpr float DEG = 3.14159265f / 180.f;

// raggio della manopola: cresce con la cella (53 px -> 19, 56 -> 20, 60 -> 22) fino a 22; solo la pagina effetti (celle da 92) le ha grandi
static inline int knobRadius(int cw) {
  if (cw >= 80) return 26;
  const int r = (int)((float)cw * 0.36f + 0.5f);
  return r < 16 ? 16 : (r > 22 ? 22 : r);
}

static void drawStepName(int col);

// ======================= PROPHET-5: disegno di manopole, tasti e scritte =======================
// Geometria dentro una fila (top = alto della fila): manopola al centro di P5_KY, tasti con il LED tra P5_BY e P5_BY + P5_BH, scritte sotto da P5_LY, sopra da P5_AY
static const int P5_KY = 50, P5_KR = 13, P5_BY = 38, P5_BH = 22, P5_BW = 20, P5_LY = 72, P5_AY = 18, P5_GY = 98, P5_LINE_H = 9;
static constexpr float P5_ANG = 150.f;                                  // la scala va da -150 a +150 gradi
static bool p5Full = false;                                             // si sta disegnando tutto il pannello (anche la scala delle manopole)
static inline int p5LineW(const char* s) { int best = 0, cur = 0; for (; *s; ++s) { if (*s == '|') { if (cur > best) best = cur; cur = 0; } else ++cur; } if (cur > best) best = cur; return best * pv_font_tiny.w; }
static void p5Text(int cx, int y, const char* s, uint16_t c) {           // scritta centrata, '|' = a capo
  char line[24]; int n = 0;
  for (const char* p = s;; ++p) {
    if (*p == '|' || *p == 0) { line[n] = 0; text(cx, y, line, pv_font_tiny, c, AL_CENTER); y += P5_LINE_H; n = 0; if (!*p) break; }
    else if (n < 23) line[n++] = *p;
  }
}
static inline int p5Lines(const char* s) { int n = 1; for (; *s; ++s) if (*s == '|') ++n; return n; }
// Simbolo delle forme d'onda (dente di sega, triangolo, quadra), largo 14 px, con la base in y
static void p5Glyph(int cx, int y, int g, uint16_t c) {
  const float x0 = (float)cx - 7.f, x1 = (float)cx + 7.f, yb = (float)y, yt = (float)y - 8.f;
  if (g == P5G_SAW) { line(x0, yb, x1, yt, 1.4f, c); line(x1, yt, x1, yb, 1.4f, c); }
  else if (g == P5G_TRI) { line(x0, yb, (float)cx, yt, 1.4f, c); line((float)cx, yt, x1, yb, 1.4f, c); }
  else if (g == P5G_SQR) { line(x0, yb, x0, yt, 1.4f, c); line(x0, yt, (float)cx, yt, 1.4f, c); line((float)cx, yt, (float)cx, yb, 1.4f, c); line((float)cx, yb, x1, yb, 1.4f, c); }
}
// Il tasto quadrato del Prophet-5: corpo scuro con il bordo chiaro e il LED rosso in alto (due LED per KEYBOARD 1/2 - FULL)
static void p5Button(int cx, int top, bool ledA, bool ledB, bool twoLeds, uint16_t body) {
  const int x = cx - P5_BW / 2, y = top + P5_BY;
  fillRect(x, y, P5_BW, P5_BH, body);
  roundRect(x, y, P5_BW, P5_BH, 2, 1.2f, P5_BTN_EDGE);
  fillRect(x + 3, y + P5_BH - 4, P5_BW - 6, 1, rgb(0x50, 0x50, 0x52));   // l'ombra in basso del tasto
  if (twoLeds) { fillCircle((float)cx - 4.5f, (float)(y + 6), 2.6f, ledA ? P5_LED : P5_LED_OFF); fillCircle((float)cx + 4.5f, (float)(y + 6), 2.6f, ledB ? P5_LED : P5_LED_OFF); }
  else fillCircle((float)cx, (float)(y + 6), 2.8f, ledA ? P5_LED : P5_LED_OFF);
}
// Ogni elemento cancella e ridisegna solo le sue parti (cerchio della manopola, corpo del tasto, righe delle sue scritte): le scritte lunghe dei vicini restano intatte
static void p5ClearLabel(int cx, int y, const char* s) { const int w = p5LineW(s) + 2; fillRect(cx - w / 2, y, w, p5Lines(s) * P5_LINE_H, C_BG); }
static void drawP5Widget(int i) {
  Widget& w = widgets[i];
  const pv::ParamDef& d = pv::PARAMS[w.id];
  const bool selected = (i == shownSel);
  const float n = uiValue(w.id);
  w.lastDrawn = n;
  const int top = w.top;
  int ctlOwner = -1;
  for (int k = 0; k < pvctl::N; ++k) if (ctlParam[k] == (int16_t)w.id) ctlOwner = k;
  const uint16_t labC = selected ? ringColor() : P5_WHITE;
  if (w.p5btn) {
    bool a = n > 0.5f, b = false;
    if (w.btnMode == P5M_UNISON) a = (int)(n * 2.f + 0.5f) == 1;        // UNISON acceso = VOICES su UNISON
    if (w.btnMode == P5M_KBD) { a = n > 0.25f && n < 0.75f; b = n >= 0.75f; }   // KEYBOARD: 1/2 oppure FULL
    fillRect(w.cx - P5_BW / 2 - 1, top + P5_BY - 1, P5_BW + 2, P5_BH + 2, C_BG);
    if (w.above) { const int ay = top + P5_AY - (p5Lines(w.label) - 1) * P5_LINE_H + 4; p5ClearLabel(w.cx, ay, w.label); p5Text(w.cx, ay, w.label, labC); }
    else if (w.glyph) { fillRect(w.cx - 8, top + P5_BY - 16, 16, 12, C_BG); p5Glyph(w.cx, top + P5_BY - 6, w.glyph, labC); }
    else if (w.btnMode == P5M_KBD) { fillRect(w.cx - 13, top + P5_BY - 12, 26, P5_LINE_H, C_BG); text(w.cx, top + P5_BY - 12, "1/2 F", pv_font_tiny, labC, AL_CENTER); }
    p5Button(w.cx, top, a, b, w.btnMode == P5M_KBD, ctlOwner >= 0 ? CTL_COLOR[ctlOwner] : P5_BTN);
    if (selected) roundRect(w.cx - P5_BW / 2, top + P5_BY, P5_BW, P5_BH, 2, 2.f, ringColor());   // selezionato: il bordo del tasto si colora
    if (!w.above && !w.glyph) { p5ClearLabel(w.cx, top + P5_LY, w.label); p5Text(w.cx, top + P5_LY, w.label, labC); }
    return;
  }
  const float cx = (float)w.cx, cy = (float)(top + P5_KY);
  fillCircle(cx, cy, (float)P5_KR + 1.8f, C_BG);                       // solo il corpo e l'anello di selezione: la scala non si tocca
  const int steps = (d.curve == pv::C_STEP) ? d.steps : 0;
  const int idx = steps ? (int)(n * (float)(steps - 1) + 0.5f) : 0;
  const int nt = steps ? steps : 11;
  if (p5Full) for (int k = 0; k < nt; ++k) {                            // la scala: 11 tacche (0..10), o una per posizione. Non cambia mai: solo col pannello intero
    const float a = (-P5_ANG + 2.f * P5_ANG * (float)k / (float)(nt - 1)) * DEG, sx = sinf(a), sy = -cosf(a);
    line(cx + sx * (P5_KR + 2.2f), cy + sy * (P5_KR + 2.2f), cx + sx * (P5_KR + 4.2f), cy + sy * (P5_KR + 4.2f), (k == 0 || k == nt - 1 || (!steps && k == 5)) ? 1.5f : 1.0f, P5_WHITE);
  }
  const bool white = w.id == pv::P_MASTER_TUNE;                          // MASTER TUNE ha la manopola bianca
  const uint16_t body = ctlOwner >= 0 ? CTL_COLOR[ctlOwner] : (white ? P5_WHITE : P5_KNOB);
  fillCircle(cx, cy, (float)P5_KR, body);
  ringCircle(cx, cy, P5_KR - 0.8f, 1.2f, white ? P5_GREY : P5_RIM);
  const float v = steps > 1 ? (float)idx / (float)(steps - 1) : n;
  const float a = (-P5_ANG + 2.f * P5_ANG * v) * DEG, sx = sinf(a), sy = -cosf(a);
  line(cx, cy, cx + sx * (P5_KR - 1.5f), cy + sy * (P5_KR - 1.5f), 2.2f, (white || ctlOwner >= 0) ? C_BG : P5_WHITE);
  if (selected) ringCircle(cx, cy, (float)P5_KR + 0.9f, 1.6f, ringColor());   // selezionata: il bordo della manopola si colora
  p5ClearLabel(w.cx, top + P5_LY, w.label);
  p5Text(w.cx, top + P5_LY, w.label, labC);
}

// Scritte di gruppo: "—— SHAPE ——"
static void p5DrawDecos() {
  for (int i = 0; i < nP5Deco; ++i) {
    const P5Deco& d = p5Deco[i];
    const int cx = (d.x0 + d.x1) / 2, tw = textWidth(pv_font_tiny, d.t);
    text(cx, d.y, d.t, pv_font_tiny, P5_WHITE, AL_CENTER);
    const int ly = d.y + 4;
    if (cx - tw / 2 - 4 > d.x0) fillRect(d.x0, ly, cx - tw / 2 - 4 - d.x0, 1, P5_WHITE);
    if (d.x1 > cx + tw / 2 + 4) fillRect(cx + tw / 2 + 4, ly, d.x1 - (cx + tw / 2 + 4), 1, P5_WHITE);
  }
}
// Una cifra a 7 segmenti rossi (quelli spenti si vedono appena, come sul display vero), in un riquadro di w x h
static void p5Digit(int x, int y, int w, int h, int digit) {
  static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   // bit: a b c d e f g
  const uint8_t m = (digit >= 0 && digit <= 9) ? SEG[digit] : 0;
  const int t = 3, hm = h / 2;
  struct S { int x, y, w, h; } s[7] = {{x + t, y, w - 2 * t, t}, {x + w - t, y + t, t, hm - t}, {x + w - t, y + hm + 1, t, hm - t - 1}, {x + t, y + h - t, w - 2 * t, t},
                                       {x, y + hm + 1, t, hm - t - 1}, {x, y + t, t, hm - t}, {x + t, y + hm - 1, w - 2 * t, t}};
  for (int k = 0; k < 7; ++k) fillRect(s[k].x, s[k].y, s[k].w, s[k].h, (m >> k) & 1 ? P5_LED : P5_SEG_OFF);
  fillRect(x + w + 1, y + h - 2, 2, 2, P5_LED);                       // il punto in basso a destra di ogni cifra
}
static int p5KeyState(int k) {                                         // stato da disegnare (cambia = si ridisegna)
  switch (k) {
    case PK_PRESET: return loadedValid && !presetDirty();             // acceso: il suono e' quello del programma salvato
    case PK_FACTORY: return presetsOpen;
    case PK_DISPLAY: return curSlot;
    case PK_START: return seq.running() ? 1 + (((seq.step() / 2) & 1) == 0 ? 1 : 0) : 0;   // in corso: il LED lampeggia a tempo (2 passi acceso, 2 spento)
    default: return (k >= PK_P1 && k <= PK_P8) ? ((curSlot - 1) % 8 == k - PK_P1) : 0;
  }
}
static void p5DrawKey(int k) {
  const P5Key& key = p5Keys[k];
  const int cx = key.cx, top = key.top, st = p5KeyState(k);
  p5KeySig[k] = st;
  if (k == PK_DISPLAY) {
    const int x = cx - P5_DISP_W / 2, y = top + P5_BY - 4;
    fillRect(x, y, P5_DISP_W, 30, rgb(0x08, 0x02, 0x02));
    roundRect(x, y, P5_DISP_W, 30, 2, 1.2f, P5_GREY);
    const int s = curSlot < 0 ? 0 : (curSlot > 999 ? 999 : curSlot);
    for (int d = 0; d < 3; ++d) p5Digit(x + 6 + d * 16, y + 5, 11, 20, d == 0 ? s / 100 : (d == 1 ? (s / 10) % 10 : s % 10));
    p5Text(cx, top + P5_LY, PK_LABEL[k], P5_WHITE);
    return;
  }
  if (k == PK_START) {                                                  // START/STOP: il tasto verde del DG-SYNTH, con il LED che lampeggia a tempo
    const bool run = seq.running();
    const int h = P5_GKEY_H, y = top + P5_GKEY_Y;
    fillRect(cx - 26, top + 8, 52, h + 26, C_BG);
    pvkey::draw(cx, y, h, run, C_BG, run ? pvkey::G_STOP : pvkey::G_PLAY);   // triangolo di PLAY a riposo, quadrato di STOP in corso
    pvkey::led(cx, y, h, run, st == 2);
    text(cx, y + h + 4, run ? "STOP" : "START", pv_font_small, P5_WHITE, AL_CENTER);
    return;
  }
  if (k == PK_EDIT) {                                                   // SEQ EDIT: tasto nero del Prophet, senza LED; apre la pagina SEQUENCER
    const int x = cx - P5_EDIT_W / 2, y = top + P5_EDIT_Y;
    fillRect(x, y, P5_EDIT_W, P5_EDIT_H, P5_BTN);
    roundRect(x, y, P5_EDIT_W, P5_EDIT_H, 2, 1.2f, P5_BTN_EDGE);
    fillRect(x + 3, y + P5_EDIT_H - 4, P5_EDIT_W - 6, 1, rgb(0x50, 0x50, 0x52));
    p5Text(cx, y + P5_EDIT_H + 4, PK_LABEL[k], P5_WHITE);
    return;
  }
  fillRect(cx - 13, top + 12, 26, 26, C_BG);
  if (k == PK_DEC || k == PK_INC) p5Text(cx, top + P5_AY + 4, k == PK_DEC ? "DEC/-" : "INC/+", P5_WHITE);
  p5Button(cx, top, st != 0, false, false, P5_BTN);
  p5Text(cx, top + P5_LY, PK_LABEL[k], P5_WHITE);
}
static void p5DrawKeys() { for (int k = 0; k < PK_N; ++k) p5DrawKey(k); }
static int p5KeyAt(int x, int y) {
  if (x >= p5Keys[PK_START].cx - 24 && x < p5Keys[PK_START].cx + 24 && y >= p5Keys[PK_START].top + 6 && y < p5Keys[PK_START].top + P5_GKEY_Y + P5_GKEY_H + 20) return PK_START;   // il tasto verde e' piu' grande
  { const P5Key& e = p5Keys[PK_EDIT];                                  // SEQ EDIT: il tasto e la sua scritta
    if (x >= e.cx - 26 && x < e.cx + 26 && y >= e.top + P5_EDIT_Y - 4 && y < e.top + P5_EDIT_Y + P5_EDIT_H + 14) return PK_EDIT; }
  for (int k = 0; k < PK_N; ++k) {
    if (k == PK_EDIT) continue;
    const int w = k == PK_DISPLAY ? P5_DISP_W : 26;
    if (x >= p5Keys[k].cx - w / 2 && x < p5Keys[k].cx + w / 2 && y >= p5Keys[k].top + 14 && y < p5Keys[k].top + P5_GY - 4) return k;
  }
  return -1;
}
// Legno ai lati, come le fiancate dello strumento
static void p5DrawWood() {
  for (int s = 0; s < 2; ++s) {
    const int x = s ? 793 : 0;
    fillRect(x, 0, 7, 414, P5_WOOD);
    for (int y = 4; y < 414; y += 19) fillRect(x + 1 + ((y / 19) % 3) * 2, y, 2, 11, P5_WOOD2);   // venatura
  }
}

static void drawWidget(int i) {
  if (overlayActive()) return;
  if (widgets[i].style == 2) { drawP5Widget(i); if (i == shownSel) drawStatus(); return; }
  Widget& w = widgets[i];
  const pv::ParamDef& d = pv::PARAMS[w.id];
  const bool selected = (i == shownSel);
  float n = uiValue(w.id);
  w.lastDrawn = n;
  const bool compact = (w.style == 1);
  const float cx = (float)w.cx, cy = (float)(w.top + (compact ? 22 : 52));
  const int R = knobRadius(w.cw);

  if (compact) {                                                          // step del sequencer: cella bassa, solo manopola e valore
    fillRect(w.cx - w.cw / 2, w.top, w.cw, SQ_CELL_H, C_BG);
    if (selected) roundRect(w.cx - w.cw / 2 + 2, w.top + 2, w.cw - 4, SQ_CELL_H - 4, 5, 2.4f, ringColor());       // l'anello resta dentro la cella: si cancella con lei
  } else {
    fillRect(w.cx - w.cw / 2, w.top + 4, w.cw, 116, C_BG);
    if (selected) roundRect(w.cx - w.cw / 2 + 1, w.top + 5, w.cw - 2, 114, 6, 2.6f, ringColor());
  }

  int steps = (d.curve == pv::C_STEP) ? d.steps : 0;
  int idx = steps ? (int)(n * (float)(steps - 1) + 0.5f) : 0;

  int ctlOwner = -1;                                                      // controller assegnato a questo controllo: prende il colore della sua manopola fisica
  for (int k = 0; k < pvctl::N; ++k) if (ctlParam[k] == (int16_t)w.id) ctlOwner = k;

  const uint16_t textC = C_TEXT;
  if (w.kind == K_SWITCH) {
    roundRect(w.cx - 11, (int)cy - 22, 22, 44, 11, 0, C_KNOB);
    roundRect(w.cx - 11, (int)cy - 22, 22, 44, 11, 1.4f, ctlOwner >= 0 ? CTL_COLOR[ctlOwner] : C_KNOB2);   // anche il bordo: la leva e' gia' rossa di suo, il controller rosso si distingue da qui
    fillCircle(cx, cy + (idx ? 11.f : -11.f), 8.5f, ctlOwner >= 0 ? CTL_COLOR[ctlOwner] : C_RED);
    ringCircle(cx, cy + (idx ? 11.f : -11.f), 8.f, 1.2f, ctlOwner >= 0 ? C_KNOB : rgb(0x70, 0x10, 0x0C));
  } else {
    int nt = (w.kind == K_KNOB) ? 7 : steps;
    const float tickOut = compact ? fminf((float)(R + 5), 20.f) : fminf((float)(R + 8), (float)(w.cw / 2 - 1));   // le tacche restano dentro la propria cella (e la sua parte cancellata)
    const float tickIn = tickOut - (compact ? 3.f : 4.f);
    for (int k = 0; k < nt; ++k) {
      float a = (-135.f + 270.f * (float)k / (float)(nt - 1)) * DEG;
      float sx = sinf(a), sy = -cosf(a);
      line(cx + sx * tickIn, cy + sy * tickIn, cx + sx * tickOut, cy + sy * tickOut, 1.6f, C_LINE);
    }
    fillCircle(cx, cy, (float)R, ctlOwner >= 0 ? CTL_COLOR[ctlOwner] : C_KNOB);
    ringCircle(cx, cy, R - 1.5f, 1.2f, C_KNOB2);
    float v = (w.kind == K_KNOB) ? n : (steps > 1 ? (float)idx / (float)(steps - 1) : 0.f);
    float a = (-135.f + 270.f * v) * DEG;
    float sx = sinf(a), sy = -cosf(a);
    line(cx + sx * 5, cy + sy * 5, cx + sx * (R - 3), cy + sy * (R - 3), 3.f, ctlOwner >= 0 ? C_BG : C_WHITE);   // indice nero sulle manopole colorate: su quella bianca e gialla il bianco non si vedrebbe
  }

  char b[16];
  if (w.id == pv::P_SEQ_TEMPO) snprintf(b, sizeof b, "%.0f BPM", pv::mapParam(w.id, n));              // il tempo si legge direttamente in BPM
  else if (w.kind == K_KNOB) snprintf(b, sizeof b, "%.1f", n * 6.f);
  else snprintf(b, sizeof b, "%s", optionsFor(w.id)[idx]);
  if (compact) {
    text(w.cx, w.top + 46, b, pv_font_small, selected ? ringColor() : C_TEXT, AL_CENTER);
    if (w.id >= pv::P_SEQ_OCT0) drawStepName((w.id >= pv::P_SEQ_NOTE0) ? (int)(w.id - pv::P_SEQ_NOTE0) : (int)(w.id - pv::P_SEQ_OCT0));   // il nome della nota segue
  } else {
    text(w.cx, w.top + 84, w.label, pv_font_small, textC, AL_CENTER);
    text(w.cx, w.top + 100, b, pv_font_small, selected ? ringColor() : textC, AL_CENTER);
  }
  if (selected) drawStatus();
}

static void drawFrame(const Frame& f) {
  if (themeP5(curPage)) {                                     // PROPHET-5: riquadri bianchi arrotondati con il titolo al centro del bordo alto
    roundRect(f.x, f.y, f.w, f.h, 7, 1.5f, P5_WHITE);
    const int tw = textWidth(pv_font_small, f.title) + 12;
    fillRect(f.x + (f.w - tw) / 2, f.y - 7, tw, 14, C_BG);
    text(f.x + f.w / 2, f.y - 7, f.title, pv_font_small, P5_WHITE, AL_CENTER);
    return;
  }
  roundRect(f.x, f.y, f.w, f.h, 6, 1.6f, C_LINE);
  int tw = textWidth(pv_font_small, f.title) + 10;
  fillRect(f.x + 10, f.y - 8, tw, 16, C_BG);
  text(f.x + 15, f.y - 7, f.title, pv_font_small, C_TEXT);
}

static void drawReturnButton() {
  if (curPage >= 4) return;                                   // le pagine KEYS e MIDI PLAYER hanno il loro tasto EXIT
  const Rect& rr = (curPage == 2) ? R_RET2 : R_RET;
  fillRect(rr.x - 3, rr.y - 3, rr.w + 6, rr.h + 6, C_BG);
  drawButton(rr, "RETURN", C_KNOB, C_AMBER, C_AMBER, pv_font_big);
  if (shownSel == IT_RET) roundRect(rr.x - 2, rr.y - 2, rr.w + 4, rr.h + 4, 6, 2.6f, ringColor());
}

// ---- SEQUENCER ----
static bool seqShown = false, seqShown2 = false;                          // stato di start/stop disegnato sul pannello e nella pagina sequencer
static int ledStep = -2, ledLen = -1;                                     // step e lunghezza disegnati nella riga dei LED

static void seqToggle(uint32_t nowMs) { seq.toggle(nowMs); }
static void seqTick(uint32_t nowMs) { seq.tick(nowMs); pvplay::tick(nowMs); pvdst::tick(nowMs); }   // (anche la DRUM STATION, dopo il sequencer: con LINK ne segue i passi)   // da chiamare a ogni giro del ciclo di controllo (anche il lettore MIDI resta a tempo durante i ridisegni)
static bool seqFilter(uint8_t note, bool on) {                            // filtro dei tasti MIDI (trasposizione); le note che passano si vedono anche nella pagina KEYS
  const bool absorbed = seq.filterKey(note, on);
  if (!absorbed) pvkeys::midi(note, on);
  return absorbed;
}
static void keysTouch(int n, const int* xs, const int* ys, uint32_t nowMs) { pvkeys::touch(n, xs, ys, nowMs); pvdst::touch(n, xs, ys, nowMs); }   // tutte le dita sullo schermo (attive solo nelle pagine KEYS e DRUM STATION)
// I pad della DRUM STATION: fresh = rapporto nuovo del touch (n = dita vere, anche 0); senza rapporti nuovi per un po' le dita si considerano alzate
static void drumPads(bool fresh, int n, const int* xs, const int* ys, uint32_t nowMs) { pvdst::pads(fresh, n, xs, ys, nowMs); }

// Il tasto verde di START/STOP (pv_greenkey.h), uguale sul pannello e nella pagina sequencer. Mentre il sequencer gira e' "premuto" e il LED lampeggia a tempo:
// due passi acceso e due spento, cioe' un lampo per ogni semiminima.
static const int SEQKEY_Y0 = 7, SEQKEY_H0 = 59, SEQKEY_Y2 = 8, SEQKEY_H2 = 74;   // alto (dalla cima della sezione) e altezza, sul pannello e nella pagina sequencer. La larghezza viene dalle proporzioni del tasto
static int seqLedShown = -1;
static inline bool seqLedNow() { return seq.running() && ((seq.step() / 2) & 1) == 0; }
static void drawSeqKey(int cx, int y, int h) {
  const bool run = seq.running();
  pvkey::draw(cx, y, h, run, C_BG, run ? pvkey::G_STOP : pvkey::G_PLAY);   // triangolo di PLAY a riposo, quadrato di STOP in corso
  seqLedShown = seqLedNow() ? 1 : 0;
  pvkey::led(cx, y, h, run, seqLedShown != 0);
}

// sezione SEQUENCER sul pannello: start/stop (verde) e EDIT
static void drawSeqSection() {
  seqShown = seq.running();
  if (curPage != 0 || R_SEQBTN.w == 0) return;
  const int cx = R_SEQBTN.x + R_SEQBTN.w / 2, top = R_SEQBTN.y - 6;
  fillRect(R_SEQBTN.x - 2, top + 4, R_SEQBTN.w + 4, 116, C_BG);
  if (shownSel == IT_SEQ) roundRect(R_SEQBTN.x - 1, top + 5, R_SEQBTN.w + 2, 78, 6, 2.6f, ringColor());
  drawSeqKey(cx, top + SEQKEY_Y0, SEQKEY_H0);
  text(cx, top + 68, seq.running() ? "STOP" : "START", pv_font_small, shownSel == IT_SEQ ? ringColor() : C_TEXT, AL_CENTER);
  drawButton(R_EDIT, "EDIT", C_KNOB, C_KNOB2, C_TEXT);
  if (shownSel == IT_EDIT) roundRect(R_EDIT.x - 2, R_EDIT.y - 2, R_EDIT.w + 4, R_EDIT.h + 4, 6, 2.6f, ringColor());
}

// ---- pagina sequencer ----
static inline int stepCx(int col) { return SQ_X0 + col * SQ_W + SQ_W / 2; }

static void drawLed(int col) {
  const int cx = stepCx(col), cy = SQ_LED_Y;
  const bool lit = (col == seq.step()), active = (col < seq.length());
  fillRect(cx - 22, cy - 13, 44, 42, C_BG);                                  // LED e numero dello step (la riga delle ottave comincia piu' sotto)
  if (!active) {                                                            // fuori dalla lunghezza: spento e piccolo
    fillCircle((float)cx, (float)cy, 5.f, rgb(0x20, 0x20, 0x20));
    ringCircle((float)cx, (float)cy, 5.f, 1.f, rgb(0x46, 0x46, 0x46));
  } else if (lit) {                                                         // la nota che suona in questo momento
    ringCircle((float)cx, (float)cy, 12.f, 2.f, rgb(0x98, 0x22, 0x18));
    fillCircle((float)cx, (float)cy, 9.f, rgb(0xFF, 0x2C, 0x20));
    fillCircle((float)cx - 3.f, (float)cy - 3.f, 3.f, rgb(0xFF, 0xA8, 0x98));
  } else {                                                                  // dentro la sequenza, spento
    fillCircle((float)cx, (float)cy, 9.f, rgb(0x3A, 0x0A, 0x08));
    ringCircle((float)cx, (float)cy, 9.f, 1.4f, rgb(0x70, 0x14, 0x10));
  }
  char b[4];
  snprintf(b, sizeof b, "%d", col + 1);
  text(cx, SQ_NUM_Y, b, pv_font_small, lit ? C_AMBER : (active ? C_TEXT : C_LINE), AL_CENTER);
}

static void drawLeds() {
  ledStep = seq.step(); ledLen = seq.length();
  for (int c = 0; c < 16; ++c) { drawLed(c); drawStepName(c); }              // anche i nomi: cambia il colore dello step in corso e di quelli fuori lunghezza
}

// nome della nota dello step (per esempio "C#3")
static void stepNameText(int col, char* b, size_t sz) {
  const int oct = (int)(uiValue(pv::P_SEQ_OCT0 + col) * 5.f + 0.5f), note = (int)(uiValue(pv::P_SEQ_NOTE0 + col) * 11.f + 0.5f);
  if (oct == pvs::OCT_OFF) { snprintf(b, sz, "OFF"); return; }                                  // pausa: lo step non suona
  snprintf(b, sz, "%s%d", OPT_NOTE[note], (pvs::BASE_NOTE + 12 * (oct - 1) + note) / 12 - 1);
}

// la riga dei nomi, con il colore dello stato dello step (in corso / dentro la lunghezza / fuori)
static void drawStepName(int col) {
  if (col < 0 || col > 15) return;
  const bool lit = (col == seq.step()), active = (col < seq.length());
  char b[8];
  stepNameText(col, b, sizeof b);
  fillRect(stepCx(col) - 23, SQ_NAME_Y, 46, 24, C_BG);
  const bool rest = (uiValue(pv::P_SEQ_OCT0 + col) < 0.1f);                                     // pausa: nome spento (grigio) anche dentro la sequenza
  text(stepCx(col), SQ_NAME_Y, b, pv_font_big, lit ? C_AMBER : (active && !rest ? C_WHITE : C_LINE), AL_CENTER);
}

// start/stop della pagina sequencer (nella cornice TRANSPORT)
static void drawSeqTransport() {
  seqShown2 = seq.running();
  if (curPage != 2) return;
  const int cx = R_SEQ2BTN.x + R_SEQ2BTN.w / 2, top = SQ_CTL_TOP;
  fillRect(R_SEQ2BTN.x, top + 4, R_SEQ2BTN.w, 116, C_BG);
  if (shownSel == IT_SEQ2) roundRect(R_SEQ2BTN.x + 1, top + 5, R_SEQ2BTN.w - 2, 114, 6, 2.6f, ringColor());
  drawSeqKey(cx, top + SEQKEY_Y2, SEQKEY_H2);
  text(cx, top + 84, seq.running() ? "STOP" : "START", pv_font_small, C_TEXT, AL_CENTER);
  text(cx, top + 100, seq.running() ? "RUNNING" : "STOPPED", pv_font_small, shownSel == IT_SEQ2 ? ringColor() : C_TEXT, AL_CENTER);
}

static void drawSeqPage() {
  fillRect(0, 0, LW, LH, C_BG);
  for (int i = 0; i < nSeqFrames; ++i) drawFrame(seqFrames[i]);
  text(10, SQ_LED_Y - 7, "STEP", pv_font_small, C_LINE);
  text(10, SQ_OCT_TOP + 16, "OCT", pv_font_small, C_LINE);
  text(10, SQ_NOTE_TOP + 16, "NOTE", pv_font_small, C_LINE);
  text(10, SQ_NAME_Y + 4, "PITCH", pv_font_small, C_LINE);
  for (int i = 0; i < nWidgets; ++i) if (widgets[i].page == 2) drawWidget(i);
  drawLeds();
  drawSeqTransport();
  drawReturnButton();
  drawStatus();
}

static void drawFxPage() {
  fillRect(0, 0, LW, LH, C_BG);
  text(20, 16, "EFFECTS", pv_font_big, C_AMBER);
  text(130, 21, "REVERB  ECHO  FLANGER  CHORUS", pv_font_small, C_LINE);
  drawReturnButton();
  for (int c = 0; c < 4; ++c) drawFrame(fxFrames[c]);
  for (int i = 0; i < nWidgets; ++i) if (widgets[i].page == 1) drawWidget(i);
  drawStatus();
}

// ---- pagina METERS: VU meter stereo (a lancetta o a LED, si sceglie da SETTINGS) e i due volumi ----
static const Frame METER_FRAME = {296, 298, 208, 124, "VOLUME"};
static int meterStyle = pvmeter::STYLE_ANALOG;
static bool touchKnobs = false;                               // SETTINGS -> TOUCH KNOBS: le manopole si muovono anche trascinando il dito
static bool sysSavePending = false;                           // stile del meter o TOUCH KNOBS cambiati: lo sketch li salva quando c'e' silenzio (la scrittura in flash disturberebbe l'audio)
static uint32_t meterAt = 0;
static int meterBarW = 0;                                     // barra di avanzamento della pressione lunga sul meter
static void setMeterStyle(int s) { meterStyle = (s == pvmeter::STYLE_LED) ? pvmeter::STYLE_LED : pvmeter::STYLE_ANALOG; }
static void setTouchKnobs(bool on) { touchKnobs = on; }
static bool takeSysSave() { const bool r = sysSavePending; sysSavePending = false; return r; }
static void drawMeterPage() {
  fillRect(0, 0, LW, LH, C_BG);
  meterBarW = 0;
  text(20, 16, "METERS", pv_font_big, C_AMBER);
  text(130, 21, "SWIPE RIGHT = BACK   HOLD THE METER 2 S = ANALOG / LED", pv_font_small, C_LINE);
  drawReturnButton();
  pvmeter::drawPage(meterStyle);
  drawFrame(METER_FRAME);
  for (int i = 0; i < nWidgets; ++i) if (widgets[i].page == 3) drawWidget(i);
  drawStatus();
}

static void presetsDrawAll();

static void drawAll() {
  shownSel = sel; shownMode = selMode;                        // si ridisegna tutto: la selezione mostrata e' quella attuale
  if (wifiUi.state) { wifiDraw(); return; }                   // schermata di configurazione WiFi
  if (menuUi.state) { menuDraw(); return; }                   // menu SETTINGS
  if (presetsOpen) { presetsDrawAll(); return; }              // schermata dei preset
  if (curPage == 1) { drawFxPage(); return; }
  if (curPage == 2) { drawSeqPage(); return; }
  if (curPage == 3) { drawMeterPage(); return; }
  if (curPage == 4) { pvkeys::drawPage(); return; }
  if (curPage == 5) { pvplay::drawPage(); return; }
  if (curPage == 6) { pvdst::drawPage(); return; }
  fillRect(0, 0, LW, LH, C_BG);
  if (synthModel == 1) p5DrawWood();                          // PROPHET-5: le fiancate di legno ai due lati del pannello
  for (int i = 0; i < nFrames; ++i) drawFrame(frames[i]);
  p5Full = true;
  for (int i = 0; i < nWidgets; ++i) if (widgets[i].page == 0) drawWidget(i);
  p5Full = false;
  if (synthModel == 1) { p5DrawDecos(); p5DrawKeys(); }       // PROPHET-5: scritte di gruppo, PROGRAMMER e A440
  drawSeqSection();
  drawPresetBar();
  drawFxButton();
  drawStatus();
}

static void redrawChangedWidgets() {
  for (int i = 0; i < nWidgets; ++i) {
    if (widgets[i].page != curPage) continue;
    float n = uiValue(widgets[i].id);
    if (fabsf(n - widgets[i].lastDrawn) > 1e-4f) drawWidget(i);
  }
}

// cambia pagina (0 = pannello, 1 = effetti)
static void setPage(int page, bool toSelMode = false) {
  if (page == curPage) return;
  selPage[curPage] = sel;
  if (curPage == 4) pvkeys::leave();                          // le note tenute si spengono
  if (page == 4) pvkeys::enter();
  if (curPage == 5) pvplay::leave();                          // il brano continua a suonare
  if (page == 5) pvplay::enter();
  if (curPage == 6) pvdst::leave();                           // la batteria continua a suonare
  if (page == 6) pvdst::enter();
  curPage = page;
  sel = selPage[curPage];
  selMode = toSelMode;                                        // aperta col tocco: REG; aperta con l'encoder: SEL, per muoversi subito
  drawAll();
}

// cambia modo diagnostico (toccando il titolo)
// aggiornato dallo sketch con il numero di transizioni grezze dell'encoder
static void setDiagRaw(uint32_t raw) { if (raw != diagRaw) { diagRaw = raw; diagDirty = true; } }
static void setDiagClicks(uint32_t clk) { if (clk != diagClk) { diagClk = clk; diagDirty = true; } }
static void setDiagDrops(uint32_t n) { if (n != diagDrop) { diagDrop = n; diagDirty = true; } }

static void setDiag(int m) {
  const bool wasPaused = (diagMode == 1);
  diagMode = m;
  diagTouch = 0; diagEnc = 0; diagRawBase = diagRaw; diagClkBase = diagClk; diagDropBase = diagDrop;   // ogni prova riparte da zero
  drawDiagLabel();
  if (m == 1) { flush(); pvg::setPaused(true); }              // l'etichetta arriva sullo schermo, poi lo si congela
  else if (wasPaused) { pvg::setPaused(false); flushAll(); }
}

// ---- elementi selezionabili della pagina, nell'ordine in cui l'encoder li percorre in SEL ----
static int itemList(int page, int* out) {
  int n = 0;
  for (int i = 0; i < nWidgets; ++i) {
    if (widgets[i].page != page) continue;
    if (page == 0 && widgets[i].id == pv::P_LFO_WAVE) { out[n++] = IT_SEQ; out[n++] = IT_EDIT; }   // SEQUENCER e' il primo della fila centrale, a sinistra di LFO
    out[n++] = i;
  }
  if (page == 0) { out[n++] = IT_FX; out[n++] = IT_PRESET; out[n++] = IT_SAVE; }   // poi la fila in basso, nell'ordine dello schermo
  else if (page == 2) { out[n++] = IT_SEQ2; out[n++] = IT_RET; }                  // dopo i controlli: start/stop e RETURN
  else out[n++] = IT_RET;
  return n;
}

static void redrawItem(int it) {
  if (it < 1000) drawWidget(it);
  else if (it == IT_SEQ || it == IT_EDIT) drawSeqSection();
  else if (it == IT_SEQ2) drawSeqTransport();
  else if (it == IT_PRESET || it == IT_SAVE) drawPresetBar();
  else if (it == IT_FX) drawFxButton();
  else if (it == IT_RET) drawReturnButton();
}

// La selezione e il modo si aggiornano subito nella logica; lo schermo li raggiunge al prossimo poll() (ogni 30 ms).
// Se si gira l'encoder velocemente si ridisegnano solo il punto di partenza e quello di arrivo, non ogni passo intermedio.
static void setSel(int it) { sel = it; }
static void setSelMode(bool m) { selMode = m; }

// ridisegna i due elementi coinvolti e la riga di stato, se la selezione o il modo sono cambiati
static void syncSelection() {
  if (shownSel == sel && shownMode == selMode) return;
  const int old = shownSel;
  shownSel = sel;
  shownMode = selMode;
  if (old != sel && old != -1) redrawItem(old);
  redrawItem(sel);
  drawStatus();
}

// ======================= PRESET =======================
static void setCurName(const char* n) {
  strncpy(curName, n, pvp::NAME_LEN);
  curName[pvp::NAME_LEN] = 0;
}

static bool loadSlot(int slot) {
  pvp::Preset p;
  if (!store || !store->read(slot, p)) return false;
  slewCancel();                                               // niente scorrimenti in sospeso che sovrascrivano il preset
  pvp::apply(*eng, p);
  loaded = p;
  loadedValid = true;
  curSlot = slot;
  setCurName(p.name);
  redrawChangedWidgets();
  drawPresetBar();
  return true;
}

// prossimo slot che contiene un preset valido, in senso dir (+1/-1), con giro; 0 se non ce ne sono
static int nextExisting(int from, int dir) {
  pvp::Preset tmp;
  for (int k = 1; k <= pvp::MAX_SLOTS; ++k) {
    int s = ((from - 1 + dir * k) % pvp::MAX_SLOTS + pvp::MAX_SLOTS) % pvp::MAX_SLOTS + 1;
    if (store && store->read(s, tmp)) return s;
  }
  return 0;
}

static void presetStep(int dir) {
  int s = nextExisting(curSlot, dir);
  if (s) loadSlot(s);
}

// ======================= SCHERMATA CON TUTTI I PRESET =======================
// Si apre tenendo premuto 2 secondi il nome del preset sul pannello (dito, o pulsante dell'encoder con PRESET selezionato). A pagine, 32 preset l'una.
// Il tocco carica il preset e la schermata resta aperta, per provarne altri; si esce con RETURN. Le frecce del pannello non c'entrano e restano come sono.
// I nomi si rileggono dalla flash a ogni cambio di pagina: si tengono in memoria solo quelli della pagina a schermo, e non possono essere vecchi.
static const int PL_COLS = 4, PL_ROWS = 8, PL_N = PL_COLS * PL_ROWS, PL_X = 11, PL_Y = 42, PL_W = 192, PL_H = 44, PL_GAP = 3;
static const int PL_PAGES = (pvp::MAX_SLOTS + PL_N - 1) / PL_N;
static const int PL_PREV = 100, PL_NEXT = 101, PL_RET = 102;  // i tasti in basso; 0..PL_N-1 sono le caselle
static const Rect R_PLPREV = {11, 424, 120, 50}, R_PLNEXT = {271, 424, 120, 50}, R_PLRET = {657, 424, 131, 50};
static const uint32_t PRESET_HOLD_MS = 2000, PRESET_BAR_MS = 250;
struct PresetsUi {
  int page = -1, cursor = 1, shownSlot = 1, press = -1, x0 = 0, y0 = 0;   // page: la pagina dei nomi in memoria; cursor: la casella dell'encoder
  bool waitLift = false, swallow = false;                     // waitLift: il dito che ha aperto la schermata non deve caricare niente; swallow: lo stesso per il pulsante dell'encoder
  uint32_t seenAt = 0, valid = 0;                             // valid: un bit per casella, 0 = slot vuoto
  char names[PL_N][pvp::NAME_LEN + 1];
};
static PresetsUi pl;
static inline int plPageOf(int slot) { return (slot - 1) / PL_N; }
static inline int plFirst(int page) { return page * PL_N + 1; }
static inline Rect plCell(int i) { const Rect r = {PL_X + (i % PL_COLS) * (PL_W + PL_GAP), PL_Y + (i / PL_COLS) * (PL_H + PL_GAP), PL_W, PL_H}; return r; }

static void presetsRead(int page) {
  pl.page = page; pl.valid = 0;
  for (int i = 0; i < PL_N; ++i) {
    pl.names[i][0] = 0;
    const int slot = plFirst(page) + i;
    pvp::Preset p;
    if (slot <= pvp::MAX_SLOTS && store && store->read(slot, p)) { pl.valid |= (uint32_t)1 << i; strncpy(pl.names[i], p.name, pvp::NAME_LEN); pl.names[i][pvp::NAME_LEN] = 0; }
    idle();                                                   // leggere una pagina non deve fermare sequencer e MIDI
  }
}
static void presetsDrawCell(int slot) {
  if (slot < 1 || slot > pvp::MAX_SLOTS || plPageOf(slot) != pl.page) return;
  const int i = slot - plFirst(pl.page);
  const Rect r = plCell(i);
  const bool cur = slot == curSlot, ok = (pl.valid >> i) & 1;
  fillRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, C_BG);
  drawButton(r, "", cur ? C_AMBER : C_KNOB, cur ? C_AMBER : C_KNOB2, C_TEXT);
  char n[4]; snprintf(n, sizeof n, "%02d", slot);
  text(r.x + 6, r.y + (r.h - pv_font_small.h) / 2, n, pv_font_small, cur ? C_BG : C_LINE);
  text(r.x + 28, r.y + (r.h - pv_font_big.h) / 2, ok ? pl.names[i] : "<EMPTY>", pv_font_big, cur ? C_BG : (ok ? C_TEXT : C_LINE));
  if (slot == pl.cursor) roundRect(r.x, r.y, r.w, r.h, 5, 2.6f, C_WHITE);
}
static void presetsDrawAll() {
  const int page = plPageOf(pl.cursor);
  if (page != pl.page) presetsRead(page);
  pl.shownSlot = curSlot;
  fillRect(0, 0, LW, LH, C_BG);
  text(PL_X, 11, "PRESETS", pv_font_big, C_AMBER);
  text(788, 15, tr("ENCODER = MOVE    PUSH = LOAD    HOLD = RETURN", "ENCODER = SCORRI    PREMI = CARICA    TIENI = ESCI"), pv_font_small, C_LINE, AL_RIGHT);
  for (int i = 0; i < PL_N; ++i) presetsDrawCell(plFirst(page) + i);
  drawButton(R_PLPREV, "<", C_KNOB, C_KNOB2, C_TEXT, pv_font_big);
  char b[24]; snprintf(b, sizeof b, tr("PAGE %d/%d", "PAGINA %d/%d"), page + 1, PL_PAGES);
  text((R_PLPREV.x + R_PLPREV.w + R_PLNEXT.x) / 2, R_PLPREV.y + (R_PLPREV.h - pv_font_small.h) / 2, b, pv_font_small, C_TEXT, AL_CENTER);
  drawButton(R_PLNEXT, ">", C_KNOB, C_KNOB2, C_TEXT, pv_font_big);
  drawButton(R_PLRET, tr("RETURN", "INDIETRO"), C_KNOB, C_AMBER, C_AMBER, pv_font_big);
}
static void presetsOpenNow(uint32_t nowMs, bool buttonHeld) {
  if (!store || !store->available()) return;
  presetsOpen = true;
  pl.cursor = (curSlot >= 1 && curSlot <= pvp::MAX_SLOTS) ? curSlot : 1;
  pl.page = -1; pl.press = -1; pl.waitLift = true; pl.swallow = buttonHeld; pl.seenAt = nowMs;
  presetsDrawAll();
}
static void presetsClose() { presetsOpen = false; drawAll(); }
// Il preset corrente puo' cambiare anche dal MIDI o dalla pagina web
static void presetsSync() {
  if (curSlot == pl.shownSlot) return;
  const int old = pl.shownSlot;
  pl.shownSlot = curSlot;
  presetsDrawCell(old);
  presetsDrawCell(curSlot);
}
static void presetsSetCursor(int slot) {
  const int old = pl.cursor;
  pl.cursor = slot;
  if (plPageOf(slot) != pl.page) { presetsDrawAll(); return; }
  presetsDrawCell(old);
  presetsDrawCell(slot);
}
static void presetsMove(int d) { presetsSetCursor(((pl.cursor - 1 + d) % pvp::MAX_SLOTS + pvp::MAX_SLOTS) % pvp::MAX_SLOTS + 1); }
static void presetsPage(int d) { presetsSetCursor(plFirst(((plPageOf(pl.cursor) + d) % PL_PAGES + PL_PAGES) % PL_PAGES)); }
static void presetsLoadCursor() {
  if (plPageOf(pl.cursor) != pl.page || !((pl.valid >> (pl.cursor - plFirst(pl.page))) & 1)) return;   // slot vuoto: non c'e' niente da caricare
  if (loadSlot(pl.cursor)) presetsSync();
}

// All'avvio: crea il preset 1 "INIT" se manca, ripristina l'ultimo suono e lo slot in cui si era
// useLast = false: avvio pulito, il suono parte dai valori predefiniti e l'ultimo stato salvato in flash viene ignorato
// (i preset salvati restano intatti)
static void presetStartup(bool useLast = true) {
  curSlot = 1; curName[0] = 0; loadedValid = false;
  if (!store || !store->available()) { setCurName("NO STORAGE"); return; }
  pvp::Preset p;
  if (!store->read(1, p)) { pvp::defaults(p, "INIT"); store->write(1, p); }
  pvp::Preset last;
  int slot = 1;
  if (useLast && store->readLast(last, slot)) {
    pvp::apply(*eng, last, true);           // l'ultimo stato include anche i volumi OUT e SPK
    curSlot = (slot >= 1 && slot <= pvp::MAX_SLOTS) ? slot : 1;
  }
  if (store->read(curSlot, p)) { loaded = p; loadedValid = true; setCurName(p.name); }
}

static inline int slot() { return curSlot; }
static inline void captureCurrent(pvp::Preset& p) { pvp::capture(*eng, p); strncpy(p.name, curName, pvp::NAME_LEN); p.name[pvp::NAME_LEN] = 0; }

// ======================= FINESTRA DI SALVATAGGIO =======================
// Schermo intero: slot (< >), nome con tastiera a video (max 16 caratteri), CANCEL / SAVE.
enum { KC_NONE = 0, KC_DEL = 1, KC_CANCEL = 2, KC_SAVE = 3, KC_PREV = 4, KC_NEXT = 5 };
static const char* const KROW[4] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM-._"};
static const int DK_X0 = 23, DK_Y0 = 164, DK_W = 70, DK_H = 48, DK_PX = 76, DK_PY = 54;
static const Rect R_DSPACE = {23, 384, 330, 48}, R_DCANCEL = {359, 384, 200, 48}, R_DSAVE = {565, 384, 212, 48},
                  R_DPREV = {20, 54, 56, 40}, R_DNEXT = {226, 54, 56, 40}, R_DNAME = {20, 104, 360, 44};

static bool dlgKeyRect(int code, Rect& r) {
  if (code == ' ') { r = R_DSPACE; return true; }
  if (code == KC_CANCEL) { r = R_DCANCEL; return true; }
  if (code == KC_SAVE) { r = R_DSAVE; return true; }
  if (code == KC_PREV) { r = R_DPREV; return true; }
  if (code == KC_NEXT) { r = R_DNEXT; return true; }
  for (int row = 0; row < 4; ++row) {
    int n = (int)strlen(KROW[row]) + (row == 2 ? 1 : 0);
    for (int c = 0; c < n; ++c) {
      int ch = (row == 2 && c == 9) ? (int)KC_DEL : (int)KROW[row][c];
      if (ch == code) { r = {DK_X0 + c * DK_PX, DK_Y0 + row * DK_PY, DK_W, DK_H}; return true; }
    }
  }
  return false;
}

static int dlgKeyAt(int x, int y) {
  if (inRect(R_DSPACE, x, y)) return ' ';
  if (inRect(R_DCANCEL, x, y)) return KC_CANCEL;
  if (inRect(R_DSAVE, x, y)) return KC_SAVE;
  if (inRect(R_DPREV, x, y)) return KC_PREV;
  if (inRect(R_DNEXT, x, y)) return KC_NEXT;
  if (y < DK_Y0 || x < DK_X0) return KC_NONE;
  int row = (y - DK_Y0) / DK_PY, col = (x - DK_X0) / DK_PX;
  if (row > 3 || col > 9) return KC_NONE;
  if ((y - DK_Y0) % DK_PY >= DK_H || (x - DK_X0) % DK_PX >= DK_W) return KC_NONE;
  return (row == 2 && col == 9) ? (int)KC_DEL : (int)KROW[row][col];
}

static void dlgDrawKey(int code, bool pressed) {
  Rect r;
  if (!dlgKeyRect(code, r)) return;
  char one[2] = {0, 0};
  const char* lab;
  if (code == KC_DEL) lab = "DEL";
  else if (code == ' ') lab = "SPACE";
  else if (code == KC_CANCEL) lab = "CANCEL";
  else if (code == KC_SAVE) lab = "SAVE";
  else if (code == KC_PREV) lab = "<";
  else if (code == KC_NEXT) lab = ">";
  else { one[0] = (char)code; lab = one; }
  bool amber = (code == KC_SAVE);
  drawButton(r, lab, pressed ? C_KEYDN : C_KNOB, amber ? C_AMBER : C_KNOB2, pressed ? C_BG : (amber ? C_AMBER : C_TEXT), pv_font_big);
}

static void dlgDrawSlot() {
  fillRect(0, 48, LW, 52, C_BG);
  dlgDrawKey(KC_PREV, false);
  char b[24];
  snprintf(b, sizeof b, "SLOT %02d", dlg.slot);
  text(151, 62, b, pv_font_big, C_TEXT, AL_CENTER);
  dlgDrawKey(KC_NEXT, false);
  pvp::Preset p;
  if (store && store->read(dlg.slot, p)) {
    char h[48];
    snprintf(h, sizeof h, "OVERWRITES: %s", p.name);
    text(300, 66, h, pv_font_small, C_AMBER);
  } else {
    text(300, 66, "EMPTY SLOT", pv_font_small, C_LINE);
  }
}

static void dlgDrawName() {
  fillRect(R_DNAME.x - 3, R_DNAME.y - 3, 700, R_DNAME.h + 6, C_BG);
  roundRect(R_DNAME.x, R_DNAME.y, R_DNAME.w, R_DNAME.h, 6, 1.8f, C_AMBER);
  char b[24];
  snprintf(b, sizeof b, "%s_", dlg.name);
  text(R_DNAME.x + 12, R_DNAME.y + (R_DNAME.h - pv_font_big.h) / 2, b, pv_font_big, C_TEXT);
  if (dlg.failed) text(R_DNAME.x + R_DNAME.w + 16, R_DNAME.y + 15, "SAVE FAILED", pv_font_small, C_RED);
  else text(R_DNAME.x + R_DNAME.w + 16, R_DNAME.y + 15, "NAME (16 MAX)", pv_font_small, C_LINE);
}

static void dlgDrawAll() {
  fillRect(0, 0, LW, LH, C_BG);
  text(20, 14, "SAVE PRESET", pv_font_big, C_AMBER);
  dlgDrawSlot();
  dlgDrawName();
  for (int row = 0; row < 4; ++row) {
    int n = (int)strlen(KROW[row]) + (row == 2 ? 1 : 0);
    for (int c = 0; c < n; ++c) dlgDrawKey((row == 2 && c == 9) ? (int)KC_DEL : (int)KROW[row][c], false);
  }
  dlgDrawKey(' ', false); dlgDrawKey(KC_CANCEL, false); dlgDrawKey(KC_SAVE, false);
  text(23, 446, "ENCODER = SLOT    PUSH = SAVE    HOLD = CANCEL", pv_font_small, C_LINE);
}

static void dlgPrefill() {
  pvp::Preset p;
  if (store && store->read(dlg.slot, p)) {
    strncpy(dlg.name, p.name, pvp::NAME_LEN);
    dlg.name[pvp::NAME_LEN] = 0;
    dlg.len = (int)strlen(dlg.name);
  }
}

static void saveLight(bool on, uint32_t nowMs) {
  if (saveLit == on) return;
  saveLit = on;
  if (on) saveLitAt = nowMs;
  if (curPage == 0 && !dlg.active && !overlayActive()) drawSaveKey();
}

static void dlgOpen() {
  saveLit = false; saveOpenAt = 0;                            // al ritorno sul pannello il tasto e' di nuovo a riposo, con il LED spento
  dlg.active = true; dlg.failed = false; dlg.down = KC_NONE;
  dlg.slot = curSlot;
  strncpy(dlg.name, curName[0] ? curName : "NEW SOUND", pvp::NAME_LEN);
  dlg.name[pvp::NAME_LEN] = 0;
  dlg.len = (int)strlen(dlg.name);
  dlgDrawAll();
}

static void saveOpen(uint32_t nowMs) {                        // il lampo e' gia' durato abbastanza: si apre subito; altrimenti ci pensa poll() (senza fermare il task: qui gira anche il sequencer)
  if (!saveLit || nowMs - saveLitAt >= SAVE_LED_MS) dlgOpen();
  else saveOpenAt = saveLitAt + SAVE_LED_MS;
}

static void dlgClose() {
  dlg.active = false;
  drawAll();
}

static void dlgSave() {
  while (dlg.len > 0 && dlg.name[dlg.len - 1] == ' ') dlg.name[--dlg.len] = 0;
  if (dlg.len == 0) { strcpy(dlg.name, "UNTITLED"); dlg.len = 8; }
  slewFinish();                                               // si salva il valore voluto, non quello ancora in corsa
  pvp::Preset p;
  pvp::capture(*eng, p);
  strncpy(p.name, dlg.name, pvp::NAME_LEN);
  p.name[pvp::NAME_LEN] = 0;
  if (store && store->available() && store->write(dlg.slot, p)) {
    curSlot = dlg.slot;
    loaded = p;
    loadedValid = true;
    setCurName(p.name);
    dlgClose();
  } else {
    dlg.failed = true;
    dlgDrawName();
  }
}

static void dlgSlotStep(int d) {
  dlg.slot = ((dlg.slot - 1 + d) % pvp::MAX_SLOTS + pvp::MAX_SLOTS) % pvp::MAX_SLOTS + 1;
  dlg.failed = false;
  dlgPrefill();
  dlgDrawSlot();
  dlgDrawName();
}

static void dlgAction(int code) {
  switch (code) {
    case KC_CANCEL: dlgClose(); break;
    case KC_SAVE: dlgSave(); break;
    case KC_PREV: dlgSlotStep(-1); break;
    case KC_NEXT: dlgSlotStep(+1); break;
    case KC_DEL: if (dlg.len > 0) { dlg.name[--dlg.len] = 0; dlg.failed = false; dlgDrawName(); } break;
    default:
      if (code >= ' ' && dlg.len < pvp::NAME_LEN) { dlg.name[dlg.len++] = (char)code; dlg.name[dlg.len] = 0; dlg.failed = false; dlgDrawName(); }
      break;
  }
}

// MIDI Program Change 0..127 -> slot 1..99
static void presetProgram(int prog) {
  int slot = prog + 1;
  if (slot < 1 || slot > pvp::MAX_SLOTS || dlg.active || !store || !store->available()) return;
  if (loadSlot(slot)) { flush(); return; }
  // slot vuoto: lo si seleziona senza cambiare il suono, cosi' sulla barra si legge "<EMPTY>" (e un SAVE lo riempie)
  curSlot = slot; curName[0] = 0; loadedValid = false;
  drawPresetBar();
  flush();
}

// ---- comandi dalla rete (pagina web): si eseguono nel ciclo di controllo, come se arrivassero dal MIDI o dall'encoder ----
// Se sulla scheda e' aperta la finestra di salvataggio non si fa niente (restituiscono false): non si cambia il suono sotto le dita di chi la usa.
static bool remoteLoad(int slot) {
  if (dlg.active || !store || !store->available() || slot < 1 || slot > pvp::MAX_SLOTS) return false;
  presetProgram(slot - 1);
  return true;
}
static bool remoteSave(int slot, const char* name) {
  if (dlg.active || !store || !store->available() || slot < 1 || slot > pvp::MAX_SLOTS) return false;
  char nm[pvp::NAME_LEN + 1];
  size_t k = 0;
  for (; name && *name && k < pvp::NAME_LEN; ++name) if ((unsigned char)*name >= 32 && (unsigned char)*name < 127) nm[k++] = *name;
  while (k > 0 && nm[k - 1] == ' ') --k;
  nm[k] = 0;
  if (k == 0) strcpy(nm, "UNTITLED");
  slewFinish();                                               // si salva il valore voluto, non quello ancora in corsa
  pvp::Preset p;
  pvp::capture(*eng, p);
  strncpy(p.name, nm, pvp::NAME_LEN);
  p.name[pvp::NAME_LEN] = 0;
  if (!store->write(slot, p)) return false;
  curSlot = slot;
  loaded = p;
  loadedValid = true;
  setCurName(p.name);
  drawPresetBar();
  if (presetsOpen) { pl.page = -1; presetsDrawAll(); }        // la schermata dei preset e' aperta: un nome e' cambiato
  flush();
  return true;
}

// MIDI: preset successivo / precedente tra quelli salvati (gli slot vuoti si saltano)
static void presetStepMidi(int dir) {
  if (dlg.active) return;
  presetStep(dir);
  flush();
}

// ======================= BEGIN / SELEZIONE / ENCODER =======================
// ======================= PROPHET-5: costruzione del pannello =======================
struct P5Slot { int cell, below, above; };
// Centri dei controlli tra x0 e x1: tra due vicini almeno la cella, e se hanno scritte sulla stessa riga quanto basta perche' non si tocchino; lo spazio che avanza si divide in parti uguali
static void p5Spread(const P5Slot* s, int n, int x0, int x1, int* cx, int* cw) {
  int d[24], span = 0;
  auto hw = [&](int i) { int m = s[i].cell == 32 ? 36 : s[i].cell; if (s[i].below > m) m = s[i].below; if (s[i].above > m) m = s[i].above; return m / 2; };   // (manopola: anche la scala)
  for (int i = 0; i + 1 < n; ++i) {
    int dd = (s[i].cell + s[i + 1].cell) / 2 + 2;
    if (s[i].cell != s[i + 1].cell && dd < 29) dd = 29;                // manopola accanto a un tasto: la scala non tocca il tasto
    if (s[i].below && s[i + 1].below && (s[i].below + s[i + 1].below) / 2 + 4 > dd) dd = (s[i].below + s[i + 1].below) / 2 + 4;
    if (s[i].above && s[i + 1].above && (s[i].above + s[i + 1].above) / 2 + 4 > dd) dd = (s[i].above + s[i + 1].above) / 2 + 4;
    d[i] = dd; span += dd;
  }
  const int m0 = hw(0), m1 = hw(n - 1);
  int extra = (x1 - x0) - (m0 + span + m1);
  if (extra < 0) extra = 0;
  const float per = (float)extra / (float)(n + 1);
  float x = (float)(x0 + m0) + per;
  cx[0] = (int)(x + 0.5f);
  for (int i = 0; i + 1 < n; ++i) { x += (float)d[i] + per; cx[i + 1] = (int)(x + 0.5f); }
  for (int i = 0; i < n; ++i) {                                     // cella: fino a meta' strada dai vicini (per il tocco e l'anello di selezione)
    int l = i > 0 ? (cx[i] - cx[i - 1]) : 2 * (cx[i] - x0), r = i + 1 < n ? (cx[i + 1] - cx[i]) : 2 * (x1 - cx[i]);
    cw[i] = l < r ? l : r;
    if (cw[i] < s[i].cell) cw[i] = s[i].cell;
  }
}
static P5Slot p5SlotOf(const P5Item& it) {
  P5Slot s;
  const bool btn = it.kind == P5_BTN_I;
  s.cell = btn ? 22 : 32;
  s.below = (!btn || (!it.above && !it.glyph)) ? p5LineW(it.label) : 0;
  s.above = it.above ? p5LineW(it.label) : (it.glyph ? 16 : (it.mode == P5M_KBD ? 25 : 0));
  return s;
}
// Una sezione: i controlli tra x0 e x1 nella fila che comincia a top, con la cornice e il titolo se frame. Restituisce l'indice del primo controllo
static int p5Section(const char* title, int x0, int x1, int top, const P5Item* it, int n, bool frame) {
  P5Slot s[12]; int cx[12], cw[12];
  for (int i = 0; i < n; ++i) s[i] = p5SlotOf(it[i]);
  p5Spread(s, n, x0 + 4, x1 - 4, cx, cw);
  if (frame) frames[nFrames++] = {x0, top + 6, x1 - x0, P5_ROW_H - 10, title};
  const int first = nWidgets;
  for (int i = 0; i < n; ++i) {
    Widget& wd = widgets[nWidgets++];
    wd.id = it[i].id;
    const pv::ParamDef& d = pv::PARAMS[wd.id];
    wd.p5btn = it[i].kind == P5_BTN_I ? 1 : 0;
    wd.kind = wd.p5btn ? K_SWITCH : ((d.curve == pv::C_STEP) ? (d.steps == 2 ? K_SWITCH : K_SELECT) : K_KNOB);
    wd.cx = (int16_t)cx[i]; wd.top = (int16_t)top; wd.cw = (int16_t)cw[i];
    wd.label = it[i].label; wd.sec = title;
    wd.page = 0; wd.style = 2; wd.lastDrawn = -1.f;
    wd.glyph = it[i].glyph; wd.btnMode = it[i].mode; wd.above = it[i].above;
  }
  return first;
}
static void p5Group(int wa, int wb, const char* t, int top) {
  if (nP5Deco >= 12) return;
  p5Deco[nP5Deco++] = {(int16_t)(widgets[wa].cx - widgets[wa].cw / 2 + 3), (int16_t)(widgets[wb].cx + widgets[wb].cw / 2 - 3), (int16_t)(top + P5_GY), t};
}
static void buildP5() {
  nP5Deco = 0;
  int w;
  // fila in alto
  w = p5Section("POLY-MOD", 10, 178, P5_RA, P5_POLY, 5, true);         p5Group(w, w + 1, "SOURCE AMOUNT", P5_RA);
  w = p5Section("OSCILLATOR A", 182, 334, P5_RA, P5_OSCA, 5, true);    p5Group(w + 1, w + 2, "SHAPE", P5_RA);
  p5Section("MIXER", 338, 450, P5_RA, P5_MIX, 3, true);
  frames[nFrames++] = {454, P5_RA + 6, 180, P5_RB + P5_ROW_H - 4 - (P5_RA + 6), "FILTER"};   // il filtro occupa due file, come sull'originale
  p5Section("FILTER", 454, 634, P5_RA, P5_FILT1, 4, false);
  p5Section("MASTER TUNE", 638, 724, P5_RA, P5_TUNE, 1, false);
  p5Keys[PK_START] = {(int16_t)758, (int16_t)P5_RA};
  p5Keys[PK_EDIT] = {(int16_t)758, (int16_t)P5_RA};                     // sotto START/STOP
  // fila centrale
  w = p5Section("LFO", 10, 178, P5_RB, P5_LFO, 5, true);               p5Group(w + 2, w + 4, "SHAPE", P5_RB);
  w = p5Section("OSCILLATOR B", 182, 450, P5_RB, P5_OSCB, 8, true);    p5Group(w + 2, w + 4, "SHAPE", P5_RB);
  p5Section("FILTER", 454, 634, P5_RB, P5_FILT2, 4, false);
  p5Section("AMPLIFIER", 638, 790, P5_RB, P5_AMP, 4, true);
  // fila in basso
  w = p5Section("WHEEL-MOD", 10, 178, P5_RC, P5_WHEEL, 6, true);       p5Group(w + 1, w + 5, "DESTINATION", P5_RC);
  // fila in basso stretta: GLIDE, PROGRAMMER e VOLUME (RELEASE, OUT, SPK) sono larghi quanto basta perche' nulla si tocchi
  p5Section("GLIDE", 180, 252, P5_RC, P5_GLIDE, 2, false);
  {                                                                     // PROGRAMMER: tasti e display (non sono parametri)
    frames[nFrames++] = {256, P5_RC + 6, 424, P5_ROW_H - 10, "PROGRAMMER"};
    P5Slot s[PK_START]; int cx[PK_START], cw[PK_START];
    for (int k = 0; k < PK_START; ++k) {
      s[k].cell = k == PK_DISPLAY ? P5_DISP_W : 22;
      s[k].below = p5LineW(PK_LABEL[k]);
      s[k].above = (k == PK_DEC || k == PK_INC) ? 25 : 0;
    }
    p5Spread(s, PK_START, 260, 676, cx, cw);
    for (int k = 0; k < PK_START; ++k) p5Keys[k] = {(int16_t)cx[k], (int16_t)P5_RC};
    if (nP5Deco < 12) p5Deco[nP5Deco++] = {(int16_t)(cx[PK_P1] - 12), (int16_t)(cx[PK_P8] + 12), (int16_t)(P5_RC + P5_GY), "PROGRAM SELECT"};
  }
  p5Section("VOLUME", 684, 790, P5_RC, P5_VOL, 3, false);
  R_SEQBTN = {0, 0, 0, 0}; R_EDIT = {0, 0, 0, 0};                      // niente sezione SEQUENCER sul pannello del Prophet-5 (resta la pagina KEYS)
  for (int k = 0; k < PK_N; ++k) p5KeySig[k] = -1;
}

// Costruisce i controlli di tutte le pagine; il pannello principale dipende dal modello di synth (SETTINGS -> SYNTH MODEL). Si puo' rifare in qualsiasi momento
static void buildLayout() {
  nWidgets = 0; nFrames = 0;
  memset(widgets, 0, sizeof widgets);                         // i campi del PROPHET-5 (simbolo, tasto) partono da zero anche per le altre pagine
  if (synthModel == 1) buildP5();                             // PROPHET-5: il suo pannello (poi le altre pagine come sempre)
  else {
    // Le tre file finiscono allineate a destra (x = 794). Celle: 56 px in alto (13 controlli), 60 al centro a sinistra (LFO, FILTER, FILTER MOD) e 53 per FILTER ENVELOPE,
    // 62 in basso a sinistra (le manopole non crescono oltre 21 px di raggio: lo spazio in piu' resta tra le sezioni).
    // FILTER ENVELOPE e AMP ENVELOPE hanno la stessa x e la stessa larghezza, uno sopra l'altro.
    const int xEnv = 794 - (4 * 53 + 2 * PADX);
    addRow(ROW1, 4, ROW_TOP[0], 56);
    frames[nFrames++] = {MARGIN, ROW_TOP[1], SEQ_W, SEC_H, "SEQUENCER"};                // la fila centrale parte dalla sezione SEQUENCER
    R_SEQBTN = {MARGIN + 4, ROW_TOP[1] + 6, SEQ_W - 8, 78};                              // start/stop
    R_EDIT = {MARGIN + 10, ROW_TOP[1] + 90, SEQ_W - 20, 26};                             // EDIT
    addRowFit(ROW2A, 3, ROW_TOP[1], 60, MARGIN + SEQ_W + GAP, xEnv - GAP);       // LFO, FILTER e FILTER MOD: celle da 60 px (7 controlli)
    addRow(ROW2B, 1, ROW_TOP[1], 53, xEnv);
    addRowFit(ROW3A, 3, ROW_TOP[2], 62, MARGIN, xEnv - GAP);
    addRow(ROW3B, 1, ROW_TOP[2], 53, xEnv);
  }
  const int firstFx = nWidgets;
  addFxPage();
  const int firstSeq = nWidgets;
  addSeqPage();
  const int firstMeter = nWidgets;
  {                                                           // pagina METERS: gli stessi due parametri del pannello (la manopola li mostra ovunque uguali)
    static const Item MK[2] = {{pv::P_VOLUME, "OUT"}, {pv::P_SPK_VOLUME, "SPK"}};
    for (int k = 0; k < 2; ++k) {
      Widget& w = widgets[nWidgets++];
      w.id = MK[k].id; w.page = 3; w.style = 0; w.kind = K_KNOB;
      w.cx = (int16_t)(METER_FRAME.x + 52 + k * 104); w.top = (int16_t)METER_FRAME.y; w.cw = 96;
      w.label = MK[k].label; w.sec = METER_FRAME.title; w.lastDrawn = -1.f;
    }
  }
  curPage = 0;
  sel = 0;
  for (int i = 0; i < nWidgets; ++i) if (widgets[i].id == pv::P_CUTOFF) sel = i;
  shownSel = -1;
  selPage[0] = sel;
  selPage[1] = firstFx;                                       // nella pagina effetti parte dal primo controllo (ON del riverbero)
  selPage[2] = firstSeq;                                      // nella pagina sequencer parte dall'ottava del primo step
  selPage[3] = firstMeter;
  selPage[4] = IT_RET;                                        // la pagina KEYS non ha manopole
  selPage[5] = IT_RET;                                        // neanche la pagina MIDI PLAYER
  selPage[6] = IT_RET;                                        // ne' la DRUM STATION
}

// Cambia il modello di synth: suono (motore) e pannello. Si chiama dal menu SETTINGS (il pannello si ridisegna alla chiusura del menu)
// Ogni modello ha la sua memoria di preset: il suono di adesso si mette da parte come "ultimo suono" del modello che si lascia, e si riprende l'ultimo suono del
// nuovo modello (la prima volta: il suo preset 1). I volumi OUT e SPK non cambiano. Non disegna (il menu e' aperto)
static void setSynthModel(int m) {
  m = (m >= 0 && m < MODEL_N) ? m : 0;
  if (store && store->available()) {
    slewFinish();
    pvp::Preset cur; captureCurrent(cur);
    store->writeLast(cur, curSlot);
    store->setBank(m);
    slewCancel();
    pvp::Preset last, p; int slot = 1;
    if (store->readLast(last, slot)) { pvp::apply(*eng, last); curSlot = (slot >= 1 && slot <= pvp::MAX_SLOTS) ? slot : 1; }
    else { curSlot = 1; if (store->read(1, p)) pvp::apply(*eng, p); }
    loadedValid = false; curName[0] = 0;
    if (store->read(curSlot, p)) { loaded = p; loadedValid = true; setCurName(p.name); }
  }
  synthModel = m;
  if (eng) eng->setModel(synthModel);
  buildLayout();
}

static void begin(pv::Engine* e, pvp::Store* st = nullptr, bool useLast = true) {
  eng = e;
  store = st;
  eng->setModel(synthModel);                                  // lo sketch ha gia' letto il modello dalla NVS
  if (store) store->setBank(synthModel);                      // e la memoria dei preset e' quella del modello
  seq = pvs::Sequencer(); seq.begin(e);
  seqShown = false; seqShown2 = false; ledStep = -2; ledLen = -1;
  buildLayout();
  pvkeys::begin(e, &seq);
  pvplay::begin(e, &seq, &langIt);
  pvdst::begin(&seq, &langIt, e);                             // (la batteria usa il tempo del sequencer e riparte da capo quando lui parte)
  dlg.active = false;
  presetStartup(useLast);
  drawAll();
}

static void select(int i) {                                   // selezione col tocco: porta sempre in REG
  if (i < 0 || i >= nWidgets || widgets[i].page != curPage) return;
  selMode = false;
  sel = i;
}

static void setNorm(int wi, float n) {
  if (n < 0.f) n = 0.f;
  if (n > 1.f) n = 1.f;
  const int id = widgets[wi].id;
  if (widgets[wi].kind != K_KNOB) { eng->setParam((ParamId)id, n); slewOn[id] = false; return; }   // interruttori e selettori: subito
  if (!slewOn[id]) slewLast[id] = eng->getParam((ParamId)id);
  slewTgt[id] = n;                                            // manopole: il valore voluto e' subito questo; il motore ci arriva progressivamente
  slewOn[id] = true;
}

static uint32_t lastEncMs = 0;

// Tocco su un controllo: lo seleziona e, se e' un interruttore a due posizioni, lo commuta subito
static void p5ModeStep(int wi, int dir) {                      // tasti PROPHET-5 su parametri non a due posizioni
  const float n = uiValue(widgets[wi].id);
  if (widgets[wi].btnMode == P5M_UNISON) { setNorm(wi, (int)(n * 2.f + 0.5f) == 1 ? 1.f : 0.5f); return; }   // UNISON <-> POLY
  int pos = n < 0.25f ? 0 : (n < 0.75f ? 1 : 2);                                                             // KEYBOARD: spento, 1/2, FULL
  pos = dir == 0 ? (pos + 1) % 3 : pos + dir;
  if (pos < 0) pos = 0;
  if (pos > 2) pos = 2;
  setNorm(wi, (float)pos * 0.5f);
}
static void touchTap(int wi) {
  select(wi);
  if (widgets[wi].btnMode) { p5ModeStep(wi, 0); return; }
  if (widgets[wi].kind == K_SWITCH) {
    const float n = uiValue(widgets[wi].id);
    setNorm(wi, n > 0.5f ? 0.f : 1.f);
  }
}

// scatti con segno: + = senso orario
// ======================= configurazione WiFi sul display: elenco delle reti e tastiera a schermo =======================
// Si apre toccando il testo di rete accanto al titolo. Non dipende dal punto di accesso ne' dal browser: la scheda cerca le reti, si tocca la propria,
// si scrive la password sulla tastiera a schermo e si prova il collegamento. Le funzioni di rete le fornisce lo sketch (WifiHooks).
static const int WF_ROW_Y = 56, WF_ROW_H = 54, WF_ROWS = 6, WF_LIST_X = 10, WF_LIST_W = 582;
static const int KB_X0 = 10, KB_P = 78, KB_Y0 = 186, KB_PY = 58, KB_H = 52, KB_N = 44;
enum { WB_UP = 0, WB_DOWN, WB_SCAN, WB_MANUAL, WB_FORGET, WB_BACK, WB_N };
enum { KK_CHAR = 0, KK_SHIFT, KK_BACK, KK_SYM, KK_SPACE, KK_SHOW, KK_CANCEL, KK_OK, KK_NONE };
static const char* const KB_LOW[4] = {"1234567890", "qwertyuiop", "asdfghjkl.", "zxcvbnm"};
static const char* const KB_SYM[4] = {"!@#$%^&*()", "-_=+[]{}|\\", ";:'\",.<>/?", "`~"};
static const int WIFI_MAX_PASS = 63, WIFI_MAX_SSID = 32;

static inline Rect wifiBtn(int b) { return Rect{606, 56 + b * 68, 184, 58}; }

// geometria e significato del tasto i della tastiera
static void wifiKeyInfo(int i, Rect& r, char& ch, uint8_t& kind) {
  int row = 0; float col = 0.f, units = 1.f; kind = KK_CHAR; ch = 0;
  if (i < 30) { row = i / 10; col = (float)(i % 10); const int c = i % 10; ch = wifiUi.sym ? KB_SYM[row][c] : KB_LOW[row][c]; if (!wifiUi.sym && ch >= 'a' && ch <= 'z' && (wifiUi.shift || wifiUi.lock)) ch = (char)(ch - 32); }
  else if (i == 30) { row = 3; col = 0.f; units = 1.5f; kind = KK_SHIFT; }
  else if (i <= 37) {
    row = 3; col = 1.5f + (float)(i - 31);
    if (wifiUi.sym) { const int c = i - 31; if (c < 2) ch = KB_SYM[3][c]; else kind = KK_NONE; }
    else { ch = KB_LOW[3][i - 31]; if (wifiUi.shift || wifiUi.lock) ch = (char)(ch - 32); }
  }
  else if (i == 38) { row = 3; col = 8.5f; units = 1.5f; kind = KK_BACK; }
  else if (i == 39) { row = 4; col = 0.f; units = 1.5f; kind = KK_SYM; }
  else if (i == 40) { row = 4; col = 1.5f; units = 4.f; kind = KK_SPACE; }
  else if (i == 41) { row = 4; col = 5.5f; units = 1.5f; kind = KK_SHOW; }
  else if (i == 42) { row = 4; col = 7.f; units = 1.5f; kind = KK_CANCEL; }
  else { row = 4; col = 8.5f; units = 1.5f; kind = KK_OK; }
  r = Rect{KB_X0 + (int)(col * KB_P + 0.5f), KB_Y0 + row * KB_PY, (int)(units * KB_P + 0.5f) - 6, KB_H};
}
static int wifiKeyAt(int x, int y) {
  for (int i = 0; i < KB_N; ++i) { Rect r; char ch; uint8_t k; wifiKeyInfo(i, r, ch, k); if (k != KK_NONE && inRect(r, x, y)) return i; }
  return -1;
}
static void wifiDrawKey(int i, bool pressed) {
  Rect r; char ch; uint8_t k; wifiKeyInfo(i, r, ch, k);
  fillRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, C_BG);
  if (k == KK_NONE) return;
  const bool on = (k == KK_SHIFT && (wifiUi.shift || wifiUi.lock)) || (k == KK_SYM && wifiUi.sym) || (k == KK_SHOW && wifiUi.show);
  uint16_t fill = pressed ? C_KEYDN : (on ? C_AMBER : C_KNOB), fg = (pressed || on) ? C_BG : C_TEXT;
  char lab[10] = {0};
  switch (k) {
    case KK_CHAR: lab[0] = ch; break;
    case KK_SHIFT: snprintf(lab, sizeof lab, wifiUi.lock ? "CAPS" : "SHIFT"); break;
    case KK_BACK: snprintf(lab, sizeof lab, "%s", tr("DEL", "CANC")); break;
    case KK_SYM: snprintf(lab, sizeof lab, wifiUi.sym ? "ABC" : "?123"); break;
    case KK_SPACE: snprintf(lab, sizeof lab, "%s", tr("SPACE", "SPAZIO")); break;
    case KK_SHOW: snprintf(lab, sizeof lab, "%s", wifiUi.show ? tr("HIDE", "NASCONDI") : tr("SHOW", "MOSTRA")); break;
    case KK_CANCEL: snprintf(lab, sizeof lab, "%s", tr("CANCEL", "ANNULLA")); fill = pressed ? C_KEYDN : C_KNOB; break;
    default: snprintf(lab, sizeof lab, "OK"); fill = pressed ? C_KEYDN : C_AMBER; fg = C_BG; break;
  }
  drawButton(r, lab, fill, pressed ? C_WHITE : C_KNOB2, fg, pv_font_big);
}
static void wifiDrawKeyboard() { for (int i = 0; i < KB_N; ++i) wifiDrawKey(i, false); }

static char* wifiText() { return wifiUi.editSsid ? wifiUi.ssid : wifiUi.pass; }
static int wifiTextMax() { return wifiUi.editSsid ? WIFI_MAX_SSID : WIFI_MAX_PASS; }
static void wifiDrawField() {
  const Rect f = {10, 74, 780, 52};
  fillRect(f.x - 2, f.y - 2, f.w + 4, f.h + 4, C_BG);
  roundRect(f.x, f.y, f.w, f.h, 6, 1.4f, C_AMBER);
  const char* t = wifiText();
  char b[72]; int n = (int)strlen(t);
  if (wifiUi.editSsid || wifiUi.show) snprintf(b, sizeof b, "%s_", t); else { for (int k = 0; k < n; ++k) b[k] = '*'; b[n] = '_'; b[n + 1] = 0; }
  text(f.x + 12, f.y + (f.h - pv_font_big.h) / 2, b, pv_font_big, C_TEXT);
  char c[16]; snprintf(c, sizeof c, "%d/%d", n, wifiTextMax());
  text(f.x + f.w - 8, f.y + f.h - pv_font_small.h - 2, c, pv_font_small, C_LINE, AL_RIGHT);
}
static void wifiDrawMsg() {
  fillRect(0, 132, 800, 46, C_BG);
  if (wifiUi.msg[0]) text(12, 140, wifiUi.msg, pv_font_big, wifiUi.msgBad ? C_RED : C_AMBER);
}
static void wifiDrawTextPage() {
  fillRect(0, 0, LW, LH, C_BG);
  text(12, 8, wifiUi.editSsid ? tr("NETWORK NAME", "NOME DELLA RETE") : "PASSWORD", pv_font_big, C_AMBER);
  char b[60]; snprintf(b, sizeof b, "%s", wifiUi.ssid[0] ? wifiUi.ssid : tr("(new network)", "(nuova rete)"));
  if (!wifiUi.editSsid) text(12, 40, b, pv_font_big, C_TEXT);
  wifiDrawField(); wifiDrawMsg(); wifiDrawKeyboard();
}

// Testo di stato del WiFi da MOSTRARE. Il codice riconosce gli stati confrontando le frasi inglesi di pvweb::infoShort ("WIFI OFF", "SCAN FAILED"):
// quelle restano come sono e qui si traduce solo cio' che va a schermo.
static void wifiInfoShown(char* out, size_t n) {
  out[0] = 0;
  if (!wifiHooks || !wifiHooks->info) return;
  if (!langIt) { wifiHooks->info(out, n); return; }
  char raw[72] = {0}; wifiHooks->info(raw, sizeof raw);
  static const char* const P[][2] = {                         // le frasi piu' lunghe per prime: NOT CONNECTED prima di CONNECTED
    {"WIFI OFF (CRASH PROTECTION OR CLEAN START)", "WIFI SPENTO (PROTEZIONE CRASH O AVVIO PULITO)"},
    {"NOT CONNECTED", "NON COLLEGATO"}, {"NO NETWORK SAVED", "NESSUNA RETE SALVATA"}, {"CONNECTED", "COLLEGATO"},
    {"SCANNING", "RICERCA IN CORSO"}, {"SCAN FAILED", "RICERCA FALLITA"}, {"SCAN:", "RICERCA:"}, {"FOUND", "TROVATE"}};
  size_t w = 0;
  for (const char* p = raw; *p && w + 1 < n; ) {
    bool hit = false;
    for (const auto& e : P) {
      const size_t len = strlen(e[0]);
      if (strncmp(p, e[0], len) == 0) { for (const char* q = e[1]; *q && w + 1 < n; ++q) out[w++] = *q; p += len; hit = true; break; }
    }
    if (!hit) out[w++] = *p++;
  }
  out[w] = 0;
}

// ---- elenco ----
static void wifiRowText(int idx, char* ssid, int& rssi, bool& secured) { ssid[0] = 0; rssi = -100; secured = true; if (wifiHooks && wifiHooks->scanGet) wifiHooks->scanGet(idx, ssid, &rssi, &secured); }
static void wifiDrawRow(int r, bool pressed) {
  const Rect rr = {WF_LIST_X, WF_ROW_Y + r * WF_ROW_H, WF_LIST_W, WF_ROW_H - 6};
  fillRect(rr.x - 1, rr.y - 1, rr.w + 2, rr.h + 2, C_BG);
  const int idx = wifiUi.top + r;
  const int count = wifiHooks && wifiHooks->scanCount ? wifiHooks->scanCount() : 0;
  if (idx >= count) return;
  char ssid[40]; int rssi; bool secured; wifiRowText(idx, ssid, rssi, secured);
  roundRect(rr.x, rr.y, rr.w, rr.h, 6, 0, pressed ? C_KEYDN : C_KNOB);
  roundRect(rr.x, rr.y, rr.w, rr.h, 6, 1.2f, pressed ? C_WHITE : C_KNOB2);
  const uint16_t fg = pressed ? C_BG : C_TEXT;
  char nm[40]; snprintf(nm, sizeof nm, "%s", ssid);
  text(rr.x + 14, rr.y + (rr.h - pv_font_big.h) / 2, nm, pv_font_big, fg);
  const int bars = rssi > -55 ? 4 : (rssi > -67 ? 3 : (rssi > -78 ? 2 : 1));        // segnale a tacche
  const int bx = rr.x + rr.w - 150;
  for (int k = 0; k < 4; ++k) { const int h = 7 + 5 * k; fillRect(bx + k * 9, rr.y + rr.h - 10 - h, 6, h, k < bars ? (pressed ? C_BG : C_AMBER) : (pressed ? C_KNOB2 : C_BEZEL)); }
  char d[16]; snprintf(d, sizeof d, "%d", rssi); text(bx + 44, rr.y + 6, d, pv_font_small, pressed ? C_BG : C_LINE);
  if (!secured) text(bx + 44, rr.y + rr.h - 20, tr("OPEN", "APERTA"), pv_font_small, pressed ? C_BG : C_LINE);
}
static void wifiDrawBtn(int b, bool pressed) {
  static const char* const L[WB_N] = {"UP", "DOWN", "RESCAN", "MANUAL", "FORGET", "BACK"};
  static const char* const L_IT[WB_N] = {"SU", "GIU'", "CERCA", "MANUALE", "DIMENTICA", "INDIETRO"};
  const Rect r = wifiBtn(b);
  fillRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, C_BG);
  const char* lab = tr(L[b], L_IT[b]);
  uint16_t fill = pressed ? C_KEYDN : C_KNOB, fg = pressed ? C_BG : C_TEXT;
  if (b == WB_FORGET && wifiUi.forgetArmed) { lab = tr("SURE?", "SICURO?"); fill = pressed ? C_KEYDN : C_RED; fg = pressed ? C_BG : C_WHITE; }
  if (b == WB_BACK && !pressed) fg = C_AMBER;
  drawButton(r, lab, fill, pressed ? C_WHITE : C_KNOB2, fg, pv_font_big);
}
static void wifiDrawInfo() {
  fillRect(0, 0, 800, 50, C_BG);
  text(12, 8, "WIFI", pv_font_big, C_AMBER);
  char b[72] = {0};
  wifiInfoShown(b, sizeof b);
  text(110, 14, b, pv_font_small, C_LINE);
  const int count = wifiHooks && wifiHooks->scanCount ? wifiHooks->scanCount() : 0;
  const bool busy = wifiHooks && wifiHooks->scanBusy && wifiHooks->scanBusy();
  fillRect(0, WF_ROW_Y + WF_ROWS * WF_ROW_H - 4, 600, 70, C_BG);
  if (busy) text(12, 40, tr("SCANNING...", "RICERCA IN CORSO..."), pv_font_small, C_AMBER);
  else { char c[40]; snprintf(c, sizeof c, tr("%d NETWORKS", "%d RETI"), count); text(12, 40, c, pv_font_small, C_LINE); }
}
static void wifiDrawList() {
  fillRect(0, 0, LW, LH, C_BG);
  wifiDrawInfo();
  for (int r = 0; r < WF_ROWS; ++r) wifiDrawRow(r, false);
  for (int b = 0; b < WB_N; ++b) wifiDrawBtn(b, false);
  const int count = wifiHooks && wifiHooks->scanCount ? wifiHooks->scanCount() : 0;
  const bool busy = wifiHooks && wifiHooks->scanBusy && wifiHooks->scanBusy();
  if (count == 0) {
    char inf[64] = {0}; if (wifiHooks && wifiHooks->info) wifiHooks->info(inf, sizeof inf);
    const bool off = strncmp(inf, "WIFI OFF", 8) == 0;                         // il task del WiFi non gira (protezione dai crash o avvio pulito)
    const bool failed = strstr(inf, "SCAN FAILED") != nullptr;
    text(WF_LIST_X + 12, WF_ROW_Y + 20, off ? tr("WIFI IS OFF: POWER-CYCLE THE BOARD", "WIFI SPENTO: TOGLI E RIDAI CORRENTE") : (busy ? tr("LOOKING FOR NETWORKS...", "CERCO LE RETI...") : (failed ? tr("SCAN FAILED: PRESS RESCAN OR USE MANUAL", "RICERCA FALLITA: PREMI CERCA O MANUALE") : tr("NO NETWORKS FOUND: TRY RESCAN OR MANUAL", "NESSUNA RETE: PROVA CERCA O MANUALE"))), pv_font_big, failed ? C_RED : C_AMBER);
  }
  if (wifiUi.msg[0]) text(12, 436, wifiUi.msg, pv_font_big, wifiUi.msgBad ? C_RED : C_AMBER);
}
static void wifiDrawWait() {
  fillRect(0, 0, LW, LH, C_BG);
  char b[64]; snprintf(b, sizeof b, tr("NETWORK: %s", "RETE: %s"), wifiUi.ssid);
  text(400, 150, b, pv_font_big, C_TEXT, AL_CENTER);
  const char* m = wifiUi.waitResult == 2 ? tr("CONNECTED", "COLLEGATO") : tr("CONNECTING", "COLLEGAMENTO");
  char d[24]; snprintf(d, sizeof d, "%s%s", m, wifiUi.waitResult == 2 ? "!" : (wifiUi.phase % 4 == 0 ? "" : (wifiUi.phase % 4 == 1 ? "." : (wifiUi.phase % 4 == 2 ? ".." : "..."))));
  text(400, 210, d, pv_font_big, wifiUi.waitResult == 2 ? C_AMBER : C_TEXT, AL_CENTER);
  if (wifiUi.waitResult == 2) { char ip[72] = {0}; wifiInfoShown(ip, sizeof ip); text(400, 250, ip, pv_font_big, C_WHITE, AL_CENTER); }
  else text(400, 300, tr("UP TO 45 SECONDS", "FINO A 45 SECONDI"), pv_font_small, C_LINE, AL_CENTER);
}
static void wifiDraw() {
  if (wifiUi.state == WS_LIST) wifiDrawList();
  else if (wifiUi.state == WS_TEXT) wifiDrawTextPage();
  else if (wifiUi.state == WS_WAIT) wifiDrawWait();
}

// ---- comportamento ----
static void wifiSetMsg(const char* m, bool bad) { strncpy(wifiUi.msg, m, sizeof wifiUi.msg - 1); wifiUi.msg[sizeof wifiUi.msg - 1] = 0; wifiUi.msgBad = bad; }
static void wifiOpen(bool fromTouch = false) {
  if (!wifiHooks || wifiUi.state != WS_OFF || dlg.active) return;      // (dal menu SETTINGS si apre con il tasto WIFI)
  wifiUi.state = WS_LIST; wifiUi.top = 0; wifiUi.touch = fromTouch; wifiUi.pressed = -1;      // aperta da un tocco: il resto di quel tocco non preme niente nella schermata wifiUi.forgetArmed = false; wifiUi.msg[0] = 0;
  wifiUi.lastCount = -1; wifiUi.lastBusy = false;
  if (wifiHooks->scan) wifiHooks->scan();
  wifiDraw(); flush();
}
static void wifiClose() { wifiUi.state = WS_OFF; wifiUi.touch = false; wifiUi.pressed = -1; if (menuUi.state) { menuUi.touch = false; menuUi.pressed = -1; menuDraw(); } else drawAll(); flush(); }     // si torna al menu da cui si era partiti
static void wifiCloseAll() { wifiUi.state = WS_OFF; wifiUi.touch = false; wifiUi.pressed = -1; menuUi.state = MN_OFF; menuUi.armed = -1; drawAll(); flush(); }   // collegata: si torna al pannello
static void wifiToText(bool editSsid) {
  wifiUi.state = WS_TEXT; wifiUi.editSsid = editSsid; wifiUi.shift = wifiUi.lock = wifiUi.sym = wifiUi.show = false; wifiUi.touch = false; wifiUi.pressed = -1;
  if (editSsid) wifiUi.ssid[0] = 0;
  wifiUi.pass[0] = 0;
  wifiUi.msg[0] = 0;
  wifiDraw();
}
static void wifiKeyAction(int i, uint32_t nowMs) {
  Rect r; char ch; uint8_t k; wifiKeyInfo(i, r, ch, k);
  char* t = wifiText(); int n = (int)strlen(t);
  switch (k) {
    case KK_CHAR: case KK_SPACE:
      if (n < wifiTextMax()) { t[n] = (k == KK_SPACE) ? ' ' : ch; t[n + 1] = 0; }
      if (wifiUi.shift) { wifiUi.shift = false; wifiDrawKeyboard(); }
      wifiSetMsg("", false); wifiDrawMsg(); wifiDrawField(); break;
    case KK_BACK: if (n > 0) t[n - 1] = 0; wifiDrawField(); break;
    case KK_SHIFT:
      if (wifiUi.lock) { wifiUi.lock = false; wifiUi.shift = false; }
      else if (wifiUi.shift && nowMs - wifiUi.shiftAt < 450) { wifiUi.lock = true; wifiUi.shift = false; }
      else { wifiUi.shift = !wifiUi.shift; }
      wifiUi.shiftAt = nowMs; wifiDrawKeyboard(); break;
    case KK_SYM: wifiUi.sym = !wifiUi.sym; wifiDrawKeyboard(); break;
    case KK_SHOW: wifiUi.show = !wifiUi.show; wifiDrawKey(41, false); wifiDrawField(); break;
    case KK_CANCEL: wifiUi.state = WS_LIST; wifiUi.msg[0] = 0; wifiDraw(); break;
    case KK_OK:
      if (wifiUi.editSsid) {
        if (n == 0) { wifiSetMsg(tr("TYPE THE NETWORK NAME", "SCRIVI IL NOME DELLA RETE"), true); wifiDrawMsg(); break; }
        wifiUi.editSsid = false; wifiUi.pass[0] = 0; wifiUi.shift = wifiUi.lock = wifiUi.sym = wifiUi.show = false; wifiDraw(); break;
      }
      if (wifiHooks && wifiHooks->connect && wifiHooks->connect(wifiUi.ssid, wifiUi.pass)) {
        wifiUi.state = WS_WAIT; wifiUi.waitAt = nowMs; wifiUi.waitResult = 1; wifiUi.phase = 0; wifiUi.nextTick = nowMs + 400; wifiDraw();
      } else {
        char inf[64] = {0}; if (wifiHooks && wifiHooks->info) wifiHooks->info(inf, sizeof inf);
        wifiSetMsg(strncmp(inf, "WIFI OFF", 8) == 0 ? tr("WIFI IS OFF: POWER-CYCLE THE BOARD", "WIFI SPENTO: TOGLI E RIDAI CORRENTE") : (strstr(inf, "TOO NEW") ? tr("C6 FIRMWARE TOO NEW: CONNECT BLOCKED (SEE SYSTEM)", "FIRMWARE C6 TROPPO NUOVO: COLLEGAMENTO BLOCCATO (VEDI SYSTEM)") : tr("NOT ACCEPTED: CHECK NAME AND PASSWORD", "NON ACCETTATA: CONTROLLA NOME E PASSWORD")), true); wifiDrawMsg();
      }
      break;
    default: break;
  }
}
static void wifiListAction(int code, uint32_t nowMs) {
  if (code >= 100 && code < 100 + WF_ROWS) {                                          // una rete dell'elenco
    const int idx = wifiUi.top + (code - 100); const int count = wifiHooks->scanCount ? wifiHooks->scanCount() : 0; if (idx >= count) return;
    char ssid[40]; int rssi; bool secured; wifiRowText(idx, ssid, rssi, secured);
    strncpy(wifiUi.ssid, ssid, sizeof wifiUi.ssid - 1); wifiUi.ssid[sizeof wifiUi.ssid - 1] = 0;
    wifiToText(false); if (!secured) wifiSetMsg(tr("OPEN NETWORK: PRESS OK", "RETE APERTA: PREMI OK"), false); wifiDraw(); return;
  }
  const int b = code - 200; const int count = wifiHooks->scanCount ? wifiHooks->scanCount() : 0;
  switch (b) {
    case WB_UP: wifiUi.top = wifiUi.top - WF_ROWS > 0 ? wifiUi.top - WF_ROWS : 0; wifiDrawList(); break;
    case WB_DOWN: if (wifiUi.top + WF_ROWS < count) wifiUi.top += WF_ROWS; wifiDrawList(); break;
    case WB_SCAN: if (wifiHooks->scan) wifiHooks->scan(); wifiUi.top = 0; wifiSetMsg("", false); wifiDrawList(); break;
    case WB_MANUAL: wifiToText(true); break;
    case WB_FORGET:
      if (!wifiUi.forgetArmed) { wifiUi.forgetArmed = true; wifiUi.forgetAt = nowMs; wifiDrawBtn(WB_FORGET, false); }
      else { wifiUi.forgetArmed = false; if (wifiHooks->forget) wifiHooks->forget(); wifiSetMsg(tr("SAVED NETWORK ERASED", "RETE SALVATA CANCELLATA"), false); wifiDrawList(); }
      break;
    case WB_BACK: wifiClose(); break;
    default: break;
  }
}
// bersaglio sotto il dito: 0..43 tasti, 100.. righe dell'elenco, 200.. tasti dell'elenco (-1 = niente)
static int wifiHit(int x, int y) {
  if (wifiUi.state == WS_TEXT) return wifiKeyAt(x, y);
  if (wifiUi.state != WS_LIST) return -1;
  for (int b = 0; b < WB_N; ++b) if (inRect(wifiBtn(b), x, y)) return 200 + b;
  for (int r = 0; r < WF_ROWS; ++r) { const Rect rr = {WF_LIST_X, WF_ROW_Y + r * WF_ROW_H, WF_LIST_W, WF_ROW_H - 6}; const int count = wifiHooks->scanCount ? wifiHooks->scanCount() : 0; if (wifiUi.top + r < count && inRect(rr, x, y)) return 100 + r; }
  return -1;
}
static void wifiHighlight(int code, bool on) {
  if (code < 0) return;
  if (wifiUi.state == WS_TEXT && code < KB_N) wifiDrawKey(code, on);
  else if (code >= 200) wifiDrawBtn(code - 200, on);
  else if (code >= 100) wifiDrawRow(code - 100, on);
}
static void wifiPointer(bool down, int x, int y, uint32_t nowMs) {
  if (wifiUi.state == WS_WAIT) return;
  if (down) {
    const int code = wifiHit(x, y);
    if (!wifiUi.touch) { wifiUi.touch = true; wifiUi.pressed = code; wifiHighlight(code, true); }
    else if (code != wifiUi.pressed && wifiUi.pressed >= 0) { wifiHighlight(wifiUi.pressed, false); wifiUi.pressed = -1; }   // il dito e' uscito dal tasto: niente comando
  } else if (wifiUi.touch) {
    const int p = wifiUi.pressed; wifiUi.touch = false; wifiUi.pressed = -1;
    if (p >= 0) { wifiHighlight(p, false); if (wifiUi.state == WS_TEXT) wifiKeyAction(p, nowMs); else wifiListAction(p, nowMs); }
  }
}
// da chiamare ogni giro: aggiorna l'elenco quando la ricerca finisce, l'attesa dell'esito e la conferma di FORGET
static void wifiPoll(uint32_t nowMs) {
  if (wifiUi.state == WS_LIST) {
    const int count = wifiHooks->scanCount ? wifiHooks->scanCount() : 0; const bool busy = wifiHooks->scanBusy && wifiHooks->scanBusy();
    if (count != wifiUi.lastCount || busy != wifiUi.lastBusy) { wifiUi.lastCount = count; wifiUi.lastBusy = busy; if (wifiUi.top >= count) wifiUi.top = 0; wifiDrawList(); }
    if (wifiUi.forgetArmed && nowMs - wifiUi.forgetAt > 3000) { wifiUi.forgetArmed = false; wifiDrawBtn(WB_FORGET, false); }
  } else if (wifiUi.state == WS_WAIT) {
    if (wifiUi.waitResult == 2) { if (nowMs >= wifiUi.doneAt) wifiCloseAll(); return; }
    if (nowMs >= wifiUi.nextTick) {
      wifiUi.nextTick = nowMs + 400; ++wifiUi.phase;
      const int res = wifiHooks->result ? wifiHooks->result() : 0;
      if (res == 2) { wifiUi.waitResult = 2; wifiUi.doneAt = nowMs + 2800; wifiDrawWait(); return; }
      if (res == 3 || nowMs - wifiUi.waitAt > 60000) { wifiUi.state = WS_TEXT; wifiUi.editSsid = false; wifiSetMsg(tr("FAILED: CHECK THE PASSWORD", "FALLITO: CONTROLLA LA PASSWORD"), true); wifiDraw(); return; }
      wifiDrawWait();
    }
  }
}
static void wifiEncoder(int detents) {
  if (wifiUi.state != WS_LIST) return;
  const int count = wifiHooks->scanCount ? wifiHooks->scanCount() : 0;
  int t = wifiUi.top + detents;                                // uno scorrimento di una rete per scatto
  if (t > count - WF_ROWS) t = count - WF_ROWS;
  if (t < 0) t = 0;
  if (t != wifiUi.top) { wifiUi.top = t; wifiDrawList(); }
}
static void wifiButton() { if (wifiUi.state == WS_LIST) wifiClose(); }          // pressione dell'encoder: dall'elenco si esce
// ======================= controller aggiuntivi (4 encoder assegnabili) =======================
// Ogni controller muove UN parametro del pannello, con la stessa regola dell'encoder principale (0,01 a scatto, x2 e x4 se si gira veloce; interruttori e selettori
// uno scatto = un passo). La manopola sullo schermo gira da sola perche' il valore e' quello del motore. L'assegnazione e' un dato di sistema (non dei preset).
static uint32_t ctlLastMs[pvctl::N] = {0, 0, 0, 0}, ctlMovedAt[pvctl::N] = {0, 0, 0, 0};
// Controlli assegnabili: quelli del pannello principale e della pagina effetti, piu' tempo, lunghezza e transpose del sequencer (non i 32 passi)
static bool ctlAssignable(const Widget& w) {
  if (w.page == 0 || w.page == 1) return true;
  return w.page == 2 && (w.id == pv::P_SEQ_TEMPO || w.id == pv::P_SEQ_LEN || w.id == pv::P_SEQ_TRANSPOSE);
}
static int ctlBuildList(int16_t* list, int maxN) {
  int n = 0;
  for (int i = 0; i < nWidgets && n < maxN; ++i) if (ctlAssignable(widgets[i])) list[n++] = (int16_t)widgets[i].id;
  return n;
}
static int ctlWidgetOf(int param) {
  for (int i = 0; i < nWidgets; ++i) if ((int)widgets[i].id == param && ctlAssignable(widgets[i])) return i;
  return -1;
}
static void ctlName(int param, char* out, size_t n) {            // "FILTER CUTOFF", "AMP ENVELOPE ATK"
  const int wi = param < 0 ? -1 : ctlWidgetOf(param);
  if (wi < 0) { snprintf(out, n, "%s", tr("NONE", "NESSUNO")); return; }
  snprintf(out, n, "%s %s", widgets[wi].sec, widgets[wi].label);
  for (char* c = out; *c; ++c) if (*c == '|') *c = ' ';
}
static void widgetValueText(int wi, char* out, size_t n) {       // lo stesso testo della riga di stato: "4.1  2.00 kHz", oppure il nome dell'opzione
  out[0] = 0;
  if (wi < 0 || wi >= nWidgets) return;
  const Widget& w = widgets[wi];
  const pv::ParamDef& d = pv::PARAMS[w.id];
  const float v = uiValue(w.id);
  if (d.curve == pv::C_STEP) { int idx = (int)(v * (float)(d.steps - 1) + 0.5f); snprintf(out, n, "%s", optionsFor(w.id)[idx]); }
  else { char phys[24]; physText(w.id, v, phys, sizeof phys); snprintf(out, n, "%.1f  %s", v * 6.f, phys); }
}
static void adjustWidget(int wi, int detents, uint32_t dtMs) {   // un controllo cambia di "detents" scatti (la regola dell'encoder principale)
  Widget& w = widgets[wi];
  const float n = uiValue(w.id);                                  // si parte dal valore voluto, cosi' nessuno scatto veloce va perso
  if (w.btnMode) { p5ModeStep(wi, w.btnMode == P5M_UNISON ? 0 : (detents > 0 ? 1 : -1)); return; }
  if (w.kind == K_KNOB) { setNorm(wi, n + pvctl::knobStep(detents, dtMs)); return; }
  const int S = pv::PARAMS[w.id].steps;
  int pos = (int)(n * (float)(S - 1) + 0.5f) + detents;
  if (pos < 0) pos = 0;
  if (pos > S - 1) pos = S - 1;
  setNorm(wi, (float)pos / (float)(S - 1));
}
// Il controller k (0-3) e' stato girato di "detents" scatti: da chiamare dal ciclo di controllo con gli scatti letti dall'encoder (pvi::takeCtlDetents)
static void controller(int k, int detents, uint32_t nowMs) {
  if (k < 0 || k >= pvctl::N || detents == 0 || nWidgets == 0) return;
  if (diagMode == 2 || diagMode == 4) return;                     // NO ENC / ENC OFF
  if (dlg.active || wifiUi.state != WS_OFF) return;               // finestra SAVE o configurazione WiFi: i controller non toccano il suono
  if (menuUi.state != MN_OFF && menuUi.state != MN_CTL && menuUi.state != MN_CTLPICK) return;
  ctlMovedAt[k] = nowMs ? nowMs : 1;                              // (nella schermata CONTROLLER ASSIGN la riga si illumina: si capisce quale e' quale)
  const int wi = ctlParam[k] < 0 ? -1 : ctlWidgetOf(ctlParam[k]);
  if (wi < 0) return;
  const uint32_t dt = ctlLastMs[k] ? nowMs - ctlLastMs[k] : 1000;
  adjustWidget(wi, detents, dt);
  ctlLastMs[k] = nowMs;
}
// Assegnazione letta dalla flash: parametri sconosciuti e doppioni diventano "nessuno"
static void setControllerAssign(const int16_t* a) {
  int16_t list[100]; const int n = ctlBuildList(list, 100);
  int16_t t[pvctl::N]; memcpy(t, a, sizeof t);
  pvctl::sanitize(t, list, n);
  memcpy(ctlParam, t, sizeof t);
  drawAll();                                                      // il pannello era gia' disegnato senza assegnazioni: ora le manopole prendono i colori dei controller
}

// ======================= menu SETTINGS =======================
// Si apre tenendo premuta per 3 secondi l'area in basso a sinistra (titolo DG-SYNTH.XX, oscilloscopio, testo di rete, riga di stato). Sezioni: WIFI (schermata
// di configurazione della rete), CONTROLLER ASSIGN (assegna i 4 encoder aggiuntivi ai controlli del pannello), DEVICE ID (numero 00-99 della scheda: nome DG-SYNTH.XX su USB MIDI e sulla rete), FLASH MODE, FACTORY RESET (preset di
// fabbrica), SYSTEM (versione, ultimo reset, memoria). FLASH MODE e FACTORY RESET chiedono un secondo tocco per confermare. Altre sezioni si aggiungono qui sotto.
// FLASH MODE e' l'ultima voce (la piu' rara e la piu' delicata). Il tasto BACK e' piccolo (300 px invece di 740) e sta tutto a destra: a sinistra, in basso, c'e' l'angolo con cui si
// apre il menu (tenuto premuto 3 secondi): il dito che lo apre non deve trovarsi sopra BACK.
// Le voci sono piu' di quelle che entrano: l'elenco SCORRE (dito o encoder) e i tasti restano alti 48 px. BACK e' fisso.
enum { MB_MODEL = 0, MB_WIFI, MB_CTL, MB_TOUCH, MB_LANG, MB_DEVID, MB_FACTORY, MB_SYSTEM, MB_FLASH, MB_BACK, MB_N };
static const int MENU_ROWS = 7;                     // righe visibili
static const int MENU_LIST_Y = 48, MENU_LIST_H = MENU_ROWS * 52 - 4;
static const int MENU_DRAG_START = 16, MENU_DRAG_STEP = 40;   // pixel oltre i quali il tocco diventa scorrimento, e pixel per ogni riga
static inline Rect menuBtn(int b) { return b == MB_BACK ? Rect{470, 414, 300, 54} : Rect{30, MENU_LIST_Y + (b - menuUi.top) * 52, 740, 48}; }
static inline bool menuRowVisible(int b) { return b == MB_BACK || (b >= menuUi.top && b < menuUi.top + MENU_ROWS); }
static const uint32_t MENU_OPEN_GUARD_MS = 700;     // dopo l'apertura i tocchi si ignorano per un po': un contatto perso e ritrovato dal dito che ha aperto il menu non preme niente
static const int MENU_SYS_LINES = 14;
static void showMessage(const char* l1, const char* l2);

// testo ingrandito (ogni punto del carattere diventa un quadrato sc x sc): per il numero della scheda
static void textScaled(int x, int y, const char* s, const PvFont& f, uint16_t c, int sc, Align al = AL_LEFT) {
  const int wpx = (int)strlen(s) * f.w * sc;
  if (al == AL_CENTER) x -= wpx / 2; else if (al == AL_RIGHT) x -= wpx;
  int cx = x;
  for (const char* p = s; *p; ++p, cx += f.w * sc) {
    const int ch = (unsigned char)*p;
    if (ch < 32 || ch > 126) continue;
    const uint8_t* g = f.data + (size_t)(ch - 32) * f.w * f.h;
    for (int gx = 0; gx < f.w; ++gx) for (int gy = 0; gy < f.h; ++gy) {
      const uint8_t a = g[gy * f.w + gx];
      if (!a) continue;
      for (int dx = 0; dx < sc; ++dx) for (int dy = 0; dy < sc; ++dy) putA(cx + gx * sc + dx, y + gy * sc + dy, c, a);
    }
  }
  dirty(x, y, wpx, f.h * sc);
}

// ---- schermata DEVICE ID ----
enum { IB_M10 = 0, IB_M1, IB_P1, IB_P10, IB_CANCEL, IB_SAVE, IB_N };
static inline Rect idBtn(int b) {
  if (b <= IB_P10) return Rect{35 + b * 185, 214, 175, 74};
  return b == IB_CANCEL ? Rect{35, 318, 355, 84} : Rect{405, 318, 360, 84};
}
static void idName(int v, char* out, size_t n) { snprintf(out, n, "DG-SYNTH.%02d", v < 0 ? 0 : (v > 99 ? 99 : v)); }
static void idDrawValue() {
  fillRect(95, 60, 610, 134, C_BG);
  roundRect(95, 64, 610, 126, 8, 1.2f, C_AMBER);
  char nm[20]; idName(menuUi.idVal, nm, sizeof nm);
  textScaled(400, 84, nm, pv_font_big, C_TEXT, 3, AL_CENTER);
  const bool changed = menuUi.idVal != menuUi.idOrig;
  fillRect(0, 194, LW, 18, C_BG);
  char cap[64]; if (changed) snprintf(cap, sizeof cap, tr("WAS %02d: SAVE TO USE THE NEW NAME", "ERA %02d: SALVA PER USARE IL NUOVO NOME"), menuUi.idOrig); else snprintf(cap, sizeof cap, "%s", tr("NAME SEEN ON USB MIDI AND ON THE NETWORK", "NOME VISTO SU USB MIDI E IN RETE"));
  text(400, 196, cap, pv_font_small, changed ? C_AMBER : C_LINE, AL_CENTER);
}
static void idDrawBtn(int b, bool pressed) {
  static const char* const L[IB_N] = {"-10", "-1", "+1", "+10", "CANCEL", "SAVE & RESTART"};
  static const char* const L_IT[IB_N] = {"-10", "-1", "+1", "+10", "ANNULLA", "SALVA E RIAVVIA"};
  const Rect r = idBtn(b);
  fillRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, C_BG);
  const bool changed = menuUi.idVal != menuUi.idOrig;
  const bool dis = (b == IB_SAVE && !changed);
  uint16_t fill = pressed ? C_KEYDN : (b == IB_SAVE && changed ? C_AMBER : C_KNOB), fg = pressed ? C_BG : (b == IB_SAVE && changed ? C_BG : (dis ? C_LINE : C_TEXT));
  roundRect(r.x, r.y, r.w, r.h, 8, 0, fill);
  roundRect(r.x, r.y, r.w, r.h, 8, 1.2f, pressed ? C_WHITE : C_KNOB2);
  const char* lab = (b == IB_SAVE && !changed) ? tr("NO CHANGE", "NESSUNA MODIFICA") : tr(L[b], L_IT[b]);
  text(r.x + r.w / 2, r.y + (r.h - pv_font_big.h) / 2, lab, pv_font_big, b == IB_CANCEL && !pressed ? C_AMBER : fg, AL_CENTER);
}
static void idDraw() {
  fillRect(0, 0, LW, LH, C_BG);
  text(30, 16, tr("DEVICE ID", "ID DISPOSITIVO"), pv_font_big, C_AMBER);
  idDrawValue();
  for (int b = 0; b < IB_N; ++b) idDrawBtn(b, false);
}

static void menuDrawBtn(int b, bool pressed);
// ---- schermata CONTROLLER ASSIGN: i 4 controller con a fianco il parametro che controllano ----
static inline Rect ctlRow(int k) { return Rect{30, 54 + k * 84, 740, 76}; }
static inline Rect ctlLabelBox(int k) { const Rect r = ctlRow(k); return Rect{r.x, r.y + 6, 200, 64}; }       // il riquadro fisso «CONTROLLER n» (non e' un parametro)
static constexpr uint16_t C_LBLFILL = rgb(0x3A, 0x28, 0x06), C_LBLEDGE = rgb(0xC0, 0x84, 0x18);          // ambra scuro: si distingue dai riquadri grigi dei parametri
static inline Rect ctlNameBox(int k) { const Rect r = ctlRow(k); return Rect{r.x + 210, r.y + 6, 360, 64}; }
static inline Rect ctlPrevBtn(int k) { const Rect r = ctlRow(k); return Rect{r.x + 580, r.y + 6, 70, 64}; }
static inline Rect ctlNextBtn(int k) { const Rect r = ctlRow(k); return Rect{r.x + 660, r.y + 6, 70, 64}; }
static void ctlDrawRow(int k, int pressedPart) {
  const Rect r = ctlRow(k);
  fillRect(r.x - 5, r.y - 4, r.w + 10, r.h + 8, C_BG);
  char info[40] = "-"; bool active = true;
  if (menuHooks && menuHooks->ctlInfo) active = menuHooks->ctlInfo(k, info, sizeof info); else snprintf(info, sizeof info, "NOT AVAILABLE");
  char nm[16]; snprintf(nm, sizeof nm, "CONTROLLER %d", k + 1);
  const Rect lb = ctlLabelBox(k);
  roundRect(lb.x, lb.y, lb.w, lb.h, 8, 0, active ? CTL_COLOR[k] : C_KBLK);       // il tasto ha il colore della manopola fisica (spento: solo il bordo)
  roundRect(lb.x, lb.y, lb.w, lb.h, 8, 1.2f, active ? C_KNOB2 : CTL_COLOR[k]);
  text(lb.x + lb.w / 2, lb.y + (active ? (lb.h - pv_font_big.h) / 2 : 10), nm, pv_font_big, active ? C_BG : C_LINE, AL_CENTER);
  if (!active) text(lb.x + lb.w / 2, lb.y + 40, tr("NOT ACTIVE", "NON ATTIVO"), pv_font_small, C_RED, AL_CENTER);                 // senza dire i pin: solo che quell'encoder non c'e'
  const bool act = menuUi.ctlAct[k];                                            // girato da poco: si illumina
  const Rect nb = ctlNameBox(k);
  roundRect(nb.x, nb.y, nb.w, nb.h, 8, 0, pressedPart == 0 ? C_KEYDN : C_KNOB);
  roundRect(nb.x, nb.y, nb.w, nb.h, 8, act ? 2.4f : 1.2f, pressedPart == 0 ? C_WHITE : (act ? C_AMBER : C_KNOB2));
  char name[48]; ctlName(ctlParam[k], name, sizeof name);
  const bool none = ctlParam[k] < 0;
  const uint16_t fg = pressedPart == 0 ? C_BG : (none ? C_LINE : C_TEXT);
  text(nb.x + 14, nb.y + 8, name, pv_font_big, fg);
  char val[40]; val[0] = 0;
  if (!none) widgetValueText(ctlWidgetOf(ctlParam[k]), val, sizeof val);
  text(nb.x + 14, nb.y + 40, none ? tr("TAP TO CHOOSE", "TOCCA PER SCEGLIERE") : val, pv_font_small, pressedPart == 0 ? C_BG : (act ? C_AMBER : C_LINE));
  for (int b = 0; b < 2; ++b) {
    const Rect br = b == 0 ? ctlPrevBtn(k) : ctlNextBtn(k);
    const bool pr = pressedPart == b + 1;
    roundRect(br.x, br.y, br.w, br.h, 8, 0, pr ? C_KEYDN : C_KNOB);
    roundRect(br.x, br.y, br.w, br.h, 8, 1.2f, pr ? C_WHITE : C_KNOB2);
    text(br.x + br.w / 2, br.y + (br.h - pv_font_big.h) / 2, b == 0 ? "<" : ">", pv_font_big, pr ? C_BG : C_TEXT, AL_CENTER);
  }
  if (menuUi.ctlSel == k) roundRect(r.x - 3, r.y - 2, r.w + 6, r.h + 4, 8, 2.6f, menuUi.ctlReg ? C_AMBER : C_WHITE);       // come nel pannello: bianco = SEL (si sceglie la voce), ambra = REG (si cambia il valore)
}
static void ctlDrawBack(bool pressed) {                                                   // il tasto BACK, con l'anello se e' la voce scelta con l'encoder
  const Rect r = menuBtn(MB_BACK);
  fillRect(r.x - 5, r.y - 5, r.w + 10, r.h + 10, C_BG);
  menuDrawBtn(MB_BACK, pressed);
  if (menuUi.ctlSel == 4) roundRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 8, 2.6f, C_WHITE);
}
static void ctlDrawHeader() {
  fillRect(0, 0, LW, 50, C_BG);
  text(30, 16, tr("CONTROLLER ASSIGN", "ASSEGNA CONTROLLER"), pv_font_big, C_AMBER);
  const char* hint = menuUi.ctlSel == 4 ? tr("SEL  BACK: PUSH TO LEAVE", "SEL  INDIETRO: PREMI PER USCIRE") : (menuUi.ctlReg ? tr("REG  TURN: CHANGE THE CONTROL   PUSH: OK   LONG: NONE", "REG  GIRA: CAMBIA IL CONTROLLO   PREMI: OK   LUNGO: NESSUNO") : tr("SEL  TURN: CHOOSE   PUSH: EDIT", "SEL  GIRA: SCEGLI   PREMI: MODIFICA"));
  if (menuUi.ctlSaveBad) text(770, 20, tr("NOT SAVED: FLASH ERROR", "NON SALVATO: ERRORE FLASH"), pv_font_small, C_RED, AL_RIGHT);
  else text(770, 20, hint, pv_font_small, menuUi.ctlReg ? C_AMBER : C_LINE, AL_RIGHT);
}
static void ctlDrawPage() {
  fillRect(0, 0, LW, LH, C_BG);
  ctlDrawHeader();
  for (int k = 0; k < pvctl::N; ++k) ctlDrawRow(k, -1);
  ctlDrawBack(false);
}

// elenco per scegliere il parametro di un controller: "nessuno" + i parametri che nessun altro controller ha gia'
static int16_t ctlPick[100];
static int ctlPickN = 0;
static const int CTL_PICK_ROWS = 6;
static inline Rect pickRow(int r) { return Rect{30, 54 + r * 54, 560, 48}; }
static inline Rect pickBtn(int b) { return Rect{606, 54 + b * 70, 164, 60}; }            // 0 = UP, 1 = DOWN, 2 = NONE (toglie l'assegnazione senza scorrere l'elenco)
static void ctlPickBuild() {
  int16_t list[100]; const int n = ctlBuildList(list, 100);
  ctlPickN = 0; ctlPick[ctlPickN++] = pvctl::NONE;
  for (int i = 0; i < n && ctlPickN < 100; ++i) if (pvctl::available(ctlParam, menuUi.ctlK, list[i])) ctlPick[ctlPickN++] = list[i];
}
static void ctlDrawPickRow(int r, bool pressed) {
  const Rect rr = pickRow(r);
  fillRect(rr.x - 1, rr.y - 1, rr.w + 2, rr.h + 2, C_BG);
  const int idx = menuUi.ctlTop + r;
  if (idx >= ctlPickN) return;
  const bool cur = ctlPick[idx] == ctlParam[menuUi.ctlK];
  roundRect(rr.x, rr.y, rr.w, rr.h, 6, 0, pressed ? C_KEYDN : C_KNOB);
  roundRect(rr.x, rr.y, rr.w, rr.h, 6, cur ? 2.2f : 1.2f, pressed ? C_WHITE : (cur ? C_AMBER : C_KNOB2));
  char name[48]; if (ctlPick[idx] < 0) snprintf(name, sizeof name, "%s", tr("NONE (NOT ASSIGNED)", "NESSUNO (NON ASSEGNATO)")); else ctlName(ctlPick[idx], name, sizeof name);
  text(rr.x + 14, rr.y + (rr.h - pv_font_big.h) / 2, name, pv_font_big, pressed ? C_BG : (ctlPick[idx] < 0 ? C_LINE : C_TEXT));
  if (cur) text(rr.x + rr.w - 12, rr.y + (rr.h - pv_font_small.h) / 2, tr("CURRENT", "ATTUALE"), pv_font_small, pressed ? C_BG : C_AMBER, AL_RIGHT);
}
static void ctlDrawPickBtn(int b, bool pressed) {
  const Rect r = pickBtn(b);
  fillRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, C_BG);
  roundRect(r.x, r.y, r.w, r.h, 8, 0, pressed ? C_KEYDN : C_KNOB);
  roundRect(r.x, r.y, r.w, r.h, 8, 1.2f, pressed ? C_WHITE : C_KNOB2);
  text(r.x + r.w / 2, r.y + (r.h - pv_font_big.h) / 2, b == 0 ? tr("UP", "SU") : (b == 1 ? tr("DOWN", "GIU'") : tr("NONE", "NESSUNO")), pv_font_big, pressed ? C_BG : (b == 2 ? C_AMBER : C_TEXT), AL_CENTER);
}
static void ctlDrawPick() {
  fillRect(0, 0, LW, LH, C_BG);
  char t[40]; snprintf(t, sizeof t, tr("ENC %d: CHOOSE A CONTROL", "ENC %d: SCEGLI UN CONTROLLO"), menuUi.ctlK + 1);
  text(30, 16, t, pv_font_big, C_AMBER);
  char c[64]; snprintf(c, sizeof c, tr("%d AVAILABLE (THE OTHERS ARE ON OTHER ENCODERS)", "%d DISPONIBILI (GLI ALTRI SONO SU ALTRI ENCODER)"), ctlPickN - 1);
  text(770, 20, c, pv_font_small, C_LINE, AL_RIGHT);
  for (int r = 0; r < CTL_PICK_ROWS; ++r) ctlDrawPickRow(r, false);
  ctlDrawPickBtn(0, false); ctlDrawPickBtn(1, false); ctlDrawPickBtn(2, false);
  menuDrawBtn(MB_BACK, false);
}

static void menuDrawBtn(int b, bool pressed) {
  if (!menuRowVisible(b)) return;                     // voce fuori dall'elenco visibile (es. conferma scaduta su una riga che e' scorsa via)
  const Rect r = menuBtn(b);
  fillRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, C_BG);
  const bool armed = (menuUi.armed == b);
  const uint16_t fill = pressed ? C_KEYDN : (armed ? C_RED : C_KNOB), border = pressed ? C_WHITE : (armed ? C_WHITE : C_KNOB2);
  const uint16_t fg = pressed ? C_BG : (armed ? C_WHITE : C_TEXT), sub = pressed ? C_BG : (armed ? C_WHITE : C_LINE);
  roundRect(r.x, r.y, r.w, r.h, 8, 0, fill);
  roundRect(r.x, r.y, r.w, r.h, 8, 1.2f, border);
  if (b == MB_BACK) { text(r.x + r.w / 2, r.y + (r.h - pv_font_big.h) / 2, tr("BACK", "INDIETRO"), pv_font_big, pressed ? C_BG : C_AMBER, AL_CENTER); return; }
  const char* label = ""; const char* subt = ""; char sb[72] = {0};
  switch (b) {
    case MB_MODEL:
      snprintf(sb, sizeof sb, "%s%s", tr("SYNTH MODEL: ", "MODELLO SYNTH: "), MODEL_NAME[synthModel]); label = sb;
      subt = tr("TAP TO CHANGE: PANEL AND SOUND OF ANOTHER 80s SYNTH", "TOCCA PER CAMBIARE: PANNELLO E SUONO DI UN ALTRO SYNTH ANNI '80");
      break;
    case MB_WIFI: label = "WIFI"; if (wifiHooks && wifiHooks->info) { wifiInfoShown(sb, sizeof sb); subt = sb; } else subt = tr("NOT AVAILABLE", "NON DISPONIBILE"); break;
    case MB_CTL: label = tr("CONTROLLER ASSIGN", "ASSEGNA CONTROLLER"); subt = tr("ASSIGN THE 4 EXTRA ENCODERS TO ANY CONTROL OF THE PANEL", "ASSEGNA I 4 ENCODER AGGIUNTIVI A QUALSIASI CONTROLLO DEL PANNELLO"); break;
    case MB_TOUCH: label = touchKnobs ? tr("TOUCH KNOBS: ON", "MANOPOLE TOUCH: SI") : tr("TOUCH KNOBS: OFF", "MANOPOLE TOUCH: NO"); subt = tr("WHEN ON, DRAG UP OR DOWN ON A KNOB TO CHANGE ITS VALUE", "SE ATTIVE, TRASCINA SU O GIU' SU UNA MANOPOLA PER CAMBIARNE IL VALORE"); break;
    case MB_LANG: label = tr("LANGUAGE: ENGLISH", "LINGUA: ITALIANO"); subt = tr("TAP TO SWITCH TO ITALIAN", "TOCCA PER PASSARE ALL'INGLESE"); break;
    case MB_DEVID: label = tr("DEVICE ID", "ID DISPOSITIVO"); snprintf(sb, sizeof sb, tr("THIS UNIT IS %s ON USB MIDI AND ON THE NETWORK", "QUESTA SCHEDA E' %s SU USB MIDI E IN RETE"), devName); subt = sb; break;
    case MB_FLASH: label = armed ? tr("TAP AGAIN TO CONFIRM", "TOCCA ANCORA PER CONFERMARE") : tr("FLASH MODE", "MODO FLASH"); subt = armed ? tr("THE SYNTH STOPS AND WAITS FOR NEW FIRMWARE", "IL SYNTH SI FERMA E ASPETTA IL NUOVO FIRMWARE") : tr("REBOOT TO UPLOAD NEW FIRMWARE", "RIAVVIA PER CARICARE UN NUOVO FIRMWARE"); break;
    case MB_FACTORY: label = armed ? tr("TAP AGAIN TO CONFIRM", "TOCCA ANCORA PER CONFERMARE") : tr("FACTORY RESET", "RIPRISTINO DI FABBRICA"); subt = armed ? tr("ALL 99 PRESETS WILL BE OVERWRITTEN", "TUTTI I 99 PRESET SARANNO SOVRASCRITTI") : tr("RESTORE ALL 99 PRESETS TO DEFAULT", "RIPORTA TUTTI I 99 PRESET A QUELLI DI FABBRICA"); break;
    default: label = tr("SYSTEM", "SISTEMA"); subt = tr("VERSION, LAST RESET, MEMORY", "VERSIONE, ULTIMO RESET, MEMORIA"); break;
  }
  text(r.x + 22, r.y + 5, label, pv_font_big, fg);
  text(r.x + 22, r.y + 31, subt, pv_font_small, sub);
  if (b == MB_WIFI || b == MB_SYSTEM || b == MB_DEVID || b == MB_CTL) text(r.x + r.w - 24, r.y + (r.h - pv_font_big.h) / 2, ">", pv_font_big, fg, AL_RIGHT);
}
static void menuDrawSysLines() {
  fillRect(0, 50, LW, 336, C_BG);
  for (int i = 0; i < MENU_SYS_LINES; ++i) {
    char b[80] = {0};
    if (!menuHooks || !menuHooks->sysLine || !menuHooks->sysLine(i, b, sizeof b)) break;
    text(30, 56 + i * 24, b, pv_font_big, C_TEXT);
  }
}
static void menuDraw() {
  fillRect(0, 0, LW, LH, C_BG);
  if (menuUi.state == MN_ID) { idDraw(); return; }
  if (menuUi.state == MN_CTL) { ctlDrawPage(); return; }
  if (menuUi.state == MN_CTLPICK) { ctlDrawPick(); return; }
  if (menuUi.state == MN_SYSTEM) {
    text(30, 16, tr("SYSTEM", "SISTEMA"), pv_font_big, C_AMBER);
    menuDrawSysLines();
    menuDrawBtn(MB_BACK, false);
    return;
  }
  text(30, 16, tr("SETTINGS", "IMPOSTAZIONI"), pv_font_big, C_AMBER);
  text(770, 20, tr("DRAG OR TURN THE ENCODER TO SCROLL", "TRASCINA O GIRA L'ENCODER PER SCORRERE"), pv_font_small, C_LINE, AL_RIGHT);
  for (int b = 0; b < MB_N; ++b) menuDrawBtn(b, false);
  const int thumbH = MENU_LIST_H * MENU_ROWS / MB_BACK, thumbY = MENU_LIST_Y + (MENU_LIST_H - thumbH) * menuUi.top / (MB_BACK - MENU_ROWS);   // barra di scorrimento a destra: dice che sotto c'e' altro
  fillRect(778, MENU_LIST_Y, 8, MENU_LIST_H, C_KNOB);
  fillRect(778, thumbY, 8, thumbH, C_AMBER);
}
static void menuScroll(int delta) {
  int t = menuUi.top + delta; const int maxTop = MB_BACK - MENU_ROWS;
  if (t < 0) t = 0;
  if (t > maxTop) t = maxTop;
  if (t == menuUi.top) return;
  menuUi.top = t; menuUi.armed = -1;                  // una conferma in sospeso (FLASH MODE, FACTORY RESET) non sopravvive allo scorrimento
  menuDraw();
}
static void menuOpen(uint32_t nowMs = 0) {
  if (menuUi.state != MN_OFF || wifiUi.state != WS_OFF || dlg.active) return;
  menuUi.openAt = nowMs;
  menuUi.top = 0; menuUi.dragOk = false;
  menuUi.state = MN_MAIN; menuUi.touch = ts.down; menuUi.pressed = -1; menuUi.armed = -1;      // il dito che ha fatto la pressione lunga e' ancora giu': il resto di quel tocco non preme niente
  menuDraw(); flush();
}
static void menuClose() { if (menuUi.state == MN_CTL || menuUi.state == MN_CTLPICK) ctlSaveIfDirty(); menuUi.ctlReg = false; menuUi.state = MN_OFF; menuUi.armed = -1; menuUi.touch = false; menuUi.pressed = -1; drawAll(); flush(); }
static void menuArm(int b, uint32_t nowMs) {
  const int old = menuUi.armed; menuUi.armed = b; menuUi.armedAt = nowMs;
  if (old >= 0 && old != b) menuDrawBtn(old, false);
  menuDrawBtn(b, false);
}
static void idAction(int b) {
  switch (b) {
    case IB_M10: case IB_M1: case IB_P1: case IB_P10: {
      static const int step[4] = {-10, -1, +1, +10};
      int v = menuUi.idVal + step[b]; if (v < 0) v = 0; if (v > 99) v = 99;
      const bool wasChanged = menuUi.idVal != menuUi.idOrig;
      menuUi.idVal = v; idDrawValue();
      if (wasChanged != (v != menuUi.idOrig)) idDrawBtn(IB_SAVE, false);                          // il tasto SAVE cambia aspetto quando c'e' qualcosa da salvare
      break; }
    case IB_CANCEL: menuUi.state = MN_MAIN; menuDraw(); break;
    case IB_SAVE:
      if (menuUi.idVal == menuUi.idOrig) break;                                                    // niente da salvare
      if (menuHooks && menuHooks->saveId && menuHooks->saveId(menuUi.idVal)) {
        char nm[20]; idName(menuUi.idVal, nm, sizeof nm);
        showMessage(nm, tr("SAVED - RESTARTING TO USE THE NEW NAME", "SALVATO - RIAVVIO PER USARE IL NUOVO NOME"));
        if (menuHooks->restart) menuHooks->restart();                                              // (la scheda si riavvia: il computer la vede con il nome nuovo)
        menuClose();
      } else {
        showMessage(tr("DEVICE ID NOT SAVED", "ID NON SALVATO"), tr("FLASH MEMORY ERROR", "ERRORE DELLA MEMORIA FLASH")); menuUi.state = MN_ID; menuDraw();        // (resta nella schermata: si puo' riprovare)
      }
      break;
    default: break;
  }
}

static void ctlSave() { menuUi.ctlSaveBad = !(menuHooks && menuHooks->saveCtl && menuHooks->saveCtl(ctlParam)); menuUi.ctlDirty = menuUi.ctlSaveBad; }
static void ctlSaveIfDirty() { if (menuUi.ctlDirty) ctlSave(); }                    // girando l'encoder si cambia in diretta; si salva quando si conferma o si esce
static void ctlLeavePage() { ctlSaveIfDirty(); menuUi.ctlReg = false; menuUi.state = MN_MAIN; menuDraw(); }
static void ctlAction(int code) {                                                    // codici: 300 + 3 * controller + (0 nome, 1 precedente, 2 successivo)
  const int k = (code - 300) / 3, part = (code - 300) % 3;
  if (k < 0 || k >= pvctl::N) return;
  if (menuUi.ctlSel != k || menuUi.ctlReg) { const int old = menuUi.ctlSel; ctlSaveIfDirty(); menuUi.ctlSel = k; menuUi.ctlReg = false; if (old >= 0 && old < pvctl::N && old != k) ctlDrawRow(old, -1); if (old == 4) ctlDrawBack(false); ctlDrawHeader(); }       // il tocco sposta anche la selezione dell'encoder
  if (part == 0) {                                                                    // il nome: si apre l'elenco
    menuUi.ctlK = k; ctlPickBuild();
    int cur = 0; for (int i = 0; i < ctlPickN; ++i) if (ctlPick[i] == ctlParam[k]) cur = i;
    menuUi.ctlTop = cur - 2 < 0 ? 0 : cur - 2; const int maxTop = ctlPickN - CTL_PICK_ROWS > 0 ? ctlPickN - CTL_PICK_ROWS : 0; if (menuUi.ctlTop > maxTop) menuUi.ctlTop = maxTop;
    menuUi.state = MN_CTLPICK; menuDraw(); return;
  }
  int16_t list[100]; const int n = ctlBuildList(list, 100);
  ctlParam[k] = pvctl::cycle(ctlParam, k, list, n, part == 2 ? +1 : -1);              // frecce: si salta quello che hanno gia' gli altri controller
  menuUi.ctlAct[k] = false; ctlSave();
  ctlDrawRow(k, -1); ctlDrawHeader();
}
static void ctlPickAction(int code) {                                                // 400 + riga, 410 = UP, 411 = DOWN
  if (code >= 400 && code < 400 + CTL_PICK_ROWS) {
    const int idx = menuUi.ctlTop + (code - 400); if (idx >= ctlPickN) return;
    ctlParam[menuUi.ctlK] = ctlPick[idx]; ctlSave();
    menuUi.state = MN_CTL; menuDraw(); return;
  }
  if (code == 412) { ctlParam[menuUi.ctlK] = pvctl::NONE; ctlSave(); menuUi.state = MN_CTL; menuDraw(); return; }       // NONE: nessun parametro
  const int maxTop = ctlPickN - CTL_PICK_ROWS > 0 ? ctlPickN - CTL_PICK_ROWS : 0;
  if (code == 410) menuUi.ctlTop = menuUi.ctlTop - CTL_PICK_ROWS < 0 ? 0 : menuUi.ctlTop - CTL_PICK_ROWS;
  else if (code == 411) menuUi.ctlTop = menuUi.ctlTop + CTL_PICK_ROWS > maxTop ? maxTop : menuUi.ctlTop + CTL_PICK_ROWS;
  ctlDrawPick();
}
static void menuAction(int b, uint32_t nowMs) {
  if (menuUi.state == MN_ID) { idAction(b - 100); return; }
  if (menuUi.state == MN_CTL) { if (b == MB_BACK) ctlLeavePage(); else if (b >= 300) ctlAction(b); return; }
  if (menuUi.state == MN_CTLPICK) { if (b == MB_BACK) { menuUi.state = MN_CTL; menuDraw(); } else ctlPickAction(b); return; }
  if (menuUi.state == MN_SYSTEM) { if (b == MB_BACK) { menuUi.state = MN_MAIN; menuDraw(); } return; }
  switch (b) {
    case MB_MODEL:                                                            // modello successivo: suono subito, pannello alla chiusura del menu
      if (menuUi.armed >= 0) { const int o = menuUi.armed; menuUi.armed = -1; menuDrawBtn(o, false); }
      setSynthModel((synthModel + 1) % MODEL_N); sysSavePending = true; menuDrawBtn(MB_MODEL, false); break;
    case MB_WIFI: if (menuUi.armed >= 0) { const int o = menuUi.armed; menuUi.armed = -1; menuDrawBtn(o, false); } wifiOpen(); break;
    case MB_CTL:
      if (menuUi.armed >= 0) { const int o = menuUi.armed; menuUi.armed = -1; menuDrawBtn(o, false); }
      menuUi.ctlSel = 0; menuUi.ctlReg = false; for (int k = 0; k < pvctl::N; ++k) { menuUi.ctlAct[k] = false; menuUi.ctlVal[k][0] = 0; }  // conserva eventuali salvataggi falliti, da ritentare
      menuUi.state = MN_CTL; menuDraw(); break;
    case MB_TOUCH:
      if (menuUi.armed >= 0) { const int o = menuUi.armed; menuUi.armed = -1; menuDrawBtn(o, false); }
      touchKnobs = !touchKnobs; sysSavePending = true; menuDrawBtn(MB_TOUCH, false); break;
    case MB_LANG:
      menuUi.armed = -1;
      langIt = !langIt; sysSavePending = true; menuDraw(); break;                 // tutto il menu cambia lingua subito
    case MB_DEVID:
      if (menuUi.armed >= 0) { const int o = menuUi.armed; menuUi.armed = -1; menuDrawBtn(o, false); }
      menuUi.idOrig = (menuHooks && menuHooks->getId) ? menuHooks->getId() : 0; if (menuUi.idOrig < 0) menuUi.idOrig = 0; if (menuUi.idOrig > 99) menuUi.idOrig = 99;
      menuUi.idVal = menuUi.idOrig; menuUi.state = MN_ID; menuDraw(); break;
    case MB_FLASH:
      if (menuUi.armed != MB_FLASH) menuArm(MB_FLASH, nowMs);
      else { flashReq = true; menuClose(); }                                  // lo sketch vede la richiesta e passa in modalita' programmazione
      break;
    case MB_FACTORY:
      if (menuUi.armed != MB_FACTORY) menuArm(MB_FACTORY, nowMs);
      else {
        menuUi.armed = -1;
        if (menuHooks && menuHooks->factoryReset) menuHooks->factoryReset();   // scrive i 99 preset (lo sketch mostra l'avanzamento)
        menuClose();
        remoteLoad(1);                                                         // si riparte dal primo preset di fabbrica
      }
      break;
    case MB_SYSTEM: if (menuUi.armed >= 0) { const int o = menuUi.armed; menuUi.armed = -1; menuDrawBtn(o, false); } menuUi.state = MN_SYSTEM; menuUi.sysAt = nowMs; menuDraw(); break;
    case MB_BACK: menuClose(); break;
    default: break;
  }
}
static int menuHit(int x, int y) {
  if (menuUi.state == MN_ID) { for (int b = 0; b < IB_N; ++b) if (inRect(idBtn(b), x, y)) return 100 + b; return -1; }
  if (menuUi.state == MN_CTL) {
    if (inRect(menuBtn(MB_BACK), x, y)) return MB_BACK;
    for (int k = 0; k < pvctl::N; ++k) { if (inRect(ctlNameBox(k), x, y)) return 300 + k * 3; if (inRect(ctlPrevBtn(k), x, y)) return 301 + k * 3; if (inRect(ctlNextBtn(k), x, y)) return 302 + k * 3; }
    return -1;
  }
  if (menuUi.state == MN_CTLPICK) {
    if (inRect(menuBtn(MB_BACK), x, y)) return MB_BACK;
    if (inRect(pickBtn(0), x, y)) return 410;
    if (inRect(pickBtn(1), x, y)) return 411;
    if (inRect(pickBtn(2), x, y)) return 412;
    for (int r = 0; r < CTL_PICK_ROWS; ++r) if (menuUi.ctlTop + r < ctlPickN && inRect(pickRow(r), x, y)) return 400 + r;
    return -1;
  }
  for (int b = 0; b < MB_N; ++b) { if (menuUi.state == MN_SYSTEM && b != MB_BACK) continue; if (menuRowVisible(b) && inRect(menuBtn(b), x, y)) return b; }
  return -1;
}
static void menuHighlight(int code, bool on) {
  if (code < 0) return;
  if (code >= 400) { if (code >= 410) ctlDrawPickBtn(code - 410, on); else ctlDrawPickRow(code - 400, on); }
  else if (code >= 300) ctlDrawRow((code - 300) / 3, on ? (code - 300) % 3 : -1);
  else if (code >= 100) idDrawBtn(code - 100, on); else menuDrawBtn(code, on);
}
static void menuPointer(bool down, int x, int y, uint32_t nowMs) {
  if (down) {
    const int code = menuHit(x, y);
    if (!menuUi.touch) {
      menuUi.touch = true; menuUi.dragOk = false; menuUi.dragged = false;
      if (nowMs - menuUi.openAt < MENU_OPEN_GUARD_MS && menuUi.openAt != 0) { menuUi.pressed = -1; return; }           // appena aperto: questo tocco non preme niente
      menuUi.pressed = code; menuHighlight(code, true);
      menuUi.dragOk = menuUi.state == MN_MAIN && y >= MENU_LIST_Y && y < MENU_LIST_Y + MENU_LIST_H; menuUi.dragY = y;   // nell'elenco principale il dito puo' anche far scorrere
    }
    else if (menuUi.dragOk && (menuUi.dragged || abs(y - menuUi.dragY) >= MENU_DRAG_START)) {                           // scorrimento: la riga sotto il dito non scatta piu'
      if (!menuUi.dragged) { menuUi.dragged = true; if (menuUi.pressed >= 0) { menuHighlight(menuUi.pressed, false); menuUi.pressed = -1; } }
      if (abs(y - menuUi.dragY) >= MENU_DRAG_STEP) { menuScroll(y < menuUi.dragY ? +1 : -1); menuUi.dragY = y; }        // l'elenco segue il dito
    }
    else if (code != menuUi.pressed && menuUi.pressed >= 0) { menuHighlight(menuUi.pressed, false); menuUi.pressed = -1; }        // il dito e' uscito dal tasto: niente comando
  } else if (menuUi.touch) {
    const int p = menuUi.pressed; menuUi.touch = false; menuUi.pressed = -1;
    if (p >= 0) { menuHighlight(p, false); menuAction(p, nowMs); }
  }
}
// Encoder principale ruotato con il menu aperto. Nella pagina CONTROLLER ASSIGN funziona come nel pannello: in SEL sceglie la voce (i 4 controller e BACK, con giro
// completo), in REG cambia il parametro del controller scelto scorrendo TUTTI quelli possibili (NONE compreso) e saltando quelli degli altri controller.
static void menuEncoder(int detents) {
  if (menuUi.state == MN_MAIN) { menuScroll(detents); return; }                  // elenco principale: l'encoder lo fa scorrere
  if (menuUi.state == MN_CTL) {
    if (!menuUi.ctlReg) {
      const int old = menuUi.ctlSel, nw = ((old + detents) % 5 + 5) % 5;
      if (nw != old) {
        menuUi.ctlSel = nw;
        if (old < pvctl::N) ctlDrawRow(old, -1); else ctlDrawBack(false);
        if (nw < pvctl::N) ctlDrawRow(nw, -1); else ctlDrawBack(false);
        ctlDrawHeader();
      }
      return;
    }
    const int k = menuUi.ctlSel; if (k < 0 || k >= pvctl::N) return;
    int16_t list[100]; const int n = ctlBuildList(list, 100);
    for (int i = 0; i < (detents < 0 ? -detents : detents); ++i) ctlParam[k] = pvctl::cycle(ctlParam, k, list, n, detents > 0 ? +1 : -1);
    menuUi.ctlDirty = true; menuUi.ctlAct[k] = false;
    ctlDrawRow(k, -1);
    return;
  }
  if (menuUi.state == MN_CTLPICK) {
    const int maxTop = ctlPickN - CTL_PICK_ROWS > 0 ? ctlPickN - CTL_PICK_ROWS : 0;
    int t = menuUi.ctlTop + detents; if (t < 0) t = 0; if (t > maxTop) t = maxTop;
    if (t != menuUi.ctlTop) { menuUi.ctlTop = t; ctlDrawPick(); }
  }
}
// Pulsante dell'encoder premuto e rilasciato con il menu aperto (longPress = oltre 0,7 s)
static void menuButton(bool longPress) {
  if (menuUi.state == MN_CTL) {
    if (!menuUi.ctlReg) {
      if (menuUi.ctlSel == 4) { ctlLeavePage(); return; }                                    // voce BACK
      const int k = menuUi.ctlSel;
      if (longPress) { ctlParam[k] = pvctl::NONE; ctlSave(); ctlDrawRow(k, -1); ctlDrawHeader(); return; }   // pressione lunga: nessun parametro (il "valore iniziale")
      menuUi.ctlReg = true; ctlDrawRow(k, -1); ctlDrawHeader(); return;                       // SEL -> REG: da qui l'encoder cambia il parametro
    }
    const int k = menuUi.ctlSel;
    if (longPress && k >= 0 && k < pvctl::N) { ctlParam[k] = pvctl::NONE; menuUi.ctlDirty = true; }
    menuUi.ctlReg = false; ctlSave();                                                          // REG -> SEL: si conferma e si salva
    if (k >= 0 && k < pvctl::N) ctlDrawRow(k, -1);
    ctlDrawHeader();
    return;
  }
  if (menuUi.state == MN_CTLPICK) { menuUi.state = MN_CTL; menuDraw(); return; }
  if (menuUi.state == MN_SYSTEM || menuUi.state == MN_ID) { menuUi.state = MN_MAIN; menuDraw(); return; }
  menuClose();
}
static void menuPoll(uint32_t nowMs) {
  if (menuUi.armed >= 0 && nowMs - menuUi.armedAt > 4000) { const int o = menuUi.armed; menuUi.armed = -1; menuDrawBtn(o, false); }   // conferma scaduta
  if (menuUi.state == MN_SYSTEM && nowMs - menuUi.sysAt >= 1000) { menuUi.sysAt = nowMs; menuDrawSysLines(); }
  if (menuUi.state == MN_CTL && !menuUi.touch) {                                                                                      // un controller girato: la sua riga si illumina e mostra il valore
    for (int k = 0; k < pvctl::N; ++k) {
      const bool act = ctlMovedAt[k] != 0 && nowMs - ctlMovedAt[k] < 800;
      char v[28]; v[0] = 0; if (ctlParam[k] >= 0) widgetValueText(ctlWidgetOf(ctlParam[k]), v, sizeof v);
      if (act != menuUi.ctlAct[k] || (act && strcmp(v, menuUi.ctlVal[k]) != 0)) { menuUi.ctlAct[k] = act; snprintf(menuUi.ctlVal[k], sizeof menuUi.ctlVal[k], "%s", v); ctlDrawRow(k, -1); }
    }
  }                       // i numeri si aggiornano ogni secondo
}

static void encoder(int detents, uint32_t nowMs) {
  if (detents == 0 || nWidgets == 0) return;
  diagEnc += abs(detents); diagDirty = true;                  // contatore diagnostico
  if (diagMode == 2 || diagMode == 4) return;                 // NO ENC / ENC OFF: l'encoder non fa niente  if (wifiUi.state) { wifiEncoder(detents); flush(); return; }   // schermata WiFi: scorre l'elenco
  if (menuUi.state) { menuEncoder(detents); flush(); return; }  // menu SETTINGS: solo la pagina CONTROLLER ASSIGN usa la rotazione
  if (presetsOpen) { presetsMove(detents); flush(); return; }   // schermata dei preset: l'encoder sposta la casella scelta
  if (dlg.active) {                                           // nella finestra di salvataggio l'encoder sceglie lo slot
    for (int k = 0; k < abs(detents); ++k) dlgSlotStep(detents > 0 ? 1 : -1);
    return;
  }
  if (curPage == 4) {                                         // pagina KEYS: l'encoder regola il tempo
    const int wt = ctlWidgetOf(pv::P_SEQ_TEMPO);
    if (wt >= 0) adjustWidget(wt, detents, nowMs - lastEncMs);
    lastEncMs = nowMs;
    return;
  }
  if (curPage == 5) { pvplay::encoder(detents); return; }     // pagina MIDI PLAYER: l'encoder scorre l'elenco dei file
  if (curPage == 6) {                                         // DRUM STATION: l'encoder regola il tempo comune (SPEED del sequencer) a passi di 1 BPM
    pvdst::bpmStep(detents);
    lastEncMs = nowMs;
    return;
  }
  if (selMode) {                                              // SEL: si scorrono tutti gli elementi della pagina, con giro completo
    int list[80];
    const int n = itemList(curPage, list);
    int idx = 0;
    for (int k = 0; k < n; ++k) if (list[k] == sel) idx = k;
    idx = ((idx + detents) % n + n) % n;
    setSel(list[idx]);
    return;
  }
  if (sel == IT_PRESET) {                                     // REG sull'elemento PRESET: si scorrono i preset
    for (int k = 0; k < abs(detents); ++k) presetStep(detents > 0 ? 1 : -1);
    return;
  }
  if (sel >= 1000) return;                                    // i tasti SAVE / EFFECTS / RETURN non hanno un valore da regolare
  adjustWidget(sel, detents, nowMs - lastEncMs);              // manopole con accelerazione se giri veloce; interruttori e selettori un passo per scatto
  lastEncMs = nowMs;
}

static bool btnHeld = false;
static uint32_t btnDownAt = 0;

static void encoderButton(bool down, uint32_t nowMs) {
  if (nWidgets == 0) return;
  if (diagMode == 2 || diagMode == 4) { btnHeld = false; return; }   // NO ENC / ENC OFF
  if (down && !btnHeld) {
    btnHeld = true; btnDownAt = nowMs;
    if (sel == IT_SAVE && curPage == 0 && !dlg.active && !overlayActive()) saveLight(true, nowMs);
    return;
  }
  if (!down && btnHeld) {
    btnHeld = false;    const bool longPress = (nowMs - btnDownAt >= 700);
    if (presetsOpen) {                                        // schermata dei preset: breve = carica, lunga = esce. Il rilascio della pressione che l'ha aperta non conta
      if (pl.swallow) pl.swallow = false;
      else if (longPress) presetsClose();
      else presetsLoadCursor();
      flush();
      return;
    }
    if (wifiUi.state) { wifiButton(); flush(); return; }
    if (menuUi.state) { menuButton(longPress); flush(); return; }                                          // menu: la pagina CONTROLLER ASSIGN ha REG/SEL come il pannello; altrove la pressione torna indietro     // pressione dell'encoder: indietro
    if (dlg.active) {                                         // finestra di salvataggio: breve = SAVE, lunga = CANCEL
      if (longPress) dlgClose(); else dlgSave();
      return;
    }
    if (curPage == 4) { seqToggle(nowMs); return; }           // pagina KEYS: il pulsante fa partire e ferma la sequenza
    if (curPage == 5) { pvplay::button(longPress, nowMs); return; }   // pagina MIDI PLAYER: apre la riga; pressione lunga: torna al pannello
    if (curPage == 6) { pvdst::button(longPress, nowMs); return; }    // DRUM STATION: play/stop; pressione lunga: torna al pannello
    if (longPress) {                                          // pressione lunga in REG: valore iniziale del controllo
      if (!selMode && sel < 1000) setNorm(sel, pv::PARAMS[widgets[sel].id].defNorm);
      return;
    }
    if (sel == IT_SEQ || sel == IT_SEQ2) { seqToggle(nowMs); return; }   // tasti: la pressione li attiva
    if (sel == IT_EDIT) { setPage(2, true); return; }
    if (sel == IT_SAVE) { saveOpen(nowMs); return; }
    if (sel == IT_FX) { setPage(1, true); return; }
    if (sel == IT_RET) { setPage(0, true); return; }
    setSelMode(!selMode);                                     // altrimenti: REG <-> SEL
  }
}

// ======================= TOCCO =======================

static int hitWidget(int x, int y) {
  for (int i = 0; i < nWidgets; ++i) {
    const Widget& w = widgets[i];
    if (w.page != curPage) continue;
    const int y0 = w.style == 1 ? w.top : (w.style == 2 ? w.top + 12 : w.top + 4), y1 = w.style == 1 ? w.top + SQ_CELL_H : (w.style == 2 ? w.top + P5_GY - 4 : w.top + 120);
    if (x >= w.cx - w.cw / 2 && x < w.cx + w.cw / 2 && y >= y0 && y < y1) return i;
  }
  return -1;
}

static void dlgPointer(bool down, int x, int y) {
  if (down && !ts.down) {                                     // un tocco = un tasto (niente ripetizione)
    ts.down = true;
    int code = dlgKeyAt(x, y);
    dlg.down = code;
    if (code != KC_NONE) {
      bool closes = (code == KC_CANCEL || code == KC_SAVE);
      if (!closes) dlgDrawKey(code, true);
      dlgAction(code);
    }
  } else if (!down && ts.down) {
    if (dlg.active && dlg.down != KC_NONE) dlgDrawKey(dlg.down, false);
    dlg.down = KC_NONE;
    ts.down = false;
  }
}

// ---- swipe: a sinistra dal pannello si va alla pagina METERS, a destra si torna ----
// Sul pannello un tocco puo' essere l'inizio di uno swipe: interruttori e tasti scattano quando il dito si alza, e solo se il dito non si e' spostato
static const int SWIPE_DX = 120, SWIPE_DY = 70, TAP_MOVE_MAX = 40;
static const uint32_t SWIPE_MS = 700;
static int swX0 = 0, swY0 = 0;
static uint32_t swAt = 0;
static bool swDone = false;
static const int TAP_NONE = -1, TAP_PREV = 2000, TAP_NEXT = 2001, TAP_STAFF = 2002, TAP_P5 = 2100;   // TAP_P5 + n = tasto n del PROGRAMMER (o A440) del PROPHET-5
// PROPHET-5: i tasti del PROGRAMMER e START/STOP
static void p5KeyAction(int k, uint32_t nowMs) {
  switch (k) {
    case PK_PRESET: loadSlot(curSlot); break;                                   // torna al programma salvato (le modifiche si perdono, come sull'originale)
    case PK_RECORD: saveOpen(nowMs); break;                                     // salva: la stessa finestra di SAVE
    case PK_FACTORY: presetsOpenNow(nowMs, false); break;                       // l'elenco di tutti i programmi
    case PK_DEC: presetStep(-1); break;
    case PK_INC: presetStep(+1); break;
    case PK_START: seqToggle(nowMs); break;                                  // il sequencer parte e si ferma
    case PK_EDIT: setPage(2); return;                                        // la pagina SEQUENCER (step, TEMPO, LEN...); RETURN riporta al pannello del Prophet
    default:
      if (k >= PK_P1 && k <= PK_P8) {                                           // PROGRAM SELECT: il programma n del gruppo da 8 in cui si e'
        const int s = ((curSlot - 1) / 8) * 8 + (k - PK_P1) + 1;
        pvp::Preset tmp;
        if (s >= 1 && s <= pvp::MAX_SLOTS && store && store->read(s, tmp)) loadSlot(s);
      }
      break;
  }
  if (curPage == 0 && !overlayActive() && !dlg.active) for (int i = 0; i < PK_N; ++i) if (p5KeyState(i) != p5KeySig[i]) p5DrawKey(i);
}
static int swTap = TAP_NONE;                                 // comando in attesa del rilascio: indice del controllo, oppure uno degli IT_ / TAP_
static void runTap(int t, uint32_t nowMs) {
  if (t >= 0 && t < nWidgets) touchTap(t);
  else if (t == IT_SEQ) seqToggle(nowMs);
  else if (t == IT_EDIT) setPage(2);
  else if (t == IT_FX) setPage(1);
  else if (t == TAP_PREV) presetStep(-1);
  else if (t == TAP_NEXT) presetStep(+1);
  else if (t == IT_SAVE) saveOpen(nowMs);
  else if (t == TAP_STAFF) pvkeys::tapStaff(swX0);
  else if (t >= TAP_P5 && t < TAP_P5 + PK_N) p5KeyAction(t - TAP_P5, nowMs);
}
static void swipeCheck(int x, int y, uint32_t nowMs) {
  if (swDone || nowMs - swAt > SWIPE_MS) return;
  const int dx = x - swX0, dy = y - swY0;
  int target = -1;
  if (abs(dy) <= SWIPE_DY) {                                  // in orizzontale
    if (curPage == 0) target = dx <= -SWIPE_DX ? 3 : (dx >= SWIPE_DX ? 4 : -1);   // METERS a sinistra, KEYS a destra
    else if (curPage == 3 && dx >= SWIPE_DX) target = 0;
    else if (curPage == 4 && dx <= -SWIPE_DX && swY0 < pvkeys::STAFF_H) target = 0;   // solo dal pentagramma: sui tasti scivolare col dito e' un glissando
  } else if (abs(dx) <= SWIPE_DY) {                           // in verticale
    if (curPage == 0 && dy >= SWIPE_DX) target = 5;           // MIDI PLAYER verso il basso
    else if (curPage == 0 && dy <= -SWIPE_DX) target = 6;     // DRUM STATION verso l'alto
    else if (curPage == 5 && dy <= -SWIPE_DX && !pvplay::inList(swX0, swY0)) target = 0;   // sull'elenco il dito fa scorrere le righe
    else if (curPage == 6 && dy >= SWIPE_DX && pvdst::inHead(swY0)) target = 0;   // solo dall'intestazione: sulla griglia il dito "dipinge" i passi
  }
  if (target >= 0) {
    swDone = true; swTap = TAP_NONE;
    titleDown = false; holdBarShown = false;                  // uno swipe partito dall'angolo in basso a sinistra non conta per il menu
    setPage(target);
  }
}

// ---- manopole mosse col dito (SETTINGS -> TOUCH KNOBS). Il primo movimento decide: in verticale si muove la manopola, in orizzontale resta lo swipe ----
static const int DRAG_START = 8;                              // pixel prima di decidere (un tocco fermo seleziona soltanto)
static const float DRAG_RANGE = 180.f;                        // pixel per tutta la corsa della manopola
static int dragWi = -1, dragY0 = 0;
static float dragN0 = 0.f;
static bool dragVert = false, dragHoriz = false;
static void dragBegin(int x, int y) {
  (void)x;
  dragVert = dragHoriz = false; dragWi = -1;
  if (!touchKnobs) return;
  const int wi = hitWidget(x, y);
  if (wi < 0 || widgets[wi].kind == K_SWITCH) return;         // gli interruttori restano a tocco
  dragWi = wi; dragN0 = uiValue(widgets[wi].id);
}
static void dragMove(int x, int y) {
  if (dragWi < 0 || dragHoriz) return;
  if (!dragVert) {
    const int ax = abs(x - swX0), ay = abs(y - swY0);
    if (ay >= DRAG_START && ay >= ax) { dragVert = true; dragY0 = y; }
    else if (ax >= DRAG_START) { dragHoriz = true; return; }
    else return;
  }
  const Widget& w = widgets[dragWi];
  const float n = dragN0 + (float)(dragY0 - y) / DRAG_RANGE;
  if (w.kind == K_KNOB) { setNorm(dragWi, n); return; }
  const int S = pv::PARAMS[w.id].steps;                       // selettore: una posizione alla volta
  if (S < 2) return;
  int pos = (int)(n * (float)(S - 1) + 0.5f);
  pos = pos < 0 ? 0 : (pos > S - 1 ? S - 1 : pos);
  const float v = (float)pos / (float)(S - 1);
  if (fabsf(v - uiValue(w.id)) > 1e-4f) setNorm(dragWi, v);
}

// ---- pressione lunga sul VU meter: cambia da lancetta a LED e viceversa ----
static const uint32_t METER_HOLD_MS = 2000, METER_BAR_MS = 250;
static const Rect R_METERS = {8, pvmeter::AREA_Y, 784, pvmeter::AREA_H};
static bool meterHold = false;
static uint32_t meterHoldAt = 0, meterSeenAt = 0;            // inizio della pressione e ultimo istante in cui il dito e' stato visto
static int meterX0 = 0, meterY0 = 0;
static void meterBarDraw(int w) {
  if (w == meterBarW) return;
  if (curPage != 3) { meterBarW = 0; return; }                // la barra esiste solo in questa pagina (qui sotto ci sono altri controlli)
  if (w < meterBarW) fillRect(R_METERS.x, 288, R_METERS.w, 3, C_BG);
  if (w > 0) fillRect(R_METERS.x, 288, w, 3, C_AMBER);
  meterBarW = w;
}
static void meterHoldCancel() { meterHold = false; meterBarDraw(0); }
// Il touch puo' perdere il contatto per un istante anche col dito fermo: come per il menu, un'interruzione piu' breve di PV_FLASH_GAP_MS non azzera il conteggio
static void meterHoldPress(int x, int y, uint32_t nowMs) {
  if (curPage != 3 || !inRect(R_METERS, x, y)) { if (meterHold) meterHoldCancel(); return; }
  if (!meterHold || nowMs - meterSeenAt > PV_FLASH_GAP_MS) { meterHoldAt = nowMs; meterX0 = x; meterY0 = y; }
  meterHold = true; meterSeenAt = nowMs;
}
static void meterHoldCheck(int x, int y, uint32_t nowMs) {
  if (!meterHold) return;
  meterSeenAt = nowMs;
  if (abs(x - meterX0) > TAP_MOVE_MAX || abs(y - meterY0) > TAP_MOVE_MAX) { meterHoldCancel(); return; }   // il dito si e' spostato: era uno swipe
  const uint32_t t = nowMs - meterHoldAt;
  if (t >= METER_HOLD_MS) {
    meterHold = false;
    setMeterStyle(meterStyle == pvmeter::STYLE_LED ? pvmeter::STYLE_ANALOG : pvmeter::STYLE_LED);
    sysSavePending = true;
    drawAll();
  } else if (t >= METER_BAR_MS) meterBarDraw((int)((uint32_t)R_METERS.w * t / METER_HOLD_MS));
}

// ---- pressione lunga sul nome del preset: apre la schermata con tutti i preset. La barra dentro il riquadro del nome dice che il gesto e' riconosciuto ----
static bool nameHold = false;
static uint32_t nameHoldAt = 0, nameSeenAt = 0;
static int nameX0 = 0, nameY0 = 0, nameBarW = 0;
static void nameBarDraw(int w) {
  if (w == nameBarW) return;
  if (curPage != 0 || overlayActive()) { nameBarW = 0; return; }
  const int bx = R_NAME.x + 6, by = R_NAME.y + R_NAME.h - 7;
  if (w < nameBarW) fillRect(bx, by, R_NAME.w - 12, 3, C_BG);
  if (w > 0) fillRect(bx, by, w, 3, C_AMBER);
  nameBarW = w;
}
static inline int nameBarOf(uint32_t t) { return (int)((uint32_t)(R_NAME.w - 12) * t / PRESET_HOLD_MS); }
static void nameHoldCancel() { nameHold = false; nameBarDraw(0); }
static void nameHoldPress(int x, int y, uint32_t nowMs) {     // come per il VU meter: un'interruzione piu' breve di PV_FLASH_GAP_MS non azzera il conteggio
  if (curPage != 0 || !inRect(R_NAME, x, y)) { if (nameHold) nameHoldCancel(); return; }
  if (!nameHold || nowMs - nameSeenAt > PV_FLASH_GAP_MS) { nameHoldAt = nowMs; nameX0 = x; nameY0 = y; }
  nameHold = true; nameSeenAt = nowMs;
}
static void nameHoldCheck(int x, int y, uint32_t nowMs) {
  if (!nameHold) return;
  nameSeenAt = nowMs;
  if (abs(x - nameX0) > TAP_MOVE_MAX || abs(y - nameY0) > TAP_MOVE_MAX) { nameHoldCancel(); return; }   // il dito si e' spostato: era uno swipe
  const uint32_t t = nowMs - nameHoldAt;
  if (t >= PRESET_HOLD_MS) { nameHoldCancel(); presetsOpenNow(nowMs, btnHeld); }
  else if (t >= PRESET_BAR_MS) nameBarDraw(nameBarOf(t));
}

static int presetsHit(int x, int y) {
  if (inRect(R_PLPREV, x, y)) return PL_PREV;
  if (inRect(R_PLNEXT, x, y)) return PL_NEXT;
  if (inRect(R_PLRET, x, y)) return PL_RET;
  for (int i = 0; i < PL_N; ++i) if (plFirst(pl.page) + i <= pvp::MAX_SLOTS && inRect(plCell(i), x, y)) return i;
  return -1;
}
// Tutto al rilascio: il dito puo' anche scorrere le pagine in orizzontale
static void presetsPointer(bool down, int x, int y, uint32_t nowMs) {
  if (pl.waitLift) {                                          // il dito che ha aperto la schermata e' ancora li': finche' non si stacca davvero non conta
    if (down) pl.seenAt = nowMs;
    else if (nowMs - pl.seenAt > PV_FLASH_GAP_MS) pl.waitLift = false;
    return;
  }
  if (down && !ts.down) { ts.down = true; pl.x0 = x; pl.y0 = y; pl.press = presetsHit(x, y); return; }
  if (down || !ts.down) return;
  const int dx = x - pl.x0, dy = y - pl.y0, hit = pl.press;
  pl.press = -1;
  if (abs(dx) >= SWIPE_DX && abs(dy) <= SWIPE_DY) { presetsPage(dx < 0 ? 1 : -1); return; }
  if (abs(dx) > TAP_MOVE_MAX || abs(dy) > TAP_MOVE_MAX) return;
  if (hit == PL_PREV) presetsPage(-1);
  else if (hit == PL_NEXT) presetsPage(+1);
  else if (hit == PL_RET) presetsClose();
  else if (hit >= 0) { presetsSetCursor(plFirst(pl.page) + hit); presetsLoadCursor(); }
}

static void pointer(bool down, int x, int y, uint32_t nowMs) {
  if (down && !diagDown) { ++diagTouch; diagDirty = true; }   // conta ogni nuovo tocco (anche quelli fantasma)
  diagDown = down;
  if (!down && nameHold && nowMs - nameSeenAt > PV_FLASH_GAP_MS) nameHoldCancel();   // lo stesso per la pressione lunga sul nome del preset
  if (!down && titleDown && nowMs - titleSeenAt > PV_FLASH_GAP_MS) titleDown = false;   // contatto perso per troppo tempo: il conteggio finisce
  if (!down && meterHold && nowMs - meterSeenAt > PV_FLASH_GAP_MS) meterHoldCancel();   // lo stesso per la pressione lunga sul VU meter
  if (diagMode == 3 && !ts.down && !inRect(R_MENU, x, y)) return;   // NO TOUCH: solo l'angolo in basso a sinistra risponde, per poter uscire
  if (dlg.active) { dlgPointer(down, x, y); flush(); return; }
  if (wifiUi.state) { wifiPointer(down, x, y, nowMs); if (!down) ts.down = false; flush(); return; }     // schermata WiFi: elenco e tastiera (a dito sollevato lo stato del tocco si azzera)
  if (menuUi.state) { menuPointer(down, x, y, nowMs); if (!down) ts.down = false; flush(); return; }     // menu SETTINGS
  if (presetsOpen) { presetsPointer(down, x, y, nowMs); if (!down) ts.down = false; flush(); return; }   // schermata dei preset
  if (down && !ts.down) {                                     // pressione
    ts.down = true;
    swX0 = x; swY0 = y; swAt = nowMs; swDone = false; swTap = TAP_NONE;
    dragBegin(x, y);
    meterHoldPress(x, y, nowMs);
    nameHoldPress(x, y, nowMs);
    if (curPage == 4) {                                       // pagina KEYS: tasti e comandi li gestisce keysTouch (tutte le dita); qui il tocco sul pentagramma
      if (y < pvkeys::STAFF_H) swTap = TAP_STAFF;
      flush();
      return;
    }
    if (curPage == 5) {                                       // pagina MIDI PLAYER: i comandi scattano al rilascio
      pvplay::press(x, y);
      flush();
      return;
    }
    if (curPage == 6) { flush(); return; }                    // DRUM STATION: griglia, pad e comandi li gestisce keysTouch (tutte le dita); qui resta solo lo swipe
    if (curPage == 3) {                                       // pagina METERS: volumi e RETURN
      if (inRect(R_RET, x, y)) setPage(0);
      else { int wf = hitWidget(x, y); if (wf >= 0) touchTap(wf); }
      flush();
      return;
    }
    if (curPage == 2) {                                       // pagina sequencer: step, controlli, start/stop e RETURN
      if (inRect(R_RET2, x, y)) setPage(0);
      else if (inRect(R_SEQ2BTN, x, y)) seqToggle(nowMs);
      else { int wf = hitWidget(x, y); if (wf >= 0) touchTap(wf); }
      flush();
      return;
    }
    if (curPage == 1) {                                       // pagina effetti: controlli e RETURN
      if (inRect(R_RET, x, y)) setPage(0);
      else { int wf = hitWidget(x, y); if (wf >= 0) touchTap(wf); }
      flush();
      return;
    }
    const int pk = synthModel == 1 ? p5KeyAt(x, y) : -1;       // PROPHET-5: tasti del PROGRAMMER e A440 (scattano al rilascio)
    if (pk >= 0) { swTap = TAP_P5 + pk; flush(); return; }
    int wi = hitWidget(x, y);
    if (wi >= 0) {
      if (widgets[wi].kind == K_SWITCH) swTap = wi;           // l'interruttore si commuta al rilascio
      else touchTap(wi);                                      // manopole e selettori: il tocco li seleziona soltanto
    } else if (inRect(R_MENU, x, y)) {
      if (!titleDown || nowMs - titleSeenAt > PV_FLASH_GAP_MS) titleDownAt = nowMs;   // nuovo conteggio, o continuazione dopo un contatto perso
      titleDown = true; titleSeenAt = nowMs;                  // tenuto premuto PV_FLASH_HOLD_MS (3 s): si apre il menu SETTINGS
#if PV_DIAG
      if (inRect(R_TITLE, x, y)) setDiag((diagMode + 1) % 5);
#endif
    } else if (inRect(R_SEQBTN, x, y)) {
      swTap = IT_SEQ;
    } else if (inRect(R_EDIT, x, y)) {
      swTap = IT_EDIT;
    } else if (inRect(R_FX, x, y)) {
      swTap = IT_FX;
    } else if (inRect(R_NAME, x, y)) {
      selMode = false; sel = IT_PRESET;                         // il nome del preset si seleziona col tocco: poi l'encoder passa da un preset all'altro
    } else if (inRect(R_PREV, x, y)) {
      swTap = TAP_PREV;
    } else if (inRect(R_NEXT, x, y)) {
      swTap = TAP_NEXT;
    } else if (inRect(R_SAVE, x, y)) {
      swTap = IT_SAVE;
      saveLight(true, nowMs);
    }
  } else if (down && ts.down) {                               // dito che resta appoggiato
    if (titleDown) titleSeenAt = nowMs;                       // il dito c'e' ancora (anche se spostato di qualche pixel)
    dragMove(x, y);
    if (curPage == 5) pvplay::move(x, y);
    if (!dragVert) swipeCheck(x, y, nowMs);                   // la manopola che si sta muovendo non diventa uno swipe
    if (swDone) dragWi = -1;
    meterHoldCheck(x, y, nowMs);
    nameHoldCheck(x, y, nowMs);
  } else if (!down && ts.down) {                              // rilascio
    ts.down = false;
    dragWi = -1;
    if (curPage == 5) pvplay::release(x, y, nowMs);
    const int t = swTap; swTap = TAP_NONE;
    if (t != TAP_NONE && !swDone && abs(x - swX0) <= TAP_MOVE_MAX && abs(y - swY0) <= TAP_MOVE_MAX) runTap(t, nowMs);
  }
  flush();
}

// Ridisegna i controlli modificati dall'esterno (MIDI CC, patch) e invia le righe sporche
// Indicatore di avanzamento sotto il titolo mentre si tiene premuto (titolo o pulsante dell'encoder): si vede che il gesto e'
// riconosciuto e quanto manca
static void drawHoldBar(float frac) {
  if (curPage != 0) return;
  fillRect(2, 476, 296, 3, C_BG);                             // lungo il bordo inferiore dell'angolo sensibile
  if (frac > 0.f) fillRect(2, 476, (int)(296.f * (frac > 1.f ? 1.f : frac)), 3, C_AMBER);
  holdBarShown = frac > 0.f;
}

// nowMs serve a riconoscere il titolo (o il pulsante dell'encoder) tenuto premuto (0 = non controllare)
static void poll(uint32_t nowMs = 0) {
  if (nowMs) pvplay::service(nowMs);                          // lettore MIDI: brano caricato, fine del brano. Anche con la pagina chiusa; non disegna
  if (nowMs && saveOpenAt) {                                  // tasto SAVE: finito il lampo si apre la finestra
    if ((int32_t)(nowMs - saveOpenAt) >= 0) {
      saveOpenAt = 0;
      if (curPage == 0 && !dlg.active && !overlayActive()) { dlgOpen(); flush(); return; }
    }
  } else if (nowMs && saveLit && swTap != IT_SAVE && !btnHeld) saveLight(false, nowMs);   // dito scivolato via, swipe, pressione lunga dell'encoder: il tasto torna a riposo
  if (nowMs && !dlg.active && !overlayActive() && curPage == 0) {
    float frac = 0.f;
    if (titleDown && nowMs - titleSeenAt <= PV_FLASH_GAP_MS) frac = (float)(nowMs - titleDownAt) / (float)PV_FLASH_HOLD_MS;
    if (frac >= 1.f) { titleDown = false; holdBarShown = false; menuOpen(nowMs); flush(); return; }   // pressione lunga completata: si apre il menu SETTINGS
    if (frac > 0.12f || holdBarShown) drawHoldBar(frac > 0.12f ? frac : 0.f);   // la barra compare dopo circa 0,4 s
    if (btnHeld && sel == IT_PRESET) {                        // pulsante dell'encoder tenuto premuto su PRESET: come il dito sul nome
      const uint32_t t = nowMs - btnDownAt;
      if (t >= PRESET_HOLD_MS) { nameBarDraw(0); presetsOpenNow(nowMs, true); flush(); return; }
      if (t >= PRESET_BAR_MS) nameBarDraw(nameBarOf(t));
    } else if (!nameHold && nameBarW) nameBarDraw(0);
  }
  if (dlg.active) { flush(); return; }
  if (wifiUi.state) { wifiPoll(nowMs); flush(); return; }
  if (menuUi.state) { menuPoll(nowMs); flush(); return; }
  if (presetsOpen) { presetsSync(); flush(); return; }
  syncSelection();
  redrawChangedWidgets();
  bool d = presetDirty();
  if (d != lastDirtyDrawn) drawPresetBar();                   // compare/sparisce l'asterisco
  if (curPage == 0 && synthModel == 1) for (int k = 0; k < PK_N; ++k) if (p5KeyState(k) != p5KeySig[k]) p5DrawKey(k);   // PROPHET-5: LED e display del PROGRAMMER
  if (curPage == 0 && fxMask() != lastFxMaskDrawn) drawFxButton();   // spie degli effetti
  if (curPage == 0 && seq.running() != seqShown) drawSeqSection();           // il tasto start/stop del pannello cambia stato
  if (curPage == 2) {                                                        // pagina sequencer: i LED seguono lo step in corso
    if (seq.step() != ledStep || seq.length() != ledLen) drawLeds();
    if (seq.running() != seqShown2) drawSeqTransport();
  }
  if ((curPage == 0 && R_SEQBTN.w) || curPage == 2) {                        // il LED del tasto verde: si ridisegna solo lui, e solo quando cambia
    const int led = seqLedNow() ? 1 : 0;
    if (led != seqLedShown) {
      seqLedShown = led;
      const int cx = curPage == 0 ? R_SEQBTN.x + R_SEQBTN.w / 2 : R_SEQ2BTN.x + R_SEQ2BTN.w / 2;
      const int ky = curPage == 0 ? R_SEQBTN.y - 6 + SEQKEY_Y0 : SQ_CTL_TOP + SEQKEY_Y2;
      pvkey::led(cx, ky, curPage == 0 ? SEQKEY_H0 : SEQKEY_H2, seq.running(), led != 0);
    }
  }
  if (curPage == 3 && nowMs - meterAt >= 30) { meterAt = nowMs; pvmeter::frame(nowMs); }   // VU meter
  if (curPage == 4) { if (pvkeys::exitReq) setPage(0); else pvkeys::frame(); }             // pagina KEYS: disegna solo cio' che e' cambiato
  if (curPage == 5) { if (pvplay::exitReq) setPage(0); else pvplay::frame(); }             // pagina MIDI PLAYER: lo stesso
  if (curPage == 6) { if (pvdst::exitReq) setPage(0); else pvdst::frame(); }               // DRUM STATION: lo stesso
  if (diagDirty && curPage == 0) drawDiagLabel();             // contatori diagnostici
  if (SCOPE_ON && nowMs && curPage == 0 && nowMs - scopeAt >= (uint32_t)PV_SCOPE_MS) { scopeAt = nowMs; scopeFrame(); }   // oscilloscopio
  flush();
}

// true una volta sola quando e' stata chiesta la modalita' programmazione
static bool takeFlashRequest() { const bool r = flashReq; flashReq = false; return r; }

// schermo a tutto campo con un messaggio (due righe), e ritorno al pannello
static void showMessage(const char* l1, const char* l2) {
  fillRect(0, 0, LW, LH, C_BG);
  text(LW / 2, 190, l1, pv_font_big, C_AMBER, AL_CENTER);
  if (l2) text(LW / 2, 240, l2, pv_font_small, C_TEXT, AL_CENTER);
  flushAll();
}
static void restoreScreen() { drawAll(); flushAll(); }

}  // namespace pvui
