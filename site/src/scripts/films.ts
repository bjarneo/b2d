// The films of the games: the right file for this screen.
const media = `${import.meta.env.BASE_URL.replace(/\/$/, '')}/media/`;
const av1 = document.createElement('video').canPlayType('video/webm; codecs="av01.0.08M.10"') === 'probably';

export const picture = (id: string) => `${media}${id}.jpg`;
/** `wide` is how much of the window the film fills, from 0 to 1. */
export function film(id: string, wide = 1) {
  if (id === 'floe-tall') return `${media}${id}-540.mp4`;
  if (innerWidth * wide * Math.min(devicePixelRatio, 2) < 1100) return `${media}${id}-540.mp4`;
  return `${media}${id}${av1 ? '-900.webm' : '-720.mp4'}`;
}
