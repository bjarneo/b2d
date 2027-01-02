# More tools

## Particles

For particles in a 3D scene, read [Particles in 3D](3d.md#particles-in-3d).

`b2d.Spray` tells what the particles are like. Write only what you want to change:

```blood
let fire = b2d.Particles.new(b2d.Spray {
    rate: 200.0
    life: 0.4, life_most: 1.0
    angle: -1.57, spread: 0.3
    speed: 60.0, speed_most: 160.0
    size: 24.0, size_end: 4.0
    color: b2d.hex(0xFFD23B), color_end: b2d.hex(0xFF3B4E).with_alpha(0.0)
})
fire.x = 400.0
fire.y = 500.0

while g.next() {
    fire.update(g.dt())
    g.blend(.Add)
    g.particles(fire)
}
```

- `burst(50)` makes 50 particles at once. Use it with `rate: 0.0` for an explosion.
- `g.particles_as(fire, image)` draws each one as an image.
- You can change `fire.spray` at any time.
- A source has 10,000 particles at most. `most: 200000` allows more: the graphics card moves them, so many are no problem.

## Random numbers

```blood
let speed = g.random(100.0, 200.0)
let color = colors[g.random_below(colors.len())]
if g.chance(0.25) { g.play(jump) }
```

These numbers are different each time. For a world that you can make again, use your own row:

```blood
let dice = b2d.Random.new(1234)
let height = dice.range(10.0, 50.0)
```

`b2d.noise` gives smooth numbers from 0 to 1, for hills and clouds:

```blood
for i in 0..100u32 {
    let h = b2d.noise(i.to_f32() * 0.1, 0.0, 7) * 200.0
    g.rect(i.to_f32() * 10.0, 600.0 - h, 10.0, h)
}
```

## Saved files

`save` keeps text. `load` gives it back, or `.None` if there is no such file.

```blood
g.save("best.txt", "${score}")?
if g.load("best.txt")? is .Some(text) { g.text("Best: ${text}", 20.0, 20.0) }
```

The file goes to `~/.local/share`, in a folder with the title of the game. If the computer stops in the middle, the old file is still there.

For binary data, use `g.save_bytes("state.bin", bytes)?` and `g.load_bytes("state.bin")?`. `g.list_saves()?` returns all saved file names, and `g.delete_save("state.bin")?` removes one.

A name must not contain `/`.

## Files of the game

`load_image`, `load_sound`, `load_font`, `play_music` and `b2d.read_file` look in this order:

1. Inside the program, if it is [packed](sharing.md).
2. In the folder where you started it.
3. In the folder of the program.

## Pictures and films

These work with every game, without a change to its code. Start the program with one of them:

| Setting | What it does |
|---|---|
| `B2D_SHOT=60:frame.png` | Saves frame 60 as a picture, and stops. |
| `B2D_FILM=600:film.y4m` | Saves the first 600 frames as a film, and stops. |
| `B2D_THINGS=1` | Writes into the film what is where. See [below](#what-is-where). |
| `B2D_SIZE=1920x1080` | Opens the window in this size. |
| `B2D_LIVE=words` | Reads what happens from a file or a pipe, while the game runs. See [below](#change-the-game-while-it-runs). |
| `B2D_KEYS="30:Down 40:Return"` | Plays the game: what happens in which frame. |
| `B2D_SHARE=3` | Gives the pictures to another program, which shows and plays the game. See [below](#play-the-game-in-another-program). |
| `B2D_VR=fake` | Shows the game in a [simulated headset](vr.md#try-it-without-a-headset). |

`B2D_KEYS` takes the names of keys, as in `b2d.Key` or in SDL, and these words:

| Word | What it does |
|---|---|
| `40:Return` | A key goes down in frame 40, and up two frames later. |
| `40:+W 90:-W` | It stays down from frame 40 to frame 90. |
| `40:'Ada'` | The player writes text. `40:text:It%27s%20me` is for a text with a sign that has another use here. |
| `40:@640,360 45:click` | The mouse moves there and clicks. The other buttons are `second`, `middle`, `back` and `forward`. `wheel-1` turns the wheel, and `wheel:1,0` turns it to the side. |
| `40:by@12,-3` | The mouse moves by this way and stays in its place, for a game that catches the mouse. |
| `40:touch@640,360` | A finger taps there. `+touch@`, `move@` and `-touch@` pull it. |
| `40:pad:A 40:stick:1,0` | A button and the left stick of a gamepad. `look:` is the right stick, and `trigger:0,1` has both triggers. |
| `40:pad2:A 40:stick2:1,0` | The same on the second gamepad. There are four. `+pad2:` only connects it, and `-pad2:` takes it away. |
| `90:release` | All keys, buttons and sticks go up. |
| `60:away 90:front` | The player goes to another window in frame 60 and comes back in frame 90. All keys, buttons and sticks go up, and `g.has_focus()` is false in between. |
| `40:hold 90:go` | Time stands still from frame 40 to frame 90. `step` shows one more frame, and then it stands still again. |
| `40:tune:Push=900` | Gives a [number of the game](#change-the-game-while-it-runs) another value. `40:tune:Push=` gives it back to the game. |

A film has 60 frames in a second, also if the computer needs longer to draw them. The random numbers are the same each time. A film has no sound. The file is large, so send it to `ffmpeg`:

```sh
B2D_SIZE=1920x1080 B2D_FILM=600:/dev/stdout ./catch | ffmpeg -i - -pix_fmt yuv420p film.mp4
```

Add `SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy` to do this without a window.

`g.screenshot("picture.png")` saves a picture while you play.

## What is where

A program that shows your game, such as an editor, sees only pictures. Tell it the names of the things in them:

```blood
g.push()
g.move_by(x, y)
g.here("Pink slime", -80.0, -110.0, 160.0, 120.0)
g.pop()
```

`g.here` draws nothing. Without `B2D_THINGS=1` it returns at once. The box moves, turns and grows with the camera and the transform, as a rectangle does. A thing that comes later lies on top. Take a name that the player understands. It has at most 200 bytes.

With `B2D_THINGS=1`, each picture of a film starts with the things in it, after the word `FRAME`:

```text
FRAME XPink%20slime=410,220,96,88 XTree=40,12,60,130
```

The numbers are the left side, the top, the width and the height, in pixels of the film. A thing at the edge can lie partly outside. In a name, `%20` stands for a space, as in the address of a web page. The words with `X` are comments in the format Y4M, but many tools take only short lines. So use the setting only for a program that reads them.

## Change the game while it runs

Ask for a number with `g.tune`, and a person can change it while they play. Say its name, its value, the least and the most:

```blood
let push = g.tune("Slime: push", 820.0, 200.0, 2000.0)
x += push * g.dt()
```

Start the game with `B2D_LIVE` and the path of an empty file:

```sh
: > words
B2D_LIVE=words ./catch &
```

When the window is there, add one line at a time. Each one happens in the next frame:

```sh
echo 'tune:Slime:%20push=1600' >> words
echo 'hold' >> words
echo 'step' >> words
echo 'tune:Slime:%20push=' >> words
echo 'go' >> words
```

- A line has the words of `B2D_KEYS`, without a frame: `+W`, `click`, `@640,360`, `pad:A`, `hold`, `tune:`. All words of a line happen in the same frame. A line has at most 4095 bytes.
- In its first frame, the game reads all lines that are in the file already.
- The path can also be a pipe, such as `/dev/fd/3`. The game never waits for it. Windows and browsers do not have `B2D_LIVE`.
- In a name, write `%20` for a space, `%27` for `'` and `%25` for `%`.
- `g.tune` keeps a new value between the least and the most. Two calls with the same name are one number.
- When nobody can change a number, `g.tune` gives back the value in the call, and it costs nothing.

With `B2D_THINGS=1`, each picture of a film also says all numbers that the game asked for since its start: what each one is now, the least and the most. A program that shows the game can make a handle from that:

```text
FRAME XPink%20slime=410,220,96,88 XSlime:%20push=1600:200:2000
```

The name of a thing, a colon and a space at the start say that the number belongs to this thing. Write the value itself into the call, and not a name for it. Then such a program finds the place where it can keep a new one.

`hold` is not a pause of the game. `g.dt()` is then a millionth of a second, and never 0, because games divide by it. The game still draws, so a new size, place or colour shows at once. A speed or a force shows only when time goes on, with `step` or `go`. Sounds go on. Ask for the number in a part of the code that runs in each frame. A game that counts frames goes on.

## Play the game in another program

A film is for looking. Its time has even steps, its chance is always the same, and the processor copies each picture. With `B2D_SHARE`, another program shows the game in its own window while somebody plays it. The game has its clock, its chance and its sound, and it opens no window. Both programs see the same memory of the graphics card, so nobody copies the pictures.

This works on Linux, with a graphics card. A driver that draws with the processor does not count. Make a pair of sockets of the kind `SOCK_SEQPACKET`, keep one, and start the game with the number of the other one:

| Setting | What it does |
|---|---|
| `B2D_SHARE=3` | The number of the open socket. |
| `B2D_SIZE=2880x1800` | The size of the pictures, in pixels. |
| `B2D_SCALE=2` | How many pixels one unit of the desktop has. |
| `B2D_LIVE=/dev/fd/4` | The [words](#change-the-game-while-it-runs) for the keys, the mouse, the gamepads and the time. |
| `B2D_THINGS=1` | Each picture also says what is where. |

The game sends one message for each of these:

| Message | What it says |
|---|---|
| `BUFFERS 1 2880x1800 stride=11520 offset=0 format=875713089` | Three files come with it. Each one is a dmabuf with one picture in `ARGB8888` and plain rows, `DRM_FORMAT_MOD_LINEAR`. The first number counts the sizes. |
| `PICTURE 1:2 heard=17 XTree=40,12,60,130` | The third buffer of the first size has a new picture, and the graphics card is done with it. The game read 17 lines of `B2D_LIVE` before it drew this picture. The words with `X` are the same as in a film. |
| `RUMBLE 1 0.500 0.500 250` | The first gamepad shakes, with the slow and the fast motor, for 250 milliseconds. |
| `NO there is no graphics card in /dev/dri` | It does not work on this computer, and why. The game ends with the code 3. Show a film then. |

A picture can also say `mouse=hidden`, `mouse=caught` for a game that wants only the way of the mouse, `cursor=1` for the shape of the pointer in the order of `b2d.Cursor`, and `types=1` while the game takes text.

Your program answers with these:

| Message | What it does |
|---|---|
| `free 1:2` | You do not read this buffer any more, so the game can draw into it. |
| `next` | You want another picture. The game waits for this before it reads the keys, as it waits for the display in a window. Send it each time your window draws. |

- When nobody wants a picture for 50 milliseconds, the game goes on without you. It never stands still.
- Send `size:1440x900:2` over `B2D_LIVE` when your window gets another size. New buffers come before the next picture. When the new size does not work, such as without memory, the pictures keep the last size. The game tries the new one again a little later.
- Places of the mouse are in units of the desktop, from the corner of the picture at the top left.
- Send `away` when your window is not in front any more, and `front` when it is again. A game can pause then, as in a window of its own. No key stays down.
- Send `release` when your window is still in front but the keys go to another part of it, because nobody tells you then that a key goes up.
- The game does not read gamepads itself, and it shows nothing in a headset.
- The game ends when you close your socket.

In a sandbox, the game needs `/dev/dri` and what its sound needs, such as the socket of PipeWire. The two files come from your program, so the sandbox needs no other way in. `tests/share/play.py` is a small program that does all of this.

## Profiler HUD, replays, hot-reload & HTTP

- **Live Profiler HUD (`b2d.Profiler`)**: Call `prof.draw(mut g, 16.0, 16.0)` each frame to record the last frame and display FPS, rolling frame-time graph, draw calls, quads, and 3D triangles.
- **Deterministic Replays (`b2d.Replay`)**: Record fixed-tick `ReplayInput` snapshots with `r.record(...)`, serialize compactly with RLE compression & FNV-1a checksum (`r.save_bytes()`), and verify/playback with `b2d.Replay.load_bytes(bytes)`.
- **Hot-reload timestamps**: `b2d.file_mtime(path)` returns the last-modified Unix timestamp so development builds can reload shaders, maps, or data live on save.
- **Non-blocking HTTP/HTTPS (`b2d.http_get`, `http_post`, `http_request`)**: Runs on a background thread on native (with TLS 1.2/1.3 + SNI via dynamic OpenSSL) and browser `fetch()` on WebAssembly; poll once per frame with `req.poll()`.
