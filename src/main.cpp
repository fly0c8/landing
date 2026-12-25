// The homepage of the ZeroC8 games: start-up, input and the picture of each frame.
// With WebGPU the whole page is drawn here. Without it the HTML page stays visible, and only the
// burning logo and the news scroller are drawn into it, by the same code.
#include "gpu.h"
#include "logo.h"
#include "news.h"
#include "page.h"
#include "text.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <emscripten.h>
#include <emscripten/html5.h>

namespace {
constexpr int GAMES = 4;
enum class Gpu { STARTING, READY, SHOWN, NONE } state = Gpu::STARTING;
std::vector<page::Item> items;
page::Screen view;
std::vector<std::vector<gpu::Instance>> drawn; // the finished rectangles of each item, except what moves
news::Strip strip;
bool dirty = true, still = false;
int images = 0;
double last = 0, lastFire = 0;
float newsX = 0; // how far the text has come in from the right, in page pixels

// ---- choosing a game: controller (D-pad or left stick, A or Menu to start), arrow keys and Enter, or the mouse
int sel = 0, hover = -1;
bool on = false, leaving = false;
float zoom[GAMES] = {};
enum Dir { NONE, UP, DOWN, LEFT, RIGHT } dirBefore = NONE;
double repeatAt = 0;
struct { bool known, ok; } pads[8] = {};

const page::Item* card(int game) {
  for (const page::Item& it : items) if (it.game == game && it.kind == page::BOX && it.text.empty()) return &it; // the card comes before its contents
  return nullptr;
}
void mark() { page::mark(on ? sel : -1); dirty = true; }
void show() { on = true; mark(); }

// The nearest game in that direction, whatever the layout (2×2, one row, one column)
void move(Dir dir) {
  if (!on) { show(); return; }
  const page::Item* from = card(sel);
  if (!from) return;
  const bool side = dir == LEFT || dir == RIGHT;
  const float sign = dir == LEFT || dir == UP ? -1 : 1;
  const auto mid = [](const page::Item& i, bool x) { return x ? i.rect.x + i.rect.w / 2 : i.rect.y + i.rect.h / 2; };
  int best = -1; float least = INFINITY;
  for (int g = 0; g < GAMES; g++) {
    const page::Item* c = card(g);
    if (!c) continue;
    const float along = (mid(*c, side) - mid(*from, side)) * sign, off = std::abs(mid(*c, !side) - mid(*from, !side));
    if (along > 8 && off < along && along + off * 2 < least) { least = along + off * 2; best = g; }
  }
  if (best >= 0) { sel = best; mark(); }
}

void pollPads(double now) {
  Dir dir = NONE; bool go = false, woke = false;
  if (emscripten_sample_gamepad_data() != EMSCRIPTEN_RESULT_SUCCESS) return;
  const int n = std::min(emscripten_get_num_gamepads(), 8);
  for (int i = 0; i < n; i++) {
    EmscriptenGamepadEvent p;
    if (emscripten_get_gamepad_status(i, &p) != EMSCRIPTEN_RESULT_SUCCESS || !p.connected) continue;
    const auto down = [&](int b) { return b < p.numButtons && p.digitalButton[b]; };
    const float x = p.numAxes > 0 ? float(p.axis[0]) : 0, y = p.numAxes > 1 ? float(p.axis[1]) : 0;
    const bool ok = down(0) || down(9);
    if (!pads[i].known) { woke = true; pads[i] = {true, ok}; } // the press that wakes the controller only shows the selection
    if (ok && !pads[i].ok) go = true;
    pads[i].ok = ok;
    if (dir != NONE) continue;
    if (down(12)) dir = UP; else if (down(13)) dir = DOWN; else if (down(14)) dir = LEFT; else if (down(15)) dir = RIGHT;
    else if (std::max(std::abs(x), std::abs(y)) >= 0.6f) dir = std::abs(x) > std::abs(y) ? (x < 0 ? LEFT : RIGHT) : (y < 0 ? UP : DOWN);
  }
  if (woke) { show(); dirBefore = dir; repeatAt = now + 450; return; }
  if (dir != NONE && (dir != dirBefore || now > repeatAt)) { repeatAt = now + (dir != dirBefore ? 450 : 180); move(dir); }
  dirBefore = dir;
  if (!go || leaving) return;
  if (!on) { show(); return; }
  leaving = true; page::open(sel);
}

EM_BOOL onKey(int, const EmscriptenKeyboardEvent* e, void*) {
  const Dir dir = !std::strcmp(e->key, "ArrowUp") ? UP : !std::strcmp(e->key, "ArrowDown") ? DOWN : !std::strcmp(e->key, "ArrowLeft") ? LEFT
    : !std::strcmp(e->key, "ArrowRight") ? RIGHT : NONE;
  if (dir == NONE || e->ctrlKey || e->altKey || e->metaKey) return false;
  move(dir);
  return true; // no scrolling
}
EM_BOOL onMouse(int, const EmscriptenMouseEvent* e, void*) {
  if (on && (e->movementX || e->movementY)) { on = false; mark(); }
  hover = -1;
  for (int g = 0; g < GAMES; g++) if (const page::Item* c = card(g)) {
    const float x = float(e->clientX) - c->rect.x, y = float(e->clientY) - c->rect.y;
    if (x >= 0 && y >= 0 && x < c->rect.w && y < c->rect.h) hover = g;
  }
  return false;
}

// ---- the picture
gpu::Box scaled(const gpu::Box& b) { // to whole screen pixels
  const float r = view.ratio, x = std::round(b.x * r), y = std::round(b.y * r);
  return {x, y, std::round((b.x + b.w) * r) - x, std::round((b.y + b.h) * r) - y};
}
gpu::Instance solid(const gpu::Box& rect, gpu::Colour c, float radius = 0) {
  gpu::Instance q; q.rect = q.clip = rect; q.colour = c; q.radius = radius; return q;
}
gpu::Instance around(const gpu::Box& box, gpu::Mode mode, gpu::Colour c, float a, float b) {
  const float r = view.ratio, m = (a + b) * r + 2;
  gpu::Instance q; q.rect = {box.x - m, box.y - m, box.w + m * 2, box.h + m * 2}; q.clip = box; q.colour = c;
  q.mode = mode; q.radius = 8 * r; q.a = a * r; q.b = b * r;
  return q;
}

void layoutItem(const page::Item& it, std::vector<gpu::Instance>& out) {
  const float r = view.ratio;
  out.clear();
  if (it.kind != page::BOX) return;
  if (it.fill.a > 0) out.push_back(solid(scaled(it.rect), it.fill, it.radius * r));
  if (it.text.empty()) return;
  std::vector<text::Line> lines;
  for (const text::Quad& g : text::layout(it.text, {it.content.x * r, it.content.y * r, it.content.w * r, it.size * r, it.line * r, it.bold, it.centre}, &lines)) {
    gpu::Instance q = solid({g.x, g.y, g.w, g.h}, it.colour);
    q.uv = {g.u, g.v, g.w, g.h}; q.mode = gpu::GLYPH; out.push_back(q);
  }
  if (it.underline) for (const text::Line& l : lines)
    out.push_back(solid({std::round(l.x), l.base + std::round(1.5f * r), std::round(l.w), std::max(1.f, std::round(r))}, it.colour));
}
void layoutAll() {
  drawn.resize(items.size());
  for (int attempt = 0; attempt < 3; attempt++) { // once more if the glyph texture was full and started again
    const int round = text::atlas().round;
    for (size_t i = 0; i < items.size(); i++) layoutItem(items[i], drawn[i]);
    if (round == text::atlas().round) break;
  }
  if (text::atlas().changed) { gpu::glyphs(text::atlas().data.data(), text::ATLAS); text::atlas().changed = false; }
}

void add(std::vector<gpu::Instance>& out, size_t i) {
  const page::Item& it = items[i];
  const float r = view.ratio;
  if (it.kind == page::SHOT && it.game >= 0) {
    const gpu::Box b = scaled(it.rect);
    // fill the area like object-fit: cover, and a little closer when chosen
    float w = 1, h = 1;
    const float aspect = b.w / b.h * gpu::IMAGE_H / gpu::IMAGE_W;
    if (aspect > 1) h = 1 / aspect; else w = aspect;
    const float z = 1 + 0.03f * zoom[it.game];
    gpu::Instance q = solid(b, {});
    q.uv = {0.5f - w / z / 2, 0.5f - h / z / 2, w / z, h / z}; q.mode = gpu::IMAGE; q.a = float(it.game);
    if (const page::Item* c = card(it.game)) { q.clip = scaled(c->rect); q.radius = c->radius * r; }
    out.push_back(q);
  } else if (it.kind == page::LOGO) {
    gpu::Instance q = solid(scaled(it.rect), {});
    q.uv = {0, 0, float(logo::W), float(logo::H)}; q.mode = gpu::LOGO; out.push_back(q);
  } else if (it.kind == page::NEWS && !still) {
    const float px = news::PX * r, x = std::round((it.rect.x + it.rect.w - newsX) * r), h = std::round(news::LH * px);
    gpu::Instance q = solid(scaled(it.rect), {});
    q.rect.y = q.clip.y = std::round((it.rect.y + it.rect.h / 2) * r - h / 2); q.rect.h = q.clip.h = h;
    q.uv = {(q.rect.x - x) / px, 0, q.rect.w / px, float(news::LH)}; q.mode = gpu::NEWS; out.push_back(q);
  }
  out.insert(out.end(), drawn[i].begin(), drawn[i].end());
}

void draw() {
  static std::vector<gpu::Instance> out;
  out.clear();
  const bool chosen = on && card(sel);
  for (size_t i = 0; i < items.size(); i++) if (!chosen || items[i].game != sel) add(out, i);
  if (chosen) { // last, so that its glow lies over its neighbours
    const gpu::Box b = scaled(card(sel)->rect);
    out.push_back(around(b, gpu::GLOW, {1, 138 / 255.f, 0, 1}, 10, 36));
    out.push_back(around(b, gpu::RING, {0, 0, 0, 1}, 0, 3));
    out.push_back(around(b, gpu::RING, {1, 1, 1, 1}, 3, 8));
    for (size_t i = 0; i < items.size(); i++) if (items[i].game == sel) add(out, i);
  }
  for (const page::Item& it : items) if (it.focus && !(chosen && it.game == sel)) out.push_back(around(scaled(it.rect), gpu::RING, {1, 1, 1, 1}, 2, 6));
  gpu::draw(out, view.w, view.h);
}

// ---- running
void frame() {
  const double now = emscripten_get_now();
  const float dt = float(std::clamp((now - last) / 1000, 0.0, 0.1));
  last = now;
  pollPads(now);

  const bool ready = state == Gpu::READY && images == GAMES && text::ready(), shown = state == Gpu::SHOWN || ready;
  if (ready) dirty = true; // the first picture on the GPU needs everything laid out
  bool changed = dirty;
  if (dirty) {
    dirty = false;
    if (still != page::stillWanted()) { still = !still; page::setMotion(!still); }
    view = page::screen(); items = page::items();
    if (shown) layoutAll();
  }
  if (ready) gpu::news(strip.rgba.data(), strip.w, strip.h);

  if (ready || lastFire == 0 || (!still && now - lastFire > 32)) {
    if (!still) logo::burn();
    lastFire = now;
    const uint8_t* p = logo::draw(still ? 1.2 : now / 1000);
    if (shown) gpu::logo(p, logo::W, logo::H); else page::softLogo(p, logo::W, logo::H);
    changed = true;
  }
  if (!still) {
    const float width = float(view.w) / view.ratio;
    newsX += dt * news::SPEED;
    if (newsX > width + float(strip.w * news::PX)) newsX = 0;
    if (!shown) page::softNewsAt(std::round(width - newsX));
    changed = true;
  }
  if (!shown) return;
  for (int g = 0; g < GAMES; g++) {
    const float to = g == hover || (on && g == sel) ? 1 : 0;
    if (zoom[g] == to) continue;
    zoom[g] += (to - zoom[g]) * (still ? 1 : 1 - std::exp(-dt * 10));
    if (std::abs(zoom[g] - to) < 0.004f) zoom[g] = to;
    changed = true;
  }
  if (changed || ready) draw();
  if (ready) { state = Gpu::SHOWN; page::showCanvas(true); }
}

void loadFont(const char* url, bool bold) {
  emscripten_async_wget_data(url, reinterpret_cast<void*>(bold), [](void* b, void* data, int size) {
    if (!text::load(b != nullptr, data, size)) std::fprintf(stderr, "Unreadable font\n");
  }, [](void*) { std::fprintf(stderr, "Font not found; the page stays in HTML\n"); });
}
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void onLayout() { dirty = true; }
EMSCRIPTEN_KEEPALIVE void onLeave() { hover = -1; }
EMSCRIPTEN_KEEPALIVE void onShow() { leaving = false; std::memset(pads, 0, sizeof pads); dirty = true; } // back from a game
EMSCRIPTEN_KEEPALIVE void onImage(int i, uint8_t* rgba) {
  if (rgba && i < GAMES && state == Gpu::READY) gpu::image(i, rgba);
  std::free(rgba); images++;
}
}

