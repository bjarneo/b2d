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

## Rules

- A drawing function must not make a new order for each call.
- New functions start with a comment. `python3 tools/api.py` writes [the reference](api.md) from the comments.
- `python3 tools/check_docs.py` compiles all code in the documentation.
- An example is one file, plus `kit`. It has no image and no sound files, and it plays itself until somebody presses a key.
- Measure changes to drawing with `blood run bench.main --release`.

What you send in gets the [MIT licence](../LICENSE) of b2d.
