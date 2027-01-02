---
name: b2d
description: Build, update, profile, test, and ship 2D, 3D, and VR games with b2d v1.0 for Linux, Windows, Android, and WebAssembly browsers. Use when a project depends on the package "b2d", calls b2d.open or b2d.Setup, uses optional packages b2d_rpg, b2d_dialogue, or b2d_procgen, or targets .b2d packs, portable Linux bundles, Windows archives, Android APKs, WebAssembly builds, dedicated servers, or VR headsets.
---

# b2d v1.0

b2d is a game engine written in Blood for 2D, 3D, and VR across Linux, Windows, Android, and WebAssembly browsers. Every game keeps one immediate-mode loop under the developer's control. Use the exact names from `docs/api.md`. Do not invent names from other engines.

## Project setup

`package.blood`:

```text
Package {
    name: "mygame"
    src: "src"
    entry: "mygame.main"
    deps: [
        Dep {
            name: "b2d"
            source: .Git { url: "https://github.com/bjarneo/b2d.git", tag: "v1.0.0" }
            caps: []
            allow_ffi: true
        }
    ]
}
```

`src/main.blood`:

```blood
namespace mygame

fn draw_hero(mut g: b2d.Game, x: f32) needs { b2d.Host } {
    g.color(b2d.hex(0xFF3B4E))
    g.round_rect(x, 300.0, 40.0, 60.0, 8.0)
}

pub fn main() fails { b2d.Error } {
    provide { b2d.Host } {
        let g = b2d.open(b2d.Setup { title: "My game", id: "org.example.mygame" })?
        defer g.close()
        let x: f32 = 100.0
        while g.next() {
            if g.down(.Right) { x += 300.0 * g.dt() }
            if g.pressed(.Escape) { g.quit() }
            draw_hero(mut g, x)
            g.color(b2d.hex(0xFFFFFF))
            g.text("Hello", 20.0, 20.0)
        }
    }
}
```

Run `blood pkg lock` once, then `blood run`.

## Core rules

- Place `provide { b2d.Host }` only in `main`. Mark helper functions that draw, load, or play audio with `needs { b2d.Host }`.
- Pass the game as `mut g: b2d.Game` and call `f(mut g)`. Call methods as `g.circle(..)` without `mut`.
- Always write `defer g.close()` after `open`. Do the same for `b2d.World`, `b2d.World3`, `b2d.Net`, `b2d.JobPool`, and `b2d.AssetStore`.
- Write floating-point literals with a decimal point, such as `10.0`.
- Set `Setup.id` to a stable identifier so saved files stay accessible if `Setup.title` changes. Call `g.migrate_saves(old_title)` when migrating legacy saves.
- Check `g.graphics_reset()` after a graphics device reset or WebGL context restore to re-render dynamic canvases.
- Load assets before the loop, or stream them asynchronously with `b2d.AssetStore`. Free unused resources and check for leaks with `g.check_leaks()`.
- Multiply movement speeds by `g.dt()`, or drive deterministic logic and physics with `b2d.FixedClock`, `w.tick()`, and `w.set_alpha(clock.alpha())`.
- Colour, font, line width, blend mode, and transform reset at the start of every frame.
- In 2D, `(0, 0)` is top-left, Y goes down, and angles are clockwise radians. In 3D, Y goes up and front is `+z`.
- Use `g.many` for thousands of moving sprites and `g.begin_layer` / `g.layer` for static tiles.
- Look up every public signature in [docs/api.md](../../docs/api.md).

## Feature map and references

Read the matching reference file in this skill folder for exact APIs and patterns:

- **Assets, jobs, states, cameras, and saves**: [references/assets-and-states.md](references/assets-and-states.md)
  - `AssetStore` shared cache, automatic dependency tracking, ref-counted level groups, memory budgets, async preload queue, and hot reload.
  - `ResourceReport`, `Game.check_leaks`, `JobPool`, and `StepQueue`.
  - `StateStack`, `ScreenTransition`, `FixedClock`, `Clock`, `Timer`, `Cooldown`, `TimerBank`.
  - `Camera2D` dead zones, bounds, look-ahead, `CameraShake`, `CameraBlend2D`, `CameraBlend3D`, and `split_screen`.
  - `SaveData` structured binary saves, schema migrations, `.bak` backup recovery, and rolling checkpoints.
