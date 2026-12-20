// Test sul PC: g++ -std=c++17 -O2 -I.. regression_check.cpp -o regression_check
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "pv_midifile.h"
#include "pv_netlogic.h"

static void checkDuration() {
  pvmf::SeqSnap seq;
  seq.len = 4;
  seq.stepMs = 125;
  seq.note[0] = 60;
  seq.note[1] = seq.note[2] = seq.note[3] = -1;
  uint8_t bytes[pvmf::SMF_MAX];
  const size_t n = pvmf::writeSmf(seq, 2, bytes);
  pvmf::Song song;
  assert(pvmf::parse(bytes, n, song, std::malloc, std::free, nullptr) == pvmf::PR_OK);
  assert(song.notes == 2);
  assert(song.n == 4);  // i marcatori di fine traccia non sono eventi musicali
  assert(song.durMs == 1000);
  static pv::Engine engine;
  pvmf::Player player;
  player.begin(&engine);
  player.setSong(song);
  player.play(0);
  for (uint32_t t = 0; t <= 750; t += 250) player.tick(t);
  player.pause();
  player.play(1000);  // riprende dalla pausa finale, senza ricominciare il brano
  assert(player.posMs() == 750);
  player.tick(1250);
  assert(!player.playing() && player.takeEnded());
  player.play(1500);
  assert(player.posMs() == 0);  // dopo la fine effettiva, PLAY ricomincia
  player.stop();
  std::free(song.ev);

  // Le tracce simultanee (formato 1) e quelle consecutive (formato 2)
  // devono conservare la durata, senza aggiungere marcatori alla riproduzione.
  uint8_t multi[2 * pvmf::SMF_MAX];
  std::memcpy(multi, bytes, n);
  std::memcpy(multi + n, bytes + 14, n - 14);
  multi[11] = 2;
  for (uint8_t format = 1; format <= 2; ++format) {
    multi[9] = format;
    assert(pvmf::parse(multi, 2 * n - 14, song, std::malloc, std::free, nullptr) == pvmf::PR_OK);
    assert(song.n == 8);
    assert(song.durMs == (format == 1 ? 1000u : 2000u));
    std::free(song.ev);
  }
}

static void checkSmallBuffers() {
  float v[] = {0.5f};
  pvnet::StateIn state{};
  state.v = v;
  state.nv = 1;
  state.name = "TEST";
  state.ip = "127.0.0.1";
  state.host = "dgsynth";
  state.fw = "1.0";
  char out[2048];
  const int full = pvnet::formatState(out, sizeof out, state);
  assert(full > 0);
  // Lo spazio dichiarato e' seguito da byte sentinella: nessuna scrittura oltre il limite.
  for (size_t cap = 0; cap <= (size_t)full + 1; ++cap) {
    std::memset(out, '@', sizeof out);
    const int result = pvnet::formatState(out, cap, state);
    assert(result == (cap > (size_t)full ? full : -1));
    for (size_t i = cap; i < sizeof out; ++i) assert(out[i] == '@');
  }
  assert(pvnet::formatState(nullptr, 0, state) == -1);
}

static void checkEscapedNames() {
  pvnet::NetStatus status{};
  std::memset(status.preset, '\x01', sizeof status.preset - 1);
  std::memset(status.ssid, '\x02', sizeof status.ssid - 1);
  char out[4096];
  assert(pvnet::formatStatus(out, sizeof out, status) > 0);
  std::string expected = "\"ssid\":\"";
  for (size_t i = 0; i < sizeof status.ssid - 1; ++i) expected += "\\u0002";
  expected += '"';
  assert(std::strstr(out, expected.c_str()));
  expected = "\"name\":\"";
  for (size_t i = 0; i < sizeof status.preset - 1; ++i) expected += "\\u0001";
  expected += '"';
  assert(std::strstr(out, expected.c_str()));
  pvnet::StateIn state{};
  state.name = status.preset;
  assert(pvnet::formatState(out, sizeof out, state) > 0);
  assert(std::strstr(out, expected.c_str()));
  const std::string tooLong(200, 'a');
  state.name = tooLong.c_str();
  assert(pvnet::formatState(out, sizeof out, state) == -1);
}

int main(int argc, char** argv) {
  assert(argc == 2);
  if (!std::strcmp(argv[1], "duration")) checkDuration();
  else if (!std::strcmp(argv[1], "buffers")) checkSmallBuffers();
  else if (!std::strcmp(argv[1], "escaping")) checkEscapedNames();
  else return 2;
  std::puts("OK");
}
