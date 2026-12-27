# Work on b2d

```sh
git clone https://github.com/bjarneo/b2d
cd b2d
blood pkg fetch
blood run hello.main
sh tests/run.sh
```

`tests/run.sh` builds and runs every test, without a window or speakers. It also needs `ffmpeg`. Give it a folder to keep the pictures that it makes.

`tests/android.sh` runs the tests for files, sound, physics and drawing on a phone or an emulator. Read [Make an Android app](android.md) first.

## Where things are

| File | What it does |
|---|---|
| `src/game.blood` | The window, the loop and the state of a frame |
| `src/stream.blood` | Collects quads and sends them to the graphics card |
| `src/shaders.blood` | The one shader program that draws everything |
| `src/paint.blood` | Colours, transforms, images and shapes |
| `src/text.blood` | Fonts and text |
| `src/target.blood` | Canvases, clipping and the game's shaders |
| `src/input.blood` | Keys, mouse and gamepads |
| `src/touch.blood` | Fingers, and the controls on a touch screen |
| `src/sound.blood` | Sounds and music |
| `src/physics.blood` | Worlds and bodies |
| `src/particles.blood`, `random.blood`, `save.blood` | Smaller tools |
| `src/space.blood` | Points, turns, places, matrices, boxes and rays |
| `src/scene.blood` | Scenes in 3D: the camera, light, meshes, and the order of the draws |
| `src/light.blood`, `effects.blood`, `water.blood` | Lamps and their cells, the passes over the finished picture, and water |
| `src/shelf.blood` | Buffers that many meshes share, and memory for one scene that the graphics card reads directly |
| `src/shaders3.blood` | The programs for scenes. b2d compiles each one when a scene needs it for the first time |
| `src/shape3.blood`, `ground.blood`, `coat.blood` | Shapes, ground from heights, and textures |
| `src/many.blood`, `trail.blood`, `weather.blood`, `shadow.blood` | Copies, trails, sky and snow, shadows |
| `src/words.blood`, `src/glb.blood`, `src/packed.blood` | The outside of `.glb` and `.gltf` files: the text, lists of numbers, and packed numbers |
| `src/draft.blood` | Makes parts, materials, skeletons and clips out of such a file, without the graphics card |
| `src/tidy.blood` | Equal corners, the order of triangles, and whether a shape is closed |
| `src/model.blood` | Models on the graphics card, and figures with bones |
| `src/strange.blood` | Tests for the reader, with small files of each kind |
| `src/host.blood` | The system functions that b2d calls |
| `native/` | C code: the only place that touches raw memory. `android.c` has what only a phone needs. `many.c` has the loops over thousands of things, with a version for AVX2, `light.c` finds the lamps for each part of the picture, `hide.c` finds what is behind solid boxes, and `grains.c` moves particles |
| `tools/android.py` | Makes an Android app of a game |
| `vendor/box2d/` | Box2D 3.2, with two small changes |
| `site/` | The [web page](https://bjarneo.github.io/b2d/). Its films are in a release, not in Git |

## How drawing works

1. Each image, letter and shape becomes a `One`: 40 bytes with its place, its colour and its kind.
2. 256 of them wait in the cache of the processor. Then they go together to memory that the graphics card reads.
3. The vertex shader makes the four corners. The pixel shader reads the image, or measures how much of the pixel the shape covers.
4. `Stream.submit` draws what waits. Call it before each change that applies to a whole order, such as another target.

## How a scene in 3D works

1. `begin_3d` makes the camera. `mesh`, `copies` and the other functions put an `Order` into a list, unless the thing is outside the picture.
2. The numbers of each copy go directly to memory that the graphics card reads (`room_for`). Each copy is a `Record` of 64 bytes. A fence says when the memory is free again.
3. `end_3d` sorts small keys and not the orders. All orders with the same kind of look and the same buffers become one call, from near to far. Clear things come last, from far to near.
4. The shadow maps come first, then the scene. Each map is one more view of it, and all views share one list of orders.
5. A scene with effects or water goes into a picture with 16 bits for each colour. After the solid things come the dark corners, then what you see through, and at the end the halo and the tone.
6. On OpenGL ES, the depth buffer is thrown away at the end, because a chip that draws in tiles then does not write it to memory.

Meshes lie in shared buffers (`Shelf`), so different meshes can be in one call. A chip that cannot take a list of orders gets one call for each mesh. To test this, start a program with `B2D_LISTS=0`.

The first `begin_3d` makes the buffers and the programs. A 2D game never has them.

To find wrong calls of OpenGL, start a program with `B2D_CHECK=1`. The driver then reports each mistake, and the game is slower.

## Rules

- A drawing function must not make a new order for each call.
- New functions start with a comment. `python3 tools/api.py` writes [the reference](api.md) from the comments.
- `python3 tools/check_docs.py` compiles all code in the documentation.
- An example is one file, plus `kit`. It has no image and no sound files, and it plays itself until somebody presses a key. Only `snow3d` has two files and a model.
- Measure changes to drawing with `blood run bench.main --release`, and changes to 3D with `blood run bench.scene.main --release`. `blood run bench.models.main --release -- FILE...` measures how long models take to load.
- `blood run models.main -- sheet OUT.png 6 FILE...` draws model files on one picture. `fuzz 100 FILE...` damages files at random and loads them.

What you send in gets the [MIT licence](../LICENSE) of b2d.
