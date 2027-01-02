// Run a WebAssembly build in headless Chromium and check the first frame and input.
//   python3 tools/web.py hello.main --dev -o web && node tests/web/browser.mjs web
// CHROME names another browser. Needs Node 22 or later.
import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join, normalize } from 'node:path';

const args = process.argv.slice(2);
const checkDiff = !args.includes('--no-input-diff');
const folder = args.find((a) => !a.startsWith('-')) || 'dist';
const chrome = process.env.CHROME || ['google-chrome', 'chromium', 'chromium-browser'].find((n) => (process.env.PATH || '').split(':').some((d) => {
  try { process.getBuiltinModule('fs').accessSync(join(d, n)); return true; } catch { return false; }
}));
if (!chrome) {
  console.error('browser: no chromium or google-chrome found in PATH');
  process.exit(1);
}

function hook() {
  const orig = HTMLCanvasElement.prototype.getContext;
  window.__B2D_TEST = { gl: null, frames: 0, errors: [] };
  window.addEventListener('error', (e) => window.__B2D_TEST.errors.push(e.message || String(e)));
  window.addEventListener('unhandledrejection', (e) => window.__B2D_TEST.errors.push(String(e.reason || e)));
  const origRaf = window.requestAnimationFrame.bind(window);
  window.requestAnimationFrame = (cb) => origRaf((t) => { window.__B2D_TEST.frames++; cb(t); });
  HTMLCanvasElement.prototype.getContext = function (type, attrs) {
    if (type === 'webgl2') {
      const ctx = orig.call(this, type, { ...(attrs || {}), preserveDrawingBuffer: true });
      window.__B2D_TEST.gl = ctx;
      return ctx;
    }
    return orig.call(this, type, attrs);
  };
  window.__B2D_SAMPLE = () => {
    const gl = window.__B2D_TEST.gl;
    if (!gl) return null;
    const w = gl.drawingBufferWidth, h = gl.drawingBufferHeight;
    if (!w || !h) return null;
    const err = gl.getError();
    if (err) window.__B2D_TEST.errors.push(`WebGL error 0x${err.toString(16)}`);
    const row = new Uint8Array(w * 4);
    const pts = [];
    let distinct = new Set();
    let hash = 2166136261 >>> 0;
    for (let gy = 0; gy < 8; gy++) {
      const py = Math.floor((gy + 0.5) * h / 8);
      gl.readPixels(0, py, w, 1, gl.RGBA, gl.UNSIGNED_BYTE, row);
      for (let gx = 0; gx < 12; gx++) {
        const px = Math.floor((gx + 0.5) * w / 12) * 4;
        const r = row[px], g = row[px + 1], b = row[px + 2], a = row[px + 3];
        distinct.add((r >> 4) * 256 + (g >> 4) * 16 + (b >> 4));
        hash = Math.imul(hash ^ r ^ (g << 8) ^ (b << 16) ^ (a << 24), 16777619) >>> 0;
        pts.push(r, g, b);
      }
    }
    return { w, h, colors: distinct.size, hash, frames: window.__B2D_TEST.frames, errors: window.__B2D_TEST.errors };
  };
}

