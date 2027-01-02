---
name: b2d
description: Make, change, test and speed up 2D, 3D and VR games with the b2d engine for Linux, Windows, Android and the web (WebAssembly). Use when a project depends on the package "b2d", when code calls b2d.open or b2d.Setup, or when the user asks for a b2d game, a .b2d file, an Android app, a WebAssembly build, or a game for a VR headset.
---

# b2d

b2d is a game engine for 2D and 3D, on Linux, Windows, Android and web browsers (WebAssembly + WebGL2). A game is a Blood program with one loop. The language is at https://blood-lang.org. b2d has its own API: do not use names from other engines.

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
            source: .Git { url: "https://github.com/bjarneo/b2d.git", tag: "v0.20.0" }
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
- Write `defer g.close()` after `open`. Do the same for `b2d.World`, `b2d.World3` and `b2d.Net`.
- Numbers are `f32`: write `10.0`, not `10`.
- Load images, sounds, fonts, canvases and shaders before the loop. Free unneeded level assets with `free_image`, `free_canvas`, `free_sound`, `free_font`, `free_shader`, `free_shader_3d`, `free_trail`, and `free_skybox`.
- Multiply speeds by `g.dt()`.
- Colour, font, line width, blend and transform go back to their start values in each frame.
- (0, 0) is the top left. y goes down. Angles are radians, clockwise.
- An `Image`, `Font`, `Sound`, `Canvas` and `Body` are small values. Copy them freely.
- Window, OS, input & saves: `set_vsync`, `set_size`, `set_icon`, `set_cursor`, `is_fullscreen`, `has_focus`, `mouse().wheel_x`, `clipboard` / `set_clipboard`, `dropped_files`, `displays` / `set_display`, `locale`, `accel` / `gyro`, `pick_file` / `pick_save`, `save_bytes` / `load_bytes`, `list_saves`, `delete_save`, and hot-reload `file_mtime`.
- Drawing & text extras: `g.polygon` handles convex and concave polygons; `dashed_line`, `bezier`, `cubic_bezier`, `rect_gradient`, `circle_gradient`; stencil masks use `begin_mask` / `use_mask` / `use_mask_out` / `end_mask`; canvases with MSAA/depth/HDR use `make_canvas_with`; built-in 2D post-processing uses `g.draw_post(canvas, x, y, w, h, b2d.Post2D { bloom, vignette, saturation, contrast, chromatic, scanlines })`; text supports `TextStyle` (`text_styled`, `text_in_styled` with shadow & outline), multi-colored `Span` (`rich_text`, `rich_text_in`), and `add_fallback_font` / `clear_fallback_fonts`.
- Sound, DSP & voice: `g.play_music(path)` repeats the piece; `g.play_music_with(path, b2d.Song { fade: 1.5 })` crossfades; `g.play_stems(paths, how)` + `stem_volume` / `stem_fade` plays synchronized adaptive music layers. Mixer buses (`Bus.Master`, `.Music`, `.Effects`, `.Voice`, `.Ui`) support `bus_volume`, `bus_mute`, `bus_filter`, plus live master DSP (`audio_filter`, `audio_reverb`, `audio_delay` / `no_audio_delay`, and built-in soft limiter). Live microphone capture uses `b2d.Mic.open(16000)` + `adpcm_encode` / `adpcm_decode` (4:1 IMA-ADPCM voice compression). `g.play_loop(sound, how)` is for wind, rain and engines.
- 2D physics (`b2d.World`): supports `add_capsule`, compound `add_parts` (`Part2`), `add_mover` (`Mover2` platformer controller with coyote time, jump buffer, variable jump, moving platforms), `places`, `rays`, `sweep`, `near`, `touching`, `blast`, `glide_to`, `kick_at`, motorized `link` (`Link2`: `.Hinge`, `.Slide`, `.Wheel`) with `motor`, `bend`, `strain`, `unjoin`, and `w.debug_draw(mut g)`.
- Soft-body, debug, replays & HTTP: `b2d.Rope` and `b2d.Cloth` for Verlet ropes/capes/banners; `b2d.Profiler` for live frame-time HUD; `b2d.Replay` (`ReplayInput`, `save_bytes`, `load_bytes`, `checksum`) for deterministic RLE input replays; `b2d.http_get` / `http_post` / `http_request` + `HttpReq.poll()` for non-blocking HTTP/HTTPS.
- Thousands of moving things: keep a `Vec<b2d.Spot>` and call `g.many(sheet, w, h, spots)` one time, not `g.place` for each.
- Ground, walls and other things that do not change: draw them between `g.begin_layer()` and `g.end_layer()` before the loop, then call `g.layer(ground)` in each frame.
- Look up names in [docs/api.md](../../docs/api.md). Do not guess them.

