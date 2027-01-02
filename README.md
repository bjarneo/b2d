<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <img src="assets/logo.svg" alt="b2d" width="300">
  </picture>
</p>

<h3 align="center">A fast game engine for 2D, 3D and VR, on Linux, Windows, Android and the web.</h3>

<p align="center">
  <a href="https://bjarneo.github.io/b2d/">Web page</a> ·
  <a href="docs/getting-started.md">Get started</a> ·
  <a href="docs/README.md">Documentation</a> ·
  <a href="docs/api.md">Functions</a> ·
  <a href="examples/README.md">Ten games</a> ·
  <a href="skills/b2d/SKILL.md">Skill for AI agents</a>
</p>

<p align="center">
  <img src="docs/images/b2d.webp" alt="Ten games that are made with b2d" width="800"><br>
  <a href="https://github.com/bjarneo/b2d/releases/download/v0.6.0/b2d-promo.mp4">Watch the video, with sound (1 minute)</a>
</p>

Open a window. Loop. Draw. That is a whole game:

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

There are no callbacks, no scene files and no hidden state. Your loop is the game.

## Ten games to play and to read

Each one is a single file, and they share a small [kit](examples/kit/src/kit.blood). None of them has an image or a sound file: the code draws every picture and makes every sound. Leave a game alone, and it plays itself.

