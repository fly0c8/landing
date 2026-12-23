// The ZeroC8 logo: burning letters with a copper gradient, drawn on a 46-line pixel canvas in 12-bit Amiga colours.
{
const GLYPHS = [
  '########## ########## ########## .....####. ....####.. ...####... ..####.... .####..... ####...... ########## ########## ##########',
  '########## ########## ########## ###....... ###....... ########.. ########.. ###....... ###....... ########## ########## ##########',
  '#########. ########## ########## ###....### ###....### #########. ########.. ###.####.. ###..####. ###...#### ###....### ###....###',
  '.########. ########## ########## ###....### ###....### ###....### ###....### ###....### ###....### ########## ########## .########.',
  '.########. ########## ########## ###....### ###....... ###....... ###....... ###....... ###....### ########## ########## .########.',
  '.########. ########## ########## ###....### ###....### .########. .########. ###....### ###....### ########## ########## .########.',
].map((g) => g.split(' '));
const H = 46, GW = 20, GAP = 3, LW = GLYPHS.length * (GW + GAP) - GAP, LH = 24, TOP = 20, PAD = 6;
const FIRE = [[0, 0, 0], [70, 0, 0], [150, 10, 0], [220, 50, 0], [255, 110, 0], [255, 170, 0], [255, 225, 60], [255, 255, 190]];
const METAL = [[255, 255, 220], [255, 238, 120], [255, 204, 34], [255, 153, 0], [238, 85, 0], [170, 17, 0], [85, 0, 0], [255, 187, 51], [255, 238, 136], [255, 170, 17], [221, 68, 0], [136, 0, 0]];

// The letters at double size, with the corners smoothed (Scale2x)
const mask = new Uint8Array(LW * LH);
GLYPHS.forEach((g, n) => {
  const at = (x, y) => (g[y] && g[y][x] === '#' ? 1 : 0);
  for (let y = 0; y < 12; y++) for (let x = 0; x < 10; x++) {
    const p = at(x, y), a = at(x, y - 1), b = at(x + 1, y), c = at(x - 1, y), d = at(x, y + 1), i = n * (GW + GAP) + x * 2 + y * 2 * LW;
    mask[i] = c === a && c !== d && a !== b ? a : p; mask[i + 1] = a === b && a !== c && b !== d ? b : p;
    mask[i + LW] = d === c && d !== b && c !== a ? c : p; mask[i + LW + 1] = b === d && b !== a && d !== c ? d : p;
  }
});
const solid = (x, y) => x >= 0 && x < LW && y >= 0 && y < LH && mask[x + y * LW];
const outline = (x, y) => { for (let j = -1; j < 2; j++) for (let i = -1; i < 2; i++) if (solid(x + i, y + j)) return true; return false; };

const cv = document.getElementById('logo'), ctx = cv.getContext('2d');
const FW = LW + PAD * 2, heat = new Float32Array(FW * (H + 1));
let W = 0, img;
function size() {
  const px = innerWidth < 640 || innerHeight < 800 ? 2 : 3;
  W = Math.ceil(innerWidth / px); cv.width = W; cv.height = H; cv.style.width = W * px + 'px'; cv.style.height = H * px + 'px';
  img = ctx.createImageData(W, H);
}
function burn() {
  for (let y = 0; y < H; y++) for (let x = 0; x < FW; x++) {
    const i = x + y * FW, lx = x - PAD, ly = y - TOP;
    if (solid(lx, ly)) { heat[i] = solid(lx, ly - 1) ? 0.55 : 0.72 + Math.random() * 0.5; continue; }
    const sx = Math.max(0, Math.min(FW - 1, x + ((Math.random() * 3) | 0) - 1)), below = heat[sx + (y + 1) * FW];
    heat[i] = Math.max(0, (below * 3 + heat[i]) / 4 - Math.random() * 0.085);
  }
}
function put(x, y, c, k = 1) {
  const i = (x + y * W) * 4, d = img.data, q = (v) => Math.round(Math.min(255, v * k) / 17) * 17; // 4 bits per channel
  d[i] = q(c[0]); d[i + 1] = q(c[1]); d[i + 2] = q(c[2]); d[i + 3] = 255;
}
function draw(t) {
  const x0 = (W - LW) >> 1;
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) put(x, y, [0, 0, 0]);
  for (let y = 0; y < H; y++) for (let x = 0; x < FW; x++) {
    const lx = x - PAD, ly = y - TOP, sx = lx + x0; if (sx < 0 || sx >= W) continue;
    if (solid(lx, ly)) {
      const shine = Math.max(0, 1 - Math.abs(lx + ly * 0.8 - ((t * 70) % (LW * 2.2))) / 7);
      put(sx, y, METAL[(ly / 2) | 0].map((v) => v + 150 * shine));
    } else {
      const h = heat[x + y * FW], inside = ly >= 0 && ly < LH && lx >= 0 && lx < LW;
      // black outline, and only a dark glow between and inside the letters, so they stay readable
      if (outline(lx, ly)) put(sx, y, [0, 0, 0]);
      else if (inside) put(sx, y, FIRE[Math.min(3, (h * 4) | 0)], 0.5);
      else if (h > 0.12) put(sx, y, FIRE[Math.min(7, (h * 7.5) | 0)]);
    }
  }
  ctx.putImageData(img, 0, 0);
}
const still = matchMedia('(prefers-reduced-motion:reduce)');
let last = 0;
function frame(ms) {
  if (still.matches) return;
  if (ms - last > 32) { last = ms; burn(); draw(ms / 1000); }
  requestAnimationFrame(frame);
}
size(); for (let i = 0; i < 60; i++) burn(); draw(1.2);
addEventListener('resize', () => { size(); draw(last / 1000 || 1.2); });
still.addEventListener('change', () => requestAnimationFrame(frame));
requestAnimationFrame(frame);
}
