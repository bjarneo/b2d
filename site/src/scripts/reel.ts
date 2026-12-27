// Films that play while you see them: [data-reel] is the name of the film.
import { film } from './films';
import { moving, onMotion, watch } from './motion';

for (const v of document.querySelectorAll<HTMLVideoElement>('[data-reel]')) {
  let seen = false;
  const go = () => {
    if (!seen || !moving() || document.hidden) return v.pause();
    v.src ||= film(innerWidth < 768 ? (v.dataset.tall ?? v.dataset.reel!) : v.dataset.reel!, Number(v.dataset.wide ?? 1));
    v.play().catch(() => {});
  };
  watch(v, (s) => {
    seen = s;
    go();
  });
  onMotion(go);
  document.addEventListener('visibilitychange', go);
}

// The 2 becomes a 3 when it is in view, and a 2 again when it is out of view.
const turn = document.querySelector<HTMLElement>('[data-turns]')!;
watch(turn, (s) => s && turn.setAttribute('data-three', ''), 0.6);
watch(turn, (s) => s || turn.removeAttribute('data-three'));
