// Loaded by every game: hold View (Share/Create on PlayStation, button 8) for a second to return to the homepage.
{
const HOLD = 1000, HOME = 'https://runwayperformance.com/';
let since = 0, armed = false, box, bar;
function show(part) {
  if (!box) {
    box = document.createElement('div');
    box.style.cssText = 'position:fixed;left:50%;top:8%;transform:translateX(-50%);z-index:2147483647;pointer-events:none;padding:14px 24px 16px;border-radius:8px;background:#000d;color:#fff;font:700 22px/1.3 system-ui,sans-serif;text-align:center';
    box.textContent = 'Keep holding for all games';
    bar = document.createElement('div'); bar.style.cssText = 'height:6px;margin-top:10px;background:#ff8a00;transform-origin:left';
    box.append(bar); document.body.append(box);
  }
  box.style.display = part > 0 ? 'block' : 'none'; bar.style.transform = `scaleX(${part})`;
}
function poll(now) {
  requestAnimationFrame(poll);
  const held = [...(navigator.getGamepads ? navigator.getGamepads() : [])].some((p) => p && p.connected && p.buttons[8] && p.buttons[8].pressed);
  if (!held) { armed = true; if (since) { since = 0; show(0); } return; }
  if (!armed) return; // still held from the page before
  since = since || now;
  const t = now - since;
  if (t > 250) show(Math.min(1, t / HOLD)); // a short press keeps its meaning in the game
  if (t >= HOLD) { armed = false; since = 0; location.href = HOME; }
}
addEventListener('pageshow', (e) => { if (e.persisted) { armed = false; since = 0; if (box) show(0); } });
requestAnimationFrame(poll);
}
