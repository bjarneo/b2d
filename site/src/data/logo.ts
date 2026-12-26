// The letters of the logo as outlines: each letter is its shape and the hole in it.
export type Ring = [number, number][];
const ring = (d: string): Ring => d.split('L').map((p) => p.trim().split(' ').map(Number) as [number, number]);

export const W = 359.9;
export const H = 120;

export const b: Ring[] = [
  ring('29.92 0L65.92 0L55.95 40L103.9 40L119.1 59.41L108.8 100.6L84 120L0 120'),
  ring('48.72 69L80.72 69L75.23 91L43.23 91'),
];
export const two: Ring[] = [
  ring('142.9 0L226.9 0L242.1 19.41L233.6 53.59L208.7 73L160.7 73L157.5 86L225.5 86L217 120L113 120L126.9 64.41L151.7 45L199.7 45L202.7 33L134.7 33'),
];
export const d: Ring[] = [
  ring('241.1 59.41L265.9 40L313.9 40L323.9 0L359.9 0L330 120L246 120L230.8 100.6'),
  ring('274.7 69L306.7 69L301.2 91L269.2 91'),
];

export const path = (rings: Ring[]) => rings.map((r) => 'M' + r.map((p) => p.join(' ')).join('L') + 'Z').join('');
