// Pick a game with a controller (D-pad or left stick, A or Menu to start) or the arrow keys and Enter.
{
const games = [...document.querySelectorAll('main a')], KEY = 'zeroc8.game';
let sel = 0, on = false, leaving = false, seen = {}, dirBefore = '', repeat = 0;
try { const n = sessionStorage.getItem(KEY); if (n !== null && games[+n]) { sel = +n; on = true; } } catch { /* no storage */ }
function mark() { games.forEach((a, i) => a.classList.toggle('sel', on && i === sel)); if (on) games[sel].focus({ preventScroll: false }); }
function hide() { if (on) { on = false; mark(); } }
// The nearest game in that direction, whatever the layout (2×2, one row, one column)
function move(dir) {
  if (!on) { on = true; mark(); return; }
  const mid = (a) => { const r = a.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; };
  const [x, y] = mid(games[sel]), side = dir === 'left' || dir === 'right', sign = dir === 'left' || dir === 'up' ? -1 : 1;
  let best = -1, least = Infinity;
  games.forEach((a, i) => {
    const [u, v] = mid(a), along = (side ? u - x : v - y) * sign, off = Math.abs(side ? v - y : u - x);
    if (along > 8 && off < along && along + off * 2 < least) { least = along + off * 2; best = i; }
  });
  if (best >= 0) { sel = best; mark(); }
}
function start() { if (leaving) return; if (!on) { on = true; mark(); return; } leaving = true; games[sel].click(); }
games.forEach((a, i) => a.addEventListener('click', () => { try { sessionStorage.setItem(KEY, i); } catch { /* no storage */ } }));

function poll(now) {
  requestAnimationFrame(poll);
  let dir = '', go = false, woke = false;
  for (const p of navigator.getGamepads ? navigator.getGamepads() : []) {
    if (!p || !p.connected) continue;
    const down = (i) => !!(p.buttons[i] && p.buttons[i].pressed), x = p.axes[0] || 0, y = p.axes[1] || 0;
    const ok = down(0) || down(9);
    if (!(p.index in seen)) { woke = true; seen[p.index] = ok; } // the press that wakes the controller only shows the selection
    if (ok && !seen[p.index]) go = true;
    seen[p.index] = ok;
    dir = dir || (down(12) ? 'up' : down(13) ? 'down' : down(14) ? 'left' : down(15) ? 'right'
      : Math.max(Math.abs(x), Math.abs(y)) < 0.6 ? '' : Math.abs(x) > Math.abs(y) ? (x < 0 ? 'left' : 'right') : y < 0 ? 'up' : 'down');
  }
  if (woke) { on = true; mark(); dirBefore = dir; repeat = now + 450; return; }
  if (dir && (dir !== dirBefore || now > repeat)) { repeat = now + (dir !== dirBefore ? 450 : 180); move(dir); }
  dirBefore = dir;
  if (go) start();
}
addEventListener('keydown', (e) => {
  const dir = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right' }[e.key];
  if (dir && !e.ctrlKey && !e.altKey && !e.metaKey) { e.preventDefault(); move(dir); }
});
addEventListener('mousemove', (e) => { if (e.movementX || e.movementY) hide(); });
addEventListener('pageshow', (e) => { if (e.persisted) { leaving = false; seen = {}; } });
mark();
requestAnimationFrame(poll);
}
