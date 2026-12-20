// dg_synth.ino - DG-SYNTH: sintetizzatore monofonico stile CS30 per ESP32-P4 4.3" (Guition JC4880P443; vedi pv_board.h)
// By Davide Gatti (Survival Hacking) e Marco Prunca
// 
// V1.0 - 17/11/2026 Initial Version
//
// Configurazione Arduino IDE
// ----------------------------------
// USB CDC On Boot: Disable
// Flash Size: 16MB
// Partition Scheme: Huge APP
// PSRAM: Enables
// USB Mode: USB-OTG (TinyUSB)
//
// 
//


#include <Arduino.h>

// 1 = diagnostica: toccando il titolo si cambia modo (D0..D4) e accanto al titolo compaiono i contatori T E B K Z (devono stare qui,
// prima degli include, perche' li legge anche l'interfaccia). Di norma 0.
#define PV_DIAG 0

// ===================== MEMORIA DEI PRESET: NUMERO DI FORMATTAZIONE =====================
// Se questo numero e' DIVERSO da quello scritto nella scheda, al prossimo avvio la memoria dei preset (la partizione LittleFS) viene cancellata
// e rifatta da zero, con i 99 preset di fabbrica. Serve per una scheda con dati vecchi, di un altro progetto o danneggiati (che si riavvia di continuo):
// cambia il numero (es. 0 -> 1, poi 2...), ricarica lo sketch, e basta. 0 = non toccare niente (le schede gia' in uso restano come sono).
// Il WiFi salvato non si cancella. La nuova cancellazione si fa una volta sola: un numero uguale a quello della scheda non fa niente.
#define PV_STORAGE_FORMAT_ID 0

// ===================== ENCODER AGGIUNTIVI (CONTROLLER 1-4) =====================
// 4 encoder senza resistenze, assegnabili a qualunque controllo del pannello dal menu SETTINGS -> CONTROLLER ASSIGN (l'assegnazione e' un dato di sistema, nella NVS: non fa
// parte dei preset). Collegamento A PIN SEPARATI, NON multiplexato: ogni encoder ha i suoi due pin, il comune va a MASSA, nessuna resistenza (pull-up interni):
//     controller 1 = GPIO 29 / 30      controller 2 = GPIO 34 / 32      controller 3 = GPIO 52 / 35      controller 4 = GPIO 26 / 27
// Il GPIO52 e' anche il MIDI DIN: con il controller 3 attivo il MIDI DIN e' spento (il MIDI USB non cambia). GPIO 34 e 35 sono pin di strapping (35 e' anche il tasto BOOT):
// un contatto chiuso proprio all'accensione puo' far partire la scheda in modalita' download (basta muovere l'encoder e riavviare).
// Pin e interruttori si cambiano qui, PRIMA degli include (valori predefiniti in pv_input_esp.h): #define PV_CTLn_A / PV_CTLn_B   (PV_CTLn_ON 0 spegne un controller, PV_CTLn_REV 1 inverte il senso)
// I GPIO 7 e 8 sono il bus I2C del codec e del touch: un encoder su quei pin viene RIFIUTATO dal firmware.
#define PV_SCOPE 1                    // 1 = oscilloscopio sul display (accanto al titolo DG-SYNTH): forma d'onda in tempo reale; non e' nel pannello web. 0 = spento
#define PV_SCOPE_POST_FX 0            // 0 = mostra il suono generato dal sintetizzatore (prima degli effetti: la forma d'onda e il filtro si vedono puliti); 1 = l'uscita dopo gli effetti
#include <driver/i2s.h>          // driver legacy, come in Galagone
#include <driver/i2c_master.h>
#include <SD_MMC.h>
#if defined(ARDUINO_USB_MODE) && (ARDUINO_USB_MODE == 0) && defined(__has_include)
  #if __has_include("esp32-hal-tinyusb.h")
    #include "esp32-hal-tinyusb.h"   // usb_persist_restart(): il riavvio nel bootloader del core Arduino
    #define PV_HAVE_REBOOT_TO_BOOTLOADER 1
  #endif
#endif
// ESP32-P4: ingresso in modalita' programmazione (download) dal software. Si imposta il flag "force download boot" nel registro
// di sistema a basso consumo e si fa un reset di sistema: la ROM riparte in download sul connettore di programmazione, senza BOOT.
// E' il metodo usato su P4 da altri progetti (CircuitPython, espp); il core Arduino per il P4 non lo implementa nel riavvio USB.
#if defined(__has_include)
  #if __has_include("soc/lp_system_reg.h") && __has_include("esp_rom_sys.h") && __has_include("soc/soc.h")
    #include "soc/soc.h"
    #include "soc/lp_system_reg.h"
    #include "esp_rom_sys.h"
    #if defined(LP_SYSTEM_REG_SYS_CTRL_REG) && defined(LP_SYSTEM_REG_FORCE_DOWNLOAD_BOOT)
      #define PV_HAVE_FORCE_DOWNLOAD 1
    #endif
  #endif
#endif
#include "pv_board.h"
#include "pv_dsp.h"
#include "pv_midi.h"
#include "pv_fx.h"
#include "pv_display_esp.h"
#include "pv_input_esp.h"
#include "pv_storage_esp.h"
#include "pv_ui.h"
#include "pv_factory.h"
#include "pv_bootguard.h"
#include "pv_device.h"
#include "pv_sd_esp.h"                // microSD: lettore MIDI, esportazione delle sequenze, file manager
#define PV_WIFI 1                    // 1 = WiFi sul modulo C6 (ESP-Hosted) con pagina web di stato: nome e password della rete si scrivono in wifi_config.h (vuoti = WiFi spento)
#ifndef PV_FW_VERSION
#define PV_FW_VERSION "2026.10"
#endif
#if PV_WIFI
#include "pv_web.h"
// funzioni di rete per la schermata WiFi sul display (elenco delle reti, tastiera, esito): si apre toccando il testo di rete accanto al titolo
static const pvui::WifiHooks gWifiHooks = {pvweb::scanRequest, pvweb::scanBusy, pvweb::scanCount, pvweb::scanGet, pvweb::submitCreds, pvweb::resultCode, pvweb::infoShort, pvweb::requestReset};
#endif


#define PV_DUMP_PRESETS 1  // esportazione una tantum dei preset 1..5: via USB-MIDI (SysEx) quando la pagina dgsynth_receiver.html invia il CC 119, e sul monitor seriale con la lettera D. Poi mettere 0
#define PV_DEMO_ARP 0     // arpeggio di prova all'avvio (0 = nessuno; ora c'e' la tastiera a schermo)
#define PV_TOUCH_DEBUG 1  // stampa sulla seriale le coordinate di ogni nuovo tocco (per tarare gli assi)
#define PV_TEST_SD  0     // prova di montaggio della SD all'avvio (attivare dopo che l'audio funziona)
#ifndef PV_SR
#define PV_SR 48000       // frequenza di campionamento (Galagone: 24000)
#endif
#define PV_BLOCK 64       // frame per blocco
#define PV_SPK_MAX 1.0f   // livello massimo verso l'altoparlante (manopola SPK): se la scheda va in brownout a SPK alto, abbassalo o alimenta meglio
#define PV_EXT_MAX 1.0f   // livello massimo verso il DAC esterno (manopola OUT)
// MIDI dal cavo USB. Con Strumenti -> USB Mode: "USB-OTG (TinyUSB)" la scheda compare come periferica MIDI
// "DG-SYNTH" sulla porta USB-C High-speed (provato con usb_otg_diag). Con "Hardware CDC and JTAG" questa
// funzione si disattiva da sola e restano la presa DIN e (se vuoi) il ponte seriale.
#ifndef PV_MIDI_USB_NATIVE
  #if defined(ARDUINO_USB_MODE) && ARDUINO_USB_MODE == 0
    #define PV_MIDI_USB_NATIVE 1
  #else
    #define PV_MIDI_USB_NATIVE 0
  #endif
#endif
#ifndef PV_MIDI_USB_SERIAL
  #define PV_MIDI_USB_SERIAL 0  // 1 = legge MIDI dalla porta seriale USB tramite un ponte (es. Hairless): non serve piu'
#endif
// PV_FACTORY_PRESETS / PV_FACTORY_OVERWRITE_ONCE / PV_FACTORY_VERSION: NON SERVONO PIU'. I 99 preset di fabbrica non si scrivono piu' in flash all'avvio: si leggono dalla tabella
// nel firmware (pv_factory.h) per ogni slot che non ha un file salvato dall'utente; salvare un preset crea il file e ha la precedenza; FACTORY RESET (menu SETTINGS) formatta
// la memoria e tornano quelli di fabbrica. Le tre macro restano definite solo per compatibilita'.
#define PV_FACTORY_PRESETS 1
#define PV_FACTORY_OVERWRITE_ONCE 1
#define PV_FACTORY_VERSION 2
#define PV_EXT_I2S 1      // 1 = abilita l'uscita I2S esterna (DAC tipo PCM5102A) in parallelo al codec
#define PV_SAVE_BLANK_BACKLIGHT 0  // 1 = spegne la retroilluminazione durante il salvataggio automatico (di norma non serve: lo schermo resta fermo)
#define PV_EXT_MCK -1     // pin che manda un MCLK (256 x 48 kHz) al DAC esterno; -1 = nessuno (SCK del PCM5102 a GND, PLL interno).
                          // Per dare al PCM5102 un clock vero: collega il suo pin SCK a questo GPIO (consigliato 32), togli SCK da GND, imposta 32.
#define PV_EXT_TEST_TONE 0  // 1 = l'uscita ESTERNA manda un La 440 costante (-12 dBFS) al posto del suono: serve a sentire interruzioni e clic su un tono puro
#define PV_EXT_BEEP 1     // 1 = all'avvio 0,35 s di La 440 solo sull'uscita esterna: se lo senti, DAC e collegamenti sono a posto
#define PV_DMA_COUNT 8    // buffer DMA da 64 frame (come Galagone); ridurre a 4 per meno latenza

#if PV_MIDI_USB_NATIVE
  #include "USB.h"
  #include "USBMIDI.h"
  #if __has_include("tusb.h")
    #include "tusb.h"
    #define PV_HAVE_TUD 1
  #endif
  static USBMIDI* usbMidi = nullptr;    // creata in setup(), con il nome DG-SYNTH.XX (l'ID si legge dalla flash: non si puo' sapere prima)
  // Pacchetto USB-MIDI (4 byte) -> byte MIDI classici per il parser
  static void feedUsbPacket(pv::MidiParser& m, const midiEventPacket_t& p) { pv::feedUsbMidiPacket(m, p.header, p.byte1, p.byte2, p.byte3); }
#endif

#ifndef PV_HAVE_TUD
  #define PV_HAVE_TUD 0
#endif

