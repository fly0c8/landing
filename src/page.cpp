#include "page.h"
#include <cstdlib>
#include <emscripten.h>

// clang-format off
EM_JS(void, js_listen, (), {
  const layout = () => _onLayout();
  for (const e of ['resize', 'load']) addEventListener(e, layout);
  addEventListener('scroll', layout, { passive: true });
  for (const e of ['focusin', 'focusout']) document.addEventListener(e, layout);
  document.documentElement.addEventListener('mouseleave', () => _onLeave());
  addEventListener('pageshow', (e) => { if (e.persisted) _onShow(); });
  new ResizeObserver(layout).observe(document.body);
  document.fonts.ready.then(layout);
  matchMedia('(prefers-reduced-motion:reduce)').addEventListener('change', layout);
});
EM_JS(void, js_screen, (float* out), {
  const c = document.getElementById('gpu'), r = devicePixelRatio || 1;
  HEAPF32.set([Math.round(c.clientWidth * r), Math.round(c.clientHeight * r), r], out >> 2);
});
// Writes 26 numbers per item and returns the number of items
EM_JS(int, js_items, (float* out, int max), {
  const colour = (s) => { const m = s.match(/[0-9.]+/g).map(Number); return [m[0] / 255, m[1] / 255, m[2] / 255, m.length > 3 ? m[3] : 1]; };
  const games = [...document.querySelectorAll('main a')], kinds = { shot: 1, logo: 2, news: 3 };
  let n = 0;
  for (const el of document.querySelectorAll('#logo,.news,#news,main a,.shot,h2,.play,.cap p,footer p,footer a')) {
    const r = el.getBoundingClientRect(), s = getComputedStyle(el);
    if (n === max || !r.width || !r.height || s.clipPath !== 'none') continue; // hidden at this window size
    const px = (v) => parseFloat(v) || 0, kind = el.id === 'news' ? 0 : kinds[el.className || el.id] || 0;
    const hasText = !kind && !el.matches('main a'), text = hasText ? el.innerText.trim() : "";
    const l = px(s.paddingLeft), t = px(s.paddingTop);
    HEAPF32.set([kind, games.indexOf(el.closest('main a')), r.x, r.y, r.width, r.height, ...colour(s.backgroundColor), px(s.borderTopLeftRadius),
      r.x + l, r.y + t, r.width - l - px(s.paddingRight), r.height - t - px(s.paddingBottom), ...colour(s.color), px(s.fontSize), px(s.lineHeight),
      s.fontWeight >= 600, s.textDecorationLine.includes('underline'), s.textAlign === 'center', el.matches(':focus-visible')], (out >> 2) + n * 26);
    HEAPU32[(out >> 2) + n * 26 + 25] = text ? stringToNewUTF8(text) : 0;
    n++;
  }
  return n;
});
EM_JS(char*, js_news, (), { return stringToNewUTF8(document.getElementById('news').textContent.trim().replace(/\\s+/g, ' ')); });
EM_JS(bool, js_match, (const char* query), { return matchMedia(UTF8ToString(query)).matches; });
EM_JS(bool, js_param, (const char* name), { return new URLSearchParams(location.search).has(UTF8ToString(name)); });
EM_JS(void, js_class, (const char* name, bool on), { document.documentElement.classList.toggle(UTF8ToString(name), !!on); });
EM_JS(void, js_images, (int w, int h), {
  document.querySelectorAll('.shot img').forEach(async (img, i) => {
    let p = 0;
    try {
      await img.decode();
      const c = new OffscreenCanvas(w, h).getContext('2d', { willReadFrequently: true });
      c.drawImage(img, 0, 0, w, h);
      const { data } = c.getImageData(0, 0, w, h);
      p = _malloc(data.length); HEAPU8.set(data, p);
    } catch { /* the card then has a dark area instead */ }
    _onImage(i, p);
  });
});
EM_JS(void, js_mark, (int game), {
  document.querySelectorAll('main a').forEach((a, i) => { a.classList.toggle('sel', i === game); if (i === game) a.focus(); });
});
EM_JS(void, js_open, (int game), { document.querySelectorAll('main a')[game].click(); });
EM_JS(int, js_remembered, (), {
  try { const n = sessionStorage.getItem('zeroc8.game'); return n === null ? -1 : +n; } catch { return -1; }
});
EM_JS(void, js_remember, (int game), { try { sessionStorage.setItem('zeroc8.game', game); } catch { /* no storage */ } });
EM_JS(void, js_pixels, (const char* id, const uint8_t* p, int w, int h), {
  const c = document.getElementById(UTF8ToString(id));
  if (c.width !== w) c.width = w;
  if (c.height !== h) c.height = h;
  c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(HEAPU8.subarray(p, p + w * h * 4)), w, h), 0, 0);
});
EM_JS(void, js_news_at, (float x), { document.getElementById('strip').style.transform = `translateX(${x}px)`; });
// clang-format on
EM_JS_DEPS(landing, "$stringToNewUTF8,$UTF8ToString");

namespace page {
namespace {
std::string take(char* s) { std::string out = s ? s : ""; std::free(s); return out; }
}

void listen() { js_listen(); }
Screen screen() { float v[3]; js_screen(v); return {int(v[0]), int(v[1]), v[2]}; }
std::string newsText() { return take(js_news()); }
bool stillWanted() { return js_match("(prefers-reduced-motion:reduce)"); }
bool plainWanted() { return js_match("(forced-colors:active)") || js_param("html"); }
void showCanvas(bool on) { js_class("gpu", on); }
void setMotion(bool on) { js_class("scrolling", on); }
void loadImages() { js_images(gpu::IMAGE_W, gpu::IMAGE_H); }
void mark(int game) { js_mark(game); }
void open(int game) { js_open(game); }
int remembered() { return js_remembered(); }
void remember(int game) { js_remember(game); }
void softLogo(const uint8_t* p, int w, int h) { js_pixels("logo", p, w, h); }
void softNews(const uint8_t* p, int w, int h) { js_pixels("strip", p, w, h); }
void softNewsAt(float x) { js_news_at(x); }

std::vector<Item> items() {
  constexpr int MAX = 48;
  static union { float f; char* s; } raw[MAX][26];
  const int n = js_items(&raw[0][0].f, MAX);
  std::vector<Item> out(static_cast<size_t>(n));
  for (int i = 0; i < n; i++) {
    const auto v = [&](int k) { return raw[i][k].f; };
    Item& it = out[size_t(i)];
    it.kind = int(v(0)); it.game = int(v(1)); it.rect = {v(2), v(3), v(4), v(5)}; it.fill = {v(6), v(7), v(8), v(9)}; it.radius = v(10);
    it.content = {v(11), v(12), v(13), v(14)}; it.colour = {v(15), v(16), v(17), v(18)}; it.size = v(19); it.line = v(20);
    it.bold = v(21) != 0; it.underline = v(22) != 0; it.centre = v(23) != 0; it.focus = v(24) != 0; it.text = take(raw[i][25].s);
  }
  return out;
}
}
