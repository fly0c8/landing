#include "logo.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace logo {
namespace {
const char* GLYPHS[LETTERS][12] = {
  {"##########", "##########", "##########", ".....####.", "....####..", "...####...", "..####....", ".####.....", "####......", "##########", "##########", "##########"},
  {"##########", "##########", "##########", "###.......", "###.......", "########..", "########..", "###.......", "###.......", "##########", "##########", "##########"},
  {"#########.", "##########", "##########", "###....###", "###....###", "#########.", "########..", "###.####..", "###..####.", "###...####", "###....###", "###....###"},
  {".########.", "##########", "##########", "###....###", "###....###", "###....###", "###....###", "###....###", "###....###", "##########", "##########", ".########."},
  {".########.", "##########", "##########", "###....###", "###.......", "###.......", "###.......", "###.......", "###....###", "##########", "##########", ".########."},
  {".########.", "##########", "##########", "###....###", "###....###", ".########.", ".########.", "###....###", "###....###", "##########", "##########", ".########."},
};
struct Colour { float r, g, b; };
const Colour FIRE[] = {{0, 0, 0}, {70, 0, 0}, {150, 10, 0}, {220, 50, 0}, {255, 110, 0}, {255, 170, 0}, {255, 225, 60}, {255, 255, 190}};
const Colour METAL[] = {{255, 255, 220}, {255, 238, 120}, {255, 204, 34}, {255, 153, 0}, {238, 85, 0}, {170, 17, 0}, {85, 0, 0}, {255, 187, 51}, {255, 238, 136}, {255, 170, 17}, {221, 68, 0}, {136, 0, 0}};

bool mask[LH][LW];
float heat[H + 1][W];
uint8_t pixels[H][W][4];
uint32_t seed = 0x9e3779b9;

float rnd() { // 0 to 1
  seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
  return float(seed >> 8) / float(1 << 24);
}
bool solid(int x, int y) { return x >= 0 && x < LW && y >= 0 && y < LH && mask[y][x]; }
bool outline(int x, int y) {
  for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) if (solid(x + i, y + j)) return true;
  return false;
}
void put(int x, int y, Colour c) {
  auto q = [](float v) { return uint8_t(std::lround(std::min(255.f, v) / 17) * 17); }; // 4 bits per channel
  uint8_t* p = pixels[y][x];
  p[0] = q(c.r); p[1] = q(c.g); p[2] = q(c.b); p[3] = 255;
}
}

void init() {
  // The letters at double size, with the corners smoothed (Scale2x)
  for (int n = 0; n < LETTERS; n++) {
    auto at = [&](int x, int y) { return x >= 0 && x < 10 && y >= 0 && y < 12 && GLYPHS[n][y][x] == '#'; };
    for (int y = 0; y < 12; y++) for (int x = 0; x < 10; x++) {
      const bool p = at(x, y), a = at(x, y - 1), b = at(x + 1, y), c = at(x - 1, y), d = at(x, y + 1);
      const int px = n * (GW + GAP) + x * 2, py = y * 2;
      mask[py][px] = c == a && c != d && a != b ? a : p;
      mask[py][px + 1] = a == b && a != c && b != d ? b : p;
      mask[py + 1][px] = d == c && d != b && c != a ? c : p;
      mask[py + 1][px + 1] = b == d && b != a && d != c ? d : p;
    }
  }
  for (int i = 0; i < 60; i++) burn();
}

void burn() {
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    const int lx = x - PAD, ly = y - TOP;
    if (solid(lx, ly)) { heat[y][x] = solid(lx, ly - 1) ? 0.55f : 0.72f + rnd() * 0.5f; continue; }
    const int sx = std::clamp(x + int(rnd() * 3) - 1, 0, W - 1);
    heat[y][x] = std::max(0.f, (heat[y + 1][sx] * 3 + heat[y][x]) / 4 - rnd() * 0.085f);
  }
}

const uint8_t* draw(double t) {
  const float sweep = float(std::fmod(t * 70, LW * 2.2));
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    const int lx = x - PAD, ly = y - TOP;
    const float h = heat[y][x];
    if (solid(lx, ly)) {
      const float shine = 150 * std::max(0.f, 1 - std::abs(lx + ly * 0.8f - sweep) / 7);
      const Colour m = METAL[ly / 2];
      put(x, y, {m.r + shine, m.g + shine, m.b + shine});
    } else if (outline(lx, ly)) { // a black outline, and only a dark glow between and inside the letters, so they stay readable
      put(x, y, FIRE[0]);
    } else if (ly >= 0 && ly < LH && lx >= 0 && lx < LW) {
      const Colour f = FIRE[std::min(3, int(h * 4))];
      put(x, y, {f.r / 2, f.g / 2, f.b / 2});
    } else {
      put(x, y, h > 0.12f ? FIRE[std::min(7, int(h * 7.5f))] : FIRE[0]);
    }
  }
  return &pixels[0][0][0];
}
}