static pv::Engine synth;
static i2c_master_bus_handle_t shared_i2c_bus = NULL;   // sara' condiviso con il touch GT911
static i2c_master_dev_handle_t es8311_dev = NULL;
static volatile uint32_t gMaxBlockUs = 0;
static volatile float gCostPerVoiceUs = 0.f;
static float gCalPerVoiceUs = 900.f;              // costo di una voce nel caso peggiore con il filtro MOOG (quello normale), misurato all'avvio
static float gCalPerVoiceBpUs = 400.f;            // lo stesso con il passa-banda (solo per i preset che lo usano), piu' leggero
static float gFxCostUs[pvfx::FX_COUNT] = {0, 0, 0, 0};   // costo di ciascun effetto per blocco, misurato all'avvio
static volatile float gFxLiveUs = 0.f;            // costo degli effetti misurato dal vivo (picco con decadimento)
static volatile uint32_t gAudioBlocks = 0;       // blocchi audio prodotti in tutto (battito del task audio per la diagnostica del watchdog)
static volatile uint32_t gXrun = 0;               // blocchi audio arrivati quasi in ritardo (buco udibile)
static volatile uint32_t gMaxPeriodUs = 0;        // massimo intervallo tra due blocchi audio (normale: 1333 us)
static volatile uint32_t gDrops = 0;                // interruzioni del segnale digitale: uscita che crolla di colpo mentre una nota e' tenuta (contatore Z)
static volatile uint32_t gClicks = 0;               // clic rilevati nel segnale digitale in uscita (diagnostica, contatore K)
static volatile uint32_t gSilentBlocks = 0;       // blocchi consecutivi di silenzio in uscita (serve a salvare in flash senza disturbare)
static pvfx::Effects gFx;                         // chorus / flanger / eco / riverbero
static bool gFxOk = false;   // costo misurato per voce (picco con decadimento), per il limitatore di voci
static bool gAudioOk = false;
static bool gExtOk = false;
static FsStore gStore;                 // preset e ultimo suono in flash
static pvp::AutoSaver gAuto;           // quando salvare l'ultimo suono (dopo 6 s di calma)
static bool gDisplayOk = false;

static void P(pv::ParamId id, float n) { synth.setParam(id, n); }

// ---------------------------------------------------------------------------
// ES8311: init copiata dal progetto funzionante (audio.cpp di Galagone)
// ---------------------------------------------------------------------------
static esp_err_t es8311Write(uint8_t reg, uint8_t val) {
  uint8_t buf[2] = {reg, val};
  return i2c_master_transmit(es8311_dev, buf, 2, 100);
}

static void es8311Init() {
  es8311Write(0x00, 0x1F);  delay(20);       // reset
  es8311Write(0x00, 0x00);  delay(20);
  es8311Write(0x01, 0x30);                   // clock manager: MCLK on
  es8311Write(0x02, 0x00);
  es8311Write(0x03, 0x10);
  es8311Write(0x04, 0x10);
  es8311Write(0x05, 0x00);
  es8311Write(0x06, 0x03);                   // divisore BCLK
  es8311Write(0x07, 0x00);
  es8311Write(0x08, 0xFF);                   // LRCK: rapporto 256
  es8311Write(0x09, 0x00);                   // SDP in: I2S 16 bit
  es8311Write(0x0A, 0x00);                   // SDP out
  es8311Write(0x0B, 0x00);
  es8311Write(0x0C, 0x00);
  es8311Write(0x10, 0x1F);                   // alimentazione chip
  es8311Write(0x11, 0x7F);                   // alimentazione sezione analogica DAC
  delay(10);
  es8311Write(0x00, 0x80);                   // avvia la state machine del codec
  delay(10);
  es8311Write(0x0D, 0x01);                   // DAC enable
  es8311Write(0x0E, 0x02);
  es8311Write(0x12, 0x00);
  es8311Write(0x13, 0x10);                   // uscita DAC verso l'amplificatore
  es8311Write(0x14, 0x1A);
  es8311Write(0x01, 0x3F);                   // clock completo
  es8311Write(0x32, 0xBF);                   // volume DAC 0 dB
}

static bool initAudioHw() {
  pinMode(PV_PIN_PA_EN, OUTPUT);
  digitalWrite(PV_PIN_PA_EN, PV_PA_ON_LEVEL);          // amplificatore acceso (come Galagone)

  i2c_master_bus_config_t busCfg = {};
  busCfg.i2c_port = I2C_NUM_0;
  busCfg.sda_io_num = (gpio_num_t)PV_PIN_I2C_SDA;
  busCfg.scl_io_num = (gpio_num_t)PV_PIN_I2C_SCL;
  busCfg.clk_source = I2C_CLK_SRC_DEFAULT;
  busCfg.glitch_ignore_cnt = 7;
  esp_err_t err = i2c_new_master_bus(&busCfg, &shared_i2c_bus);
  Serial.printf("[1] I2C master bus: %s\n", esp_err_to_name(err));
  if (err != ESP_OK) return false;

  i2c_device_config_t devCfg = {};
  devCfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  devCfg.device_address = PV_ES8311_ADDR;
  devCfg.scl_speed_hz = 100000;
  err = i2c_master_bus_add_device(shared_i2c_bus, &devCfg, &es8311_dev);
  Serial.printf("[2] ES8311 su I2C 0x%02X: %s\n", PV_ES8311_ADDR, esp_err_to_name(err));
  if (err != ESP_OK) return false;
  es8311Init();
  Serial.println("[3] ES8311 init inviata");

  const i2s_config_t i2sCfg = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = PV_SR,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = 0,
    .dma_buf_count = PV_DMA_COUNT,
    .dma_buf_len = PV_BLOCK,
    .use_apll = false
  };
  err = i2s_driver_install(I2S_NUM_0, &i2sCfg, 0, NULL);
  Serial.printf("[4] I2S driver: %s\n", esp_err_to_name(err));
  if (err != ESP_OK) return false;

  const i2s_pin_config_t pins = {
    .mck_io_num = PV_PIN_I2S_MCLK,
    .bck_io_num = PV_PIN_I2S_BCLK,
    .ws_io_num = PV_PIN_I2S_WS,
    .data_out_num = PV_PIN_I2S_DOUT,
    .data_in_num = I2S_PIN_NO_CHANGE
  };
  err = i2s_set_pin(I2S_NUM_0, &pins);
  Serial.printf("[5] I2S pin (MCLK=%d BCLK=%d WS=%d DOUT=%d): %s\n",
                PV_PIN_I2S_MCLK, PV_PIN_I2S_BCLK, PV_PIN_I2S_WS, PV_PIN_I2S_DOUT, esp_err_to_name(err));
  if (err != ESP_OK) return false;

#if PV_EXT_I2S
  // Secondo controller I2S (I2S_NUM_1) verso un DAC esterno: campioni a 32 bit per sfruttare i 24 bit del DAC.
  // Se fallisce, l'audio del codec continua a funzionare.
  const i2s_config_t extCfg = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = PV_SR,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = 0,
    .dma_buf_count = PV_DMA_COUNT,
    .dma_buf_len = PV_BLOCK,
    .use_apll = false
  };
  esp_err_t e2 = i2s_driver_install(I2S_NUM_1, &extCfg, 0, NULL);
  Serial.printf("[5b] I2S esterno: driver %s\n", esp_err_to_name(e2));
  if (e2 == ESP_OK) {
    const i2s_pin_config_t extPins = {
      .mck_io_num = (PV_EXT_MCK >= 0) ? PV_EXT_MCK : I2S_PIN_NO_CHANGE,
      .bck_io_num = PV_EXT_I2S_BCK,
      .ws_io_num = PV_EXT_I2S_WS,
      .data_out_num = PV_EXT_I2S_DOUT,
      .data_in_num = I2S_PIN_NO_CHANGE
    };
    e2 = i2s_set_pin(I2S_NUM_1, &extPins);
    Serial.printf("[5c] I2S esterno pin (BCK=%d WS=%d DATA=%d MCLK=%d): %s\n", PV_EXT_I2S_BCK, PV_EXT_I2S_WS, PV_EXT_I2S_DOUT, (int)PV_EXT_MCK, esp_err_to_name(e2));
    gExtOk = (e2 == ESP_OK);
  }
#if PV_EXT_BEEP
  if (gExtOk) {                                    // prova di collegamento: un La 440 breve SOLO sull'uscita esterna
    static int32_t tone[PV_BLOCK * 2];
    float ph = 0.f;
    const float dph = 6.2831853f * 440.f / (float)PV_SR;
    const int blocks = (int)(0.35f * PV_SR / PV_BLOCK);
    for (int b = 0; b < blocks; ++b) {
      for (int i = 0; i < PV_BLOCK; ++i) {
        int32_t v = (int32_t)(0.25f * sinf(ph) * 2147483000.f);
        ph += dph;
        tone[2 * i] = v;
        tone[2 * i + 1] = v;
      }
      size_t w = 0;
      i2s_write(I2S_NUM_1, tone, sizeof(tone), &w, portMAX_DELAY);
    }
  }
#endif
#endif
  return true;
}

// ---------------------------------------------------------------------------
// Calibrazione: misura il costo di una voce nel caso peggiore (UNISON, tutti gli oscillatori a impulso,
// sub, cross-mod, risonanza) e ne ricava quante voci reggono nell'80% del tempo di un blocco audio.
// Si fa all'avvio, prima che parta l'audio, su un motore di prova separato.
// ---------------------------------------------------------------------------
static float measureVoiceCost(float filterModeNorm) {               // 0.5 = MOOG (normale), 1.0 = passa-banda
  static pv::Engine bench;
  bench.init((float)PV_SR);
  bench.setParam(pv::P_FILT_MODE, filterModeNorm);
  bench.setParam(pv::P_POLY, 0.5f);                                   // UNISON: tutte le voci insieme
  bench.setParam(pv::P_OSC1_WAVE, 1.f); bench.setParam(pv::P_OSC2_WAVE, 1.f);   // impulso = la forma piu' costosa
  bench.setParam(pv::P_SUB, 1.f); bench.setParam(pv::P_MIX_OSC2, 0.8f); bench.setParam(pv::P_MIX_SUB, 0.7f);
  bench.setParam(pv::P_MIX_NOISE, 0.3f); bench.setParam(pv::P_CROSSMOD, 0.5f); bench.setParam(pv::P_RES, 0.6f);
  bench.setParam(pv::P_SUSTAIN, 1.f);
  static float tmp[PV_BLOCK];
  bench.process(tmp, PV_BLOCK);
  bench.noteOn(60, 100);
  for (int i = 0; i < 10; ++i) bench.process(tmp, PV_BLOCK);          // assestamento
  const uint32_t t0 = micros();
  for (int i = 0; i < 40; ++i) bench.process(tmp, PV_BLOCK);
  const float us = (float)(micros() - t0) / 40.f;
  const int nv = bench.activeVoices() > 0 ? bench.activeVoices() : 1;
  return us / (float)nv;
}