- **2D, 3D, large worlds, and VR**: [references/graphics-3d-vr.md](references/graphics-3d-vr.md)
  - KTX2 and Basis Universal textures, `AtlasPacker`, `Skeleton2D`, `NormalLight2D`, `ParticleDef`, extended `Post2D`, staggered and hexagonal Tiled maps, and Tiled object templates.
  - `Effects` with SSR, volumetric light and fog, TAA, and foveation, plus `bake_lightmap`, `LightProbeGrid`, `ReflectionProbe`, `LodChain`, Draco decoding, `WorldStreamer`, `FloatingOrigin`, `FoliageLayer`, auto colliders, and `TerrainSplat`.
  - VR foveated rendering, `DynamicRes`, passthrough, `AnchorStore`, `vr_eye_gaze`, `VrGrabber`, and `VrLocomotion`.
- **Multiplayer, replays, voice, and devtools**: [references/multiplayer-devtools.md](references/multiplayer-devtools.md)
  - `Inspector`, `DebugConsole`, `LiveVars`, `FrameStepper`, `Profiler` percentiles, per-system CPU timings, GPU pass timings, and `Game.memory_stats`.
  - `World.snapshot`, `World3.snapshot`, `Replay` checkpoints, and `Replay.verify_tick`.
  - `Predictor`, `Rollback`, `Replicator` delta compression and interest management, `SessionVault`, `ServerMonitor`, `tools/server.py`, and `VoiceChat`.
- **Localization, accessibility, AI, ECS, animation, and optional packages**: [references/gameplay-locale-packages.md](references/gameplay-locale-packages.md)
  - `Translations`, CLDR plurals, Arabic shaping, bidirectional visual reordering, grapheme-cluster wrapping, IME composition, and `Accessibility`.
  - Optional `EntityRegistry`, `ComponentStore<T>`, `ObjectPool<T>`, and `TransformTree`.
  - `Fsm`, `BehaviorTree`, `Perception`, steering, `Crowd`, `NavMesh` clearance and off-mesh links, `AnimMachine`, `AnimEventTrack`, and cutscene `Timeline`.
  - Optional packages `b2d_rpg`, `b2d_dialogue`, and `b2d_procgen`.

## Headless testing and verification

Capture a deterministic screenshot without a display or speakers:

```sh
blood build mygame.main -o mygame
B2D_SHOT=60:frame.png SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy ./mygame
```

Script keys, clicks, live parameter tuning, and frame stepping with `B2D_KEYS` or `B2D_LIVE`:

```sh
B2D_KEYS="30:Return 60:+D 120:-D 130:click" B2D_SHOT=150:frame.png SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy ./mygame
```

Label on-screen entities for external inspection tools with `g.here("Hero", x, y, w, h)` and `B2D_THINGS=1`.

Show and play a game inside another program on Linux with `B2D_SHARE`: dmabufs over a socket, with the real clock and the real sound. `docs/tools.md` has the messages.

Test VR without hardware using `B2D_VR=fake` or `B2D_VR=both`. Test multiplayer on one machine using `B2D_NET=here` or `B2D_NET=here,loss=5,delay=40,jitter=20`.

Verify an engine change before committing:

```sh
python3 tools/check_c.py
python3 tools/api.py
SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy blood test b2d b2d_rpg b2d_dialogue b2d_procgen
python3 tools/check_docs.py
```

## Packaging and shipping

- **Single-file Linux pack**: `B2D_PACK=art:mygame.b2d ./mygame`
- **Portable Linux bundle**: `python3 tools/linux_bundle.py mygame.main --files art --format tar -o mygame-linux.tar.gz`
- **Windows archive**: `python3 tools/windows.py mygame.main --files art -o mygame.zip`
- **Android phone or Quest APK**: `python3 tools/android.py mygame.main --files art --id org.example.mygame -o mygame.apk`
- **WebAssembly build**: `python3 tools/web.py mygame.main --files art --incremental --compat -o dist/`
- **Dedicated headless server**: `python3 tools/server.py build mygame.server --release -o server && python3 tools/server.py run ./server --restart --health-port 8080`
- **Release verification**: `python3 tools/release.py verify`

## Full documentation

Read [docs/README.md](../../docs/README.md), [docs/api.md](../../docs/api.md), [docs/compatibility.md](../../docs/compatibility.md), and [examples/README.md](../../examples/README.md).