## Menus, sprites, maps and ways

- A menu is code in the loop: `g.begin_menu("Pause", b2d.Panel {})`, then `if g.button("Go on") { open = false }`, then `g.end_menu()`. It works with the mouse, the keys, a gamepad and fingers. Includes `dropdown`, `color_picker`, `tooltip`, modal `confirm`, scrollable `rich_log`, `field`, and multi-line `text_area` (with text selection `Shift+arrows`, `Ctrl+A/C/X/V` and an automatic gamepad on-screen keyboard). `g.menu_back()` is Escape or B, and one press does one thing only. See [menus](../../docs/menus.md).
- Own keys: `let jump = keys.add("Jump", [.Key(.Space)])` in a `b2d.Actions`, then `g.begins(keys, jump)`. `g.keys_page` is the page where the player changes them. See [input](../../docs/input.md).
- Sprites: `g.load_sheet` reads the JSON of Aseprite, and `b2d.Sprite` plays clips. See [animation](../../docs/animation.md).
- Maps: `g.load_map` reads Tiled files. `map.add_to(world)` makes its walls solid. See [maps](../../docs/maps.md).
- Ways: `b2d.Paths` for one figure, `b2d.Flow` for hundreds with one goal, `b2d.Blocks` for worlds of blocks, and `b2d.NavMesh` (`from_shape`, `from_heights`, `add_obstacle`, `add_box_obstacle`, `remove_obstacle`, `clear_obstacles`, `debug_draw`, `find`, `find_to`, `ray`) for sloped 3D levels and terrain. A figure that asks for a new way walks to its first point first. See [ways](../../docs/paths.md).
- Dark scenes: `g.make_night(dark)`, `night.add(b2d.Torch { .. })`, and `g.night(mut night)` after the scene. See [light and dark](../../docs/night.md).

## Multiplayer

- `b2d.Net.open(b2d.Lan { game: "mygame" })`, then in each frame: `n.update()`, `n.next(mut m)` until it gives `.None`, and `n.flush()` at the end.
- Beyond LAN (native & browsers): `n.join_at("host.example.com:7777")` resolves DNS and IPv6/IPv4 dual-stack. Set `Lan { encrypt: true }` for X25519 + ChaCha20-Poly1305 AEAD packet encryption (`n.is_encrypted()`). Set `Lan { stun: "stun.example.com:3478" }` for `n.public_address()`, or `Lan { relay: "relay.example.com:28709" }` (or `"wss://relay.example.com:28710"` in browsers) with `n.host_room(...)` / `n.host_public_room(...)` / `n.query_rooms()` / `n.public_rooms()` / `n.join_room(code)` for room codes, public lobbies, NAT hole-punching and encrypted UDP+WebSocket relay (`python3 tools/relay.py --host :: --port 28709 --ws-port 28710`).
- `send`, `send_all` always arrive, in order: use them for what happened. `quick_all` can get lost: use it for places, 20 to 60 times a second. Show others with `b2d.Glide` or `b2d.Glide3`.
- Each player moves only their own figure. The host decides all the rest. Look at `from`, and ask `m.ok()` before you use what you read.
- Test with some programs on one computer: `B2D_NET=here`, or `B2D_NET=here,loss=5,delay=40,jitter=20` for a bad network. See [multiplayer](../../docs/multiplayer.md).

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

