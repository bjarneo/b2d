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
| **[Drawing](docs/drawing.md)** | Circles, boxes, dashed lines, quadratic/cubic Bézier curves, linear & radial gradients, arcs, concave polygons, KTX2/Basis Universal textures, automatic sprite atlases, 2D skeletal animation with IK, and 2D normal-mapped lights. |
| **[Text & localization](docs/localization.md)** | Sharp in every zoom with drop shadows, outlines (`TextStyle`), inline rich text (`Span`), font fallback chains, `Translations` with CLDR plurals, Arabic shaping, bidirectional RTL layout, grapheme-cluster wrapping, and OS IME composition. |
| **[Canvases and shaders](docs/drawing.md#canvases)** | Draw on an image with optional MSAA, depth/stencil, and 16-bit HDR. Built-in `Post2D` post-processing (bloom, vignette, colour grading, chromatic aberration, scanlines, sepia, pixelate, grain, blur, transitions) or custom GLSL shaders. |
| **[Menus & accessibility](docs/accessibility.md)** | Buttons, sliders, dropdowns, color pickers, tooltips, modal confirm dialogs, rich logs, text areas, lists and bags for mouse, keys, gamepad, and touch, plus `Accessibility` scaling, high contrast, reduced motion, colour-blind remapping, and `CaptionQueue`. |
| **[Animation & timelines](docs/gameplay.md)** | Sprites with clips, Aseprite sheets, springs, 2D skeletons, multi-layer `AnimMachine` state machines, 3D clip events (`AnimEventTrack`), and cutscene `Timeline`s. |
| **[Maps](docs/maps.md) and [ways](docs/paths.md)** | Orthogonal, isometric, staggered, and hexagonal Tiled maps with object templates. Grid JPS/A\*, flow fields, block worlds, 3D `NavMesh` with agent clearance, dynamic obstacles, off-mesh links, and reciprocal `Crowd` avoidance. |
| **[Light and dark](docs/night.md)** | 2D lamps with soft shadows and tangent-space normal-mapped lighting. |
| **[3D & large worlds](docs/3d.md)** | Sun, lamps, fog, shadows, skyboxes, decals, sculptable terrain with 4-layer splatmaps, baked lightmaps & GI probes, reflection probes, SSR, volumetric light & fog, TAA, automatic mesh LODs, world streaming, floating origin, foliage scatter, and auto colliders. |
| **[Models](docs/models.md)** | `.glb` and `.gltf` files with bones, clips, 2-bone & look-at IK, root motion, 2D blend spaces, meshopt and sequential Draco compression, embedded lights and cameras, and PBR surfaces. |
| **[Physics](docs/physics.md)** | Box2D worlds with capsules, compound parts, `Mover2`, motorized joints, visual debug draw, and binary `World.snapshot` / `World.restore`. |
| **[Physics in 3D](docs/physics-3d.md)** | Box3D worlds with walkers, cars, ragdolls, Verlet ropes & cloth, chunked block worlds, auto colliders, and `World3.snapshot` / `World3.restore`. |
| **[Virtual reality](docs/vr.md)** | OpenXR and WebXR with hands, fingers, haptics, menus on panels, foveated rendering, `DynamicRes`, mixed-reality passthrough, `AnchorStore`, eye gaze, `VrGrabber`, and `VrLocomotion`. |
| **[Multiplayer & voice](docs/multiplayer.md)** | Up to 64 players over LAN or internet with X25519 + ChaCha20-Poly1305 AEAD, IPv6, STUN, relays, host migration, `Predictor`, `Rollback`, delta `Replicator` with interest management, `SessionVault`, headless `tools/server.py`, and positional `VoiceChat`. |
| **[Assets, states & jobs](docs/assets.md)** | `AssetStore` shared cache, dependency tracking, memory budgets, ref-counted level groups, async preload queue, hot reload, leak checks, `JobPool`, `StateStack`, `FixedClock`, `Camera2D`, `split_screen`, and versioned `SaveData` with backups and checkpoints. |
| **[Developer tools](docs/tools.md)** | Live `Profiler` with percentiles, CPU systems, GPU pass queries, and `memory_stats`, plus `Inspector`, `DebugConsole`, `LiveVars`, `FrameStepper`, checkpointed `Replay` with divergence checks, and HTTP/HTTPS across Linux, Windows, Android, and Web. |
| **[Optional AI, ECS & packages](docs/packages.md)** | Optional `EntityRegistry`, `ComponentStore<T>`, `ObjectPool<T>`, `TransformTree`, `Fsm`, `BehaviorTree`, `Perception`, plus workspace packages `b2d_rpg`, `b2d_dialogue`, and `b2d_procgen`. |
| **[Distribution & releases](docs/compatibility.md)** | Single-file `.b2d` packs, portable Linux bundles (`tools/linux_bundle.py`), Windows archives (`tools/windows.py`), Android APKs (`tools/android.py`), incremental + non-JSPI WebAssembly (`tools/web.py`), and `tools/release.py`. |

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