int main() {
  logo::init();
  strip = news::render(page::newsText());
  page::softNews(strip.rgba.data(), strip.w, strip.h);
  page::setMotion(true);
  view = page::screen();
  newsX = float(view.w) / view.ratio * 0.6f; // start with the first words already in view
  if (const int g = page::remembered(); g >= 0 && g < GAMES) { sel = g; show(); }
  page::listen();
  emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false, onKey);
  emscripten_set_mousemove_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false, onMouse);
  for (int g = 0; g < GAMES; g++) {
    char a[40]; std::snprintf(a, sizeof a, "main a:nth-of-type(%d)", g + 1);
    emscripten_set_click_callback(a, reinterpret_cast<void*>(g), false, [](int, const EmscriptenMouseEvent*, void* game) -> EM_BOOL {
      page::remember(int(reinterpret_cast<intptr_t>(game))); return false;
    });
  }
  if (page::plainWanted()) state = Gpu::NONE;
  else {
    loadFont("fonts/noto-sans-regular.ttf", false);
    loadFont("fonts/noto-sans-bold.ttf", true);
    gpu::start("#gpu", [](bool ok) {
      state = ok ? Gpu::READY : Gpu::NONE;
      if (ok) page::loadImages();
    }, [] { state = Gpu::NONE; page::showCanvas(false); dirty = true; });
  }
  emscripten_set_main_loop(frame, 0, false);
}
