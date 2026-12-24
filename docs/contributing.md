# Work on b2d

## Folders

| Folder | Contents |
|---|---|
| `src/` | the engine: drawing, sound, particles, fonts, data and threads |
| `lua/` | the API: names, default values, checks and messages |
| `native/` | the interface to Box2D and OpenEXR |
| `vendor/` | LuaJIT, Box2D and tinyexr, with small changes |
| `tools/gen.lua` | writes the table that connects `lua/` to `src/` |
| `tests/` | tests |
| `bench/` | measurements |

`src/stream.blood` collects what you draw. `src/gpu.blood` has textures, canvases, shaders and meshes.
`src/shape.blood` makes shapes and lines. `src/audio.blood` mixes sound.

## How a call goes through b2d

`love.graphics.draw` is a small Lua function in `lua/graphics.lua`. It reads the engine's state from memory and calls
an engine function through a pointer. LuaJIT compiles this into the machine code of the game's loop. The engine
writes four vertices to memory that the graphics card reads. Nothing more occurs until the batch ends.

To add an engine function, mark it with `@export("b2d_name")` in `src/`. `tools/gen.lua` finds it, and Lua can call `api.name`.

## Build

```sh
./build.sh
```

The build runs `tools/gen.lua`, compiles `native/` and `vendor/` if they changed, and then compiles `src/`.

## Test

```sh
tests/same.sh build/b2d /path/to/love              # everything
tests/same.sh build/b2d /path/to/love drawing font # some parts
build/b2d tests/input                              # keys, mouse and gamepads
tests/ring.sh build/b2d                            # large amounts of vertices
```

`tests/same.sh` runs one program in b2d and in LÖVE 11.5 and prints each line that differs. The expected differences are:

- uninitialised values that LÖVE returns for some fonts
- the last decimal place of some numbers
- the function name in some error messages
- functions that only b2d has

The tests do not open a window.

## Measure

```sh
bench/wide.sh build/b2d /path/to/love          # everything, some minutes
bench/wide.sh build/b2d /path/to/love text     # tests with "text" in the name
```

Measure before and after a change, on a computer that does nothing else. Measure at least three times.

## Rules

- The API must do the same as LÖVE 11.5. Games must run without changes.
- A change for speed needs a measurement.
- Do not make functions or tables in code that runs for each drawing call.
- Add a test if you correct an error.