static void calibrateVoices() {
  gCalPerVoiceUs = measureVoiceCost(0.5f);
  gCalPerVoiceBpUs = measureVoiceCost(1.f);
  if (gCalPerVoiceBpUs > gCalPerVoiceUs) gCalPerVoiceBpUs = gCalPerVoiceUs;
  Serial.printf("Calibrazione voci: %.0f us per voce nel caso peggiore con il filtro MOOG, %.0f us con il passa-banda\n", gCalPerVoiceUs, gCalPerVoiceBpUs);
}

// Costo di ciascun effetto, acceso da solo con regolazioni impegnative. Serve a calcolare in anticipo quante voci
// restano disponibili quando l'utente accende un effetto.
static void calibrateFx() {
  if (!gFxOk) return;
  static float in[PV_BLOCK], L[PV_BLOCK], R[PV_BLOCK];
  for (int i = 0; i < PV_BLOCK; ++i) in[i] = 0.3f * sinf(0.2f * (float)i);
  for (int e = 0; e < pvfx::FX_COUNT; ++e) {
    pvfx::FxParams p;
    p.choOn = (e == pvfx::FX_CHORUS); p.flgOn = (e == pvfx::FX_FLANGER); p.echoOn = (e == pvfx::FX_ECHO); p.revOn = (e == pvfx::FX_REVERB);
    p.choMix = p.flgMix = p.echoMix = p.revMix = 0.6f; p.echoPing = true; p.revSize = 0.9f; p.echoFb = 0.7f;
    for (int i = 0; i < 12; ++i) gFx.process(in, L, R, PV_BLOCK, p);   // rampa di accensione e assestamento
    const uint32_t t0 = micros();
    for (int i = 0; i < 40; ++i) gFx.process(in, L, R, PV_BLOCK, p);
    gFxCostUs[e] = (float)(micros() - t0) / 40.f;
  }
  gFx.reset();
  Serial.printf("Calibrazione effetti (us per blocco): chorus %.0f  flanger %.0f  eco %.0f  riverbero %.0f\n",
                gFxCostUs[0], gFxCostUs[1], gFxCostUs[2], gFxCostUs[3]);
}

// ---------------------------------------------------------------------------
// Task audio: core 1, priorita' alta, nient'altro
// ---------------------------------------------------------------------------
static void IRAM_ATTR audioTask(void*) {
  static float buf[PV_BLOCK], fxL[PV_BLOCK], fxR[PV_BLOCK], gOutArr[PV_BLOCK];
  static int16_t pcm[PV_BLOCK * 2];
  static int32_t pcm32[PV_BLOCK * 2];
  float gSpk = 0.f, gOut = 0.f;                    // guadagni smussati (~2 ms) per evitare scricchiolii girando le manopole
  float cvPeak = 0.f, fxPeak = 0.f;                // costi misurati, con decadimento lento
  float lastN[pv::P_COUNT];
  for (int i = 0; i < pv::P_COUNT; ++i) lastN[i] = -1.f;
  pvfx::FxParams fxp;
  float tonePh = 0.f;                                // fase del tono di prova (PV_EXT_TEST_TONE)
  float peakHist[8] = {0, 0, 0, 0, 0, 0, 0, 0};      // picchi degli ultimi 8 blocchi, per vedere se l'uscita crolla di colpo
  int peakIdx = 0;
  float ckPrev = 0.f, ckPrevD = 0.f, ckPeak = 0.f;   // rilevatore di clic: salto della derivata del segnale, confrontato con quello recente
  uint32_t tLast = micros();
  for (;;) {
    uint32_t t0 = micros();
    // intervallo tra due blocchi: normalmente 1333 us (e' l'I2S a dare il ritmo). Se supera ~9 ms il buffer DMA
    // (8 blocchi = 10,7 ms) sta per svuotarsi: sarebbe un buco udibile. Si conta per capire se qualcosa disturba l'audio.
    const uint32_t period = t0 - tLast;
    tLast = t0;
    if (period > gMaxPeriodUs) gMaxPeriodUs = period;
    if (period > 9000) ++gXrun;

    synth.process(buf, PV_BLOCK);
#if PV_SCOPE && !PV_DIAG && !PV_SCOPE_POST_FX
    pvscope::push(buf, PV_BLOCK);                  // oscilloscopio: il suono generato (prima degli effetti e dei volumi); una copia in un anello, niente di piu'
#endif
    uint32_t dt = micros() - t0;
    if (dt > gMaxBlockUs) gMaxBlockUs = dt;
    const int nv = synth.activeVoices();
    if (nv > 0) {
      cvPeak *= 0.9995f;
      const float cv = (float)dt / (float)nv;
      if (cv > cvPeak) cvPeak = cv;
      gCostPerVoiceUs = cvPeak;
    }

    // ---- effetti: mono -> stereo. I parametri si riconvertono solo se sono cambiati ----
    if (gFxOk) {
      bool changed = false;
      for (int i = pv::P_REV_ON; i <= pv::P_CHO_MIX; ++i) {                // solo i parametri degli effetti
        const float n = synth.getParam((pv::ParamId)i);
        if (n != lastN[i]) { lastN[i] = n; changed = true; }
      }
      if (changed) fxp.fromNorms(lastN);
      const uint32_t f0 = micros();
      pvfx::FxParams fxOut = fxp;                                          // tasto NO FX del lettore MIDI: gli effetti si spengono (con la loro rampa) solo qui, il preset non cambia
      if (pvplay::dryNow) fxOut.revOn = fxOut.echoOn = fxOut.flgOn = fxOut.choOn = false;
      gFx.process(buf, fxL, fxR, PV_BLOCK, fxOut);
      const uint32_t fdt = micros() - f0;
      fxPeak *= 0.9995f;
      if ((float)fdt > fxPeak) fxPeak = (float)fdt;
      gFxLiveUs = fxPeak;
    } else {
      for (int i = 0; i < PV_BLOCK; ++i) { fxL[i] = buf[i]; fxR[i] = buf[i]; }
    }

    pvdrum::kit.process(fxL, fxR, PV_BLOCK);                       // batteria dei file MIDI (canale 10), dopo gli effetti: asciutta. Senza colpi in corso non fa niente
#if PV_SCOPE && !PV_DIAG && PV_SCOPE_POST_FX
    {                                                                 // oscilloscopio sull'uscita dopo gli effetti (somma dei due canali)
      static float scopeMono[PV_BLOCK];
      for (int i = 0; i < PV_BLOCK; ++i) scopeMono[i] = 0.5f * (fxL[i] + fxR[i]);
      pvscope::push(scopeMono, PV_BLOCK);
    }
#endif
    // volumi: curva quadratica (come in pv_params.h), calcolata qui per non chiamare codice in flash a ogni blocco
    const float sn = synth.getParam(pv::P_SPK_VOLUME), on = synth.getParam(pv::P_VOLUME);
    const float mv = synth.masterVolume();                          // volume generale MIDI (CC7): moltiplica entrambe le uscite
    const float spkT = sn * sn * PV_SPK_MAX * mv;
    const float outT = on * on * PV_EXT_MAX * mv;
    float peak = 0.f;
    for (int i = 0; i < PV_BLOCK; ++i) {
      gSpk += (spkT - gSpk) * 0.01f;
      gOut += (outT - gOut) * 0.01f;
      gOutArr[i] = gOut;
      const float mono = 0.5f * (fxL[i] + fxR[i]);                  // l'altoparlante e' mono: somma dei due canali
      float v = mono * 30000.f * gSpk;
      if (v > 32767.f) v = 32767.f;
      if (v < -32768.f) v = -32768.f;
      int16_t s = (int16_t)v;
      pcm[2 * i] = s;
      pcm[2 * i + 1] = s;
      const float a = fabsf(fxL[i]) > fabsf(fxR[i]) ? fabsf(fxL[i]) : fabsf(fxR[i]);
      if (a > peak) peak = a;
      // Clic: un salto improvviso nella variazione del segnale (derivata seconda) molto piu' grande di quelli recenti. Un suono pulito
      // (seno, triangolo, filtro chiuso) ha variazioni minuscole, quindi anche un piccolo gradino si nota; un'onda a dente di sega
      // luminosa ha spigoli legittimi, che pero' tornano a ogni periodo e alzano la soglia.
#if PV_DIAG
      const float d1 = mono - ckPrev, dd = fabsf(d1 - ckPrevD);
      ckPrev = mono; ckPrevD = d1;
      if (dd > 0.01f && dd > 4.f * ckPeak) ++gClicks;
      ckPeak *= 0.9995f;
      if (dd > ckPeak) ckPeak = dd;
#endif
    }
    ++gAudioBlocks;
    pvmeter::push(fxL, fxR, PV_BLOCK, gSpk > gOut ? gSpk : gOut);   // VU meter: il segnale stereo con il volume piu' alto tra le due uscite (si muove con entrambe le manopole)
    if (peak < 0.0005f) { if (gSilentBlocks < 1000000u) ++gSilentBlocks; } else gSilentBlocks = 0;   // quanto dura il silenzio
#if PV_DIAG
    {                                                                  // interruzione: il picco crolla sotto il 10% della media recente
      float avg = 0.f;                                                 // mentre c'e' almeno una voce attiva (nota tenuta o in rilascio)
      for (int k = 0; k < 8; ++k) avg += peakHist[k];
      avg *= 0.125f;
      if (nv > 0 && avg > 0.05f && peak < 0.1f * avg) ++gDrops;
      peakHist[peakIdx] = peak;
      peakIdx = (peakIdx + 1) & 7;
    }
#endif
    size_t written = 0;
    esp_err_t e = i2s_write(I2S_NUM_0, pcm, sizeof(pcm), &written, portMAX_DELAY);   // bloccante: scandisce il ritmo
    if (e != ESP_OK || written == 0) vTaskDelay(pdMS_TO_TICKS(10));   // mai girare a vuoto: affamerebbe il watchdog
#if PV_EXT_I2S
    if (gExtOk) {                                                      // uscita esterna: STEREO vero, a 32 bit
      for (int i = 0; i < PV_BLOCK; ++i) {
        float l = fxL[i] * gOutArr[i], r = fxR[i] * gOutArr[i];
#if PV_EXT_TEST_TONE
        l = r = 0.25f * sinf(tonePh);                                  // diagnostica: tono puro 440 Hz sull'uscita esterna
        tonePh += 6.2831853f * 440.f / (float)PV_SR;
        if (tonePh > 6.2831853f) tonePh -= 6.2831853f;
#endif
        if (l > 1.f) l = 1.f;
        if (l < -1.f) l = -1.f;
        if (r > 1.f) r = 1.f;
        if (r < -1.f) r = -1.f;
        pcm32[2 * i] = (int32_t)(l * 2147483000.f);
        pcm32[2 * i + 1] = (int32_t)(r * 2147483000.f);
      }
      size_t w2 = 0;
      i2s_write(I2S_NUM_1, pcm32, sizeof(pcm32), &w2, portMAX_DELAY);
    }
#endif
  }
}

