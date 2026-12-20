// Test sul PC: g++ -std=c++17 -O0 -g -I.. security_check.cpp -o security_check
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include "pv_websafe.h"

int main() {
  using namespace pvwebsafe;
  assert(!authorized("", ""));
  assert(!authorized("", "example-test-key"));
  assert(!authorized("example-test-key", ""));
  assert(!authorized("example-test-key", "wrong"));
  assert(authorized("example-test-key", "example-test-key"));
  for (const char* h : {"192.0.2.1", "192.0.2.1:80", "dgsynth-07", "DGSYNTH-07.local:80"})
    assert(hostAllowed(h, "192.0.2.1", "dgsynth-07"));
  for (const char* h : {"", "other.example", "192.0.2.1.other.example", "192.0.2.1:81", "user@192.0.2.1", "192.0.2.1/", "192.0.2.1\r\n"})
    assert(!hostAllowed(h, "192.0.2.1", "dgsynth-07"));
  assert(writeAllowed(true, "1", "http://192.0.2.1:80", "192.0.2.1"));
  assert(writeAllowed(true, "1", "", "192.0.2.1"));
  assert(!writeAllowed(false, "1", "", "192.0.2.1"));
  assert(!writeAllowed(true, "", "", "192.0.2.1"));
  assert(!writeAllowed(true, "0", "", "192.0.2.1"));
  assert(!writeAllowed(true, "1", "null", "192.0.2.1"));
  assert(!writeAllowed(true, "1", "http://other.example", "192.0.2.1"));
  assert(!writeAllowed(true, "1", "http://192.0.2.1:81", "192.0.2.1"));
  for (const char* p : {"/midi/song.mid", "/export/My song.wav", "/.hidden", "/midi/a..b.mid"})
    assert(pathAllowed(p, strlen(p), false));
  for (const char* p : {"", "midi/a.mid", "/", "//midi", "/midi/", "/midi/../a", "/midi/./a", "/midi/.. /a", "/midi/a. /b", "/midi/a.", "/midi/a ", "/midi/a\\b", "/midi/a:b", "/midi/a\x1f"})
    assert(!pathAllowed(p, strlen(p), false));
  assert(pathAllowed("/", 1, true));
  const char embeddedNul[] = {'/', 'a', 0, 'b'};
  assert(!pathAllowed(embeddedNul, sizeof embeddedNul, false));
  std::string maxPath = "/" + std::string(MAX_PATH_BYTES - 1, 'a');
  assert(pathAllowed(maxPath.c_str(), maxPath.size(), false));
  maxPath += 'a';
  assert(!pathAllowed(maxPath.c_str(), maxPath.size(), false));
  std::puts("Sicurezza HTTP e percorsi FAT: OK");
}
