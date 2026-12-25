// The HTML page. It holds the texts, links and layout; with WebGPU it lies invisibly over the canvas, so links,
// keyboard focus and screen readers work as usual. All calls into the browser's document are in page.cpp.
#pragma once
#include "gpu.h"
#include <string>
#include <vector>

namespace page {
enum Kind { BOX, SHOT, LOGO, NEWS };
struct Item {
  int kind = BOX, game = -1;           // game: 0 to 3 for everything inside a game's card, otherwise -1
  gpu::Box rect;                       // page pixels
  gpu::Colour fill;
  float radius = 0;
  gpu::Box content;                    // where the text goes
  gpu::Colour colour;
  float size = 0, line = 0;
  bool bold = false, underline = false, centre = false, focus = false;
  std::string text;
};
struct Screen { int w = 0, h = 0; float ratio = 1; };

void listen();                         // calls onLayout, onShow and onLeave in main.cpp
Screen screen();
std::vector<Item> items();
std::string newsText();
bool stillWanted();                    // the system asks for reduced motion
bool plainWanted();                    // forced colours, or ?html in the address
void showCanvas(bool on);
void setMotion(bool on);
void loadImages();                     // calls onImage in main.cpp for each
void mark(int game);                   // -1: none
void open(int game);
int remembered();                      // the game played last in this tab, or -1
void remember(int game);
// Without WebGPU: small canvases inside the page
void softLogo(const uint8_t* rgba, int w, int h);
void softNews(const uint8_t* rgba, int w, int h);
void softNewsAt(float x);
}
