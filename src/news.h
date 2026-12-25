// The news scroller below the logo, in a 5×7 pixel font with copper colours.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace news {
constexpr int LH = 14, STEP = 13, PX = 2; // height of the text and width of a letter in pixels, and page pixels per pixel
constexpr float SPEED = 124;              // page pixels per second
struct Strip { int w = 0, h = LH; std::vector<uint8_t> rgba; };
Strip render(const std::string& utf8);    // the whole text in one long picture
}
