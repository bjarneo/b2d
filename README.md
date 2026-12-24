<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <img src="assets/logo.svg" alt="b2d" width="320">
  </picture>
</p>

<p align="center"><b>A fast 2D game engine for Linux. Write your game in Lua. Start it with one command.</b></p>

<p align="center">
  <a href="docs/getting-started.md">Get started</a> ·
  <a href="docs/README.md">Documentation</a> ·
  <a href="examples">Examples</a> ·
  <a href="skills/b2d/SKILL.md">Skill for AI agents</a>
</p>

![20,000 orbs in one drawing call](docs/images/orbs.jpg)

## Your first game

Make a folder with one file, `main.lua`:

```lua
local x = 0

function love.update(dt)
	x = x + 100 * dt
end

function love.draw()
	love.graphics.circle('fill', x, 300, 24)
end
```

Start it:

```sh
b2d mygame
```

A ball moves across the window. That is a complete game.

## What you get

- **Graphics:** images, shapes, text, meshes, canvases, particles and shaders.
- **Physics:** bodies, joints, contacts and ray casts.
- **Sound:** WAV, Ogg, MP3 and FLAC, with effects and positions in space.
- **Input:** keyboard, mouse, touch and gamepads.
- **Video, threads, files, compression and random numbers.**
- **One file to share:** `b2d --pack mygame` makes `mygame.b2d`.

b2d has the API of [LÖVE](https://love2d.org) 11.5. Games for that version run without changes.

## Why it is fast

- **Few drawing calls.** b2d joins images, shapes and text into one batch. It can use 16 images in one batch.
- **No extra copies.** Vertices go directly into memory that the graphics card reads.
- **Eight at a time.** Particles, noise and curves use the wide instructions of the processor.
- **Work is kept.** Text layouts are made one time and used again.

You write simple code. b2d does the rest. See [Make it fast](docs/performance.md).

## Install

b2d is built from source. You need Linux, an x86-64 processor with AVX2, and a graphics driver with OpenGL 4.5.

```sh
# Arch Linux
sudo pacman -S --needed git make clang lld luajit sdl3 freetype2 libvorbis libtheora mpg123 libglvnd

git clone https://github.com/bjarneo/b2d
cd b2d
./build.sh
./build/b2d examples/orbs
```

The build also needs the compiler from [blood-lang.org](https://blood-lang.org), version 0.0.22.
If a tool is missing, `build.sh` tells you its name.

## Commands

| Command | Result |
|---|---|
| `b2d mygame` | Runs a folder, a `.b2d` file or a `.love` file |
| `b2d --pack mygame` | Makes `mygame.b2d`, one file to share |
| `b2d --fuse mygame` | Makes `mygame.run`, a program with the game inside |
| `b2d --version` | Shows the version |

## Documentation

| Read this | To learn how to |
|---|---|
| [Get started](docs/getting-started.md) | build b2d and make a small game |
| [The game loop](docs/game-loop.md) | use callbacks, time and settings |
| [Graphics](docs/graphics.md) | draw images, text, canvases and shaders |
| [Input](docs/input.md) | read keys, the mouse and gamepads |
| [Sound](docs/sound.md) | play effects and music |
| [Physics](docs/physics.md) | make things fall, hit and join |
| [Files and data](docs/files.md) | load files and save progress |
| [Make it fast](docs/performance.md) | find and remove slow code |
| [Package your game](docs/packaging.md) | share your game |
| [Work on b2d](docs/contributing.md) | change and test the engine |

## Status

b2d is version 0.1.0. It runs on Linux only. If a game behaves incorrectly, please
[open an issue](https://github.com/bjarneo/b2d/issues) with a small `main.lua` that shows the problem.

[NOTICE](NOTICE) lists the code from other projects in b2d, with the licences.
