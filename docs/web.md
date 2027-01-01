# Run in a browser (WebAssembly)

Your b2d game runs in modern web browsers using WebAssembly, WebGL2, and WebAudio, without changing your `while g.next()` game loop.

## Build for the web

You need `blood`, `clang`, and `wasm-ld` (part of `lld`). On Arch Linux, these are already installed by the standard [install steps](../README.md#install).

```sh
python3 tools/web.py hello.main --files art -o dist/
```

This creates a self-contained folder `dist/` containing:

- `index.html` — full-viewport responsive canvas page
- `b2d.js` — zero-dependency WebGL2, WebAudio, font, input, and storage runtime
- `game.wasm` — your Blood game, Box2D, Box3D, and b2d's C kernels compiled to `wasm32` with SIMD128
- `assets.pack` — your packed `--files` assets (when given)

Test it locally in one command:

```sh
python3 tools/web.py hello.main --files art -o dist/ --serve
```

Then open `http://127.0.0.1:8080/` in your browser. Pass `--dev` for faster iteration builds, or omit it for full `--release` (`--opt 3 --lto thin`) size and speed.

## What works on the web

| Subsystem | Browser implementation |
|---|---|
| 2D & 3D rendering | WebGL2 (automatic GLSL ES 3.10 to 3.00 translation: PBR, shadows, skyboxes, water, decals, effects, stencil masks) |
| Physics (2D & 3D) | Full Box2D and Box3D compiled to WebAssembly (single-threaded) |
| Sound & music | WebAudio (`AudioContext`, WAV/Ogg/MP3 decoding, loops, live low-pass filter, `ConvolverNode` reverb, `DelayNode` echo, soft limiter, and `getUserMedia` `Mic` capture) |
| Text & fonts | Browser `FontFace` + Canvas2D rasterizer (built-in Vera + custom `.ttf`/`.otf` + fallback fonts + styled & rich text) |
| Input & OS | Keyboard, mouse, pointer lock, wheel, touch screens (`TouchPad`), Gamepad API, drag-and-drop files, locale, and `DeviceMotionEvent` accel/gyro sensors |
| Headsets | WebXR: a game with `vr: true` gets the button **Enter VR**. See [Virtual reality](vr.md#in-a-browser) |
| Multiplayer & HTTP | End-to-end encrypted (`X25519` + `ChaCha20-Poly1305`) multiplayer over WebSocket via `tools/relay.py --ws-port`, interoperating with native Linux/Android players, plus non-blocking `Http` via browser `fetch()` |
| Saved files | Persisted in `localStorage` (`save`, `load`, `save_bytes`, `load_bytes`, `list_saves`, `delete_save`) |
| Game loop | Uses WebAssembly JSPI (`WebAssembly.Suspending`) to yield cleanly to `requestAnimationFrame` with no COOP/COEP headers required |

## Browser requirements

- A browser with **WebGL2** and **WebAssembly JSPI** (Chrome/Edge/Chromium 137+, Firefox 139+, Safari 18.4+).
- Serve the output folder over HTTP(S) (browsers block `fetch()` of `.wasm` from `file://` URLs). Any static host works (GitHub Pages, Netlify, Cloudflare Pages, itch.io).
- For a headset, the page needs `https://` or `localhost`, and a browser with WebXR.
- For browser multiplayer (including browser-to-native play), start `python3 tools/relay.py --host :: --port 28709 --ws-port 28710` and point `Lan { relay: "ws://host:28710" }` (or `wss://...` on HTTPS pages) at it.