// ---------------------------------------------------------------------------
// Avvio di display, touch, encoder, USB e MIDI DIN. Si esegue dal task di controllo, che sta sul core 0: gli interrupt
// di queste periferiche si assegnano al core su cui vengono inizializzate. Fatti da setup() (core 1) interromperebbero
// il task audio a ogni trasferimento verso il display: era la causa piu' probabile degli artefatti mentre si usa il pannello.
// ---------------------------------------------------------------------------
// Modalita' programmazione dal software: riavvia la scheda nel bootloader ROM, cosi' non serve tenere premuto BOOT.
// Si attiva tenendo premuto il titolo DG-SYNTH per 3 secondi. Dopo il riavvio l'IDE vede la porta di programmazione e basta Upload.
// Si esce con un normale RESET (oppure finisce da sola dopo l'upload).
static volatile bool gFlashRemote = false;
static void onFlashRemote() { gFlashRemote = true; }                     // sequenza CC 118 dal MIDI: si esegue nel ciclo di controllo

static void enterFlashMode() {
  synth.allNotesOff();
  pvui::showMessage("FLASH MODE", "CLICK UPLOAD   -   THEN PRESS RESET");
  delay(900);
#if defined(PV_HAVE_FORCE_DOWNLOAD)
  Serial.flush();
  REG_SET_BIT(LP_SYSTEM_REG_SYS_CTRL_REG, LP_SYSTEM_REG_FORCE_DOWNLOAD_BOOT);   // la ROM, al prossimo reset di sistema, entra in download
  esp_rom_software_reset_system();                 // reset di sistema: da qui non si torna
  delay(1500);
#elif defined(PV_HAVE_REBOOT_TO_BOOTLOADER)
  usb_persist_restart(RESTART_BOOTLOADER);         // altrimenti: riavvio nel bootloader del core Arduino, se supportato per questa scheda
  delay(1500);
#endif
  pvui::showMessage("FLASH MODE NOT AVAILABLE", "USE THE BOOT BUTTON");                  // si arriva qui solo se il riavvio non e' disponibile
  delay(2500);
  pvui::restoreScreen();
}

// Stato dell'avvio che sopravvive ai riavvii per crash (non allo spegnimento): vedi pv_bootguard.h
RTC_NOINIT_ATTR static pvboot::State gBootState;
static int gBootLevel = 0;                         // 0 normale, 1 avvio sicuro, 2 senza memoria dei preset, 3 solo audio (dopo crash ripetuti)
static pvboot::Decision gBootInfo = {0, false, 0, 0, false};
static bool gStorageWiped = false;                 // in questo avvio la memoria dei preset e' stata cancellata (numero di formattazione o crash ripetuti)
static bool gBootConfirmed = false;
// Identita' della scheda (ID 00-99 nella flash): nome USB/MIDI "DG-SYNTH.XX" e numero di serie USB unico
static int gDeviceId = 0;
static char gUsbName[16] = "DG-SYNTH.00";
static char gUsbSerial[24] = "";
// Quanto stack e memoria restavano all'ultimo secondo prima di un reset (si legge dopo il riavvio nella schermata SYSTEM): se il crash e' uno stack overflow o
// la fine della memoria, qui si vede. Sta in memoria RTC (sopravvive ai crash, non allo spegnimento).
// Quando scatta il watchdog dei task si registra (in RTC) da quanto tempo ognuno dei nostri task non dava segno di vita: dopo il riavvio la schermata SYSTEM dice chi era fermo.
// Dopo un PANIC (reset con 2 bip): se la build ha il core dump su flash (partizione "coredump" dello schema scelto: c'e' in quasi tutti) se ne legge il riassunto: quale
// task e' andato in panic, a che indirizzo e la catena di chiamate. Si mostra in SYSTEM e si cancella dalla flash (un riassunto per crash).
#if __has_include("esp_core_dump.h")
  #include "esp_core_dump.h"
#endif
#if defined(CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH) && __has_include("esp_core_dump.h")
  #define PV_HAVE_COREDUMP 1
#else
  #define PV_HAVE_COREDUMP 0
#endif
struct PanicInfo { uint32_t magic; char task[17]; uint8_t depth; uint32_t pc; uint32_t bt[4]; };
RTC_NOINIT_ATTR static PanicInfo gPanicRtc;
static const uint32_t PANIC_MAGIC = 0x9A41C007u;
static void readCoreDump() {
#if PV_HAVE_COREDUMP
  if (esp_core_dump_image_check() != ESP_OK) return;                  // nessun crash registrato
  static esp_core_dump_summary_t sum;
  if (esp_core_dump_get_summary(&sum) == ESP_OK) {
    memset(&gPanicRtc, 0, sizeof gPanicRtc);
    gPanicRtc.magic = PANIC_MAGIC;
    strncpy(gPanicRtc.task, sum.exc_task, 16); gPanicRtc.task[16] = 0;
    gPanicRtc.pc = sum.exc_pc;
    // (la catena di chiamate exc_bt_info cambia da una versione all'altra del core: non si usa; bastano il task e l'indirizzo)
  }
  esp_core_dump_image_erase();
#endif
}
struct WdtInfo { uint32_t magic, ctrlAgeMs, webAgeMs, audioBlocksLastSec, stage; };
RTC_NOINIT_ATTR static WdtInfo gWdt;
static WdtInfo gWdtPrev = {0, 0, 0, 0, 0};
static const uint32_t WDT_MAGIC = 0x3D6A11ACu;
static volatile uint32_t gHbCtrl = 0, gAudioBlocksSnap = 0;      // battiti: ctrl (ms dell'ultimo giro) e blocchi audio prodotti nell'ultimo secondo (gAudioBlocks e' piu' in alto)
struct LiveStats { uint32_t magic, web, ctrl, audio, heapFree, heapMin; };
RTC_NOINIT_ATTR static LiveStats gLive;
static LiveStats gLivePrev = {0, 0, 0, 0, 0, 0};
static const uint32_t LIVE_MAGIC = 0x1157A7E5u;
static TaskHandle_t gAudioTask = nullptr;
extern "C" void esp_task_wdt_isr_user_handler(void) {   // chiamata dal watchdog dei task quando scatta (se la versione del core la prevede): registra chi era fermo
  const uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
  gWdt.ctrlAgeMs = now - gHbCtrl;
#if PV_WIFI
  gWdt.webAgeMs = now - pvweb::heartbeat();
#else
  gWdt.webAgeMs = 0;
#endif
  gWdt.audioBlocksLastSec = gAudioBlocksSnap;
  gWdt.stage = gBootState.stage;
  gWdt.magic = WDT_MAGIC;
}
static volatile bool gPumpOn = false;               // il pompaggio di sequencer e MIDI durante i disegni parte solo a interfaccia pronta (prima: pannello e USB non esistono ancora)
static bool gTouchWarn = false;                    // il touch non risponde: avviso rosso sullo schermo (si vede anche senza toccare niente)
static bool gSafeStart = false;                    // avvio pulito richiesto tenendo premuto l'encoder all'accensione
static volatile bool gSafeStartBoot = false;       // lo stesso, ma resta vero per tutta la durata dell'avvio (il WiFi lo guarda dopo qualche secondo)
static char gResetReasonTxt[28] = "?";            // motivo dell'ultimo reset (schermata SYSTEM)
static volatile int gCpuShared = -1;               // carico del core audio in percentuale (per la pagina web)

// Scrittura dei preset di fabbrica: lo schermo mostra l'avanzamento solo se c'e' davvero qualcosa da scrivere (al primo avvio ci vogliono
// alcuni secondi: ogni preset e' un file in flash)
// I preset di fabbrica NON si scrivono piu' in flash all'avvio: si leggono dalla tabella nel firmware (pv_factory.h, vedi FsStore::read). Niente scrittura di massa,
// niente lampeggi blu dello schermo, niente watchdog; FACTORY RESET (menu SETTINGS) formatta la memoria e tornano quelli di fabbrica.

// Bip diagnostici dopo un crash: la scheda non ha un monitor seriale (la porta USB e' del MIDI), quindi dice a suon di bip cosa e' successo.
// Prima il MOTIVO (1 = alimentazione, 2 = crash, 3 = watchdog interrupt, 4 = watchdog task, 5 = altro watchdog), pausa, poi il PUNTO dell'avvio dove
// si era arrivati (1 = START, 2 = DSP, 3 = AUDIO, 4 = DISPLAY, 5 = memoria PRESET, 6 = preset di FABBRICA, 7 = PANNELLO e ultimo suono, 8 = TOUCH e USB, 9 = in funzione).
// Si ascoltano sull'altoparlante e sull'uscita esterna (prima che parta il task audio).
static void playDiagBeeps(int reason, int stage) {
  pvboot::Beep plan[24];
  const int n = pvboot::beepPlan(reason, stage, plan, 24);
  static int16_t p16[PV_BLOCK * 2];
  static int32_t p32[PV_BLOCK * 2];
  float ph = 0.f;
  const float dph = 6.2831853f * 880.f / (float)PV_SR;
  for (int k = 0; k < n; ++k) {
    const int on = plan[k].onMs * PV_SR / 1000 / PV_BLOCK, total = on + plan[k].offMs * PV_SR / 1000 / PV_BLOCK;
    for (int b = 0; b < total; ++b) {
      for (int i = 0; i < PV_BLOCK; ++i) {
        const float v = (b < on) ? sinf(ph) : 0.f;
        ph += dph; if (ph > 6.2831853f) ph -= 6.2831853f;
        p16[2 * i] = p16[2 * i + 1] = (int16_t)(v * 6000.f);
        p32[2 * i] = p32[2 * i + 1] = (int32_t)(v * 200000000.f);
      }
      size_t w = 0;
      i2s_write(I2S_NUM_0, p16, sizeof p16, &w, pdMS_TO_TICKS(100));
#if PV_EXT_I2S
      if (gExtOk) i2s_write(I2S_NUM_1, p32, sizeof p32, &w, pdMS_TO_TICKS(100));
#endif
    }
  }
}

