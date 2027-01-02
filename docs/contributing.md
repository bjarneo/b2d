# Work on b2d

```sh
git clone https://github.com/bjarneo/b2d
cd b2d
blood pkg fetch
blood run hello.main
sh tests/run.sh
```

`tests/run.sh` builds and runs every test, without a window or speakers. It also needs `ffmpeg`. Give it a folder to keep the pictures that it makes.

`node tests/vr/browser.mjs web` tests headsets in a browser. First make the page with `python3 tools/web.py vr.main --dev -o web`. It needs Node 22 or later and Chromium. `CHROME` names another browser.

`tests/android.sh` runs the tests for files, sound, physics, drawing and headsets on a phone or an emulator. Read [Make an Android app](android.md) first.

## Where things are

| File | What it does |
|---|---|
| `src/game.blood` | The window, the loop and the state of a frame |
| `src/stream.blood` | Collects quads and sends them to the graphics card |
| `src/shaders.blood` | The one shader program that draws everything in 2D |
| `src/paint.blood` | Colours, transforms, images and shapes |
| `src/batch.blood` | Crowds (`many`) and still layers (`begin_layer` / `layer`) |
| `src/text.blood` | Fonts, glyph atlas and translation-invariant quad cache |
| `src/target.blood` | Canvases, clipping and the game's 2D shaders |
| `src/input.blood` | Keys, mouse and gamepads |
| `src/touch.blood` | Fingers, and the controls on a touch screen |
| `src/sprite.blood` | Sheets, clips, sprites, tweens and springs |
| `src/map.blood`, `src/tree.blood` | Maps of tiles, wall bitsets, and the XML/JSON reader |
| `src/path.blood`, `src/navmesh.blood` | Ways on a flat grid (JPS, A\*, `Flow`), in a world of blocks (`Blocks`, `BlockFlow`), and on sloped 3D navigation meshes (`NavMesh`) |
| `src/night.blood`, `native/night.c` | The night: lamps, and walls that throw soft shadows |
| `src/action.blood` | Actions with names, their keys, and the page to change them |
| `src/menu.blood`, `src/widgets.blood` | Menus: focus, scrolling and places, and the parts that the player sees |
| `src/sound.blood`, `src/ear.blood` | Sounds, loops, music, room echo, and 3D audio attenuation |
| `src/physics.blood` | 2D worlds and bodies around Box2D |
| `src/solid3.blood`, `src/walker.blood`, `src/car.blood`, `src/solid3_tests.blood` | Physics in 3D: worlds and bodies, people who walk, cars, and tests |
| `src/particles.blood`, `src/random.blood`, `src/save.blood` | 2D particles, random numbers, SIMD noise, and saved files |
| `src/space.blood` | Points, turns, places, matrices, boxes and rays |
| `src/scene.blood` | Scenes in 3D: the camera, light, meshes, and the order of the draws |
| `src/light.blood`, `src/effects.blood`, `src/water.blood` | Lamps and their cells, the passes over the finished picture, and water |
| `src/shelf.blood` | Buffers that many meshes share, and memory for one scene that the graphics card reads directly |
| `src/shaders3.blood` | The programs for 3D scenes, compiled on first use |
| `src/shape3.blood`, `src/ground.blood`, `src/coat.blood` | Shapes, ground from heights, and textures |
| `src/many.blood`, `src/grains.blood`, `src/trail.blood`, `src/weather.blood`, `src/shadow.blood` | Copies, 3D particles, trails, sky and snow, and shadows |
| `src/words.blood`, `src/glb.blood`, `src/packed.blood` | The outside of `.glb` and `.gltf` files: JSON text, buffers, and meshopt compression |
| `src/draft.blood` | Turns a model file into parts, materials, skeletons and clips, without the graphics card |
| `src/tidy.blood` | Vertex welding, triangle cache ordering, and closed-mesh detection |
| `src/model.blood` | Models on the graphics card, figures with bones, and shape keys |
| `src/strange.blood` | Tests for the model reader, with small and damaged files |
| `src/vr.blood`, `native/xr.c` | Headsets: the room, the head, the hands and the panel, the simulator, and OpenXR |
| `src/net.blood` | The network: search, joining, players, O(1) peer dispatch, routing, and host handoff |
| `src/link.blood` | One connection: safe and quick messages, zero-copy packet parsing, loss and rate control |
| `src/message.blood`, `src/glide.blood` | Numbers and text as bytes, and smooth places from states that arrive |
| `src/host.blood` | The system functions that b2d calls |
| `native/shim.c`, `files.c`, `play.c`, `share.c`, `android.c`, `windows.c` | Platform glue: SDL3, OpenGL streaming, FreeType, audio decode/pan/DSP (AVX2/SSE2), asset packs, scripted input, pictures for another program, Android, and Windows |
| `native/web/` | WebAssembly platform shim, weak libc fallbacks, and minimal headers for `wasm32-unknown` |
| `native/space.c`, `many.c`, `many.h`, `light.c`, `hide.c`, `grains.c` | 3D C kernels: mesh upload, AVX2 frustum culling and 12-bit active-range radix sort, clustered lamps, AVX2 software occlusion, and AVX2 3D particles |
| `native/physics.c`, `solid3.c`, `grid3.c`, `walker3.c`, `car3.c` | Physics wrappers around Box2D and Box3D: bodies, chunked block worlds, ground, walkers, and cars |
| `native/night.c`, `net.c` | AVX2 2D shadow raycasting, and dual-stack IPv6/IPv4 batched UDP sockets (`recvmmsg`/`sendmmsg`) with SipHash seals, X25519, and AVX2/SSE2 ChaCha20 + 128-bit Poly1305 AEAD |
| `bench/src/` | Performance benchmarks for every subsystem (14 binaries) |
| `tests/tunes/` | Numbers that change while the game runs, `hold`, and `B2D_LIVE` |
| `tests/share/` | A game that another program shows and plays, with `B2D_SHARE` |
| `tests/vr/` | Headsets: pictures in the simulator, and two strict stand-ins, `runtime.c` for OpenXR and `browser.mjs` for WebXR |
| `tools/` | `api.py`, `check_docs.py`, `speed.py`, `android.py`, `windows.py`, `check_c.py`, `web.py` + `web/b2d.js`, and `relay.py` |
| `vendor/box3d/`, `vendor/box2d/` | Box3D 0.1 and Box2D 3.2, with the small changes listed in `NOTICE` |
| `vendor/openxr/` | The headers of OpenXR 1.1. The loader comes from the computer of the player, or into the app for headsets |
| `site/` | The [web page](https://bjarneo.github.io/b2d/). Its films are in a release, not in Git |

## How drawing works

1. Each image, letter and shape becomes a `One`: 40 bytes with its place, its colour and its kind.
2. 256 of them wait in the cache of the processor. Then they go together to memory that the graphics card reads (using non-temporal AVX2 stores on x86-64).
3. The vertex shader makes the four corners. The pixel shader reads the image, or measures how much of the pixel the shape covers.
4. `Stream.submit` draws what waits. Call it before each change that applies to a whole order, such as another target.

## How text and menus stay fast

1. Text and menu widgets that appear a second time keep their generated `One` quads in `Type.written`, indexed by a flat power-of-two open-addressed table (`place_keys` / `place_vals`).
2. Cache keys omit the integer screen translation `(x, y)` (keeping only the quarter-pixel sub-pixel phase for small fonts). Moving, scrolling, or repeated text and widgets reuse the same cached quads with a simple `(dx, dy)` shift via `Stream.put_all_shifted` and zero allocations.
3. `Type.next_frame` sweeps stale entries in place every 128 frames using swap-compact, avoiding reallocations.

## How pathfinding works

1. **Connected components (`Paths.joined`).** When walls change, `find_parts` groups horizontal open runs on each row and merges adjacent rows with union-find, answering `joined` in O(1).
2. **Uniform grids (`Paths.find`).** When every walkable cell has cost `1`, `Paths` maintains row and column 64-bit wall bitboards and runs Jump Point Search, scanning up to 64 cells per bit-scan instruction (`ctz`/`clz`) and expanding immediate `f == cur_f` diagonal steps without queue overhead.
3. **Weighted grids and flow fields (`Flow`).** Weighted searches and Dijkstra fields use a bucketed priority queue backed by a 4096-bit occupancy bitset and packed `u64` `(run, cost)` marks so a new search starts in O(1) without clearing arrays.
4. **Block worlds (`Blocks`, `BlockFlow`).** Each `(x, z)` column stores 64-bit solid/stand bitmasks (`lzcnt` finds the floor in O(1)) plus a 1-byte fast path for single-surface columns, avoiding general multi-layer lookups in open terrain.
5. **3D navigation meshes (`NavMesh`).** `from_heights` wires grid adjacency in O(W×D); `closest` prunes spatial-grid cells by exact XZ box distance; `find` / `find_to` fast-path clear straight-line corridors and otherwise run 4-ary-heap portal-midpoint A\* plus Simple Stupid Funnel string pulling.

## How 2D shadows work

1. Each lamp builds a 1024-direction distance map around a square (256 directions per side). Along one side, `1 / distance` to a straight wall changes linearly per direction; `slant[k]` is factored out of every wall and applied once at the end.
2. On x86-64 CPUs with AVX2, `native/night.c` batches 8 walls at a time for setup and rasterizes spans with overlapping 8-wide SIMD stores, followed by SIMD sliding-window penumbra smoothing and 16-bit packing.
3. Results stay in a texture row per lamp and are recomputed only when the lamp moves or a wall inside its reach changes.

## How a scene in 3D works

1. `begin_3d` makes the camera. `mesh`, `copies` and the other functions put an `Order` into a list, unless the thing is outside the picture.
2. `native/many.c` culls crowds and sprites 8 at a time with AVX2 and compacts visible items branchlessly with a 256-entry `vpermd` table. `native/hide.c` rasterizes occluder boxes into an AVX2 software depth buffer with hierarchical tile bounds.
3. The numbers of each copy go directly to memory that the graphics card reads (`room_for`). Each copy is a `Record` of 64 bytes. A fence says when the memory is free again.
4. `end_3d` sorts small keys with a variable-width active-bit-range radix sort (`b2d_sort`, up to 12 bits per pass) and groups adjacent orders in O(G log G). All orders with the same kind of look and the same buffers become one call, from near to far. Clear things come last, from far to near.
5. The shadow maps come first, then the scene. Each map is one more view of it, and all views share one list of orders.
6. A scene with effects or water goes into a picture with 16 bits for each colour. After the solid things come the dark corners, then what you see through, and at the end the halo and the tone.
7. On OpenGL ES, the depth buffer is thrown away at the end, because a chip that draws in tiles then does not write it to memory.

Meshes lie in shared buffers (`Shelf`), so different meshes can be in one call. A chip that cannot take a list of orders gets one call for each mesh. To test this, start a program with `B2D_LISTS=0`.

The first `begin_3d` makes the buffers and the programs. A 2D game never has them.

To find wrong calls of OpenGL, start a program with `B2D_CHECK=1`. The driver then reports each mistake, and the game is slower.

## How a headset works

1. `native/xr.c` looks for an OpenXR runtime while the program runs, so the program also starts without one. In a browser, `tools/web/b2d.js` does the same with WebXR.
2. `Game.look_vr` waits at the start of a frame until the headset wants a picture. It then gets one `RawVr`: the head, the eyes, the hands and the buttons. This struct has the same form in C, in Blood and in JavaScript.
3. Both eyes are next to each other on one target. A scene has one `Pane` for each eye. The culling takes what both see together, the orders are sorted one time, and each pass draws them for each pane.
4. All 2D goes to a canvas that stands in for the window. `show_eyes` puts it into the room with the depth of the scene, so that a hand in front of it covers it.
5. `hands_to_keys` turns the controllers into gamepad 0, and the ray of a hand into the mouse. So the rest of b2d knows nothing of headsets.

## How 3D physics works

1. `native/solid3.c` wraps Box3D with handle-indexed bodies, fixed 1/60 s stepping, and smooth render interpolation (`b2d_solid_places` fast-paths sleeping and fixed bodies).
2. Block worlds (`native/grid3.c`) store 16×16×16 chunks with per-chunk `y_mask` / `low_y..high_y` vertical bounds and two 64-bit bitmasks (`coarse` for any solid 4×4×4 sub-cube, `full` for all 64 blocks solid).
3. `b2d_ray_on` walks chunk coordinates in strict front-to-back 3D DDA order and calls `b2d_block_ray_fast` with precomputed inverse ray directions, skipping empty sky, empty sub-cubes, and all-solid sub-cubes in one step.

## How the network works

1. `native/net.c` has one UDP socket for each `Net`. It takes and gives up to 64 packets per syscall (`recvmmsg`/`sendmmsg`), and it never waits. The kernel writes down when each packet came, so the ping and the shared clock do not depend on the frames. That is why there is no thread.
2. `Net.hear` dispatches incoming packets to their `Link` in O(1) via a 128-slot open-addressed `(ip, port)` table and parses packet frames directly from the receive buffer with a zero-copy bounds-checked cursor (`Packet`).
3. **Search.** A question goes to all devices, and also to each address nearby, one by one. A question is always longer than its answer. So nobody can use a host to send much to somebody else.
4. **Joining** takes four packets: a question, a number that proves the address, the same number again, and the welcome with a key. The host keeps nothing before the third one.
5. **Each packet** has a seal: 4 bytes of SipHash-1-3 with that key. When `Lan.encrypt` is enabled, the handshake exchanges X25519 keys and seals every packet with AVX2/SSE2 ChaCha20 + 128-bit Poly1305 AEAD (RFC 8439). A packet with a wrong seal or tag is thrown away.
6. **Internet play.** `native/net.c` opens a dual-stack IPv6+IPv4 socket with DNS resolution (`join_at`), STUN public-address discovery (`Lan.stun`), and room codes with simultaneous UDP NAT hole-punching and encrypted relay fallback (`host_room` / `join_room` with `tools/relay.py`).
6. **Safe messages** are one row of bytes in pieces of 1,100. The other side says which pieces it has. A piece is lost when one that left later is there. How many are on the way follows from how many arrive in a second, and not from the losses, because Wi-Fi loses packets at any speed.
7. **Limits.** What waits for one player, what came and nobody read, and what guests send through the host: each has its limit. A guest who sends too much has to wait. One who confirms nothing is lost after `Lan.patience`.
8. **The next host.** The host gives all guests a secret and their addresses. When it goes, each of them finds the same next host and makes the same keys, without a word.

`tests/net/several.sh` plays with a program for each player, and `tests/net/walls.sh` with computers that are not there: with firewalls, with a switch that stops questions to all, and with two network cards. Measure with `B2D_NET=here blood run bench.net.main --release`.

## Rules

- A drawing function must not make a new order for each call.
- Keep pure-Blood modules free of `Host` FFI so public effect signatures stay unchanged.
- In C, a number that Blood calls `u64` is a `uint64_t`, and a place in memory too. A `long` has only 32 bits on Windows. The length of a slice is a `size_t`: it has 32 bits on the web.
- A `bool` in Blood is a `bool` in C, and never an `int`: the other bytes of an argument can hold anything on Windows. `python3 tools/check_c.py` compares all functions.
- A function of OpenGL that is newer than version 1.1 needs its name in `native/windows.c` too.
- New functions start with a comment. `python3 tools/api.py` writes [the reference](api.md) from the comments.
- `python3 tools/check_docs.py` compiles all code in the documentation and checks all links.
- An example is one file, plus `kit`. It has no image and no sound files, and it plays itself until somebody presses a key. Only `snow3d` has two files and a model.
- Measure changes with the matching benchmark in `bench/src/` (`bench.engine.main` for pure CPU subsystems, `bench.scene.main` for 3D scenes, `bench.solid3.main` for 3D physics, `bench.path.main` for pathfinding, `bench.night.main` for 2D shadows, `bench.menu.main` for UI, `bench.map.main` for tilemaps, `bench.sprite.main` for sprites and springs, `bench.net.main` for multiplayer).
- Compare two commits back-to-back with `python3 tools/speed.py OLD NEW` (3D scenes) or `python3 tools/speed.py OLD NEW engine` (CPU subsystems).
- `blood run bench.models.main --release -- FILE...` measures how long models take to load.
- `blood run models.main -- sheet OUT.png 6 FILE...` draws model files on one picture. `fuzz 100 FILE...` damages files at random and loads them.

What you send in gets the [MIT licence](../LICENSE) of b2d.
