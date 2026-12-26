// One switch for all that moves on the page. It starts as the system asks for it.
const asked = matchMedia('(prefers-reduced-motion: reduce)');
let on = !asked.matches;
const list: ((on: boolean) => void)[] = [];

export const moving = () => on;
export const onMotion = (f: (on: boolean) => void) => list.push(f);

function set(next: boolean) {
  on = next;
  document.documentElement.classList.toggle('still', !on);
  const button = document.querySelector<HTMLButtonElement>('[data-motion]')!;
  button.setAttribute('aria-pressed', String(!on));
  const name = on ? 'Stop all movement' : 'Start all movement';
  button.setAttribute('aria-label', name);
  button.title = name;
  list.forEach((f) => f(on));
}

document.querySelector('[data-motion]')!.addEventListener('click', () => set(!on));
asked.addEventListener('change', () => set(!asked.matches));
queueMicrotask(() => set(on));

/** Calls `f` when the part comes into view and when it leaves. */
export function watch(el: Element, f: (seen: boolean) => void, part = 0) {
  new IntersectionObserver((e) => f(e[e.length - 1].isIntersecting), { threshold: part }).observe(el);
}

/** Is this part in the middle of the window? Then the arrow keys belong to it. */
export function centred(el: Element) {
  const r = el.getBoundingClientRect();
  return r.top < innerHeight / 2 && r.bottom > innerHeight / 2;
}
