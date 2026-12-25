// Everything on the page is a rectangle; the GPU draws them all in one instanced call, back to front.
#pragma once
#include <cstdint>
#include <vector>

namespace gpu {
constexpr int IMAGES = 4, IMAGE_W = 1280, IMAGE_H = 720;
enum Mode { FILL, IMAGE, GLYPH, LOGO, NEWS, RING, GLOW };
struct Colour { float r = 0, g = 0, b = 0, a = 1; };
struct Box { float x = 0, y = 0, w = 0, h = 0; };
struct Instance {
  Box rect;           // screen pixels
  Box uv;             // GLYPH, LOGO, NEWS: texels; IMAGE: 0 to 1
  Colour colour;
  Box clip;           // drawn only inside this rounded box; RING and GLOW: the box they surround
  float mode = FILL, radius = 0, a = 0, b = 0; // IMAGE: a is the picture; RING: from a to b outside the box; GLOW: a is the spread, b the blur
};

void start(const char* canvas, void (*ready)(bool ok), void (*lost)()); // ready(false): no WebGPU here
void image(int index, const uint8_t* rgba); // IMAGE_W×IMAGE_H
void glyphs(const uint8_t* alpha, int size);
void logo(const uint8_t* rgba, int w, int h);
void news(const uint8_t* rgba, int w, int h);
void draw(const std::vector<Instance>& items, int width, int height); // the size of the canvas in screen pixels
}
