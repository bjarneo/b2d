<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <img src="assets/logo.svg" alt="b2d" width="320">
  </picture>
</p>

<p align="center"><b>A fast 2D game engine for Linux.</b></p>

<p align="center">
  <a href="docs/getting-started.md">Get started</a> ·
  <a href="docs/README.md">Documentation</a> ·
  <a href="docs/api.md">Functions</a> ·
  <a href="examples">Examples</a> ·
  <a href="skills/b2d/SKILL.md">Skill for AI agents</a>
</p>

![Boxes and balls that fell into a pile](docs/images/tumble.jpg)

## A complete game

```blood
namespace hello

pub fn main() fails { b2d.Error } {
    provide { b2d.Host } {
        let g = b2d.open(b2d.Setup { title: "Hello" })?
        defer g.close()
        let x: f32 = 100.0

        while g.next() {
            if g.down(.Right) { x += 400.0 * g.dt() }
            g.color(b2d.hex(0xFF3B4E))
            g.circle(x, 360.0, 50.0)
        }
    }
}
```

Open the window. Loop. Draw. There are no callbacks and no hidden state.

## What you get

- **Shapes with smooth edges:** circles, boxes, lines, arcs and polygons, in every size.
- **Images, canvases and shaders.**
- **Sharp text in every zoom.** A font is included.
- **Physics:** bodies, joints, sensors and rays.
- **Sound and music:** WAV, Ogg Vorbis and MP3.
- **Keyboard, mouse and up to four gamepads.**
- **Particles, random numbers, noise and saved files.**
- **One file to share:** `game.b2d` holds the program and all its files.

## Why it is fast

- **One form for everything.** An image, a letter and a circle are each 40 bytes for the graphics card. They go there together, in one order.
- **No waste on the way.** b2d writes directly to memory that the graphics card reads.
- **No pauses.** Nothing collects garbage while you play.

This is the time for one call, on a Ryzen 5 2600X from 2018:

| Call | Time |
|---|---|
| `g.rect` or `g.circle` | 4 ns |
| `g.image` | 5 ns |
| `g.place`, turned and scaled | 15 ns |
| `g.text`, each letter | 22 ns |

So 100,000 images take half a millisecond. Measure your own computer with `blood run bench.main --release`.

## Install

You need Linux, an x86-64 processor with AVX2, and a graphics driver with OpenGL 4.5.

1. Install the compiler, version 0.0.22, from [blood-lang.org](https://blood-lang.org). Then check that your terminal finds it:

   ```sh
   blood --version
   ```

   If it does not, add this line to `~/.bashrc` and open a new terminal:

   ```sh
   export PATH="$HOME/.blood/bin:$PATH"
   ```

2. Install the libraries. On Arch Linux:

   ```sh
   sudo pacman -S --needed clang lld sdl3 freetype2 libvorbis mpg123 libglvnd
   ```

3. Try an example:

   ```sh
   git clone https://github.com/bjarneo/b2d
   cd b2d
   blood run tumble.main --release
   ```

Now [make your own game](docs/getting-started.md).

## Status

b2d is young. The version is 0.2, and names can still change. It runs on Linux only.

b2d contains Box2D and the Vera font. [NOTICE](NOTICE) has their licences.
