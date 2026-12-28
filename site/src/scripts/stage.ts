// The first part of the page: a red plate with the logo cut out of it, and the games behind it.
// Scrolling flies through the letters. Then you choose a game, or they play by themselves.
import { b, two, d, W, H, type Ring } from '../data/logo';
import { games } from '../data/games';
import { film, picture } from './films';
import { centred, moving, onMotion, watch } from './motion';

const $ = <T extends Element = HTMLElement>(q: string, from: ParentNode = document) => from.querySelector<T>(q)!;
const root = $('[data-stage]');
const sticky = $('[data-sticky]');
const plate = $<SVGSVGElement>('[data-plate]');
const cut = $<SVGPathElement>('path', plate);
const hero = $('[data-hero]');
const select = $('[data-select]');
const mark = $('[data-mark]');
const tiles = [...document.querySelectorAll<HTMLButtonElement>('[data-tiles] button')];
const films = [...document.querySelectorAll<HTMLVideoElement>('[data-film]')];
const band = $('[data-band]');
const auto = $('[data-auto]');
const TURN = 6500;

/* The plate */

type Part = { rings: Ring[]; x: number; y: number; s: number };
let parts: Part[] = [];
let view = { w: 1, h: 1 };
let hole = { x: 0, y: 0 }; // The place in the letters that we fly through.
let far = 9;

function layout() {
  const w = sticky.clientWidth;
  const h = sticky.clientHeight;
  view = { w, h };
  const side = Math.min(Math.max(20, w * 0.046), 88);
  const top = h < 560 ? 72 : Math.max(84, w < 768 ? 0 : h * 0.115);
  const room = h - top - hero.offsetHeight - (w < 768 ? 26 : 12);
  if (w / h < 0.85) {
    // A tall window: the letters go down like stairs.
    const s = Math.min((room - 16) / (H * 3), (w - side * 2) / 215);
    const step = (w - side * 2 - 130 * s) / 2;
    parts = [
      { rings: b, x: side, y: top, s },
      { rings: two, x: side + step - 113 * s, y: top + H * s + 8, s },
      { rings: d, x: side + step * 2 - 230.8 * s, y: top + H * s * 2 + 16, s },
    ];
    hole = { x: parts[1].x + 168 * s, y: parts[1].y + 103 * s };
    far = Math.max(h / 2 / 14, w / 2 / 40) / s;
  } else {
    const s = Math.min((w - side * 2) / W, room / H);
    const x = side;
    parts = [b, two, d].map((rings) => ({ rings, x, y: top + (room - H * s) * 0.35, s }));
    hole = { x: x + 168 * s, y: parts[0].y + 103 * s };
    far = Math.max(h / 2 / 14, w / 2 / 40) / s;
  }
  draw();
}

let intro = 1;
function draw() {
  const p = Math.min(1, Math.max(0, (scrollY - root.offsetTop) / (view.h * 1.1)));
  const fly = moving();
  const e = p ** 1.4;
  const s = fly ? far ** e * intro : 1;
  const cx = hole.x + (view.w / 2 - hole.x) * (fly ? e : 0);
  const cy = hole.y + (view.h / 2 - hole.y) * (fly ? e : 0);
  if (p < 1) {
    let path = `M-9-9H${view.w + 9}V${view.h + 9}H-9Z`;
    for (const part of parts)
      for (const ring of part.rings) {
        path += 'M';
        ring.forEach(([x, y], i) => {
          path += `${i ? 'L' : ''}${(cx + (part.x + x * part.s - hole.x) * s).toFixed(1)} ${(cy + (part.y + y * part.s - hole.y) * s).toFixed(1)}`;
        });
        path += 'Z';
      }
    cut.setAttribute('d', path);
  }
  plate.style.display = p < 1 ? 'block' : 'none';
  plate.style.opacity = fly ? '1' : String(1 - p);
  hero.style.opacity = String(Math.max(0, 1 - p * 5));
  hero.style.transform = `translateY(${-p * view.h * 0.35}px)`;
  hero.inert = p > 0.2;
  const open = p > 0.86;
  select.toggleAttribute('data-open', open);
  select.inert = !open;
  mark.toggleAttribute('data-on', scrollY > view.h * 0.6);
}

let waits = false;
addEventListener('scroll', () => {
  if (waits) return;
  waits = true;
  requestAnimationFrame(() => {
    waits = false;
    draw();
  });
}, { passive: true });
new ResizeObserver(layout).observe(sticky);
document.fonts.ready.then(layout);

/* The games */

let now = 0;
let front = 0;
let taken = false; // True when the visitor has the controls.
let seen = true;
let held = false; // True while somebody points at the links of a game, so that they do not change.
let since = 0;
let turn: ReturnType<typeof setTimeout> | undefined;

function play(v: HTMLVideoElement) {
  if (moving() && seen && !document.hidden) v.play().catch(() => {});
  else v.pause();
}

function load(v: HTMLVideoElement, i: number) {
  if (v.dataset.i === String(i)) return;
  v.dataset.i = String(i);
  v.poster = picture(games[i].id);
  v.src = film(games[i].id);
}