// ---- menu SETTINGS (pv_ui.h): righe della schermata SYSTEM e FACTORY RESET ----
static int menuSysLine(int i, char* out, size_t n) {
  int k = 0;
  if (i == k++) { const uint32_t u = millis() / 1000; snprintf(out, n, "FIRMWARE %s  BUILD %s  UP %02u:%02u:%02u", PV_FW_VERSION, __DATE__, (unsigned)(u / 3600), (unsigned)((u / 60) % 60), (unsigned)(u % 60)); return 1; }
  if (i == k++) { snprintf(out, n, "DEVICE ID %02d  =  %s  (USB MIDI)   TOUCH %s", gDeviceId, gUsbName, pvd::touchOk ? "OK" : "NOT FOUND"); return 1; }
  if (i == k++) { snprintf(out, n, "LAST RESET: %s", gResetReasonTxt); return 1; }
  if (i == k++) {
    // Encoder in diretta: livello grezzo "AB" di ogni ingresso (11 = a riposo, -- = controller spento) e quante volte e' cambiato dall'avvio. Girando un encoder il suo
    // conteggio deve salire: se non sale, il segnale non arriva al pin (cablaggio, massa, pin sbagliato).
    char rs[5][3]; unsigned long ed[5];
    { const uint8_t m = pvi::masterRaw(); rs[0][0] = '0' + ((m >> 1) & 1); rs[0][1] = '0' + (m & 1); rs[0][2] = 0; ed[0] = (unsigned long)pvi::rawEdges(); }
    for (int c = 0; c < 4; ++c) { const uint8_t v = pvi::ctlRaw(c); if (v == 0xFF) { rs[c + 1][0] = rs[c + 1][1] = '-'; } else { rs[c + 1][0] = '0' + ((v >> 1) & 1); rs[c + 1][1] = '0' + (v & 1); } rs[c + 1][2] = 0; ed[c + 1] = (unsigned long)pvi::ctlEdges(c); }
    snprintf(out, n, "ENCODER (AB/CHANGES)  M %s/%lu  1 %s/%lu  2 %s/%lu  3 %s/%lu  4 %s/%lu", rs[0], ed[0], rs[1], ed[1], rs[2], ed[2], rs[3], ed[3], rs[4], ed[4]);
    return 1;
  }
  if (i == k++) { snprintf(out, n, "BOOT LEVEL %d%s  STAGE %s  FORMAT ID %u/%u%s", gBootLevel, gBootLevel ? " SAFE" : "", pvboot::STAGE_NAMES[gBootInfo.crashed && gBootInfo.lastStage < pvboot::ST_N ? gBootInfo.lastStage : 0], (unsigned)storageStoredId(), (unsigned)PV_STORAGE_FORMAT_ID, gStorageWiped ? " ERASED" : ""); return 1; }
#if PV_WIFI
  for (int w = 0; w < 4; ++w) if (i == k++) { pvweb::diagLine(w, out, n); return 1; }
#endif
  if (i == k++) { if (gLivePrev.magic == LIVE_MAGIC) snprintf(out, n, "BEFORE RESET: HEAP %u KB (MIN %u KB)  WEB STACK FREE %u B", (unsigned)(gLivePrev.heapFree / 1024), (unsigned)(gLivePrev.heapMin / 1024), (unsigned)gLivePrev.web); else snprintf(out, n, "BEFORE RESET: NO DATA (POWER-ON START)"); return 1; }
  if (i == k++) { if (gLivePrev.magic == LIVE_MAGIC) snprintf(out, n, "BEFORE RESET: CTRL STACK FREE %u B  AUDIO STACK FREE %u B", (unsigned)gLivePrev.ctrl, (unsigned)gLivePrev.audio); else snprintf(out, n, "BEFORE RESET: NO DATA"); return 1; }
  if (i == k++) { snprintf(out, n, "HEAP %u KB  PSRAM %u KB  AUDIO CPU %d%%  LATE %u", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getFreePsram() / 1024), (int)gCpuShared, (unsigned)gXrun); return 1; }
  if (i == k++) { if (gWdtPrev.magic == WDT_MAGIC) snprintf(out, n, "LAST WDT: CTRL %u MS  WEB %u MS  AUDIO %u BLK/S  STAGE %u", (unsigned)gWdtPrev.ctrlAgeMs, (unsigned)gWdtPrev.webAgeMs, (unsigned)gWdtPrev.audioBlocksLastSec, (unsigned)gWdtPrev.stage); else snprintf(out, n, "LAST WDT: NONE RECORDED"); return 1; }
  if (i == k++) {
#if PV_HAVE_COREDUMP
    if (gPanicRtc.magic == PANIC_MAGIC) snprintf(out, n, "LAST PANIC: TASK %s  PC %08X", gPanicRtc.task, (unsigned)gPanicRtc.pc);
    else snprintf(out, n, "LAST PANIC: NONE RECORDED");
#else
    snprintf(out, n, "LAST PANIC: CORE DUMP NOT ENABLED IN THIS BUILD");
#endif
    return 1;
  }
  return 0;
}
static void menuFactoryReset() {
  const char* const fTitle = pvui::tr("FACTORY RESET", "RIPRISTINO DI FABBRICA");
  pvui::showMessage(fTitle, pvui::tr("RESTORING THE FACTORY PRESETS...", "RIPRISTINO DEI PRESET DI FABBRICA..."));
  delay(400);
  pvd::backlightSet(false);                         // una scrittura in flash fa lampeggiare lo schermo: spento solo per il tempo della formattazione
  const bool okf = gStore.factoryReset();           // una sola formattazione, non 99 scritture
  pvd::backlightSet(true);
  pvui::showMessage(fTitle, okf ? pvui::tr("DONE", "FATTO") : pvui::tr("FLASH ERROR: NOTHING ERASED", "ERRORE FLASH: NIENTE CANCELLATO"));
  delay(1200);
}
static int menuGetId() { return gDeviceId; }
static bool menuSaveId(int id) { return deviceIdSave(id); }
static bool menuSaveCtl(const int16_t* a) { return ctlAssignSave(a); }                  // assegnazione dei controller: dati di sistema (NVS)
static bool menuCtlInfo(int k, char* out, size_t n) { return pvi::ctlInfo(k, out, n); }
static void menuRestart() { delay(400); ESP.restart(); }          // il computer vede la scheda ricomparire con il nome nuovo
static const pvui::MenuHooks gMenuHooks = {menuSysLine, menuFactoryReset, menuGetId, menuSaveId, menuRestart, menuSaveCtl, menuCtlInfo};

// ---- pagina MIDI PLAYER (pv_player.h): quello che tocca SD e rete sta in pv_sd_esp.h ----
static bool playerExport(const pvmf::SeqSnap& s, int mask, int loops) {   // si fotografa il suono di adesso: il WAV si rende con questi parametri anche se poi si girano le manopole
  static pvp::Preset p;
  static float v[pv::P_COUNT];
  pvui::captureCurrent(p);
  for (int i = 0; i < pv::P_COUNT; ++i) v[i] = synth.getParam((pv::ParamId)i);
  return pvsd::requestExport(s, mask, loops, v, p, pvui::slot(), PV_SR, synth.maxVoices(), gFxOk);
}
static void playerWebAddr(char* out, size_t n) {
#if PV_WIFI
  if (pvweb::gConnIp[0]) { snprintf(out, n, "WIFI: http://%s/files", pvweb::gConnIp); return; }
#endif
  if (n) out[0] = 0;
}
static const pvplay::Hooks gPlayerHooks = {pvsd::hState, pvsd::hRequestList, pvsd::hListBusy, pvsd::hListGen, pvsd::hListItems, pvsd::hTakeDirty, pvsd::hRequestLoad, pvsd::hLoadBusy, pvsd::hTakeLoaded, pvsd::hFreeSong, playerExport, pvsd::hExportBusy, pvsd::hExportStatus, playerWebAddr};

// Avviso rosso accanto al titolo: avvio sicuro e/o touch che non risponde. Il touch GT911 puo' non rispondere per cablaggio (un encoder che tiene a massa il suo
// reset o l'interrupt, fili in corto), alimentazione o reset: senza questo avviso lo schermo si vede ma non risponde e non si capisce perche'.
static void applyWarning() {
  char base[24] = "";
  if (gBootLevel >= 1) snprintf(base, sizeof base, "SAFE MODE %d", gBootLevel); else if (gSafeStart) snprintf(base, sizeof base, "SAFE START");
  gTouchWarn = gDisplayOk && !pvd::touchOk;
  char w[32];
  if (gTouchWarn) { if (base[0]) snprintf(w, sizeof w, "%s / NO TOUCH", base); else snprintf(w, sizeof w, "NO TOUCH (CHECK WIRING)"); }
  else snprintf(w, sizeof w, "%s", base);
  pvui::showWarning(w);
}
// Ogni 2 secondi, se il touch non c'e': si controlla se il GT911 e' comparso sul bus (e in quel caso lo si avvia e l'avviso sparisce)
static void touchWatch(uint32_t now) {
  static uint32_t last = 0; static int tries = 0;
  if (!gDisplayOk || pvd::touchOk || tries >= 20 || now - last < 2000) return;
  last = now;
  if (pvd::touchProbe()) { ++tries; if (pvd::touchBegin()) { applyWarning(); pvg::flush(); } }
}