- In 3D, y goes up and the front of a thing is +z. Angles are radians. Set `Camera3 { ortho: 20.0 }` for orthographic/isometric views.
- Call `g.sun`, `g.fog`, `g.shadows`, `g.sky` and `g.lamp` after `begin_3d` and before the first mesh. `g.effects` can come at any place before `end_3d`.
- `g.effects(b2d.Effects {})` adds halos, dark corners and smooth edges. `Look { rough: 0.3, metal: 1.0 }` is a real surface, `g.load_skybox` / `g.load_equirect_skybox` adds a 360-degree skybox with cubemap PBR reflections, `g.decal(b2d.Decal3 { .. })` projects box decals onto surfaces, and `g.water` is a lake.
- `g.blockers(boxes)` skips what is behind houses. `b2d.Particles3` is for fire, smoke and sparks. `g.listen_at(camera)` / `g.listen_moving(camera, vel)` and `g.play_at` / `g.play_at_moving` / `g.play_at_occluded` (`g.occlude_sound`) are for 3D sounds with Doppler pitch shift and wall occlusion. Sounds with a place come from their real direction (also above, below and behind); `g.headphones(false)` is for speakers, and `g.to_ear(place)` gives the direction as numbers. `g.touchpad_always(true)` lets a touchpad work while keys are held.
- Make meshes, copies, ground and models before the loop. For ground, use `b2d.Heights` and `g.make_ground`: `heights.height(x, z)` keeps a thing on it, and `ground.update_area(mut g, heights, x, z, radius)` incrementally rebuilds edited craters/sculpted regions.
- Trees and rocks: `g.make_copies` one time, then `g.copies`. Things that move: `g.meshes`. Smoke: `g.sprites`.
- A figure: `g.load_model`, one `m.stance()` for each figure, then `s.play(m, clip, time, k)` and `g.figure(m, s, place)`. Supports 2-bone IK (`s.reach`), look-at/aim IK (`s.aim_bone`), root motion (`m.root_delta`), 2D locomotion blend spaces (`s.blend_2d`), skeleton introspection (`bone_count`, `bone_parent`, `bone_name`, `bone_turn`), embedded `m.lights()` and `m.cameras()`, and glTF baked AO.
- `g.stats()` has `triangles` and `draws_3d`. For a handheld, stay near 40,000 triangles. `python3 tools/speed.py OLD NEW` compares the speed of two versions.
- Physics in 3D: `b2d.World3`, in metres, y up. Players are `add_walker`, not capsules. Blocks are `add_blocks`. Draw many bodies with `places` and `g.meshes`, visualize colliders with `w.debug_draw(mut g, 0.02)`, or spawn 3D ragdolls with `b2d.Ragdoll.from_model`. See [physics in 3D](../../docs/physics-3d.md).
- Files: `.glb` and `.gltf`, see [models](../../docs/models.md).
- All of it is in [docs/3d.md](../../docs/3d.md). [snow3d](../../examples/snow3d/src/main.blood) is a complete example.

## Headsets (VR)

`b2d.Setup { depth: true, samples: 4, vr: true }` shows the game in a headset when there is one, and in the window when not. Write one game for both.

```blood
g.vr_room(b2d.VrRoom {})
while g.next() {
    if g.vr_hand(.Right) is .Some(h) {
        if g.vr_pressed(.Right, .Trigger) { g.vr_rumble(.Right, 0.5, 0.05) }
        let _ = (h.grip.at, h.aim.way, h.speed)
    }
    g.begin_3d(b2d.Camera3 { eye: b2d.v3(0.0, 1.6, 2.0) })
    g.vr_hands(b2d.Look {})
    g.end_3d()
}
```

