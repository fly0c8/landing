// The news scroller below the logo: a straight scroller in a 5×7 pixel font with copper colours,
// which flips upside down now and then and back again.
// The text is the content of #news in index.html. It shows letters, digits and . , ! ? : ' - + only.
// Without scripts, or when the system asks for reduced motion, that text is shown as a normal line instead.
{
// Seven rows per letter, five bits per row
const FONT = {
  A: '0E11111F111111', B: '1E11111E11111E', C: '0E11101010110E', D: '1E11111111111E', E: '1F10101E10101F', F: '1F10101E101010', G: '0E11101711110F',
  H: '1111111F111111', I: '0E04040404040E', J: '0702020202120C', K: '11121418141211', L: '1010101010101F', M: '111B1515111111', N: '11111915131111',
  O: '0E11111111110E', P: '1E11111E101010', Q: '0E11111115120D', R: '1E11111E141211', S: '0F10100E01011E', T: '1F040404040404', U: '1111111111110E',
  V: '11111111110A04', W: '11111115151B11', X: '11110A040A1111', Y: '11110A04040404', Z: '1F01020408101F', Ä: '0A000E111F1111', Ö: '0A000E1111110E', Ü: '0A00111111110E',
  0: '0E11131519110E', 1: '040C040404040E', 2: '0E11010204081F', 3: '1F02040201110E', 4: '02060A121F0202', 5: '1F101E0101110E', 6: '0608101E11110E',
  7: '1F010204080808', 8: '0E11110E11110E', 9: '0E11110F01020C',
  '.': '00000000000C0C', ',': '000000000C0408', '!': '04040404040004', '?': '0E110102040004', ':': '000C0C000C0C00', "'": '0C040800000000', '-': '0000001F000000', '+': '0004041F040400',
};
const COPPER = ['#fff', '#ffc', '#fe8', '#fd4', '#fb1', '#f90', '#f70', '#e50', '#f70', '#f90', '#fb1', '#fd4', '#fe8', '#ffc'];
const PX = 2, LH = 14, STEP = 13, H = 20, SPEED = 62; // canvas pixels; SPEED per second
const UPRIGHT = 8, FLIPPED = 4, TURN = 0.7; // seconds the text stays upright, stays upside down, and takes to turn over

const p = document.getElementById('news'), text = p.textContent.trim().replace(/\s+/g, ' ').toUpperCase();
const strip = document.createElement('canvas'), sc = strip.getContext('2d');
strip.width = text.length * STEP; strip.height = LH;
[...text].forEach((ch, n) => {
  const g = FONT[ch]; if (!g) return;
  const at = (x, y) => (x < 0 || x > 4 || y < 0 || y > 6 ? 0 : (parseInt(g.substr(y * 2, 2), 16) >> (4 - x)) & 1);
  for (let y = 0; y < 7; y++) for (let x = 0; x < 5; x++) { // double size with smoothed corners (Scale2x), as in the logo
    const e = at(x, y), a = at(x, y - 1), b = at(x + 1, y), c = at(x - 1, y), d = at(x, y + 1);
    const back = x === 0 && 'BDEFLPR'.includes(ch); // keep the straight back square, or D reads as O
    [!back && c === a && c !== d && a !== b ? a : e, a === b && a !== c && b !== d ? b : e, !back && d === c && d !== b && c !== a ? c : e, b === d && b !== a && d !== c ? d : e]
      .forEach((v, k) => { if (!v) return; const py = y * 2 + (k >> 1); sc.fillStyle = COPPER[py]; sc.fillRect(n * STEP + x * 2 + (k & 1), py, 1, 1); });
  }
});

const cv = document.createElement('canvas'), ctx = cv.getContext('2d'), still = matchMedia('(prefers-reduced-motion:reduce)');
cv.id = 'scroller'; cv.setAttribute('aria-hidden', 'true'); p.after(cv);
let W = 0, x = 0, clock = 0, last = 0, running = false;
function size() { W = Math.ceil(innerWidth / PX); cv.width = W; cv.height = H; cv.style.width = W * PX + 'px'; cv.style.height = H * PX + 'px'; }
// Height of the text: 1 upright, -1 upside down, and in between while it turns over
function flip(t) {
  t %= UPRIGHT + FLIPPED + TURN * 2;
  if (t < UPRIGHT) return 1;
  if (t < UPRIGHT + TURN) return Math.cos((t - UPRIGHT) / TURN * Math.PI);
  if (t < UPRIGHT + TURN + FLIPPED) return -1;
  return -Math.cos((t - UPRIGHT - TURN - FLIPPED) / TURN * Math.PI);
}
function frame(ms) {
  if (still.matches) { running = false; return; }
  const dt = Math.max(0, Math.min(0.1, (ms - last) / 1000)); last = ms; clock += dt; x += dt * SPEED;
  if (x > W + strip.width) x = 0;
  ctx.setTransform(1, 0, 0, 1, 0, 0); ctx.clearRect(0, 0, W, H);
  ctx.imageSmoothingEnabled = false; ctx.setTransform(1, 0, 0, flip(clock), 0, H / 2); // turn around the middle of the line
  ctx.drawImage(strip, W - Math.floor(x), -LH / 2); // the text enters from the right
  requestAnimationFrame(frame);
}
function mode() {
  document.documentElement.classList.toggle('scrolling', !still.matches);
  if (!still.matches && !running) { running = true; last = performance.now(); requestAnimationFrame(frame); }
}
size(); x = W * 0.6; mode(); // start with the first words already in view
addEventListener('resize', size);
still.addEventListener('change', mode);
}