const kinds = { html: 'text/html', js: 'text/javascript', wasm: 'application/wasm', pack: 'application/octet-stream' };
const server = createServer(async (ask, give) => {
  const path = normalize(new URL(ask.url, 'http://x').pathname).replace(/^(\.\.[/\\])+/, '');
  try {
    const data = await readFile(join(folder, path === '/' ? 'index.html' : path));
    give.writeHead(200, { 'content-type': kinds[path.split('.').pop()] || (path === '/' ? kinds.html : 'application/octet-stream') });
    give.end(data);
  } catch {
    give.writeHead(404);
    give.end();
  }
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const profile = await mkdtemp(join(tmpdir(), 'b2d-web-'));
const flags = [
  '--headless=new', '--no-first-run', '--remote-debugging-port=0',
  `--user-data-dir=${profile}`, '--use-angle=swiftshader', '--enable-unsafe-swiftshader',
  '--window-size=960,540', ...(process.env.CI ? ['--no-sandbox'] : []), 'about:blank',
];
const browser = spawn(chrome, flags, { stdio: ['ignore', 'ignore', 'pipe'] });
let done = false;
async function end(why) {
  if (done) return;
  done = true;
  if (why) console.error(`web browser test failed: ${why}`);
  const gone = new Promise((r) => browser.once('exit', r));
  browser.kill();
  await gone;
  server.close();
  await rm(profile, { recursive: true, force: true, maxRetries: 5 }).catch(() => {});
  process.exit(why ? 1 : 0);
}
setTimeout(() => end('timed out after 60 seconds'), 60000).unref();
process.on('uncaughtException', (e) => end(e.stack));
process.on('unhandledRejection', (e) => end(e?.stack || String(e)));
for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => end(s));

const address = await new Promise((r) => {
  let text = '';
  browser.stderr.on('data', (d) => {
    text += d;
    const m = text.match(/ws:\/\/\S+/);
    if (m) r(m[0]);
  });
});
const port = new URL(address).port;
const page = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((t) => t.type === 'page');
const line = new WebSocket(page.webSocketDebuggerUrl);
await new Promise((r) => line.addEventListener('open', r));

let next = 0;
const waits = new Map();
const consoleErrors = [];
const call = (method, params = {}) => new Promise((r) => { waits.set(++next, r); line.send(JSON.stringify({ id: next, method, params })); });
const run = async (code) => (await call('Runtime.evaluate', { expression: code, returnByValue: true, awaitPromise: true })).result?.result?.value;
line.addEventListener('message', ({ data }) => {
  const m = JSON.parse(data);
  if (m.id) { waits.get(m.id)?.(m); waits.delete(m.id); }
  if (m.method === 'Runtime.exceptionThrown') consoleErrors.push(m.params.exceptionDetails.exception?.description || 'exception');
});

await call('Runtime.enable');
await call('Page.enable');
await call('Page.addScriptToEvaluateOnNewDocument', { source: `(${hook})()` });
await call('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/` });

// Wait for the game to start and draw at least 8 frames.
let before = null;
for (let i = 0; i < 400; i++) {
  const errBanner = await run(`(() => { const e = document.getElementById('b2d-err'); return e && getComputedStyle(e).display !== 'none' ? document.getElementById('b2d-err-msg')?.textContent || 'startup error' : null; })()`);
  if (errBanner) await end(errBanner);
  const s = await run('window.__B2D_SAMPLE && window.__B2D_SAMPLE()');
  if (s && s.frames >= 8 && s.colors >= 2) { before = s; break; }
  await new Promise((r) => setTimeout(r, 50));
}
if (!before) await end('canvas did not render a visible frame');
if (before.errors.length || consoleErrors.length) await end([...before.errors, ...consoleErrors].join('; '));

// Focus canvas with a mouse click, then hold ArrowRight to test keyboard input.
await call('Input.dispatchMouseEvent', { type: 'mousePressed', x: 480, y: 270, button: 'left', clickCount: 1 });
await call('Input.dispatchMouseEvent', { type: 'mouseReleased', x: 480, y: 270, button: 'left', clickCount: 1 });
await call('Input.dispatchKeyEvent', { type: 'keyDown', key: 'ArrowRight', code: 'ArrowRight', windowsVirtualKeyCode: 39 });
const startFrames = before.frames;
for (let i = 0; i < 120; i++) {
  const f = await run('window.__B2D_TEST.frames');
  if (f >= startFrames + 15) break;
  await new Promise((r) => setTimeout(r, 25));
}
await call('Input.dispatchKeyEvent', { type: 'keyUp', key: 'ArrowRight', code: 'ArrowRight', windowsVirtualKeyCode: 39 });
await new Promise((r) => setTimeout(r, 100));

const after = await run('window.__B2D_SAMPLE()');
if (!after) await end('canvas unavailable after input');
if (after.errors.length || consoleErrors.length) await end([...after.errors, ...consoleErrors].join('; '));
if (after.frames <= before.frames) await end('game loop stopped advancing after input');
if (checkDiff && after.hash === before.hash) await end('frame did not change after ArrowRight input');

console.log(`web browser test passed (${after.w}x${after.h}, ${after.frames} frames, ${after.colors} colors)`);
await end('');
