// Plays the VR test in a browser, with a headset that exists only for the page. Its picture takes drawing only inside a frame, as the standard says.
//   python3 tools/web.py vr.main --dev -o web && node tests/vr/browser.mjs web
// CHROME names another browser. It needs Node 22 or later.
import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join, normalize } from 'node:path';

const folder = process.argv[2] || 'dist';
const chrome = process.env.CHROME || ['google-chrome', 'chromium'].find((n) => (process.env.PATH || '').split(':').some((d) => { try { process.getBuiltinModule('fs').accessSync(join(d, n)); return true; } catch { return false; } }));

/** This runs in the page before anything else. */
function headset() {
  const W = 400, H = 480, mistakes = [], seen = [];
  const bad = (why) => { if (mistakes.length < 20) mistakes.push(why); };
  const turn0 = { x: 0, y: 0, z: 0, w: 1 };
  const at = (x, y, z, more = {}) => ({ transform: { position: { x, y, z, w: 1 }, orientation: turn0 }, ...more });
  const lens = (i) => (i ? [-0.7, 0.8, 0.75, -0.85] : [-0.8, 0.7, 0.75, -0.85]).map(Math.tan);
  let sessions = 0;
  window.__VR = { mistakes, seen, turn: 0, get sessions() { return sessions; } };

  class Session extends EventTarget {
    constructor() {
      super();
      this.number = ++sessions; this.visibilityState = 'visible'; this.frameRate = 90; this.turn = 0; this.moved = 0; this.wanted = []; this.over = false;
      const pad = () => ({ buttons: Array.from({ length: 6 }, () => ({ pressed: false, value: 0 })), axes: [0, 0, 0, 0], hapticActuators: [{ pulse: (k, ms) => { seen.push(`shakes ${k} ${ms}`); return Promise.resolve(true); } }] });
      const bones = (way) => Array.from({ length: 25 }, (_, i) => ({ joint: i, way }));
      this.inputSources = ['left', 'right'].map((handedness) => ({ handedness, targetRayMode: 'tracked-pointer', gamepad: pad(), gripSpace: { hand: handedness, z: -0.3 }, targetRaySpace: { hand: handedness, z: -0.35 }, hand: this.number === 2 ? { values: () => bones(handedness === 'left' ? 1 : -1) } : undefined }));
      requestAnimationFrame((t) => this.tick(t));
    }
    updateRenderState(s) { this.layer = s.baseLayer; }
    async requestReferenceSpace(kind) {
      const space = new EventTarget();
      space.kind = kind;
      if (kind === 'bounded-floor') space.boundsGeometry = [[-1.5, -1], [1.5, -1], [1.5, 1], [-1.5, 1]].map(([x, z]) => ({ x, y: 0, z, w: 1 }));
      if (kind === 'local') this.local = space;
      return space;
    }
    requestAnimationFrame(f) { if (this.over) bad('a frame after the end'); this.wanted.push(f); return this.wanted.length; }
    async end() { if (this.over) return; this.over = true; this.dispatchEvent(new Event('end')); }
    script() {
      const t = this.turn, [l, r] = this.inputSources.map((s) => s.gamepad), set = (p, i, v) => { p.buttons[i] = { pressed: v > 0.5, value: v }; };
      if (this.number === 1) {
        set(r, 0, t >= 20 && t < 30 ? 0.9 : 0); set(r, 4, t >= 30 && t < 35 ? 1 : 0); set(l, 1, t >= 45 && t < 50 ? 0.7 : 0);
        l.axes = t >= 35 && t < 40 ? [0, 0, 0.5, 0.25] : [0, 0, 0, 0];
        this.visibilityState = t >= 55 && t < 60 ? 'visible-blurred' : 'visible';
        if (t === 65) { this.moved = 0.5; this.local.dispatchEvent(new Event('reset')); }
        if (t === 90) this.end();
      } else {
        set(r, 0, t >= 15 && t < 20 ? 0.9 : 0);
        if (t === 40) this.end();
      }
    }
    place(space) {
      if (space.hand) return at(space.hand === 'left' ? -0.2 : 0.2, 1.2, space.z, { linearVelocity: { x: 0, y: 0, z: -1 }, angularVelocity: { x: 0, y: 2, z: 0 } });
      return space.kind === 'local' ? at(this.moved, 1.5, 0) : at(0, 0, 0);
    }
    tick(time) {
      if (this.over) return;
      if (!this.layer || !this.wanted.length) { requestAnimationFrame((t) => this.tick(t)); return; }
      window.__VR.turn = ++this.turn;
      this.script();
      const session = this, layer = this.layer, calls = this.wanted.splice(0), blind = this.number === 1 && this.turn >= 50 && this.turn < 55;
      let open = true;
      const ask = () => { if (!open) bad('a question to a frame that is over'); };
      const frame = {
        session,
        getViewerPose() {
          ask();
          if (blind) return null;
          return { ...at(0.1, 1.5, 0.25), views: [0, 1].map((i) => {
            const [a, b, u, d] = lens(i), n = 0.1, f = 1000;
            return { eye: i ? 'right' : 'left', ...at(0.1 + (i ? 0.032 : -0.032), 1.5, 0.25), projectionMatrix: new Float32Array([2 / (b - a), 0, 0, 0, 0, 2 / (u - d), 0, 0, (b + a) / (b - a), (u + d) / (u - d), (f + n) / (n - f), -1, 0, 0, 2 * f * n / (n - f), 0]) };
          }) };
        },
        getPose(space) { ask(); return session.place(space); },
        fillPoses(spaces, base, to) {
          ask();
          for (const { joint: i, way } of spaces) { to.fill(0, i * 16, i * 16 + 16); to.set([way * (-0.2 + (i + 1) * 0.005), 1.2, -0.3], i * 16 + 12); }
          return true;
        },
      };
      if (!this.over) layer.open();
      // The browser runs all that waits for a callback before the next one starts. So the first is the frame, and the second its end.
      requestAnimationFrame((t) => { for (const f of calls) f(t, frame); });
      requestAnimationFrame((t) => { open = false; if (!this.over) { layer.shut(this.turn, blind); this.tick(t); } });
    }
  }
  window.XRRigidTransform = class { constructor(p) { this.position = p; } };
  window.XRWebGLLayer = class {
    constructor(session, gl, how) {
      if (!gl.getContextAttributes().xrCompatible && !gl.__ready) bad('the context is not ready for a headset');
      Object.assign(this, { gl, framebufferWidth: W * 2, framebufferHeight: H, framebuffer: gl.createFramebuffer(), plain: gl.createFramebuffer(), parts: [gl.createRenderbuffer(), gl.createRenderbuffer(), gl.createRenderbuffer()] });
      const was = gl.getParameter(gl.FRAMEBUFFER_BINDING), smooth = how.antialias ? 4 : 0;
      for (const [i, form, n] of [[0, gl.RGBA8, smooth], [1, gl.DEPTH_COMPONENT24, smooth], [2, gl.RGBA8, 0]]) { gl.bindRenderbuffer(gl.RENDERBUFFER, this.parts[i]); gl.renderbufferStorageMultisample(gl.RENDERBUFFER, n, form, W * 2, H); }
      gl.bindFramebuffer(gl.FRAMEBUFFER, this.plain);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.RENDERBUFFER, this.parts[2]);
      gl.bindRenderbuffer(gl.RENDERBUFFER, null);
      gl.bindFramebuffer(gl.FRAMEBUFFER, was);
    }
    getViewport(v) { return { x: v.eye === 'left' ? 0 : W, y: 0, width: W, height: H }; }
    hold(parts) {
      const { gl } = this, was = gl.getParameter(gl.FRAMEBUFFER_BINDING);
      gl.bindFramebuffer(gl.FRAMEBUFFER, this.framebuffer);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.RENDERBUFFER, parts[0]);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, parts[1]);
      gl.bindFramebuffer(gl.FRAMEBUFFER, was);
    }
    complain(when) { for (let e; (e = this.gl.getError());) bad(`WebGL gave 0x${e.toString(16)} ${when}`); }
    open() { this.complain('between two frames'); this.hold(this.parts); }
    shut(turn, blind) {
      const { gl } = this, c = new Uint8Array(4);
      this.complain('in a frame');
      if (turn === 15 && !blind) {
        const reads = gl.getParameter(gl.READ_FRAMEBUFFER_BINDING), draws = gl.getParameter(gl.DRAW_FRAMEBUFFER_BINDING), cut = gl.isEnabled(gl.SCISSOR_TEST);
        gl.disable(gl.SCISSOR_TEST);
        gl.bindFramebuffer(gl.READ_FRAMEBUFFER, this.framebuffer); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, this.plain);
        gl.blitFramebuffer(0, 0, W * 2, H, 0, 0, W * 2, H, gl.COLOR_BUFFER_BIT, gl.NEAREST);
        gl.bindFramebuffer(gl.READ_FRAMEBUFFER, this.plain);
        for (const i of [0, 1]) for (const up of [0, 0.3]) {
          const [a, b, u, d] = lens(i);
          gl.readPixels(i * W + Math.floor(-a / (b - a) * W), Math.floor((up - d) / (u - d) * H), 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, c);
          seen.push(`eye ${i} sees ${[c[0], c[1], c[2]].map((v) => (v & 0xF8).toString(16).padStart(2, '0')).join('').toUpperCase()} ${up ? 'above' : 'ahead'}`);
        }
        gl.bindFramebuffer(gl.READ_FRAMEBUFFER, reads); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, draws);
        if (cut) gl.enable(gl.SCISSOR_TEST);
        this.complain('in the test');
      }
      this.hold([null, null]);
    }
  };
  WebGL2RenderingContext.prototype.makeXRCompatible = async function () { this.__ready = true; };
  Object.defineProperty(navigator, 'xr', { value: Object.assign(new EventTarget(), {
    isSessionSupported: async (kind) => kind === 'immersive-vr',
    requestSession: async (kind) => {
      if (!navigator.userActivation.isActive) { bad('no click before the start'); throw new DOMException('no click', 'SecurityError'); }
      return new Session();
    },
  }) });
}

