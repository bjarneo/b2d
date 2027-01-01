# Examples

Start any of them from the folder of b2d. You need the first line only one time:

```sh
blood pkg fetch
blood run swarm.main --release
```

Until you press a key, the ten games play themselves.

You can play all ten with a gamepad: each game shows its buttons when one is connected. P or Start is a pause, F11 shows the keys again, and Escape or Back and Start together end the game.

You can also play them without the compiler. The web page has [fourteen of them](https://bjarneo.github.io/b2d/games/) for Linux and for Android. On Linux, make the file a program with `chmod +x`, and start it.

## Start here

| Example | What you learn |
|---|---|
| [hello](hello/src/main.blood) | The window, the loop and the keys, in 25 lines. |
| [tumble](tumble/src/main.blood) | Physics and particles, in 70 lines. |
| [orbs](orbs/src/main.blood) | Thousands of things that move. |
| [hello3d](hello3d/src/main.blood) | A scene in 3D with a tree, a ball and shadows, in 30 lines. |

## In 3D

| Example | You play it with | What you learn |
|---|---|---|
| [snow3d](snow3d/src/main.blood) | Left, Right, Down, Space | Ground from heights, 990 trees, a figure with a skeleton, shadows, a trail, snow in the air |
| [wreck3d](wreck3d/src/main.blood) | Arrow keys, Space, Shift | Physics in 3D: a truck, towers of stones, blasts, dolls that walk, fall and get up again |
| [cans](cans/src/main.blood) | Your hands in a headset, or the mouse | One game for a headset and for a screen: hands that take and throw, a sign in the world, a simulator |

To see `cans` in a headset without having one, start it with `B2D_VR=fake blood run cans.main`. [Virtual reality](../docs/vr.md) tells which keys move the hands.

`snow3d` reads the model `data/rider.glb`. [`art/rider.py`](snow3d/art/rider.py) makes it with Blender. Start the game from the folder of b2d, so that it finds the file.

## With others

| Example | You play it with | What you learn |
|---|---|---|
| [floe](floe/src/main.blood) | Arrow keys, Space | A lobby that finds games on the network, players who come and go, bots, ice that breaks for everybody at once, a new host when the old one leaves |

Two to eight people play `floe` on one network. To try it alone, start it in two terminals:

```sh
blood run floe.main -- host
blood run floe.main -- join
```

[Multiplayer](../docs/multiplayer.md) tells how it works.

## A game with menus

| Game | You play it with | What you learn |
|---|---|---|
| [prowl](prowl/src/main.blood) | WASD, Shift, or keys that you choose | Menus, own keys, a map from text, sprites with clips, guards that find ways, a night with lamps |

A cat steals the jewels of a museum at night. The guards see what is in the light of their lamps, and they hear a cat that runs. Nobody sees a cat that sits still in a box.

## Ten games

| Game | You play it with | What you learn |
|---|---|---|
| [swarm](swarm/src/main.blood) | WASD, the mouse, Space | Lines that glow, a floor of springs, a list of foes |
| [horde](horde/src/main.blood) | WASD, then 1, 2 or 3 | A grid that finds who is near, thousands of foes, choices |
| [koi](koi/src/main.blood) | Arrow keys or the mouse | A canvas, a shader with values from the game, bodies that bend |
| [cavern](cavern/src/main.blood) | WASD, the mouse | Lights and shadows, a cave from random numbers, a way through it |
| [dunes](dunes/src/main.blood) | Arrow keys | Wheels and joints, ground from noise, a camera, colours that change |
| [drift](drift/src/main.blood) | Arrow keys, Space | Cars, a smooth road through points, a canvas that remembers |
| [siege](siege/src/main.blood) | The mouse, or Up, Down and Space | Bodies that break, blasts, how to aim |
| [hop](hop/src/main.blood) | Arrow keys, Space | Pixel art from text, tiles, a jump that feels good |
| [pulse](pulse/src/main.blood) | D, F, J, K | A song from numbers, the beat, a road into the distance |
| [gems](gems/src/main.blood) | The mouse, or arrow keys and Space | A board, smooth movement, a saved score |

[kit](kit/src/kit.blood) is what the ten games share: sounds from numbers, soft light, glow, and the seat for the player. Copy what you need.
