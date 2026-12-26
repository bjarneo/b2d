// The program on the page, line for line, in the browser.
import { centred, moving, onMotion, watch } from './motion';

const root = document.querySelector<HTMLElement>('[data-loop]')!;
const canvas = root.querySelector<HTMLCanvasElement>('[data-game]')!;
const c = canvas.getContext('2d')!;
const v: Record<string, number> = { left: 400, right: 400, y: 360, r: 50 };
let color = '#ff3b4e';
let x = 640;
const down = { left: false, right: false };
let taken = false;
let seen = false;
let last = 0;
let clock = 0;

function hold(way: 'left' | 'right', on: boolean, byHand = true) {
  if (byHand) taken = true;
  down[way] = on;
  root.querySelector(`[data-hold=${way}]`)!.toggleAttribute('data-down', on);
  root.querySelector(`[data-if=${way}]`)!.toggleAttribute('data-down', on);
  if (byHand && on) run();
}

function draw() {
  c.fillStyle = '#0d0d12';
  c.fillRect(0, 0, 1280, 720);
  c.fillStyle = color;
  c.beginPath();
  c.arc(x, v.y, v.r, 0, 7);
  c.fill();
}

let on = false;
function frame(t: number) {
  const dt = Math.min(0.05, (t - last) / 1000);
  last = t;
  if (!taken && moving()) {
    // Nobody is here yet: walk from side to side.
    clock += dt;
    if (down.right && x > 1120) (hold('right', false, false), (clock = 0));
    else if (down.left && x < 160) (hold('left', false, false), (clock = 0));
    else if (!down.left && !down.right && clock > 0.45) hold(x > 640 ? 'left' : 'right', true, false);
  }
  if (down.left) x -= v.left * dt;
  if (down.right) x += v.right * dt;
  draw();
  on = seen && !document.hidden && (moving() || down.left || down.right);
  if (on) requestAnimationFrame(frame);
}
function run() {
  if (on || !seen) return;
  on = true;
  last = performance.now();
  requestAnimationFrame(frame);
}

for (const b of root.querySelectorAll<HTMLElement>('[data-hold]')) {
  const way = b.dataset.hold as 'left' | 'right';
  b.addEventListener('pointerdown', (e) => {
    b.setPointerCapture(e.pointerId);
    hold('left', false);
    hold('right', false);
    hold(way, true);
  });
  for (const end of ['pointerup', 'pointercancel', 'lostpointercapture', 'blur']) b.addEventListener(end, () => hold(way, false));
  b.addEventListener('contextmenu', (e) => e.preventDefault());
  for (const [type, is] of [['keydown', true], ['keyup', false]] as const)
    b.addEventListener(type, (e) => {
      if (e.key !== ' ' && e.key !== 'Enter') return;
      e.preventDefault();
      hold(way, is);
    });
}

const way = (e: KeyboardEvent) => (e.key === 'ArrowLeft' ? 'left' : e.key === 'ArrowRight' ? 'right' : null);
addEventListener('keydown', (e) => {
  const w = way(e);
  if (!w || e.ctrlKey || e.altKey || e.metaKey || !centred(root) || (e.target as Element).closest('[role=slider], input')) return;
  e.preventDefault();
  if (!taken) (hold('left', false), hold('right', false));
  if (!e.repeat) hold(w, true);
});
addEventListener('keyup', (e) => {
  const w = way(e);
  if (w && taken) hold(w, false);
});

/* The yellow numbers */

for (const el of root.querySelectorAll<HTMLElement>('[role=slider]')) {
  const k = el.dataset.k!;
  const step = Number(el.dataset.step);
  const [least, most] = [Number(el.ariaValueMin), Number(el.ariaValueMax)];
  const set = (n: number) => {
    v[k] = Math.min(most, Math.max(least, Math.round(n / step) * step));
    el.textContent = v[k].toFixed(1);
    el.ariaValueNow = String(v[k]);
    draw();
  };
  set(v[k]);
  let from: { x: number; n: number } | null = null;
  el.addEventListener('pointerdown', (e) => {
    from = { x: e.clientX, n: v[k] };
    el.setPointerCapture(e.pointerId);
  });
  el.addEventListener('pointermove', (e) => from && set(from.n + ((e.clientX - from.x) * step) / 2));
  for (const end of ['pointerup', 'pointercancel']) el.addEventListener(end, () => (from = null));
  el.addEventListener('keydown', (e) => {
    const by = { ArrowRight: 1, ArrowUp: 1, ArrowLeft: -1, ArrowDown: -1, PageUp: 10, PageDown: -10 }[e.key];
    if (by) set(v[k] + by * step);
    else if (e.key === 'Home') set(least);
    else if (e.key === 'End') set(most);
    else return;
    e.preventDefault();
  });
}
root.querySelector<HTMLInputElement>('[data-color]')!.addEventListener('input', (e) => {
  color = (e.target as HTMLInputElement).value;
  root.querySelector('[data-hex]')!.textContent = `0x${color.slice(1).toUpperCase()}`;
  draw();
});

draw();
watch(root, (s) => ((seen = s), run()));
onMotion(run);
document.addEventListener('visibilitychange', run);