**[Play in your browser or get the games](https://bjarneo.github.io/b2d/games/)** (WebAssembly, Linux, and Android). You need no compiler and no account.

<table>
  <tr>
    <td width="50%"><a href="examples/swarm/src/main.blood"><img src="docs/images/swarm.jpg" alt="Neon shapes on a floor that bends"></a><br><b>Swarm</b> · light, particles, a floor of springs<br><code>blood run swarm.main --release</code></td>
    <td width="50%"><a href="examples/horde/src/main.blood"><img src="docs/images/horde.jpg" alt="One hero between thousands of monsters"></a><br><b>Horde</b> · more than 5,000 foes in a few draw calls<br><code>blood run horde.main --release</code></td>
  </tr>
  <tr>
    <td><a href="examples/koi/src/main.blood"><img src="docs/images/koi.jpg" alt="Koi fish under water with moving light"></a><br><b>Koi</b> · a shader that makes water<br><code>blood run koi.main --release</code></td>
    <td><a href="examples/cavern/src/main.blood"><img src="docs/images/cavern.jpg" alt="A dark cave with coloured lights and shadows"></a><br><b>Cavern</b> · lights with real shadows<br><code>blood run cavern.main --release</code></td>
  </tr>
  <tr>
    <td><a href="examples/dunes/src/main.blood"><img src="docs/images/dunes.jpg" alt="A red truck on sand hills in the evening"></a><br><b>Dunes</b> · wheels, joints and hills without end<br><code>blood run dunes.main --release</code></td>
    <td><a href="examples/drift/src/main.blood"><img src="docs/images/drift.jpg" alt="Cars that drift through a corner"></a><br><b>Drift</b> · a canvas keeps every tyre mark<br><code>blood run drift.main --release</code></td>
  </tr>
  <tr>
    <td><a href="examples/siege/src/main.blood"><img src="docs/images/siege.jpg" alt="A cannon shoots at a tower with slimes"></a><br><b>Siege</b> · physics: towers that fall and break<br><code>blood run siege.main --release</code></td>
    <td><a href="examples/hop/src/main.blood"><img src="docs/images/hop.jpg" alt="A pixel fox jumps over a gap"></a><br><b>Hop</b> · pixel art with square pixels<br><code>blood run hop.main --release</code></td>
  </tr>
  <tr>
    <td><a href="examples/pulse/src/main.blood"><img src="docs/images/pulse.jpg" alt="Notes come down a road to a striped sun"></a><br><b>Pulse</b> · a rhythm game that writes its own song<br><code>blood run pulse.main --release</code></td>
    <td><a href="examples/gems/src/main.blood"><img src="docs/images/gems.jpg" alt="A board with coloured gems"></a><br><b>Gems</b> · the mouse, smooth movement, a saved score<br><code>blood run gems.main --release</code></td>
  </tr>
</table>

## And these show the rest

<table>
  <tr>
    <td width="50%"><a href="examples/prowl/src/main.blood"><img src="docs/images/prowl.jpg" alt="A cat in a dark museum between the lamps of the guards"></a><br><b>Prowl</b> · menus, own keys, maps, guards that find ways, a night with lamps<br><code>blood run prowl.main --release</code></td>
    <td width="50%"><a href="examples/floe/src/main.blood"><img src="docs/images/floe.jpg" alt="Penguins on a sheet of ice that breaks"></a><br><b>Floe</b> · two to eight people on one network<br><code>blood run floe.main --release</code></td>
  </tr>
  <tr>
    <td><a href="examples/snow3d/src/main.blood"><img src="docs/images/snow3d.jpg" alt="A snowboarder on a hill with trees"></a><br><b>Snow</b> · 3D: a hill, 990 trees, a figure with bones<br><code>blood run snow3d.main --release</code></td>
    <td><a href="examples/wreck3d/src/main.blood"><img src="docs/images/wreck3d.jpg" alt="A truck with a cannon, and a tower that blows up"></a><br><b>Wreck</b> · physics in 3D: a truck, towers and blasts<br><code>blood run wreck3d.main --release</code></td>
  </tr>
  <tr>
    <td><a href="examples/cans/src/main.blood"><img src="docs/images/cans.jpg" alt="A ball hits a pyramid of ten cans in a booth"></a><br><b>Cans</b> · throw balls with your hands in a headset, or with the mouse<br><code>blood run cans.main --release</code></td>
    <td></td>
  </tr>
</table>

New here? Read [hello](examples/hello/src/main.blood) first, then [tumble](examples/tumble/src/main.blood). The [guide to the examples](examples/README.md) tells what you learn from each game.

## What you get

| | |
|---|---|
| **[Drawing](docs/drawing.md)** | Circles, boxes, dashed lines, quadratic/cubic Bézier curves, linear & radial gradients, arcs and convex or concave polygons with smooth edges in every size. Images, sheets, crowds, layers, stencil masks, blend modes, a camera. |
| **[Text](docs/drawing.md#text)** | Sharp in every zoom with drop shadows, outlines (`TextStyle`), inline multi-colored rich text (`Span`, `rich_text`), and font fallback chains (`add_fallback_font`). A font is included. |
| **[Canvases and shaders](docs/drawing.md#canvases)** | Draw on an image (with optional MSAA, depth/stencil and 16-bit HDR). Built-in 2D post-processing (`Post2D`: bloom, vignette, color grading, chromatic aberration, scanlines) or custom GLSL shaders. |
| **[Menus](docs/menus.md)** | Buttons, sliders, dropdowns, color pickers, tooltips, modal confirm dialogs, rich colored logs, text areas, lists and bags — for mouse, keys, gamepad (with on-screen keyboard) and touch. [Keys that the player chooses](docs/input.md). |
| **[Animation](docs/animation.md)** | Sprites with clips, files of Aseprite, springs and smooth movement. |
| **[Maps](docs/maps.md) and [ways](docs/paths.md)** | Maps of the editor Tiled. Figures find their way around walls, over blocks, and across sloped 3D navigation meshes (`NavMesh` with dynamic runtime obstacles), alone or by the thousand. |
| **[Light and dark](docs/night.md)** | Lamps, and walls that throw soft shadows. |
| **[3D](docs/3d.md)** | Scenes with sun, lamps, fog, shadows, skyboxes with cubemap PBR reflections, orthographic cameras, and projected 3D decals. Sculptable terrain (`Ground.update_area`), thousands of trees, fire and smoke, 3D sounds with Doppler and wall occlusion. |
| **[Models](docs/models.md)** | `.glb` and `.gltf` files with bones, clips, 2-bone & look-at IK (`aim_bone`), root motion (`root_delta`), 2D locomotion blend spaces (`blend_2d`), faces, baked AO, embedded lights and cameras, and real surfaces. |
| **[Physics](docs/physics.md)** | Boxes, circles, capsules, compound parts, motorized joints, `Mover2` platformer controller, sensors, sweeps, rays, blasts, groups, and visual debug draw. Box2D is inside. |
| **[Physics in 3D](docs/physics-3d.md)** | Bodies, walkers, cars, 3D ragdolls (`Ragdoll`), Verlet ropes & cloth (`Rope`, `Cloth`), joints, block worlds, and visual debug draw. Box3D is inside. |
| **[Virtual reality](docs/vr.md)** | One line shows a game in a headset: on a PC, on a Quest and others with Android inside, and in the browser. Hands with fingers, rumble, walks and jumps, menus on a panel with a laser, and a simulator for when you have no headset. This part is new: tell us what does not work. |
| **[Multiplayer](docs/multiplayer.md)** | Up to 64 players over LAN or the internet across Linux, Windows, Android, and browsers (dual-stack IPv6 + DNS, X25519 + ChaCha20-Poly1305 AEAD encryption, STUN, room codes, public lobby browser, NAT hole-punching, rate-limited UDP+WebSocket relay, and seamless host handoff). |
| **[Sound](docs/sound.md)** | WAV, Ogg Vorbis, MP3, or numbers from your code. Mixer buses, live low-pass, room reverb, stereo echo/delay and soft limiter DSP, multi-stem adaptive music, loops, 3D Doppler + occlusion, and live `Mic` capture with IMA-ADPCM 4:1 voice compression. |
| **[Input & OS](docs/input.md)** | Keyboard, mouse, up to four gamepads, touch controls, drag-and-drop files, multi-monitor displays, locale, native file dialogs, and accelerometer/gyroscope sensors. |
| **[Tools](docs/tools.md)** | Particles, live `Profiler` HUD, deterministic RLE input `Replay`, non-blocking `Http`/`Https` client, hot-reload `file_mtime`, random numbers, noise, saved files, screenshots and films. |
| **[One file to share](docs/sharing.md)** | `game.b2d` is the program and all its files. |
| **[Windows programs](docs/windows.md)** | One command on Linux makes a program for Windows 10 and 11. This part is new: tell us what does not work. |
| **[Android apps](docs/android.md)** | One command makes an app of your game, without a change to its code. |
| **[WebAssembly](docs/web.md)** | One command compiles your game to WebAssembly, WebGL2, WebAudio, and encrypted WebSocket multiplayer for the browser. |

## Why it is fast

- **One form for everything.** An image, a letter and a circle are each 40 bytes for the graphics card. They go there together, in one order.
- **No waste on the way.** b2d writes directly to memory that the graphics card reads.
- **The graphics card does the work.** It turns the images, moves the particles, and keeps the parts of a level that do not change.
- **No pauses.** Nothing collects garbage while you play.

This is the time for one call, on a Ryzen 5 2600X from 2018:

| Call | Time |
|---|---|
| `g.rect` or `g.circle` | 4 ns |
| `g.image` | 5 ns |
| `g.place`, turned and scaled | 6 ns |
| `g.text`, each letter of a text that stays the same | 5 ns |

For large numbers there are [quicker ways](docs/performance.md#draw-many-things-at-once). This is a whole frame with 200,000 things on the same computer, with an RTX 2080 SUPER:

| Things | Time |
|---|---|
| A crowd: [`g.many`](docs/drawing.md#many-at-once) | 0.7 ms |
| Particles: [`g.particles`](docs/tools.md#particles) | 0.3 ms |
| The tiles of a level: [`g.layer`](docs/drawing.md#layers) | 0.05 ms |

One million things that move fit in 3 ms: `blood run bench.million.main --release`. A frame at 60 frames in a second has 16.7 ms.

## Install

You need Linux and a graphics driver with OpenGL 4.5 or OpenGL ES 3.1. The processor can be x86-64 or 64-bit ARM.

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

3. Play:

   ```sh
   git clone https://github.com/bjarneo/b2d
   cd b2d
   blood pkg fetch
   blood run swarm.main --release
   ```

   You need `blood pkg fetch` only one time. The first start of a game takes longest, because the compiler builds it.

Now [make your own game](docs/getting-started.md). It takes one page.

## Work with an AI agent

[skills/b2d](skills/b2d/SKILL.md) teaches an agent the engine: the rules, how to test a game without a window, and where to look up each name. Copy the folder to where your agent keeps its skills, such as `.claude/skills/`.

## Status

b2d v1.0 follows semantic versioning. See the [compatibility policy](docs/compatibility.md) for platform support, binary format guarantees, and the API change procedure. Games run on Linux, on 64-bit Windows 10 and 11, in browsers, on Android 9 or later, and in VR headsets.

Found a problem, or made a game? [Open an issue](https://github.com/bjarneo/b2d/issues). To change the engine, read [Work on b2d](docs/contributing.md).

## Licence

b2d is free and open source, with the [MIT licence](LICENSE). It contains Box2D, Box3D and the Vera font. [NOTICE](NOTICE) has their licences.