const kinds = { html: 'text/html', js: 'text/javascript', wasm: 'application/wasm' };
const server = createServer(async (ask, give) => {
  const path = normalize(new URL(ask.url, 'http://x').pathname).replace(/^(\.\.[/\\])+/, '');
  try { const data = await readFile(join(folder, path === '/' ? 'index.html' : path)); give.writeHead(200, { 'content-type': kinds[path.split('.').pop()] || (path === '/' ? kinds.html : 'application/octet-stream') }); give.end(data); } catch { give.writeHead(404); give.end(); }
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const profile = await mkdtemp(join(tmpdir(), 'b2d-vr-'));
const flags = ['--headless=new', '--no-first-run', '--remote-debugging-port=0', `--user-data-dir=${profile}`, '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--window-size=900,700', ...(process.env.CI ? ['--no-sandbox'] : []), 'about:blank'];
const browser = spawn(chrome, flags, { stdio: ['ignore', 'ignore', 'pipe'] });
let done = false, last = null;
async function end(why) {
  if (done) return;
  done = true;
  if (why) console.error(`browser: ${why}\n${JSON.stringify(last)}`);
  const gone = new Promise((r) => browser.once('exit', r));
  browser.kill();
  await gone;
  server.close();
  await rm(profile, { recursive: true, force: true, maxRetries: 5 }).catch(() => {});
  process.exit(why ? 1 : 0);
}
setTimeout(() => end('no end after 90 seconds'), 90000).unref();
// A mistake in this script must not leave the browser behind.
process.on('uncaughtException', (e) => end(e.stack));
process.on('unhandledRejection', (e) => end(e?.stack || String(e)));
for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => end(s));
const address = await new Promise((r) => { let text = ''; browser.stderr.on('data', (d) => { text += d; const m = text.match(/ws:\/\/\S+/); if (m) r(m[0]); }); });
const port = new URL(address).port;
const page = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((t) => t.type === 'page');
const line = new WebSocket(page.webSocketDebuggerUrl);
await new Promise((r) => line.addEventListener('open', r));
let next = 0;
const waits = new Map();
const call = (method, params = {}) => new Promise((r) => { waits.set(++next, r); line.send(JSON.stringify({ id: next, method, params })); });
const run = async (code) => (await call('Runtime.evaluate', { expression: code, returnByValue: true, awaitPromise: true })).result?.result?.value;
let over = false;
line.addEventListener('message', ({ data }) => {
  const m = JSON.parse(data);
  if (m.id) { waits.get(m.id)?.(m); waits.delete(m.id); }
  if (m.method === 'Runtime.consoleAPICalled') console.log(m.params.args.map((a) => a.value ?? a.description).join(' ').trim());
  if (m.method === 'Runtime.exceptionThrown') console.log(m.params.exceptionDetails.exception?.description);
});
await call('Runtime.enable');
await call('Page.enable');
await call('Page.addScriptToEvaluateOnNewDocument', { source: `(${headset})()` });
await call('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/` });
// Two visits, each one with a real click on the button.
while (!over && !done) {
  const spot = await run(`(() => { const b = document.getElementById('b2d-vr'); if (window.__B2D_ERR) return window.__B2D_ERR; if (!b || b.hidden) return null; const r = b.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; })()`);
  last = await run('({ title: document.title, ...window.__VR })');
  over = !!last?.title.endsWith('vr ok');
  if (typeof spot === 'string') await end(spot);
  if (Array.isArray(spot) && !over) for (const type of ['mousePressed', 'mouseReleased']) await call('Input.dispatchMouseEvent', { type, x: spot[0], y: spot[1], button: 'left', clickCount: 1 });
  await new Promise((r) => setTimeout(r, 20));
}
const { seen, mistakes, sessions } = JSON.parse(await run('JSON.stringify(window.__VR)'));
console.log([last.title, ...new Set(seen)].join('\n'));
const right = ['eye 0 sees E03040 ahead', 'eye 1 sees E03040 ahead', 'eye 0 sees 30C060 above', 'eye 1 sees 30C060 above'].every((s) => seen.filter((k) => k === s).length === 2) && seen.some((s) => s.startsWith('shakes 0.5 80')) && seen.filter((s) => s.startsWith('shakes 0.25 40')).length === 2;
await end(mistakes.length ? mistakes.join('\n') : sessions !== 2 ? `${sessions} visits and not 2` : right ? '' : 'the headset got something else');
