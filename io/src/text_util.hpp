#pragma once
// String helpers that behave like the JS ones the TypeScript reports use. JS string lengths count
// UTF-16 code units, so padEnd/padStart/slice here count code units too, not bytes. That matters for
// inputs like "R1→f+2" and names like "Χρόνος".

#include <string>
#include <string_view>
#include <vector>

namespace ub::text {

// Decodes one UTF-8 code point starting at s[i]; advances i. Invalid bytes count as one unit.
inline unsigned decode(std::string_view s, std::size_t& i) {
  const unsigned char c = static_cast<unsigned char>(s[i]);
  int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  unsigned cp = extra == 3 ? c & 0x07 : extra == 2 ? c & 0x0F : extra == 1 ? c & 0x1F : c;
  ++i;
  while (extra-- > 0 && i < s.size()) cp = (cp << 6) | (static_cast<unsigned char>(s[i++]) & 0x3F);
  return cp;
}

inline std::size_t u16len(std::string_view s) {
  std::size_t n = 0;
  for (std::size_t i = 0; i < s.size();) n += decode(s, i) > 0xFFFF ? 2u : 1u;
  return n;
}

// s.slice(0, n), counting UTF-16 units (never splits a code point).
inline std::string slice(std::string_view s, std::size_t n) {
  std::size_t units = 0, i = 0;
  while (i < s.size()) {
    std::size_t j = i;
    const std::size_t w = decode(s, j) > 0xFFFF ? 2u : 1u;
    if (units + w > n) break;
    units += w;
    i = j;
  }
  return std::string(s.substr(0, i));
}

inline std::string padEnd(std::string_view s, std::size_t n) {
  std::string out(s);
  for (std::size_t len = u16len(s); len < n; ++len) out += ' ';
  return out;
}
inline std::string padStart(std::string_view s, std::size_t n) {
  std::string pad;
  for (std::size_t len = u16len(s); len < n; ++len) pad += ' ';
  return pad + std::string(s);
}

inline std::string repeat(std::string_view s, std::size_t n) {
  std::string out;
  for (std::size_t i = 0; i < n; ++i) out += s;
  return out;
}

inline std::string join(const std::vector<std::string>& v, std::string_view sep) {
  std::string out;
  for (std::size_t i = 0; i < v.size(); ++i) { if (i) out += sep; out += v[i]; }
  return out;
}

inline bool startsWith(std::string_view s, std::string_view p) { return s.substr(0, p.size()) == p; }

inline std::string replaceAll(std::string s, std::string_view from, std::string_view to) {
  std::size_t pos = 0;
  while ((pos = s.find(from, pos)) != std::string::npos) { s.replace(pos, from.size(), to); pos += to.size(); }
  return s;
}

inline void appendUtf8(std::string& out, unsigned cp) {
  if (cp < 0x80) out += static_cast<char>(cp);
  else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
  else { out += static_cast<char>(0xF0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
}

// s.charAt(0).toUpperCase() + s.slice(1), for the scripts the kits use: ASCII, Latin-1 and Greek.
inline std::string upperFirst(std::string_view s) {
  if (s.empty()) return std::string();
  std::size_t i = 0;
  unsigned cp = decode(s, i);
  if (cp >= 'a' && cp <= 'z') cp -= 32;
  else if ((cp >= 0xE0 && cp <= 0xFE && cp != 0xF7)) cp -= 32;
  else if (cp == 0x3C2) cp = 0x3A3;                       // final sigma
  else if (cp >= 0x3B1 && cp <= 0x3C9) cp -= 32;          // α–ω
  std::string out;
  appendUtf8(out, cp);
  return out + std::string(s.substr(i));
}

}  // namespace ub::text
