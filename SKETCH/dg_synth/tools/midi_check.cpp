// Test sul PC: g++ -std=c++17 -O2 -I.. midi_check.cpp -o midi_check
// Eseguire senza -DNDEBUG: i controlli usano assert.
#include <cassert>
#include <cstdio>
#include "pv_midi.h"

static pv::Engine engine;
static int programs = 0;
static void program(uint8_t) { ++programs; }

int main() {
  pv::MidiParser midi(engine);
  midi.setProgramCallback(program);
  auto packet = [&](uint8_t cin, uint8_t a, uint8_t b = 0, uint8_t c = 0) {
    pv::feedUsbMidiPacket(midi, cin, a, b, c);
  };
  const uint8_t commonTypes[] = {0x2, 0x3};
  for (uint8_t cin : commonTypes) {
    packet(0xC, 0xC0, 4);
    const int before = programs;
    packet(cin, cin == 0x2 ? 0xF1 : 0xF2, 1, 2);
    midi.feed(5);  // dato isolato: il system common ha cancellato il running status
    assert(programs == before);
  }
  packet(0xC, 0xC0, 6);
  const int before = programs;
  packet(0xF, 0xF8);  // il clock real-time invece conserva il running status
  midi.feed(7);
  assert(programs == before + 1);
  std::puts("MIDI USB: OK");
}
