const repo = 'https://github.com/bjarneo/b2d/blob/master/examples';

const list = [
  { id: 'swarm', name: 'Swarm', line: 'Neon shapes on a floor of springs. Every shot bends it.', keys: 'WASD, mouse, Space', lines: 470, ink: '#9d8bff' },
  { id: 'horde', name: 'Horde', line: 'More than 5,000 foes at one time, in a few draw calls.', keys: 'WASD, then 1, 2 or 3', lines: 684, ink: '#6fe06a' },
  { id: 'koi', name: 'Koi', line: 'A pond. One small shader makes the water and its light.', keys: 'Arrow keys or mouse', lines: 486, ink: '#3fe3c8' },
  { id: 'dunes', name: 'Dunes', line: 'A truck with real wheels, on hills that never end.', keys: 'Arrow keys', lines: 423, ink: '#ff9466' },
  { id: 'siege', name: 'Siege', line: 'A cannon, and castles that fall and break.', keys: 'Mouse', lines: 588, ink: '#62c8ff' },
  { id: 'cavern', name: 'Cavern', line: 'A dark cave. Each light throws real shadows.', keys: 'WASD, mouse', lines: 556, ink: '#ff8fd0' },
  { id: 'drift', name: 'Drift', line: 'Six cars. The road remembers every tyre mark.', keys: 'Arrow keys, Space', lines: 473, ink: '#a9e34b' },
  { id: 'hop', name: 'Hop', line: 'Pixel art with square pixels, and a jump that feels good.', keys: 'Arrow keys, Space', lines: 548, ink: '#ffc14d' },
  { id: 'pulse', name: 'Pulse', line: 'A rhythm game that writes its own song when it starts.', keys: 'D, F, J, K', lines: 374, ink: '#ff7ae6' },
  { id: 'gems', name: 'Gems', line: 'Swap, match, fall. A small game with smooth movement.', keys: 'Mouse', lines: 472, ink: '#c79bff' },
];

export const games = list.map((g) => ({
  ...g,
  run: `blood run ${g.id}.main --release`,
  code: `${repo}/${g.id}/src/main.blood`,
}));
export type Game = (typeof games)[number];
