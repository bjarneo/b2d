---
name: b2d
description: Make, change, test and speed up 2D games with the b2d engine for Linux and Android. Use when a project depends on the package "b2d", when code calls b2d.open or b2d.Setup, or when the user asks for a b2d game, a .b2d file or an Android app of one.
---

# b2d

b2d is a 2D game engine for Linux and Android. A game is a Blood program with one loop. The language is at https://blood-lang.org. b2d has its own API: do not use names from other engines.

## Start a game

`package.blood`:

```text
Package {
    name: "mygame"
    src: "src"
    entry: "mygame.main"
    deps: [
        Dep {
            name: "b2d"
            source: .Git { url: "https://github.com/bjarneo/b2d.git", tag: "v0.10.0" }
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
        let g = b2d.open(b2d.Setup { title: "My game" })?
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

Then `blood pkg lock` one time, and `blood run`.

## Rules

- `provide { b2d.Host }` is only in `main`. Each other function that draws, loads or plays has `needs { b2d.Host }`.
- Pass the game as `mut g: b2d.Game` and call with `f(mut g)`. A method call is `g.circle(..)`, without `mut`.
- Write `defer g.close()` after `open`. Do the same for `b2d.World`.
- Numbers are `f32`: write `10.0`, not `10`.
- Load images, sounds, fonts, canvases and shaders before the loop.
- Multiply speeds by `g.dt()`.
- Colour, font, line width, blend and transform go back to their start values in each frame.
- (0, 0) is the top left. y goes down. Angles are radians, clockwise.
- An `Image`, `Font`, `Sound`, `Canvas` and `Body` are small values. Copy them freely.
- `g.play_music(path)` repeats the piece. `g.play_music_with(path, b2d.Song { fade: 1.5 })` goes from one piece to the next. `g.play_loop(sound, how)` is for wind, rain and engines.
- Thousands of moving things: keep a `Vec<b2d.Spot>` and call `g.many(sheet, w, h, spots)` one time, not `g.place` for each.
- Ground, walls and other things that do not change: draw them between `g.begin_layer()` and `g.end_layer()` before the loop, then call `g.layer(ground)` in each frame.
- Look up names in [docs/api.md](../../docs/api.md). Do not guess them.

## 3D

A scene goes between `g.begin_3d(camera)` and `g.end_3d()`. 2D before it is the background, and 2D after it is the HUD. Open the window with `depth: true, samples: 4`.

```blood
let tree = g.make_mesh(b2d.Shape3.cylinder(1.0, 0.0, 3.0, 10), b2d.Look { color: b2d.hex(0x2F6B3A) })
while g.next() {
    g.begin_3d(b2d.Camera3 { eye: b2d.v3(0.0, 4.0, 9.0), target: b2d.v3(0.0, 1.0, 0.0) })
    g.fog(b2d.Fog { start: 20.0, end: 200.0 })
    g.shadows(b2d.Shadows { reach: 20.0 })
    g.mesh(tree, b2d.Place3 { at: b2d.v3(0.0, 1.5, 0.0) })
    g.end_3d()
}
```

- In 3D, y goes up and the front of a thing is +z. Angles are radians.
- Call `g.sun`, `g.fog`, `g.shadows` and `g.lamp` after `begin_3d` and before the first mesh. `g.effects` can come at any place before `end_3d`.
- `g.effects(b2d.Effects {})` adds halos, dark corners and smooth edges. `Look { rough: 0.3, metal: 1.0 }` is a real surface, and `g.water` is a lake.
- `g.blockers(boxes)` skips what is behind houses. `b2d.Particles3` is for fire, smoke and sparks. `g.listen_at(camera)` and `g.play_at(sound, place, reach, b2d.Play {})` are for sounds in the world.
- Make meshes, copies, ground and models before the loop. For ground, use `b2d.Heights` and `g.make_ground`: `heights.height(x, z)` keeps a thing on it.
- Trees and rocks: `g.make_copies` one time, then `g.copies`. Things that move: `g.meshes`. Smoke: `g.sprites`.
- A figure: `g.load_model`, one `m.stance()` for each figure, then `s.play(m, clip, time, k)` and `g.figure(m, s, place)`.
- `g.stats()` has `triangles` and `draws_3d`. For a handheld, stay near 40,000 triangles. `python3 tools/speed.py OLD NEW` compares the speed of two versions.
- All of it is in [docs/3d.md](../../docs/3d.md). [snow3d](../../examples/snow3d/src/main.blood) is a complete example.

## Test your work

You cannot see the window, so take a picture and look at it:

```sh
blood build mygame.main -o mygame
B2D_SHOT=60:frame.png SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy ./mygame
```

This saves frame 60 and stops. The time step and the random numbers are the same each time, so two pictures can be compared. Nobody presses keys in this mode. To see a later part of the game, start the game in that part for the test, or let the game play itself as the examples do.

`B2D_FILM` saves every frame, so you can see movement. `B2D_SIZE=640x360` makes it quick. This makes one sheet with every 60th picture of ten seconds:

```sh
B2D_SIZE=640x360 B2D_FILM=600:/dev/stdout SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy ./mygame | ffmpeg -i - -vf "select=not(mod(n+1\,60)),tile=3x4" -frames:v 1 sheet.jpg
```

## Speed

`g.stats()` has `quads` and `draws` of the last frame, and `work` and `took` in milliseconds. `g.frame_rate(30.0)` limits the frames to save power. `draws` must stay small. `clip`, `shader`, `begin_canvas` and the blend modes `.Multiply`, `.Screen`, `.Replace` and `.Inside` each start a new order, so group what uses them. Always measure with `blood run --release`.

## Share

```sh
blood build mygame.main --opt 3 --lto full -o mygame
B2D_PACK=art:mygame.b2d ./mygame
```

`mygame.b2d` is the program with all files of the folder `art`.

## Android

```sh
python3 tools/android.py mygame.main --files art --id org.example.mygame -o mygame.apk
```

- The code stays the same. Get `tools/android.py` and the Android SDK as [docs/android.md](../../docs/android.md) tells.
- The first finger is the mouse. For sticks and buttons, call `g.touch_pad(b2d.TouchPad { buttons: [.A] })` one time after `open`: they act as gamepad 0.
- Show the right help: `g.has_touch()`, then `g.has_pad(0)`, else the keys.
- Save when `g.leaves()` is true. Text needs `g.readable()` or more. Keep the score in `g.safe_area()`.
- Errors are in `adb logcat -s b2d`.

## Read more

- [Drawing](../../docs/drawing.md), [input](../../docs/input.md), [sound](../../docs/sound.md), [physics](../../docs/physics.md), [3D](../../docs/3d.md), [more tools](../../docs/tools.md)
- [Solve problems](../../docs/troubleshooting.md)
- Complete games: [examples](../../examples/README.md). Read the one that is nearest to what you make.
