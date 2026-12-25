#include "text.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "stb_truetype.h"
#pragma clang diagnostic pop

namespace text {
namespace {
struct Font { std::vector<uint8_t> data; stbtt_fontinfo info; int ascent = 0, descent = 0; bool ok = false; } fonts[2];
struct Glyph { int u, v, w, h, dx, dy; };
std::unordered_map<uint64_t, Glyph> cache;
Atlas sheet;
int penX = 1, penY = 1, rowH = 0;
constexpr int SUB = 4; // glyphs are kept at four horizontal positions within a pixel

void clear() {
  cache.clear(); sheet.data.assign(ATLAS * ATLAS, 0); sheet.changed = true; sheet.round++;
  penX = penY = 1; rowH = 0;
}

const Glyph& glyph(bool bold, float size, uint32_t ch, int sub) {
  const uint64_t key = uint64_t(ch) << 32 | uint64_t(std::lround(size * 16)) << 4 | uint64_t(sub) << 1 | uint64_t(bold);
  if (auto it = cache.find(key); it != cache.end()) return it->second;
  const Font& f = fonts[bold];
  const float scale = stbtt_ScaleForMappingEmToPixels(&f.info, size), shift = float(sub) / SUB;
  const int id = stbtt_FindGlyphIndex(&f.info, int(ch));
  int x0, y0, x1, y1;
  stbtt_GetGlyphBitmapBoxSubpixel(&f.info, id, scale, scale, shift, 0, &x0, &y0, &x1, &y1);
  const int w = x1 - x0, h = y1 - y0;
  if (penX + w + 1 > ATLAS) { penX = 1; penY += rowH + 1; rowH = 0; }
  if (penY + h + 1 > ATLAS) clear(); // full: start again, the caller lays out the page once more
  if (w > 0 && h > 0) stbtt_MakeGlyphBitmapSubpixel(&f.info, &sheet.data[size_t(penY) * ATLAS + penX], w, h, ATLAS, scale, scale, shift, 0, id);
  const Glyph g{penX, penY, w, h, x0, y0};
  penX += w + 1; rowH = std::max(rowH, h); sheet.changed = true;
  return cache[key] = g;
}

float advance(const Font& f, float scale, uint32_t ch) {
  int adv, lsb; stbtt_GetGlyphHMetrics(&f.info, stbtt_FindGlyphIndex(&f.info, int(ch)), &adv, &lsb);
  return float(adv) * scale;
}
}

std::vector<uint32_t> decode(const std::string& s) {
  std::vector<uint32_t> out;
  for (size_t i = 0; i < s.size();) {
    const uint8_t c = uint8_t(s[i]);
    const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    uint32_t v = n == 1 ? c : c & (0xFF >> (n + 1));
    for (int k = 1; k < n && i + k < s.size(); k++) v = v << 6 | (uint8_t(s[i + k]) & 0x3F);
    out.push_back(v); i += size_t(n);
  }
  return out;
}

bool load(bool bold, const void* data, int size) {
  Font& f = fonts[bold];
  f.data.assign(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
  const int offset = stbtt_GetFontOffsetForIndex(f.data.data(), 0);
  if (offset < 0 || !stbtt_InitFont(&f.info, f.data.data(), offset)) return false;
  int gap; stbtt_GetFontVMetrics(&f.info, &f.ascent, &f.descent, &gap);
  if (sheet.data.empty()) clear();
  return f.ok = true;
}
bool ready() { return fonts[0].ok && fonts[1].ok; }
Atlas& atlas() { return sheet; }

std::vector<Quad> layout(const std::string& utf8, const Block& b, std::vector<Line>* lines) {
  const Font& f = fonts[b.bold];
  const std::vector<uint32_t> s = decode(utf8);
  const float scale = stbtt_ScaleForMappingEmToPixels(&f.info, b.size);
  const float asc = std::round(float(f.ascent) * scale), desc = std::round(-float(f.descent) * scale); // whole pixels, as browsers do
  std::vector<Quad> out;
  float y = b.y;
  for (size_t from = 0; from < s.size();) {
    // the longest run that fits, ending at a space or after a hyphen
    size_t to = from, next = s.size(); float w = 0, width = 0; bool fits = false;
    for (size_t i = from; i <= s.size(); i++) {
      const bool end = i == s.size(), space = !end && s[i] == ' ', hyphen = !end && i > from && s[i - 1] == '-' && s[i] != ' ';
      if (end || space || hyphen) {
        if (fits && w > b.w + 0.05f) break;
        to = i; width = w; next = space ? i + 1 : i; fits = true;
      }
      if (!end) w += advance(f, scale, s[i]);
    }
    float x = b.centre ? b.x + (b.w - width) / 2 : b.x;
    const float base = std::floor(y + (b.line - asc - desc) / 2 + 0.25f) + asc;
    if (lines) lines->push_back({x, width, base});
    for (size_t i = from; i < to; i++) {
      float px = std::floor(x); int sub = int(std::lround((x - px) * SUB)); if (sub == SUB) { sub = 0; px++; }
      const Glyph& g = glyph(b.bold, b.size, s[i], sub);
      if (g.w > 0) out.push_back({px + float(g.dx), base + float(g.dy), float(g.w), float(g.h), float(g.u), float(g.v)});
      x += advance(f, scale, s[i]);
    }
    y += b.line; from = next;
  }
  return out;
}
}