- One unit is one metre. With `vr_room`, the player stands on the ground at `at`. Without it, they sit at the camera of `begin_3d`.
- The eyes of the player replace the camera. Do not move or shake the camera to show something: move the player with `vr_stand` and `vr_turn`, and only when the player asks.
- All 2D after the scene comes onto a panel. The ray of a hand is the mouse, and the controllers are gamepad 0. So menus work without a change. `g.vr_panel` puts the panel on a wall or above a hand.
- Text needs `g.readable()` or more. Ask `g.vr()` in each frame to show the right help.
- Test with `B2D_VR=fake` and a picture: `B2D_VR=fake B2D_SHOT=60:frame.png`. `B2D_VR=both` shows both eyes. In `B2D_KEYS`, `+second` holds the head, and then `+W`, `+Q`, `+F` move and grip.
- For a Quest: `python3 tools/android.py mygame.main --vr -o mygame-vr.apk`. All of it is in [docs/vr.md](../../docs/vr.md), and [cans](../../examples/cans/src/main.blood) is a complete example.

## Test your work

You cannot see the window, so take a picture and look at it:

```sh
blood build mygame.main -o mygame
B2D_SHOT=60:frame.png SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy ./mygame
```

This saves frame 60 and stops. The time step and the random numbers are the same each time, so two pictures can be compared. To see a later part of the game, press keys: `B2D_KEYS="30:Return 60:+D 120:-D 130:click"` ([all words](../../docs/tools.md)). Or start the game in that part, or let the game play itself as the examples do.

`g.here("Pink slime", x, y, w, h)` names the thing in this box for programs that show the game. Call it where you draw a figure. It draws nothing.

`let push = g.tune("Slime: push", 820.0, 200.0, 2000.0)` is a number that a person can change while the game runs: its value, the least and the most. Write the value itself into the call. `B2D_KEYS="60:tune:Slime:%20push=1600 90:hold 120:go"` changes it in a test, and `hold` lets time stand still. To change it by hand, see `B2D_LIVE` in [docs/tools.md](../../docs/tools.md#change-the-game-while-it-runs).

`B2D_FILM` saves every frame, so you can see movement. `B2D_SIZE=640x360` makes it quick. This makes one sheet with every 60th picture of ten seconds:

```sh
B2D_SIZE=640x360 B2D_FILM=600:/dev/stdout SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy ./mygame | ffmpeg -i - -vf "select=not(mod(n+1\,60)),tile=3x4" -frames:v 1 sheet.jpg
```

## Speed

`g.stats()` has `quads` and `draws` of the last frame, and `work` and `took` in milliseconds. `g.frame_rate(30.0)` limits the frames to save power. `draws` must stay small. `clip`, `shader`, `begin_canvas` and the blend modes `.Multiply`, `.Screen`, `.Replace` and `.Inside` each start a new order, so group what uses them. Always measure with `blood run --release`. For pure-processor benchmarks across every subsystem, run `blood run bench.engine.main --release` or compare two commits with `python3 tools/speed.py OLD NEW engine`.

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

## Web (WebAssembly + WebGL2)

```sh
python3 tools/web.py mygame.main --files art -o dist/ --serve
```

- Compiles the game, Box2D, Box3D, and b2d's C kernels to `wasm32` + WebGL2 + WebAudio without changing the `while g.next()` loop (uses WebAssembly JSPI).
- Pass `--dev` for fast iteration builds, or omit it for release builds (`--release`). See [docs/web.md](../../docs/web.md).

## Read more

- [Drawing](../../docs/drawing.md), [input](../../docs/input.md), [sound](../../docs/sound.md), [physics](../../docs/physics.md), [3D](../../docs/3d.md), [web](../../docs/web.md), [more tools](../../docs/tools.md)
- [Solve problems](../../docs/troubleshooting.md)
- Complete games: [examples](../../examples/README.md). Read the one that is nearest to what you make.