static void uiInit() {
  pvi::begin();                                    // encoder fisico (campionato dal core 0)
  delay(60);
  const bool held = (pvi::buttonDown(millis()) || (delay(25), pvi::buttonDown(millis())));   // pulsante tenuto premuto: avvio pulito
  gSafeStart = held || gBootLevel >= 1;            // dopo crash ripetuti (livello 1 o piu') si parte come in avvio pulito: niente ultimo suono, niente WiFi
  gSafeStartBoot = gSafeStart;
  if (gBootLevel >= 1) pvd::setBacklightLevel(60); // e lo schermo meno luminoso (meno corrente: un avvio che si riavvia di continuo puo' essere un calo di alimentazione)

  bool displayOk = false;
  if (gBootLevel >= 3) Serial.println("Modo ridotto 3: niente display, solo audio e MIDI");
  else { pvboot::mark(gBootState, pvboot::ST_DISPLAY); displayOk = pvd::begin(); }   // display: bus I2C gia' creato da initAudioHw (condiviso con il touch)
  if (displayOk) {
    if (gBootLevel >= 2) Serial.println("Modo ridotto 2: memoria dei preset saltata");
    else {
      pvboot::mark(gBootState, pvboot::ST_STORAGE);
      gStore.begin();                              // flash: preset e ultimo suono
      pvboot::mark(gBootState, pvboot::ST_PRESETS);                // (nessuna scrittura: i preset di fabbrica si leggono dal firmware; il punto resta per la diagnostica)
    }
    pvboot::mark(gBootState, pvboot::ST_PANEL);
    pvui::setDeviceName(gUsbName);                 // il titolo del pannello e' il nome della scheda: DG-SYNTH.XX
    pvui::synthModel = synthModelLoad();           // SETTINGS -> SYNTH MODEL: va letto prima del pannello (ne decide la forma) e del suono
    if (pvui::synthModel < 0 || pvui::synthModel >= pvui::MODEL_N) pvui::synthModel = 0;
    pvui::begin(&synth, &gStore, !gSafeStart);     // ripristina l'ultimo suono (salvo avvio pulito) e disegna il pannello nel framebuffer
    pvui::setMenuHooks(&gMenuHooks);
    pvplay::setHooks(&gPlayerHooks);               // swipe verso il basso: MIDI PLAYER
    pvui::setMeterStyle(meterStyleLoad());         // stile del VU meter (si cambia tenendo premuto il meter)
    pvui::setTouchKnobs(touchKnobsLoad());         // SETTINGS -> TOUCH KNOBS
    pvui::langIt = languageLoad();                 // SETTINGS -> LANGUAGE
    {                                              // DRUM STATION (swipe verso l'alto): pattern salvati. Niente nella flash: i ritmi di fabbrica
      static uint8_t dbuf[sizeof(pvdst::Store)];
      const size_t dn = drumStoreLoad(dbuf, sizeof dbuf);
      pvdst::restore(dn ? dbuf : nullptr, dn);
    }
    {                                            // assegnazione dei controller (dati di sistema nella NVS; la prima volta: l'esempio cutoff, risonanza, quantita' inviluppo filtro, volume)
      static const int16_t cdef[4] = {pv::P_CUTOFF, pv::P_RES, pv::P_FILT_ENV, pv::P_VOLUME};
      int16_t ca[4]; const int how = ctlAssignLoad(ca, cdef);
      if (how == CTL_MIGRATED) ctlAssignSave(ca);           // dati salvati con l'ordine precedente dei controller: riordinati e salvati nel nuovo formato
      pvui::setControllerAssign(ca);
    }
#if PV_WIFI
    pvui::setWifiHooks(&gWifiHooks);
#endif
    applyWarning();                                // avviso: avvio sicuro e/o touch che non risponde
    pvg::flushAll();                               // lo manda al pannello
    pvd::backlightOn();
    pvboot::mark(gBootState, pvboot::ST_TOUCH_USB);
    pvd::touchBegin();
    gDisplayOk = true;
    applyWarning();                                // (ora che si sa se il touch c'e')
    pvg::flushAll();
    Serial.println("[7] display e interfaccia pronti");
  } else {
    Serial.println("DISPLAY NON AVVIATO: continuo senza interfaccia");
  }

#if PV_TEST_SD
  // Se hai gia' un mount della SD funzionante in Galagone, usa quello al posto di questo blocco.
#if defined(SOC_SDMMC_IO_POWER_EXTERNAL)
  if (PV_SD_LDO_CHANNEL >= 0) SD_MMC.setPowerChannel(PV_SD_LDO_CHANNEL);
#endif
  SD_MMC.setPins(PV_SD_CLK, PV_SD_CMD, PV_SD_D0, PV_SD_D1, PV_SD_D2, PV_SD_D3);
  if (SD_MMC.begin("/sdcard", false)) {       // false = bus a 4 bit
    Serial.printf("SD ok: %llu MB\n", SD_MMC.cardSize() / (1024ULL * 1024ULL));
  } else {
    Serial.println("SD: begin() fallita");
  }
#endif

  pvboot::mark(gBootState, pvboot::ST_TOUCH_USB);
  if (pvi::midiRxPin() >= 0) Serial1.begin(31250, SERIAL_8N1, pvi::midiRxPin(), -1);      // (-1 se il pin e' di un controller)
#if PV_MIDI_USB_NATIVE
  usbMidi->begin();
  USB.begin();
#endif
  pvboot::mark(gBootState, pvboot::ST_RUNNING);
  gPumpOn = true;                                  // da qui un ridisegno non ferma piu' sequencer e MIDI
  if (!gSafeStart) pvsd::begin();                  // microSD: il task aspetta che parta il WiFi. Dopo un crash o con l'avvio pulito resta spenta
#if PV_WIFI
  pvweb::setReady();                               // il WiFi parte solo ora (e dopo il suo ritardo): non si sovrappone piu' alla memoria e al display all'avvio
#endif
}

// ---------------------------------------------------------------------------
// Task di controllo: core 0 (MIDI, demo; in futuro LVGL / touch / SD / patch)
// ---------------------------------------------------------------------------
// MIDI Program Change dal computer: richiama il preset (0..127 -> slot 1..99)
static bool onNoteFilter(uint8_t note, bool on) { return pvui::seqFilter(note, on); }   // con il transpose acceso i tasti trasportano la sequenza
// Durante un ridisegno il MIDI si legge lo stesso (vedi drawPump): cio' che disegna o scrive in flash si rimanda alla fine del disegno
static bool gInDrawPump = false;
static int gPendProgram = -1, gPendStep = 0;
static uint8_t gPendSysEx[260];
static size_t gPendSysExLen = 0;
static void onProgramChange(uint8_t prog) { if (gInDrawPump) { gPendProgram = prog; return; } pvui::presetProgram(prog); }
static void onPresetStep(int dir) { if (gInDrawPump) { gPendStep += dir; return; } pvui::presetStepMidi(dir); }

// Invia byte MIDI grezzi (SysEx compreso) alla periferica USB-MIDI, aspettando che il computer svuoti la coda; falso se non li legge
static bool midiSendRaw(const uint8_t* d, size_t n) {
#if PV_MIDI_USB_NATIVE && PV_HAVE_TUD
  size_t off = 0; uint32_t t0 = millis();
  while (off < n) {
    const uint32_t w = tud_midi_stream_write(0, d + off, (uint32_t)(n - off));
    off += w;
    if (w) t0 = millis();
    else { if (millis() - t0 > 400) return false; delay(1); }
  }
  return true;
#else
  (void)d; (void)n; return false;
#endif
}

// Informazioni di rete via USB-MIDI (la pagina dgsynth_receiver.html le chiede con il CC 117): l'indirizzo IP, il nome .local e il segnale
static volatile bool gInfoRequest = false;
static void onInfoRequest() { gInfoRequest = true; }
static void sendNetInfo() {
  char t[64];
#if PV_WIFI
  pvweb::infoText(t, sizeof t);
#else
  snprintf(t, sizeof t, "state=OFF");
#endif
  uint8_t b[80];
  const int n = pvp::sysexText(t, b);
  midiSendRaw(b, (size_t)n);
}

// SysEx in ingresso: per ora le credenziali WiFi dalla pagina dgsynth_receiver.html (F0 7D 'D' 'G' 'S' 10 ...). Si risponde con un testo di esito.
static void onSysEx(const uint8_t* d, size_t n) {
  if (gInDrawPump) { if (n <= sizeof gPendSysEx) { memcpy(gPendSysEx, d, n); gPendSysExLen = n; } return; }
#if PV_WIFI
  if (n > 6 && d[1] == 0x7D && d[2] == 'D' && d[3] == 'G' && d[4] == 'S' && (d[5] == pvnet::SYSEX_WIFI || d[5] == pvnet::SYSEX_WIFI_RESET)) {
    const bool ok = pvweb::onWifiSysex(d, n);
    uint8_t b[40];
    midiSendRaw(b, (size_t)pvp::sysexText(ok ? (d[5] == pvnet::SYSEX_WIFI_RESET ? "wifi=reset" : "wifi=saved") : "wifi=error", b));
  }
#else
  (void)d; (void)n;
#endif
}

#if PV_DUMP_PRESETS
static volatile bool gDumpRequest = false, gDumpSerial = false;
static void onDumpRequest() { gDumpRequest = true; }                      // CC 119 dal MIDI: si esegue nel ciclo di controllo

// Esporta i preset 1..5 come SysEx sulla porta USB-MIDI (li riceve dgsynth_receiver.html)
static void dumpPresetsMidi() {
  static uint8_t buf[pvp::SYSEX_MAX];
  int sent = 0;
  midiSendRaw(buf, (size_t)pvp::sysexAck(buf));          // prima di tutto la conferma: la pagina sa che la richiesta e' arrivata
  delay(10);
  for (int s = 1; s <= 5; ++s) {
    pvp::Preset p;
    const int n = gStore.read(s, p) ? pvp::sysexEncode(p, s, buf) : pvp::sysexEmpty(s, buf);
    if (!midiSendRaw(buf, (size_t)n)) { Serial.printf("Esportazione MIDI: il computer non legge (slot %d)\n", s); break; }
    ++sent;
    delay(30);
  }
  Serial.printf("Esportazione MIDI: inviati %d preset su 5\n", sent);
}

// Stampa i preset 1..5 come testo da copiare: una riga "PRESET n NOME" e una riga "V" con tutti i valori (0..1) nell'ordine dei parametri
static void dumpPresets() {
  static char line[pvp::EXPORT_LINE];
  Serial.println("");
  Serial.println("=== DGSYNTH PRESET EXPORT BEGIN ===");
  Serial.printf("PARAMS %d\n", (int)pv::P_COUNT);
  for (int s = 1; s <= 5; ++s) {
    pvp::Preset p;
    if (!gStore.read(s, p)) { Serial.printf("PRESET %d EMPTY\n", s); continue; }
    Serial.printf("PRESET %d NAME %s\n", s, p.name);
    pvp::exportValues(p, line, sizeof line);
    Serial.printf("V %s\n", line);
    delay(5);
  }
  Serial.println("=== DGSYNTH PRESET EXPORT END ===");
}
#endif

static pv::MidiParser* gMidiDin = nullptr;
static pv::MidiParser* gMidiNat = nullptr;
static void midiPollInputs() {
  if (pvi::midiRxPin() >= 0) while (Serial1.available()) gMidiDin->feed((uint8_t)Serial1.read());
#if PV_MIDI_USB_NATIVE
  { midiEventPacket_t pk; while (usbMidi->readPacket(&pk)) feedUsbPacket(*gMidiNat, pk); }
#endif
}
// Eseguita dal disegno (pvg::idle), una volta al millisecondo: mentre lo schermo si ridisegna il sequencer e le note MIDI restano a tempo. Non disegna niente.
static void drawPump() {
  if (!gPumpOn || gInDrawPump) return;
  const uint32_t now = millis();
  static uint32_t last = 0;
  if (now == last) return;
  last = now;
  gInDrawPump = true;
  pvui::seqTick(now);
  midiPollInputs();
  gInDrawPump = false;
}
static void runPendingMidi() {                      // i comandi MIDI arrivati durante un ridisegno
  if (gPendProgram >= 0) { const int p = gPendProgram; gPendProgram = -1; onProgramChange((uint8_t)p); }
  while (gPendStep > 0) { --gPendStep; onPresetStep(+1); }
  while (gPendStep < 0) { ++gPendStep; onPresetStep(-1); }
  if (gPendSysExLen) { const size_t n = gPendSysExLen; gPendSysExLen = 0; onSysEx(gPendSysEx, n); }
}

