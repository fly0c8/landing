// The ZeroC8 logo: burning letters with a copper gradient, in 12-bit Amiga colours.
#pragma once
#include <cstdint>

namespace logo {
constexpr int LETTERS = 6, GW = 20, GAP = 3, LW = LETTERS * (GW + GAP) - GAP, LH = 24, TOP = 20, PAD = 6;
constexpr int W = LW + PAD * 2, H = 46;
void init();
void burn();              // one step of the fire
const uint8_t* draw(double seconds); // W×H RGBA pixels
}
