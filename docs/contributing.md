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
| `src/shaders3.blood` | The programs for scenes. b2d compiles each one when a scene needs it for the first time |
| `src/shape3.blood`, `ground.blood`, `coat.blood` | Shapes, ground from heights, and textures |
| `src/many.blood`, `trail.blood`, `weather.blood`, `shadow.blood` | Copies, trails, sky and snow, shadows |
| `src/glb.blood`, `src/model.blood` | The reader for `.glb` files, and figures with bones |
| `src/host.blood` | The system functions that b2d calls |
| `native/` | C code: the only place that touches raw memory. `android.c` has what only a phone needs |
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
2. `end_3d` sorts the list. Copies of the same mesh with the same look become one draw. Each copy is a `Record` of 64 bytes.
3. The shadow map comes first, then solid things from near to far, then clear things from far to near.
4. The depth buffer is thrown away at the end, because a chip that draws in tiles then does not write it to memory.

The first `begin_3d` makes the buffers and the programs. A 2D game never has them.

To find wrong calls of OpenGL, start a program with `B2D_CHECK=1`. The driver then reports each mistake, and the game is slower.

## Rules

- A drawing function must not make a new order for each call.
- New functions start with a comment. `python3 tools/api.py` writes [the reference](api.md) from the comments.
- `python3 tools/check_docs.py` compiles all code in the documentation.
- An example is one file, plus `kit`. It has no image and no sound files, and it plays itself until somebody presses a key. Only `snow3d` has two files and a model.
- Measure changes to drawing with `blood run bench.main --release`, and changes to 3D with `blood run bench.scene.main --release`.

What you send in gets the [MIT licence](../LICENSE) of b2d.