static void controlTask(void*) {
  uiInit();                                         // display, touch, encoder, USB, MIDI DIN: tutto su questo core (0)
  pv::MidiParser midi(synth);       // MIDI da UART (presa DIN con optoisolatore)
  pv::MidiParser midiUsb(synth);    // MIDI dal cavo USB (ponte seriale-MIDI sul computer)
  pv::MidiParser midiNat(synth);    // MIDI USB nativo (porta High-speed)
  midi.setProgramCallback(onProgramChange);
  midiUsb.setProgramCallback(onProgramChange);
  midiNat.setProgramCallback(onProgramChange);
  midi.setNoteFilter(onNoteFilter);
  midiUsb.setNoteFilter(onNoteFilter);
  midiNat.setNoteFilter(onNoteFilter);
  midi.setInfoCallback(onInfoRequest);
  midiUsb.setInfoCallback(onInfoRequest);
  midiNat.setInfoCallback(onInfoRequest);
  midi.setSysExCallback(onSysEx);
  midiUsb.setSysExCallback(onSysEx);
  midiNat.setSysExCallback(onSysEx);
  midi.setFlashCallback(onFlashRemote);              // modalita' programmazione anche da remoto (pagina dgsynth_receiver.html), senza toccare la scheda
  midiUsb.setFlashCallback(onFlashRemote);
  midiNat.setFlashCallback(onFlashRemote);
#if PV_DUMP_PRESETS
  midi.setDumpCallback(onDumpRequest);
  midiUsb.setDumpCallback(onDumpRequest);
  midiNat.setDumpCallback(onDumpRequest);
#endif
  midi.setPresetStepCallback(onPresetStep);
  midiUsb.setPresetStepCallback(onPresetStep);
  midiNat.setPresetStepCallback(onPresetStep);
  gMidiDin = &midi;
  gMidiNat = &midiNat;
  pvg::setIdle(drawPump);                           // da qui in poi un ridisegno non ferma piu' sequencer e MIDI
#if PV_DEMO_ARP
  static const uint8_t arp[] = {48, 55, 60, 63, 67, 63, 60, 55};
  int step = 0, prev = -1;
  uint32_t lastNote = 0;
  P(pv::P_OSC2_RANGE, 1.f / 3.f);
  P(pv::P_MIX_OSC2, 0.8f);
  P(pv::P_SUB, 1.f / 3.f);
  P(pv::P_MIX_SUB, 0.7f);
  P(pv::P_CUTOFF, 0.5f);
  P(pv::P_RES, 0.55f);
  P(pv::P_FILT_ENV, 0.8f);
  P(pv::P_ATTACK, 0.15f);
  P(pv::P_DECAY, 0.65f);
  P(pv::P_SUSTAIN, 0.3f);
  P(pv::P_RELEASE, 0.6f);
#endif
  uint32_t safeUntil = millis() + 6000;
  uint32_t lastTouch = 0, lastPoll = 0, lastStats = 0, lastSeen = 0, lastBtn = 0, lastAuto = 0, lastSys = 0, lastSlew = 0;
  int cpuPct = -1;
  uint32_t lastXrun = 0;
  int capPenalty = 0;                               // voci tolte dopo buchi audio veri (non si recuperano da sole)
  bool touching = false;
  int tlx = 0, tly = 0;
  for (;;) {
    uint32_t now = millis();
    gHbCtrl = now;                                   // battito del task di controllo (watchdog)
    { static uint32_t lastLive = 0;                  // ogni secondo: stack rimasto ai tre task e memoria libera, in RTC
      if (now - lastLive >= 1000) {
        lastLive = now;
#if PV_WIFI
        gLive.web = pvweb::webStackFree();
#else
        gLive.web = 0;
#endif
        gLive.ctrl = (uint32_t)uxTaskGetStackHighWaterMark(nullptr); gLive.audio = gAudioTask ? (uint32_t)uxTaskGetStackHighWaterMark(gAudioTask) : 0;
        { static uint32_t prevBlocks = 0; const uint32_t b = gAudioBlocks; gAudioBlocksSnap = b - prevBlocks; prevBlocks = b; }       // blocchi audio nell'ultimo secondo (a 48 kHz: circa 750)
        gLive.heapFree = ESP.getFreeHeap(); gLive.heapMin = ESP.getMinFreeHeap(); gLive.magic = LIVE_MAGIC;
      } }
    if (!gBootConfirmed && now > 12000) { gBootConfirmed = true; pvboot::confirm(gBootState); Serial.println("Avvio confermato: 12 s di funzionamento regolare"); }   // finisce la scala dei livelli
    midiPollInputs();
    runPendingMidi();
    if (gInfoRequest) { gInfoRequest = false; sendNetInfo(); }                           // la pagina chiede l'indirizzo di rete
    if (gFlashRemote) { gFlashRemote = false; enterFlashMode(); }                        // richiesta arrivata dal MIDI
#if PV_DUMP_PRESETS
    if (gDumpRequest) { gDumpRequest = false; dumpPresetsMidi(); }                      // richiesta arrivata dal MIDI (CC 119): si risponde sul MIDI
    if (gDumpSerial) { gDumpSerial = false; dumpPresets(); }                            // lettera D sul monitor seriale: si risponde sulla seriale
#endif
#if PV_MIDI_USB_SERIAL
  #if PV_DUMP_PRESETS
    while (Serial.available()) { const int ch = Serial.read(); if (ch == 'D' || ch == 'd') gDumpSerial = true; else midiUsb.feed((uint8_t)ch); }
  #else
    while (Serial.available()) midiUsb.feed((uint8_t)Serial.read());
  #endif
#endif

    if (gDisplayOk) {
      pvui::seqTick(now);                                // sequencer: note accese e spente al momento giusto
#if PV_WIFI
      {                                                  // comandi arrivati dalla rete (pannello web): si eseguono qui, come se venissero dal MIDI o dall'encoder
        pvnet::Cmd c;
        for (int guard = 0; guard < 8 && pvweb::gCmdQ.pop(c); ++guard) {
          switch (c.type) {
            case pvnet::CMD_LOAD: pvui::remoteLoad(c.a); break;
            case pvnet::CMD_SAVE: pvui::remoteSave(c.a, c.name); break;
            case pvnet::CMD_STEP: pvui::presetStep(c.a); break;
            case pvnet::CMD_SEQ: if ((c.a != 0) != pvui::seq.running()) pvui::seqToggle(now); break;
            default: break;
          }
        }
      }
#endif
      if (pvui::takeFlashRequest()) enterFlashMode();
      if (gSafeStart && now > safeUntil) { gSafeStart = false; pvui::clearWarning(); }      // la scritta SAFE START resta 6 s
      if (now - lastSlew >= 2) { lastSlew = now; pvui::slewTick(); }     // i valori girati con l'encoder arrivano al suono con una rampa, non a gradini
      if (now - lastTouch >= 10) {                       // tocco: 100 letture al secondo
        lastTouch = now;
        int lx = 0, ly = 0, rx = 0, ry = 0;
        bool d = pvd::readTouch(lx, ly, &rx, &ry);
        if (d) {
#if PV_TOUCH_DEBUG && !PV_MIDI_USB_SERIAL
          if (!touching && Serial) Serial.printf("Touch: raw=(%d,%d) -> UI=(%d,%d)\n", rx, ry, lx, ly);
#endif
          lastSeen = now; touching = true; tlx = lx; tly = ly;
        } else if (touching && now - lastSeen > 40) {    // filtra i buchi di una lettura
          touching = false;
        }
        pvui::keysTouch(touching ? pvd::fingerN : 0, pvd::fingerX, pvd::fingerY, now);   // pagina KEYS: tutte le dita, per gli accordi
        pvui::drumPads(pvd::touchFresh, pvd::freshN, pvd::fingerX, pvd::fingerY, now);   // DRUM STATION, pad: solo i rapporti nuovi (un dito alzato si vede subito)
        pvui::pointer(touching, tlx, tly, now);
      }
#if PV_DIAG
      pvi::setEnabled(pvui::diagMode != 4);              // diagnostica D4: lettura dell'encoder spenta del tutto
      pvui::setDiagRaw(pvi::rawEdges());                 // transizioni grezze dei contatti (contatore B)
#endif
      int det = pvi::takeDetents();                      // encoder: valore del controllo selezionato
      if (det) { pvui::encoder(det, now); pvg::flush(); }
      touchWatch(now);                                   // touch assente: si riprova ogni 2 secondi
      for (int k = 0; k < pvi::CTL_N; ++k) {             // i 4 controller aggiuntivi: ognuno muove il parametro che gli e' assegnato
        const int cd = pvi::takeCtlDetents(k);
        if (cd) { pvui::controller(k, cd, now); pvg::flush(); }
      }
      if (now - lastBtn >= 10) {
        lastBtn = now;
        pvui::encoderButton(pvi::buttonDown(now), now);
        pvg::flush();
      }
      if (now - lastPoll >= 30) { lastPoll = now; pvui::poll(now); }   // aggiorna il display a blocchi ogni 30 ms (selezione, manopole mosse da encoder o da CC MIDI)
      if (now - lastSys >= 500) {                        // limitatore di voci e stato di sistema sul display
        lastSys = now;
        const float budget = (float)(PV_BLOCK * 1000000 / PV_SR);
        float fxPred = 0.f;                              // costo previsto degli effetti attualmente accesi (dalla calibrazione)
        if (synth.getParam(pv::P_CHO_ON) > 0.5f) fxPred += gFxCostUs[pvfx::FX_CHORUS];
        if (synth.getParam(pv::P_FLG_ON) > 0.5f) fxPred += gFxCostUs[pvfx::FX_FLANGER];
        if (synth.getParam(pv::P_ECHO_ON) > 0.5f) fxPred += gFxCostUs[pvfx::FX_ECHO];
        if (synth.getParam(pv::P_REV_ON) > 0.5f) fxPred += gFxCostUs[pvfx::FX_REVERB];
        // Un buco audio vero (blocco in ritardo di oltre 9 ms) toglie una voce in modo permanente.
        if (gXrun > lastXrun && capPenalty < 4) { ++capPenalty; }
        lastXrun = gXrun;
        // Il limite si ricava SOLO dalla calibrazione e dagli effetti accesi (niente misure dal vivo, che il display
        // falserebbe): cosi' non cambia da solo mentre si suona. Si abbassa subito solo se e' davvero troppo alto; altrimenti
        // si aggiorna quando c'e' silenzio, cosi' nessuna voce sparisce ne' compare nel mezzo di una nota.
        const float fm = synth.getParam(pv::P_FILT_MODE);
        const float perVoice = (fm > 0.75f) ? gCalPerVoiceBpUs : gCalPerVoiceUs;                        // il MOOG (normale) costa piu' del passa-banda
        const int capPref = (int)((0.80f * budget - fxPred) / perVoice) - capPenalty;
        const int capSafe = (int)((0.95f * budget - fxPred) / perVoice) - capPenalty;
        const int capNow = synth.maxVoices();
        if (capNow > capSafe) synth.setMaxVoices(capSafe);
        else if (capNow != capPref && gSilentBlocks > 400) synth.setMaxVoices(capPref);
        int usb = -1;
#if PV_MIDI_USB_NATIVE && PV_HAVE_TUD
        usb = tud_mounted() ? 1 : 0;
#endif
        int ext = -1;
#if PV_EXT_I2S
        ext = gExtOk ? 1 : 0;
#endif
#if PV_DIAG
        pvui::setDiagClicks(gClicks);
        pvui::setDiagDrops(gDrops);
#endif
        gCpuShared = cpuPct;
#if PV_WIFI
        pvui::setNetText(pvweb::screenText());          // l'indirizzo IP accanto al titolo
#endif
        pvui::setSystem(cpuPct, usb, ext, synth.getParam(pv::P_POLY) > 0.1f ? synth.maxVoices() : 0,   // voci: si mostrano in UNISON e POLY
                        (int)gXrun, (int)(gMaxPeriodUs / 100));
        pvg::flush();
      }
      if (now - lastAuto >= 250) {                       // ultimo suono: si salva da solo a manopole ferme e senza note
        lastAuto = now;
        { static bool sysSave = false;                   // stile del VU meter o TOUCH KNOBS cambiati: come l'ultimo suono, si scrive in flash solo a uscita muta
          if (pvui::takeSysSave()) sysSave = true;
          if (sysSave && synth.idle() && gSilentBlocks > 600) {
            const bool meterOk = meterStyleSave(pvui::meterStyle), touchOk = touchKnobsSave(pvui::touchKnobs);
            const bool langOk = languageSave(pvui::langIt), modelOk = synthModelSave(pvui::synthModel);
            sysSave = !(meterOk && touchOk && langOk && modelOk);
          } }
        { static bool drumSave = false;                  // DRUM STATION cambiata: anche lei si scrive solo a uscita muta (batteria ferma e code finite)
          if (pvdst::takeSave()) drumSave = true;
          if (drumSave && !pvdst::running && synth.idle() && gSilentBlocks > 600) drumSave = !drumStoreSave(&pvdst::st, sizeof pvdst::st); }
        pvp::Preset cur;
        pvp::capture(synth, cur);
        // la scrittura in flash ferma per qualche decina di ms il codice che sta in flash: si fa solo dopo alcuni secondi di
        // calma e con l'uscita muta da un po'
        // (compresa la coda di eco e riverbero), cosi' non puo' creare buchi nel suono
        if (gAuto.tick(now, cur.v, pv::P_COUNT, pvui::slot(), synth.idle() && gSilentBlocks > 600)) {
          pvui::captureCurrent(cur);
#if PV_SAVE_BLANK_BACKLIGHT
          pvd::backlightSet(false);                      // opzionale: spegne il pannello durante la scrittura (si vedrebbe uno sfarfallio)
#endif
          const bool savedOk = gStore.writeLast(cur, pvui::slot());
#if PV_SAVE_BLANK_BACKLIGHT
          delay(40);
          pvd::backlightSet(true);
#endif
          gAuto.saved(savedOk);
        }
      }
    }
#if PV_DEMO_ARP
    if (now - lastNote >= 220) {
      lastNote = now;
      if (prev >= 0) synth.noteOff((uint8_t)prev);
      prev = arp[step];
      synth.noteOn((uint8_t)prev, 100);
      step = (step + 1) & 7;
      P(pv::P_CUTOFF, 0.5f + 0.15f * sinf(now * 0.0015f));
    }
#endif
    if (now - lastStats > 2000) {
      lastStats = now;
      uint32_t m = gMaxBlockUs;
      gMaxBlockUs = 0;
      uint32_t budget = (uint32_t)(PV_BLOCK * 1000000 / PV_SR);
#if !PV_MIDI_USB_SERIAL
      if (Serial) Serial.printf("blocco audio: max %lu us su %lu us disponibili\n", (unsigned long)m, (unsigned long)budget);
#endif
      cpuPct = (int)(m * 100 / budget);
      gMaxPeriodUs = 0;                                  // il massimo dell'intervallo tra i blocchi riparte ogni 2 s
    }
    vTaskDelay(1);
  }
}

