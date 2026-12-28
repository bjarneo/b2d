import { base, files } from './links';
const repo = 'https://github.com/bjarneo/b2d/blob/master/examples';

const list = [
  { id: 'swarm', name: 'Swarm', line: 'Neon shapes on a floor of springs. Every shot bends it.', keys: 'WASD, mouse, Space', lines: 476, ink: '#9d8bff' },
  { id: 'snow3d', name: 'Snow', line: 'A ride down a mountain, between 990 trees.', keys: 'Left, Right, Down, Space', lines: 286, ink: '#9cc4ff' },
  { id: 'horde', name: 'Horde', line: 'More than 5,000 foes at one time, in a few draw calls.', keys: 'WASD, then 1, 2 or 3', lines: 693, ink: '#6fe06a' },
  { id: 'prowl', name: 'Prowl', line: 'A cat, a museum, and guards with lamps.', keys: 'WASD, Shift, or your own keys', lines: 977, ink: '#ffb765' },
  { id: 'koi', name: 'Koi', line: 'A pond. One small shader makes the water and its light.', keys: 'Arrow keys or mouse', lines: 489, ink: '#3fe3c8' },
  { id: 'wreck3d', name: 'Wreck', line: 'A truck with a cannon, and seven towers to break.', keys: 'Arrow keys, Space, Shift', lines: 543, ink: '#ff7f70' },
  { id: 'floe', name: 'Floe', line: 'Two to eight people on one network. The ice breaks for all of them.', keys: 'Arrow keys, Space', lines: 1002, ink: '#8feaff' },
  { id: 'dunes', name: 'Dunes', line: 'A truck with real wheels, on hills that never end.', keys: 'Arrow keys', lines: 426, ink: '#ff9466' },
  { id: 'siege', name: 'Siege', line: 'A cannon, and castles that fall and break.', keys: 'Mouse', lines: 591, ink: '#62c8ff' },
  { id: 'cavern', name: 'Cavern', line: 'A dark cave. Each light throws real shadows.', keys: 'WASD, mouse', lines: 569, ink: '#ff8fd0' },
  { id: 'drift', name: 'Drift', line: 'Six cars. The road remembers every tyre mark.', keys: 'Arrow keys, Space', lines: 480, ink: '#a9e34b' },
  { id: 'hop', name: 'Hop', line: 'Pixel art with square pixels, and a jump that feels good.', keys: 'Arrow keys, Space', lines: 550, ink: '#ffc14d' },
  { id: 'pulse', name: 'Pulse', line: 'A rhythm game that writes its own song when it starts.', keys: 'D, F, J, K', lines: 402, ink: '#ff7ae6' },
  { id: 'gems', name: 'Gems', line: 'Swap, match, fall. A small game with smooth movement.', keys: 'Mouse', lines: 497, ink: '#c79bff' },
];

export interface Game {
  id: string;
  name: string;
  /** The name on its small picture. */
  tile: string;
  line: string;
  keys: string;
  ink: string;
  /** The files to play it. */
  web?: string;
  linux: string;
  arm?: string;
  android: string;
  /** For a game that is in the repository: how to start it, and where its code is. */
  run?: string;
  code?: string;
  lines?: number;
}
const inside: Game[] = list.map((g) => ({
  ...g,
  tile: g.name,
  web: `${base}/play/${g.id}/`,
  run: `blood run ${g.id}.main --release`,
  code: `${repo}/${g.id}/src/main.blood`,
  linux: `${files}/${g.id}-x86_64.b2d`,
  arm: `${files}/${g.id}-aarch64.b2d`,
  android: `${files}/${g.id}.apk`,
}));
// Games that you only get as a program: `scripts/media.sh` gets their files.
const knut: Game = {
  id: 'knut',
  name: 'Kanada Knut',
  tile: 'Knut',
  line: '18 levels through Norway, and trolls that took the silver.',
  keys: 'Arrow keys, Space and X, or fingers',
  ink: '#ff7a5c',
  linux: `${base}/media/kanada-knut-x86_64.b2d`,
  android: `${base}/media/kanada-knut.apk`,
};
const raludo: Game = {
  id: 'raludo',
  name: 'RÅLUDO',
  tile: 'RÅLUDO',
  line: 'Ludo from Norway, gone wild. An elk runs over the board, and a kraken waits below.',
  keys: 'Mouse, Space, 1 to 9, or fingers',
  ink: '#ffd400',
  linux: `${base}/media/raludo-x86_64.b2d`,
  android: `${base}/media/raludo.apk`,
};
const cannon: Game = {
  id: 'cannon',
  name: 'Cannon',
  tile: 'Cannon',
  line: 'Small animals, 24 missions, and one very large gun. It is a bloody war.',
  keys: 'WASD and mouse, a gamepad, or fingers',
  ink: '#e2a45c',
  linux: `${base}/media/cannon-x86_64.b2d`,
  android: `${base}/media/cannon.apk`,
};
export const games: Game[] = [inside[0], knut, inside[1], raludo, inside[2], cannon, ...inside.slice(3)];
