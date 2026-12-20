// pv_websafe.h - Controlli HTTP e percorsi FAT, indipendenti dall'hardware.
#pragma once
#include <stddef.h>
#include <string.h>
#include <strings.h>

namespace pvwebsafe {

static inline bool authorized(const char* configured, const char* supplied) {
  return configured && configured[0] && supplied && !strcmp(configured, supplied);
}

// Server HTTP sulla porta 80: confronta anche le forme esplicite ':80'.
static inline bool authority(const char* in, char* out, size_t cap) {
  if (!in || !*in) return false;
  size_t n = strlen(in);
  const char* colon = strchr(in, ':');
  if (colon) {
    if (strcmp(colon, ":80")) return false;
    n = (size_t)(colon - in);
  }
  if (!n || n >= cap) return false;
  for (size_t i = 0; i < n; ++i) {
    const unsigned char c = (unsigned char)in[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
    out[i] = (char)c;
  }
  out[n] = 0;
  return true;
}

static inline bool hostAllowed(const char* host, const char* ip, const char* name) {
  char h[80];
  if (!authority(host, h, sizeof h)) return false;
  if (ip && !strcasecmp(h, ip)) return true;
  if (!name || !*name) return false;
  if (!strcasecmp(h, name)) return true;
  const size_t n = strlen(name);
  return strlen(h) == n + 6 && !strncasecmp(h, name, n) && !strcasecmp(h + n, ".local");
}

static inline bool originAllowed(const char* origin, const char* host) {
  if (!origin || !*origin) return true;  // client non browser
  if (strncmp(origin, "http://", 7)) return false;
  char a[80], b[80];
  return authority(origin + 7, a, sizeof a) && authority(host, b, sizeof b) && !strcasecmp(a, b);
}

static inline bool writeAllowed(bool post, const char* marker, const char* origin, const char* host) {
  return post && marker && !strcmp(marker, "1") && originAllowed(origin, host);
}

static const size_t MAX_PATH_BYTES = 240;
static inline bool pathAllowed(const char* p, size_t n, bool allowRoot) {
  if (!p || !n || n > MAX_PATH_BYTES || p[0] != '/') return false;
  if (n == 1) return allowRoot;
  size_t start = 1;
  for (size_t i = 1; i <= n; ++i) {
    if (i == n || p[i] == '/') {
      const size_t len = i - start;
      if (!len || p[i - 1] == '.' || p[i - 1] == ' ') return false;
      start = i + 1;
      continue;
    }
    const unsigned char c = (unsigned char)p[i];
    if (c < 32 || c == 127 || c == '\\' || c == ':' || c == '*' || c == '?' ||
        c == '"' || c == '<' || c == '>' || c == '|') return false;
  }
  return true;
}
}  // namespace pvwebsafe
