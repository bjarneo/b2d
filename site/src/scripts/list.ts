// The list of games: one film plays at a time. It is the one that you point at, or the one nearest to the middle of the window.
import { film } from './films';
import { moving, onMotion } from './motion';

const rows = [...document.querySelectorAll<HTMLElement>('[data-row]')];
const video = (row: HTMLElement) => row.querySelector<HTMLVideoElement>('[data-film]')!;
let pointed: HTMLElement | undefined;
let now: HTMLElement | undefined;

function nearest() {
  let best: HTMLElement | undefined;
  let far = innerHeight * 0.6;
  for (const row of rows) {
    const r = video(row).getBoundingClientRect();
    const d = Math.abs((r.top + r.bottom - innerHeight) / 2);
    if (d < far) [best, far] = [row, d];
  }
  return best;
}
function choose() {
  const next = moving() && !document.hidden ? (pointed ?? nearest()) : undefined;
  if (next === now) return;
  if (now) {
    now.removeAttribute('data-on');
    video(now).pause();
  }
  now = next;
  if (!next) return;
  const v = video(next);
  if (!v.src) v.src = film(v.dataset.film!, innerWidth < 768 ? 1 : 0.35);
  // The picture stays until the film has one of its own.
  v.play().then(() => next === now && next.setAttribute('data-on', ''), () => {});
}

let waits = false;
const soon = () => {
  if (waits) return;
  waits = true;
  requestAnimationFrame(() => {
    waits = false;
    choose();
  });
};
addEventListener('scroll', () => {
  pointed = undefined;
  soon();
}, { passive: true });
addEventListener('resize', soon);
document.addEventListener('visibilitychange', choose);
onMotion(choose);
for (const row of rows) {
  row.addEventListener('pointermove', (e) => {
    if (e.pointerType !== 'mouse' || pointed === row) return;
    pointed = row;
    soon();
  });
  row.addEventListener('focusin', () => {
    pointed = row;
    soon();
  });
}
