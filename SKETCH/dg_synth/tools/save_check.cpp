// Test sul PC: g++ -std=c++17 -O0 -g -I.. save_check.cpp -o save_check
#include <cassert>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include "pv_ui.h"

static pv::Engine engine;
static uint16_t framebuffer[pvg::PW * pvg::PH];
static bool writeOk = false;
static int writes = 0;
static int16_t persisted[pvctl::N];
static bool saveControllers(const int16_t* assign) {
  ++writes;
  if (!writeOk) return false;
  std::memcpy(persisted, assign, sizeof persisted);
  return true;
}

struct LastStore : pvp::Store {
  bool fail = true;
  pvp::Preset last{};
  int lastSlot = 1, attempts = 0;
  bool available() override { return true; }
  bool read(int, pvp::Preset&) override { return false; }
  bool write(int, const pvp::Preset&) override { return false; }
  bool readLast(pvp::Preset& p, int& slot) override { p = last; slot = lastSlot; return true; }
  bool writeLast(const pvp::Preset& p, int slot) override {
    ++attempts;
    if (fail) return false;
    last = p; lastSlot = slot;
    return true;
  }
};

static void checkAutoSaver() {
  LastStore storage;
  pvp::defaults(storage.last, "ORIGINAL");
  pvp::Preset current = storage.last;
  pvp::AutoSaver saver;
  assert(!saver.tick(0, current.v, pv::P_COUNT, 1, true));
  current.v[pv::P_CUTOFF] = 0.123f;
  assert(!saver.tick(100, current.v, pv::P_COUNT, 2, true));
  assert(!saver.tick(6099, current.v, pv::P_COUNT, 2, true));
  assert(!saver.tick(6100, current.v, pv::P_COUNT, 2, false)); // si aspetta il silenzio
  assert(saver.tick(6100, current.v, pv::P_COUNT, 2, true));
  saver.saved(storage.writeLast(current, 2));
  assert(storage.attempts == 1 && storage.lastSlot == 1);
  assert(saver.tick(6350, current.v, pv::P_COUNT, 2, true)); // errore: resta da salvare
  storage.fail = false;
  saver.saved(storage.writeLast(current, 2));
  assert(storage.attempts == 2 && storage.lastSlot == 2);
  assert(!std::memcmp(storage.last.v, current.v, sizeof current.v));
  assert(!saver.tick(6600, current.v, pv::P_COUNT, 2, true)); // riuscito: nessun duplicato
}

int main() {
  checkAutoSaver();
  engine.init(48000.f);
  pvg::init(framebuffer, nullptr);
  pvui::eng = &engine;
  pvui::buildLayout();
  pvui::MenuHooks hooks{};
  hooks.saveCtl = saveControllers;
  pvui::setMenuHooks(&hooks);
  float before[pv::P_COUNT];
  for (int i = 0; i < pv::P_COUNT; ++i) before[i] = engine.getParam((pv::ParamId)i);

  pvui::ctlParam[0] = pv::P_CUTOFF;
  pvui::menuUi.ctlDirty = true;
  pvui::ctlSaveIfDirty();
  assert(writes == 1 && pvui::menuUi.ctlSaveBad);
  assert(pvui::menuUi.ctlDirty);

  // Riaprire CONTROLLER ASSIGN non deve dimenticare una scrittura fallita.
  pvui::menuUi.state = pvui::MN_MAIN;
  pvui::menuAction(pvui::MB_CTL, 1000);
  assert(pvui::menuUi.ctlDirty && pvui::menuUi.ctlSaveBad);
  pvui::ctlSaveIfDirty();
  assert(writes == 2 && pvui::menuUi.ctlDirty);

  writeOk = true;
  pvui::ctlSaveIfDirty();
  assert(writes == 3 && !pvui::menuUi.ctlDirty && !pvui::menuUi.ctlSaveBad);
  assert(!std::memcmp(persisted, pvui::ctlParam, sizeof persisted));
  pvui::ctlSaveIfDirty();
  assert(writes == 3);

  // Le frecce salvano subito, anche senza un precedente ctlDirty.
  writeOk = false;
  pvui::ctlSave();
  assert(pvui::menuUi.ctlDirty && pvui::menuUi.ctlSaveBad);
  for (int i = 0; i < pv::P_COUNT; ++i) assert(before[i] == engine.getParam((pv::ParamId)i));
  std::puts("Salvataggi controller: OK; parametri audio invariati");
}