let wipe: Animation[] = [];
function show(i: number, way = 1, quick = false) {
  now = i;
  const g = games[i];
  tiles.forEach((t, k) => {
    t.setAttribute('aria-selected', String(k === i));
    t.tabIndex = k === i ? 0 : -1;
  });
  select.style.setProperty('--g', g.ink);
  $('[data-name]').textContent = g.name;
  $('[data-name]').toggleAttribute('data-long', g.name.length > 8);
  $('[data-line]').textContent = g.line;
  $('[data-keys]').textContent = g.keys;
  const web = $<HTMLAnchorElement>('[data-web]');
  web.hidden = !g.web;
  if (g.web) web.href = g.web;
  $<HTMLAnchorElement>('[data-linux]').href = g.linux;
  $<HTMLAnchorElement>('[data-android]').href = g.android;
  // A game of the repository also has a command and its code.
  const code = $<HTMLAnchorElement>('[data-code]');
  const run = $('[data-run]');
  code.hidden = !g.code;
  run.hidden = !g.run;
  if (g.code && g.run) {
    code.href = g.code;
    $('[data-lines]').textContent = String(g.lines);
    run.dataset.copy = g.run;
    const label = $('[data-copy-label]', run);
    delete label.dataset.was;
    label.textContent = g.run;
  }

  wipe.forEach((a) => a.finish());
  wipe = [];
  const old = films[front];
  const next = films[(front = 1 - front)];
  load(next, i);
  next.currentTime = 0;
  old.style.zIndex = '0';
  next.style.zIndex = '1';
  play(next);
  if (moving() && !quick) {
    // The new game wipes over the old one along the slant of the letters.
    const lean = (view.h * 0.2493 * 100) / view.w;
    const edge = (t: number) =>
      way > 0
        ? `polygon(${100 - t + lean}% 0, 100% 0, 100% 100%, ${100 - t}% 100%)`
        : `polygon(0 0, ${t}% 0, ${t - lean}% 100%, 0 100%)`;
    const time = { duration: 620, easing: 'cubic-bezier(0.65, 0, 0.15, 1)' };
    band.style.setProperty('--g', g.ink);
    band.style.display = 'block';
    band.style.zIndex = '2';
    const from = way > 0 ? view.w + view.h * 0.13 : -view.w * 0.16 - view.h * 0.13;
    const to = way > 0 ? -view.w * 0.16 - view.h * 0.13 : view.w + view.h * 0.13;
    const reveal = next.animate([{ clipPath: edge(0) }, { clipPath: edge(100 + lean) }], time);
    const sweep = band.animate([{ transform: `translateX(${from}px) skewX(-14deg)` }, { transform: `translateX(${to}px) skewX(-14deg)` }], time);
    sweep.onfinish = () => (band.style.display = 'none');
    reveal.onfinish = () => old.pause();
    wipe = [reveal, sweep];
  } else old.pause();
  plan();
}

/** The next turn, if the games play by themselves. */
function plan() {
  clearTimeout(turn);
  const bar = $('[data-time]', tiles[now]);
  bar.getAnimations().forEach((a) => a.cancel());
  if (taken || held || !moving() || !seen || document.hidden) return;
  since = performance.now();
  bar.animate([{ transform: 'scaleX(0)' }, { transform: 'scaleX(1)' }], { duration: TURN, fill: 'forwards' });
  turn = setTimeout(() => show((now + 1) % games.length), TURN);
  // Get the next film while this one plays.
  setTimeout(() => {
    if (performance.now() - since > 2000 && !taken) load(films[1 - front], (now + 1) % games.length);
  }, 2100);
}

function take(i: number, way: number) {
  taken = true;
  auto.textContent = 'You have the controls. Let it play itself.';
  if (i !== now) show(i, way);
  else plan();
}

auto.addEventListener('click', () => {
  if (!taken) return take(now, 1);
  taken = false;
  auto.textContent = 'It plays itself. Press a key.';
  show((now + 1) % games.length);
});
tiles.forEach((t, i) => t.addEventListener('click', () => take(i, i < now ? -1 : 1)));

addEventListener('keydown', (e) => {
  if (select.inert || e.altKey || e.ctrlKey || e.metaKey || e.shiftKey || dialog.open || !centred(root)) return;
  const way = e.key === 'ArrowRight' ? 1 : e.key === 'ArrowLeft' ? -1 : 0;
  if (!way) return;
  e.preventDefault();
  const i = (now + way + games.length) % games.length;
  const had = tiles.includes(document.activeElement as HTMLButtonElement);
  take(i, way);
  if (had) tiles[i].focus({ preventScroll: true });
});

const rest = () => {
  play(films[front]);
  plan();
};
const links = $('#game');
const hold = (yes: boolean) => () => {
  held = yes;
  plan();
};
links.addEventListener('pointerenter', hold(true));
links.addEventListener('pointerleave', hold(false));
links.addEventListener('focusin', hold(true));
links.addEventListener('focusout', hold(false));
onMotion(() => {
  layout();
  rest();
});
watch(root, (s) => {
  seen = s;
  rest();
});
document.addEventListener('visibilitychange', rest);

/* The film with sound */

const dialog = $<HTMLDialogElement>('[data-dialog]');
const cinema = $<HTMLVideoElement>('video', dialog);
$('[data-watch]').addEventListener('click', () => {
  cinema.src ||= cinema.dataset.src!;
  dialog.showModal();
  cinema.play().catch(() => {});
});
dialog.addEventListener('close', () => cinema.pause());
dialog.addEventListener('click', (e) => e.target === dialog && dialog.close());

/* Start */

layout();
load(films[1], 0);
show(0, 1, true);
if (moving() && scrollY < 10) {
  const start = performance.now();
  const step = (t: number) => {
    const k = Math.min(1, (t - start) / 1100);
    intro = 1 + 0.22 * (1 - k) ** 4;
    draw();
    if (k < 1) requestAnimationFrame(step);
  };
  requestAnimationFrame(step);
}