void setup() {
  gDeviceId = deviceIdLoad();                                    // ID 00-99, permanente (menu SETTINGS -> DEVICE ID)
  pvdev::usbName(gDeviceId, gUsbName, sizeof gUsbName);          // "DG-SYNTH.07"
  pvdev::usbSerial(gDeviceId, ESP.getEfuseMac(), gUsbSerial, sizeof gUsbSerial);   // unico per ogni scheda (ID + MAC): il computer non le scambia tra loro
#if PV_MIDI_USB_NATIVE
  USB.productName(gUsbName);             // da impostare prima di USB.begin(): e' il nome che il computer mostra
  USB.manufacturerName("DG");
  USB.serialNumber(gUsbSerial);          // macOS e Windows ricordano nome e impostazioni di un dispositivo per (VID, PID, numero di serie)
  usbMidi = new USBMIDI(gUsbName);       // anche il nome dell'interfaccia MIDI: DG-SYNTH.XX
#endif
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== DG-SYNTH: avvio ===");
  {
    int rr = (int)esp_reset_reason();
    const char* rn = rr == 1 ? "accensione" : rr == 3 ? "software" : rr == 4 ? "panic" : rr == 5 ? "watchdog interrupt" :
                     rr == 6 ? "watchdog task" : rr == 9 ? "BROWNOUT (alimentazione)" : "altro";
    Serial.printf("motivo ultimo reset: %d (%s)\n", rr, rn);
    {                                                // lo stesso, per la schermata SYSTEM del menu
      const char* t = rr == 1 ? "POWER ON" : rr == 2 ? "EXTERNAL PIN" : rr == 3 ? "SOFTWARE RESTART" : rr == 4 ? "PANIC (CRASH)" : rr == 5 ? "INTERRUPT WATCHDOG" :
                      rr == 6 ? "TASK WATCHDOG" : rr == 7 ? "WATCHDOG" : rr == 9 ? "BROWNOUT (POWER SUPPLY)" : rr == 11 ? "USB" : rr == 12 ? "JTAG" : "OTHER";
      snprintf(gResetReasonTxt, sizeof gResetReasonTxt, "%s", t);
    }
  }

  readCoreDump();                                             // se c'e' un panic registrato: task e indirizzo (poi si cancella)
  if (gWdt.magic == WDT_MAGIC) gWdtPrev = gWdt;               // il watchdog dei task e' scattato prima del riavvio: chi era fermo
  gWdt.magic = 0;
  if (gLive.magic == LIVE_MAGIC) gLivePrev = gLive;           // i valori dell'ultimo secondo di vita prima del riavvio
  gLive.magic = 0;
  {                                                // protezione dai riavvii a catena (pv_bootguard.h): che livello di avvio e cosa e' successo
    const int rr = (int)esp_reset_reason();
    gBootInfo = pvboot::decide(gBootState, pvboot::isCrashReason(rr), rr);
    gBootLevel = gBootInfo.level;
    if (gBootInfo.crashed) Serial.printf("Avvio precedente finito male: motivo %d, punto \"%s\"; livello di avvio %d\n", rr, pvboot::STAGE_NAMES[gBootInfo.lastStage < pvboot::ST_N ? gBootInfo.lastStage : 0], gBootLevel);
    gStorageWiped = storageFormatGuard(PV_STORAGE_FORMAT_ID, gBootInfo.wipeStorage);      // numero di formattazione cambiato (o crash ripetuti sui preset): memoria cancellata
  }
  pvboot::mark(gBootState, pvboot::ST_DSP);
  synth.init((float)PV_SR);
  pvdrum::kit.init((float)PV_SR);
  Serial.println("[0] motore DSP inizializzato");
  {                                                // memoria degli effetti: linee di ritardo in PSRAM (circa 430 KB)
    const size_t fxFloats = pvfx::Effects::memoryFloats((float)PV_SR);
    float* mem = (float*)heap_caps_malloc(fxFloats * sizeof(float), MALLOC_CAP_SPIRAM);
    gFxOk = mem && gFx.init((float)PV_SR, mem, fxFloats);
    Serial.printf("Effetti: %s (%u KB)\n", gFxOk ? "pronti" : "NON DISPONIBILI (memoria)", (unsigned)(fxFloats * sizeof(float) / 1024));
  }
  calibrateVoices();
  calibrateFx();
  {                                                // limite iniziale di voci dalla calibrazione (il limitatore lo affina poi dal vivo)
    int cap0 = (int)(0.80f * (float)(PV_BLOCK * 1000000 / PV_SR) / gCalPerVoiceUs);
    synth.setMaxVoices(cap0);
    Serial.printf("Voci massime iniziali: %d\n", synth.maxVoices());
  }

  pvboot::mark(gBootState, pvboot::ST_AUDIO);
  bool audioOk = initAudioHw();
  if (audioOk && gBootInfo.crashed) playDiagBeeps(gBootInfo.beepReason, gBootInfo.lastStage);       // dopo un crash: motivo e punto a suon di bip
  if (!audioOk) Serial.println("AUDIO NON AVVIATO: vedi l'ultimo passo [n] stampato sopra.");

  if (audioOk) xTaskCreatePinnedToCore(audioTask, "audio", 8192, nullptr, configMAX_PRIORITIES - 2, &gAudioTask, 1);
  xTaskCreatePinnedToCore(controlTask, "ctrl", 16384, nullptr, 3, nullptr, 0);   // core 0: qui parte anche l'interfaccia (uiInit)
  gAudioOk = audioOk;
#if PV_WIFI
  pvweb::Hooks h;
  h.stats = [](pvnet::NetStatus& s) {                                   // completa lo stato di rete per la pagina di stato (letture soltanto)
    s.cpu = gCpuShared; s.xrun = (int)gXrun; s.voices = synth.getParam(pv::P_POLY) > 0.1f ? synth.maxVoices() : 0;
#if PV_MIDI_USB_NATIVE && PV_HAVE_TUD
    s.usbMidi = tud_mounted();
#endif
    s.seqRunning = pvui::seq.running(); s.slot = pvui::curSlot;
    strncpy(s.preset, pvui::curName, sizeof s.preset - 1);
  };
  h.allow = []() { return !gSafeStartBoot; };
  h.getParam = [](int id) { return synth.getParam((pv::ParamId)id); };                       // atomiche: sicure da altri task
  h.setParam = [](int id, float v) { synth.setParam((pv::ParamId)id, v); };                  // come un CC MIDI: l'interfaccia se ne accorge da sola
  h.state = [](pvnet::StateIn& s) {                                      // stato per il pannello web
    s.run = pvui::seq.running(); s.step = pvui::seq.step(); s.slot = pvui::curSlot; s.name = pvui::curName; s.dirty = pvui::presetDirty();
    s.model = pvui::synthModel;                                          // la pagina mostra il pannello del modello scelto (DG-SYNTH o PROPHET-5)
    s.cpu = gCpuShared; s.xr = (int)gXrun; s.vo = synth.getParam(pv::P_POLY) > 0.1f ? synth.maxVoices() : 0;
#if PV_MIDI_USB_NATIVE && PV_HAVE_TUD
    s.usb = tud_mounted();
#endif
  };
  pvweb::setDeviceId(gDeviceId);                                         // nome sulla rete: dgsynth-XX
  pvweb::begin(h);
#endif
  Serial.println("[6] task avviati");
}

void loop() {
  if (!gAudioOk) Serial.println("(audio non avviato: guarda i messaggi [1]-[5] all'avvio)");
  vTaskDelay(pdMS_TO_TICKS(2000));            // il lavoro e' tutto nei due task
}
