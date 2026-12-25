// Text: glyphs are drawn with stb_truetype into one texture, at the exact size they have on the screen.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace text {
constexpr int ATLAS = 1024;
struct Quad { float x, y, w, h, u, v; }; // screen pixels, and the top left corner in the atlas
struct Atlas { std::vector<uint8_t> data; bool changed = false; int round = 0; };

std::vector<uint32_t> decode(const std::string& utf8);
bool load(bool bold, const void* data, int size);
bool ready();
Atlas& atlas(); // when round has changed, earlier quads are no longer valid
// Breaks the text into lines like the browser does. All lengths in screen pixels. Returns the quads; ends gives the right end of each line.
struct Block { float x, y, w, size, line; bool bold, centre; };
struct Line { float x, w, base; };
std::vector<Quad> layout(const std::string& utf8, const Block& b, std::vector<Line>* lines = nullptr);
}
