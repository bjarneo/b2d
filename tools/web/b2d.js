// b2d browser runtime: WebGL2, WebAudio, Canvas2D fonts, input, storage, and JSPI main loop.
export async function startB2D(canvas, wasmUrl = 'game.wasm', assetsUrl = 'assets.pack') {
  const dec = new TextDecoder('utf-8');
  const enc = new TextEncoder();

  // --- Incremental asset pack streaming & on-demand asset manifest ---
  const assetFiles = new Map();
  const decodedAudio = new Map();
  const assetStatus = { loaded: 0, total: 0, bytesLoaded: 0, totalBytes: 0, done: false, manifest: new Map() };
  window.__B2D_ASSETS = assetStatus;

  const parsePackBuffer = (buf) => {
    const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
    if (buf.length >= 8 && dec.decode(buf.subarray(0, 4)) === 'B2DW') {
      const count = dv.getUint32(4, true);
      assetStatus.total = count;
      let pos = 8;
      for (let i = 0; i < count; i++) {
        if (pos + 4 > buf.length) break;
        const nlen = dv.getUint32(pos, true); pos += 4;
        if (pos + nlen + 4 > buf.length) break;
        const name = dec.decode(buf.subarray(pos, pos + nlen)); pos += nlen;
        const dlen = dv.getUint32(pos, true); pos += 4;
        if (pos + dlen > buf.length) break;
        assetFiles.set(name, buf.subarray(pos, pos + dlen));
        pos += dlen;
        assetStatus.loaded = i + 1;
      }
    }
  };

  const decodeAudioBytes = async (name, data) => {
    if (!/\.(ogg|mp3)$/i.test(name) || !(window.AudioContext || window.webkitAudioContext)) return;
    try {
      const tmpCtx = new (window.AudioContext || window.webkitAudioContext)();
      const ab = await tmpCtx.decodeAudioData(data.slice().buffer);
      const ch = Math.min(ab.numberOfChannels, 2);
      const len = ab.length;
      const pcm = new Int16Array(len * ch);
      const c0 = ab.getChannelData(0);
      const c1 = ch > 1 ? ab.getChannelData(1) : c0;
      for (let i = 0; i < len; i++) {
        pcm[i * ch] = Math.max(-32768, Math.min(32767, (c0[i] * 32767) | 0));
        if (ch > 1) pcm[i * ch + 1] = Math.max(-32768, Math.min(32767, (c1[i] * 32767) | 0));
      }
      const sig = `${data.length}:${Array.from(data.subarray(0, 16)).join(',')}`;
      decodedAudio.set(sig, { rate: ab.sampleRate, channels: ch, pcm });
      tmpCtx.close().catch(() => {});
    } catch (_) {}
  };

  // Start incremental manifest or background streaming pack download without blocking game startup when manifest exists.
  const assetsReady = (async () => {
    try {
      const mResp = await fetch('assets.manifest.json');
      if (mResp.ok) {
        const man = await mResp.json();
        const items = Array.isArray(man.files) ? man.files : [];
        assetStatus.total = items.length;
        for (const it of items) {
          assetStatus.manifest.set(it.path, it.url || `assets/${it.path}`);
          assetStatus.totalBytes += Number(it.size || 0);
        }
        // Background incremental download so game can start before all assets arrive.
        (async () => {
          for (const it of items) {
            if (assetFiles.has(it.path)) continue;
            try {
              const r = await fetch(it.url || `assets/${it.path}`);
              if (r.ok) {
                const b = new Uint8Array(await r.arrayBuffer());
                assetFiles.set(it.path, b);
                assetStatus.loaded++;
                assetStatus.bytesLoaded += b.length;
                await decodeAudioBytes(it.path, b);
              }
            } catch (_) {}
          }
          assetStatus.done = true;
        })();
        return;
      }
    } catch (_) {}

    try {
      const resp = await fetch(assetsUrl);
      if (resp.ok) {
        const total = Number(resp.headers.get('content-length') || 0);
        assetStatus.totalBytes = total;
        if (resp.body && typeof resp.body.getReader === 'function') {
          const reader = resp.body.getReader();
          const chunks = [];
          let got = 0;
          for (;;) {
            const { value, done } = await reader.read();
            if (done) break;
            chunks.push(value);
            got += value.length;
            assetStatus.bytesLoaded = got;
          }
          const full = new Uint8Array(got);
          let off = 0;
          for (const ch of chunks) { full.set(ch, off); off += ch.length; }
          parsePackBuffer(full);
        } else {
          const buf = new Uint8Array(await resp.arrayBuffer());
          assetStatus.bytesLoaded = buf.length;
          parsePackBuffer(buf);
        }
      }
    } catch (_) { /* No asset pack for games without external files. */ }
    assetStatus.done = true;
  })();
  await assetsReady;

  // --- Memory helpers (always refresh views in case memory.grow occurred) ---
  let memory = null;
  let exports = null;
  const u8 = () => new Uint8Array(memory.buffer);
  const i32 = () => new Int32Array(memory.buffer);
  const u32 = () => new Uint32Array(memory.buffer);
  const f32 = () => new Float32Array(memory.buffer);
  const i16 = () => new Int16Array(memory.buffer);
  const readStr = (ptr, len) => dec.decode(u8().subarray(ptr >>> 0, (ptr >>> 0) + Number(len)));
  const readCStr = (ptr) => {
    const b = u8();
    let end = ptr >>> 0;
    while (end < b.length && b[end] !== 0) end++;
    return dec.decode(b.subarray(ptr >>> 0, end));
  };
  const writeStr = (ptr, cap, str) => {
    const bytes = enc.encode(str);
    const n = Math.min(bytes.length, Number(cap));
    u8().set(bytes.subarray(0, n), ptr >>> 0);
    return n;
  };
  const allocCopy = (bytes) => {
    const ptr = exports.malloc(bytes.length) >>> 0;
    if (!ptr) return 0;
    u8().set(bytes, ptr);
    return ptr;
  };

  // --- WebGL2 context, context-loss recovery & object handle tables ---
  let gl = null;
  let glLost = false;
  let currentProgram = 0;
  let currentVao = 0;
  let currentFbo = 0;
  let activeTexUnit = 0;
  const boundBufByTarget = new Map();
  const wantedTex2D = new Int32Array(32);
  const actualTex2D = new Int32Array(32);
  const fboColorTex = new Map();
  canvas.addEventListener('webglcontextlost', (ev) => {
    ev.preventDefault();
    glLost = true;
  }, false);
  canvas.addEventListener('webglcontextrestored', () => {
    glLost = false;
    objs.length = 1;
    shaderMeta.clear();
    progMeta.clear();
    boundBufByTarget.clear();
    fboColorTex.clear();
    vaoStates.clear();
    boundArrayBuffer = 0;
    activeTexUnit = 0;
    wantedTex2D.fill(0);
    actualTex2D.fill(0);
    currentProgram = 0;
    currentVao = 0;
    currentFbo = 0;
    if (gl) gl.getExtension('EXT_color_buffer_float');
    // Emit b2d RESET (kind 15, code 1) so Game.restore_graphics rebuilds all GPU resources.
    pushEv(15, 1, 0, 0, 0, 0, 0, 0, '');
  }, false);
  // Hidden IME input helper so browsers dispatch compositionupdate/compositionend cleanly.
  const imeInput = document.createElement('textarea');
  imeInput.setAttribute('aria-hidden', 'true');
  imeInput.tabIndex = -1;
  imeInput.style.cssText = 'position:fixed;left:-9999px;top:0;width:1px;height:1px;opacity:0;pointer-events:none;';
  document.body.append(imeInput);
  const clampUtf8 = (str, maxBytes) => {
    const b = enc.encode(str);
    if (b.length <= maxBytes) return str;
    let k = maxBytes;
    while (k > 0 && (b[k] & 0xC0) === 0x80) k--;
    return dec.decode(b.subarray(0, k));
  };
  imeInput.addEventListener('compositionupdate', (ev) => {
    if (textInputOn && ev.data) {
      const s = clampUtf8(ev.data, 32);
      pushEv(16, 0, s.length, 0, 0, 0, 0, 0, s);
    }
  });
  imeInput.addEventListener('compositionend', (ev) => {
    if (textInputOn) {
      pushEv(16, 0, 0, 0, 0, 0, 0, 0, '');
      if (ev.data) pushEv(12, 0, 0, 0, 0, 0, 0, 0, clampUtf8(ev.data, 32));
      imeInput.value = '';
    }
  });
  function syncFeedbackTextures() {
    if (!gl) return;
    const att = currentFbo ? (fboColorTex.get(currentFbo) || 0) : 0;
    let touched = false;
    for (let u = 0; u < 32; u++) {
      const want = (att && u !== 16 && wantedTex2D[u] === att) ? 0 : wantedTex2D[u];
      if (actualTex2D[u] !== want) {
        gl.activeTexture(0x84C0 + u);
        gl.bindTexture(0x0DE1, want ? getObj(want) : null);
        actualTex2D[u] = want;
        touched = true;
      }
    }
    if (touched) gl.activeTexture(0x84C0 + Math.max(0, activeTexUnit));
  }
  let boundArrayBuffer = 0;
  const glStringCache = new Map();
  const objs = [null];
  const allocObj = (o) => { objs.push(o); return objs.length - 1; };
  const getObj = (id) => (id > 0 && id < objs.length) ? objs[id] : null;
  const freeObj = (id) => { if (id > 0 && id < objs.length) objs[id] = null; };

  // Shader & program metadata (maps GLES 3.1 layout(location/binding) to WebGL2 locations)
  const shaderMeta = new Map();
  const progMeta = new Map();

  function translateShader(src) {
    const meta = { uniforms: new Map(), ubos: new Map(), samplers: new Map() };
    let s = src.replace(/#version\s+310\s+es/, '#version 300 es');
    s = s.replace(/#extension\s+GL_EXT_shader_implicit_conversions\s*:\s*\w+\s*\n?/g, '');
    let helpers = '';
    if (s.includes('packUnorm4x8(') || s.includes('unpackUnorm4x8(')) {
      helpers += `
uint packUnorm4x8(vec4 v) { uvec4 u = uvec4(clamp(v, 0.0, 1.0) * 255.0 + 0.5); return u.x | (u.y << 8u) | (u.z << 16u) | (u.w << 24u); }
vec4 unpackUnorm4x8(uint p) { return vec4(p & 255u, (p >> 8u) & 255u, (p >> 16u) & 255u, p >> 24u) / 255.0; }
`;
    }
    if (s.includes('findLSB(') && !s.includes('int findLSB(')) {
      helpers += `
int findLSB(uint v) {
  if (v == 0u) return -1;
  int n = 0;
  if ((v & 0xFFFFu) == 0u) { n += 16; v >>= 16u; }
  if ((v & 0xFFu) == 0u) { n += 8; v >>= 8u; }
  if ((v & 0xFu) == 0u) { n += 4; v >>= 4u; }
  if ((v & 0x3u) == 0u) { n += 2; v >>= 2u; }
  if ((v & 0x1u) == 0u) { n += 1; }
  return n;
}
`;
    }
    if (helpers) {
      // Inject after precision declarations so float/uint precision is already in scope!
      const m = s.match(/(#version\s+300\s+es[^\n]*\n(?:\s*precision\s+[^\n]*\n)*)/);
      if (m) s = s.slice(0, m[0].length) + helpers + s.slice(m[0].length);
    }
    // layout(std140, binding = N) uniform BlockName
    s = s.replace(/layout\s*\(\s*std140\s*,\s*binding\s*=\s*(\d+)\s*\)\s*uniform\s+(\w+)/g, (_, b, name) => {
      meta.ubos.set(name, parseInt(b, 10));
      return `layout(std140) uniform ${name}`;
    });
    // layout(binding = N) uniform [precision] samplerType name[count]?
    s = s.replace(/layout\s*\(\s*(?:location\s*=\s*\d+\s*,\s*)?binding\s*=\s*(\d+)\s*\)\s*uniform\s+((?:(?:lowp|mediump|highp)\s+)?\w+)\s+(\w+)(\s*\[\s*(\d+)\s*\])?/g, (_, b, type, name, arr, count) => {
      meta.samplers.set(name, { base: parseInt(b, 10), count: count ? parseInt(count, 10) : 1 });
      return `uniform ${type} ${name}${arr || ''}`;
    });
    // layout(location = N) uniform [precision] type name[count]?
    s = s.replace(/layout\s*\(\s*location\s*=\s*(\d+)\s*\)\s*uniform\s+((?:(?:lowp|mediump|highp)\s+)?\w+)\s+(\w+)(\s*\[\s*(\d+)\s*\])?/g, (_, loc, type, name, arr, count) => {
      const base = parseInt(loc, 10);
      const n = count ? parseInt(count, 10) : 1;
      meta.uniforms.set(base, { name, count: n });
      return `uniform ${type} ${name}${arr || ''}`;
    });
    return { code: s, meta };
  }

  // Per-VAO OpenGL ES 3.1 separated vertex format emulation -> WebGL2 vertexAttrib[I]Pointer
  const vaoStates = new Map();
  const getVao = (id) => {
    let st = vaoStates.get(id);
    if (!st) {
      st = { attribs: new Map(), bindings: new Map(), dirty: true };
      vaoStates.set(id, st);
    }
    return st;
  };
  function flushVao(baseVertex = 0) {
    const st = vaoStates.get(currentVao);
    if (!st) return;
    if (!st.dirty && baseVertex === 0) return;
    for (const [idx, a] of st.attribs.entries()) {
      const b = st.bindings.get(a.binding);
      if (!b || !b.buf) continue;
      const glBuf = getObj(b.buf);
      if (!glBuf) continue;
      gl.bindBuffer(gl.ARRAY_BUFFER, glBuf);
      // Only shift per-vertex (divisor == 0) attributes by baseVertex!
      const off = b.offset + a.relOffset + (b.divisor === 0 ? baseVertex * b.stride : 0);
      if (a.integer) gl.vertexAttribIPointer(idx, a.size, a.type, b.stride, off);
      else gl.vertexAttribPointer(idx, a.size, a.type, a.normalized, b.stride, off);
      gl.vertexAttribDivisor(idx, b.divisor);
    }
    gl.bindBuffer(gl.ARRAY_BUFFER, getObj(boundArrayBuffer));
    if (baseVertex === 0) st.dirty = false;
  }

  function resolveUniformLoc(progId, loc) {
    const pm = progMeta.get(progId);
    if (!pm) return null;
    if (pm.locCache.has(loc)) return pm.locCache.get(loc);
    const glProg = getObj(progId);
    let ul = null;
    for (const [base, info] of pm.uniforms.entries()) {
      if (loc === base) { ul = gl.getUniformLocation(glProg, info.name); break; }
      if (info.count > 1 && loc > base && loc < base + info.count) {
        ul = gl.getUniformLocation(glProg, `${info.name}[${loc - base}]`);
        break;
      }
    }
    pm.locCache.set(loc, ul);
    return ul;
  }

  function withProgram(progId, fn) {
    const glProg = getObj(progId);
    if (!glProg) return;
    const prev = currentProgram;
    if (prev !== progId) gl.useProgram(glProg);
    fn(glProg);
    if (prev !== progId) gl.useProgram(getObj(prev));
  }

  // --- Events & Input (Keyboard, Mouse, Touch, Gamepad, Resize, Focus) ---
  const CODE_TO_SDL = {
    KeyA:4, KeyB:5, KeyC:6, KeyD:7, KeyE:8, KeyF:9, KeyG:10, KeyH:11, KeyI:12, KeyJ:13, KeyK:14, KeyL:15, KeyM:16,
    KeyN:17, KeyO:18, KeyP:19, KeyQ:20, KeyR:21, KeyS:22, KeyT:23, KeyU:24, KeyV:25, KeyW:26, KeyX:27, KeyY:28, KeyZ:29,
    Digit1:30, Digit2:31, Digit3:32, Digit4:33, Digit5:34, Digit6:35, Digit7:36, Digit8:37, Digit9:38, Digit0:39,
    Enter:40, Escape:41, Backspace:42, Tab:43, Space:44, Minus:45, Equal:46, BracketLeft:47, BracketRight:48, Backslash:49,
    Semicolon:51, Quote:52, Backquote:53, Comma:54, Period:55, Slash:56,
    F1:58, F2:59, F3:60, F4:61, F5:62, F6:63, F7:64, F8:65, F9:66, F10:67, F11:68, F12:69,
    Insert:73, Home:74, PageUp:75, Delete:76, End:77, PageDown:78, ArrowRight:79, ArrowLeft:80, ArrowDown:81, ArrowUp:82,
    ControlLeft:224, ShiftLeft:225, AltLeft:226, ControlRight:228, ShiftRight:229, AltRight:230,
  };
  const CURSORS = ['default', 'pointer', 'text', 'crosshair', 'move', 'ew-resize', 'ns-resize', 'not-allowed'];
  const evQueue = [];
  let textInputOn = false;
  let clipboardText = '';
  let lastMouse = { x: 0, y: 0 };
  const padPrev = new Map();
  let winW = 1280, winH = 720;
  let frameCount = 0;
  const params = new URLSearchParams(location.search);
  const shotFrame = parseInt(params.get('shot') || '0', 10);

  function pushEv(kind, code = 0, down = 0, which = 0, x = 0, y = 0, dx = 0, dy = 0, text = null) {
    evQueue.push({ kind, code, down, which, x, y, dx, dy, text });
  }

  function resizeCanvas() {
    const dpr = Math.max(window.devicePixelRatio || 1, 1);
    const rect = canvas.getBoundingClientRect();
    const cw = Math.max(1, Math.round((rect.width || winW) * dpr));
    const ch = Math.max(1, Math.round((rect.height || winH) * dpr));
    if (canvas.width !== cw || canvas.height !== ch) {
      canvas.width = cw;
      canvas.height = ch;
      pushEv(6); // SIZED
    }
  }

  window.addEventListener('keydown', (e) => {
    if (e.isComposing || e.keyCode === 229) return;
    const sc = CODE_TO_SDL[e.code];
    if (sc && !e.repeat) {
      pushEv(2, sc, 1);
      if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space', 'Tab'].includes(e.code)) e.preventDefault();
    }
    if (textInputOn && e.key && e.key.length === 1 && !e.ctrlKey && !e.metaKey && !e.altKey) {
      pushEv(12, 0, 0, 0, 0, 0, 0, 0, e.key);
    }
  });
  window.addEventListener('keyup', (e) => {
    const sc = CODE_TO_SDL[e.code];
    if (sc) pushEv(2, sc, 0);
  });
  canvas.addEventListener('mousedown', (e) => {
    unlockAudio();
    const r = canvas.getBoundingClientRect();
    const btn = e.button === 0 ? 1 : e.button === 1 ? 2 : e.button === 2 ? 3 : e.button + 1;
    pushEv(3, btn, 1, 0, e.clientX - r.left, e.clientY - r.top);
  });
  window.addEventListener('mouseup', (e) => {
    const r = canvas.getBoundingClientRect();
    const btn = e.button === 0 ? 1 : e.button === 1 ? 2 : e.button === 2 ? 3 : e.button + 1;
    pushEv(3, btn, 0, 0, e.clientX - r.left, e.clientY - r.top);
  });
  canvas.addEventListener('mousemove', (e) => {
    const r = canvas.getBoundingClientRect();
    const x = e.clientX - r.left, y = e.clientY - r.top;
    const dx = document.pointerLockElement === canvas ? e.movementX : (x - lastMouse.x);
    const dy = document.pointerLockElement === canvas ? e.movementY : (y - lastMouse.y);
    lastMouse = { x, y };
    pushEv(4, 0, 0, 0, x, y, dx, dy);
  });
  canvas.addEventListener('wheel', (e) => {
    e.preventDefault();
    pushEv(5, 0, 0, 0, -Math.sign(e.deltaX), -Math.sign(e.deltaY));
  }, { passive: false });
  canvas.addEventListener('contextmenu', (e) => e.preventDefault());
  for (const [evName, code] of [['touchstart', 1], ['touchmove', 0], ['touchend', 2], ['touchcancel', 2]]) {
    canvas.addEventListener(evName, (e) => {
      unlockAudio();
      e.preventDefault();
      const r = canvas.getBoundingClientRect();
      for (const t of e.changedTouches) {
        pushEv(13, code, 0, (t.identifier + 1) >>> 0, (t.clientX - r.left) / Math.max(r.width, 1), (t.clientY - r.top) / Math.max(r.height, 1));
      }
    }, { passive: false });
  }
  // Drag-and-drop files + DeviceMotion sensors
  const droppedQueue = [];
  const fileMtimes = new Map();
  const sensorAccel = [0, 0, 0], sensorGyro = [0, 0, 0];
  canvas.addEventListener('dragover', (e) => { e.preventDefault(); });
  canvas.addEventListener('drop', (e) => {
    e.preventDefault();
    const list = e.dataTransfer?.files;
    if (!list) return;
    for (const f of list) {
      f.arrayBuffer().then((ab) => {
        assetFiles.set(f.name, new Uint8Array(ab));
        fileMtimes.set(f.name, Math.floor((f.lastModified || Date.now()) / 1000));
        droppedQueue.push(f.name);
      }).catch(() => {});
    }
  });
  window.addEventListener('devicemotion', (e) => {
    const a = e.accelerationIncludingGravity || e.acceleration;
    if (a) { sensorAccel[0] = a.x || 0; sensorAccel[1] = a.y || 0; sensorAccel[2] = a.z || 0; }
    const r = e.rotationRate;
    if (r) { sensorGyro[0] = (r.beta || 0) * Math.PI / 180; sensorGyro[1] = (r.gamma || 0) * Math.PI / 180; sensorGyro[2] = (r.alpha || 0) * Math.PI / 180; }
  });
  window.addEventListener('focus', () => pushEv(7, 0, 1));
  window.addEventListener('blur', () => pushEv(7, 0, 0));
  window.addEventListener('resize', resizeCanvas);

  function pollGamepads() {
    if (!navigator.getGamepads) return;
    const pads = navigator.getGamepads();
    for (let i = 0; i < pads.length; i++) {
      const p = pads[i];
      const id = i + 1;
      if (!p) {
        if (padPrev.has(id)) { padPrev.delete(id); pushEv(11, 0, 0, id); }
        continue;
      }
      if (!padPrev.has(id)) {
        padPrev.set(id, { btns: [], axes: [] });
        pushEv(10, 0, 0, id);
      }
      const prev = padPrev.get(id);
      // Standard Gamepad -> SDL3 Gamepad button mapping
      const bmap = [0, 1, 2, 3, 9, 10, 4, 6, 7, 8, 11, 12, 13, 14, 5];
      for (let b = 0; b < Math.min(p.buttons.length, bmap.length); b++) {
        const down = p.buttons[b].pressed ? 1 : 0;
        if (prev.btns[b] !== down) {
          prev.btns[b] = down;
          pushEv(8, bmap[b], down, id);
        }
      }
      const axes = [p.axes[0] || 0, p.axes[1] || 0, p.axes[2] || 0, p.axes[3] || 0, p.buttons[6]?.value || 0, p.buttons[7]?.value || 0];
      for (let a = 0; a < axes.length; a++) {
        if (Math.abs((prev.axes[a] || 0) - axes[a]) > 0.01) {
          prev.axes[a] = axes[a];
          pushEv(9, a, 0, id, axes[a], 0);
        }
      }
    }
  }

  // --- Fonts (Canvas2D + FontFace API) ---
  const faces = [null];
  const glyphCanvas = document.createElement('canvas');
  glyphCanvas.width = 512;
  glyphCanvas.height = 512;
  const gctx = glyphCanvas.getContext('2d', { willReadFrequently: true });

  // --- WebAudio ---
  let actx = null, masterGain = null, masterFilter = null, masterLimiter = null;
  let reverbNode = null, reverbWet = null;
  let delayNode = null, delayFeedback = null, delayWet = null;
  const streams = new Map();
  let nextStreamId = 1;
  const soundBuffer = (rate, channels, dataPtr, frames) => {
    const ab = actx.createBuffer(channels, frames, rate), from = i16(), off = dataPtr >>> 1;
    for (let c = 0; c < channels; c++) {
      const ch = ab.getChannelData(c);
      for (let i = 0; i < frames; i++) ch[i] = from[off + i * channels + c] / 32768.0;
    }
    return ab;
  };
  const headPanner = () => {
    const p = actx.createPanner();
    p.panningModel = 'HRTF'; p.distanceModel = 'linear'; p.rolloffFactor = 0;
    return p;
  };
  // x is to the right, y is up and z is to the front. The listener of a browser looks along -z.
  const headWay = (p, x, y, z) => {
    if (Math.hypot(x, y, z) < 1e-4) z = 1;
    p.positionX.value = x; p.positionY.value = y; p.positionZ.value = -z;
  };
  function ensureAudio() {
    if (actx) return true;
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return false;
    actx = new AC();
    masterFilter = actx.createBiquadFilter();
    masterFilter.type = 'lowpass';
    masterFilter.frequency.value = 22000;
    masterGain = actx.createGain();
    masterLimiter = actx.createDynamicsCompressor();
    masterLimiter.threshold.value = -3;
    masterLimiter.knee.value = 6;
    masterLimiter.ratio.value = 12;
    masterLimiter.attack.value = 0.002;
    masterLimiter.release.value = 0.08;
    // Master echo/delay send
    delayNode = actx.createDelay(2.0);
    delayFeedback = actx.createGain();
    delayFeedback.gain.value = 0;
    delayWet = actx.createGain();
    delayWet.gain.value = 0;
    masterFilter.connect(delayNode);
    delayNode.connect(delayFeedback);
    delayFeedback.connect(delayNode);
    delayNode.connect(delayWet);
    delayWet.connect(masterGain);
    // Master ConvolverNode reverb send
    reverbNode = actx.createConvolver();
    reverbWet = actx.createGain();
    reverbWet.gain.value = 0;
    masterFilter.connect(reverbNode);
    reverbNode.connect(reverbWet);
    reverbWet.connect(masterGain);
    // Dry path
    masterFilter.connect(masterGain);
    masterGain.connect(masterLimiter);
    masterLimiter.connect(actx.destination);
    return true;
  }
  function makeImpulse(rate, longS, soft) {
    const dur = Math.max(0.08, Math.min(6.0, longS));
    const len = Math.floor(rate * dur);
    const buf = actx.createBuffer(2, len, rate);
    const damp = Math.max(0, Math.min(0.95, soft * 0.85));
    for (let ch = 0; ch < 2; ch++) {
      const d = buf.getChannelData(ch);
      let lp = 0;
      for (let i = 0; i < len; i++) {
        const env = Math.pow(1 - i / len, 2.6);
        const n = (Math.random() * 2 - 1) * env;
        lp = lp * damp + n * (1 - damp);
        d[i] = lp * 0.55;
      }
    }
    return buf;
  }
  const mics = new Map();
  let nextMicId = 1;
  // --- WebSocket Relay Transport & Browser Fetch HTTP ---
  const netSockets = new Map();
  let nextNetId = 1;
  const httpJobs = new Map();
  let nextHttpId = 1;
  function unlockAudio() {
    if (actx && actx.state === 'suspended') actx.resume().catch(() => {});
  }

  // Pre-decode any Ogg/MP3 audio files from assetFiles before starting main()
  if (assetFiles.size > 0 && (window.AudioContext || window.webkitAudioContext)) {
    const tmpCtx = new (window.AudioContext || window.webkitAudioContext)();
    for (const [name, data] of assetFiles.entries()) {
      if (/\.(ogg|mp3)$/i.test(name)) {
        try {
          const ab = await tmpCtx.decodeAudioData(data.slice().buffer);
          const ch = Math.min(ab.numberOfChannels, 2);
          const len = ab.length;
          const pcm = new Int16Array(len * ch);
          const c0 = ab.getChannelData(0);
          const c1 = ch > 1 ? ab.getChannelData(1) : c0;
          for (let i = 0; i < len; i++) {
            pcm[i * ch] = Math.max(-32768, Math.min(32767, (c0[i] * 32767) | 0));
            if (ch > 1) pcm[i * ch + 1] = Math.max(-32768, Math.min(32767, (c1[i] * 32767) | 0));
          }
          // Key by first 16 bytes + length so b2d_song(bytes) finds it synchronously
          const sig = `${data.length}:${Array.from(data.subarray(0, 16)).join(',')}`;
          decodedAudio.set(sig, { rate: ab.sampleRate, channels: ch, pcm });
        } catch (_) {}
      }
    }
    tmpCtx.close().catch(() => {});
  }

  // --- JSPI frame yield for SDL_GL_SwapWindow ---
  let wakePage = null;
  const swapImpl = () => new Promise((resolve) => {
    frameCount++;
    if (shotFrame > 0 && frameCount === shotFrame) {
      window.__B2D_SHOT = canvas.toDataURL('image/png');
      window.__B2D_DONE = true;
      pushEv(1); // QUIT cleanly after taking the screenshot
    }
    let awake = false;
    wakePage = () => {
      if (awake) return;
      awake = true;
      wakePage = null;
      pollGamepads();
      resolve(1);
    };
    requestAnimationFrame(wakePage);
  });
  const SDL_GL_SwapWindow = (typeof WebAssembly.Suspending === 'function')
    ? new WebAssembly.Suspending(swapImpl)
    : () => 1;

  // --- A headset through WebXR: what `native/xr.c` does on other systems ---
  // The game asks for the next frame in `b2d_vr_turn` and sleeps. It wakes up in the callback of the session, before the
  // browser closes the frame, so everything that it draws until it asks again goes to the headset.
  const xr = { wants: false, there: false, session: null, layer: null, floor: null, seat: null, fbo: 0, wake: null, last: 0, moved: 0, area: [0, 0], hands: [null, null], joints: new Float32Array(25 * 16), button: null };
  function showVrButton() {
    const show = xr.wants && xr.there && !xr.session && shotFrame <= 0;
    if (show && !xr.button) {
      xr.button = document.createElement('button');
      xr.button.id = 'b2d-vr';
      xr.button.type = 'button';
      xr.button.textContent = 'Enter VR';
      xr.button.style.cssText = 'position:fixed;right:10px;top:46px;z-index:21;padding:12px 20px;border:0;border-radius:6px;background:#f4f2ee;color:#0e0d12;font:700 15px/1 system-ui,sans-serif;cursor:pointer';
      xr.button.addEventListener('click', () => { unlockAudio(); enterVr(); canvas.focus(); });
      document.body.append(xr.button);
    }
    if (xr.button) xr.button.hidden = !show;
  }
  async function lookForHeadset() {
    try { xr.there = !!(await navigator.xr?.isSessionSupported('immersive-vr')); } catch (_) { xr.there = false; }
    showVrButton();
  }
  // A browser lets a page into the headset only after a click or a key of the player.
  async function enterVr() {
    if (xr.session || xr.starting || !gl) return;
    xr.starting = true;
    let session = null;
    try {
      session = await navigator.xr.requestSession('immersive-vr', { optionalFeatures: ['local-floor', 'bounded-floor', 'hand-tracking'] });
      await gl.makeXRCompatible?.();
      const layer = new XRWebGLLayer(session, gl, { antialias: true, depth: true, stencil: false, alpha: false });
      session.updateRenderState({ baseLayer: layer });
      const ask = (kind) => session.requestReferenceSpace(kind).catch(() => null);
      const local = await ask('local'), bounds = await ask('bounded-floor');
      // Without a floor, a person sits with the eyes 1.6 metres above it.
      const floor = bounds || await ask('local-floor') || local?.getOffsetReferenceSpace(new XRRigidTransform({ x: 0, y: -1.6, z: 0 }));
      if (!floor) throw new Error('the headset does not say where it is');
      const measure = () => {
        const p = bounds?.boundsGeometry || [];
        xr.area = [0, 0];
        if (p.length > 2) for (const [i, k] of [[0, 'x'], [1, 'z']]) xr.area[i] = Math.max(...Array.from(p, (q) => q[k])) - Math.min(...Array.from(p, (q) => q[k]));
      };
      measure();
      local?.addEventListener('reset', () => { xr.moved++; measure(); });
      session.addEventListener('end', () => {
        freeObj(xr.fbo);
        xr.session = xr.layer = null;
        xr.fbo = 0;
        xr.hands = [null, null];
        showVrButton();
        xr.wake?.();
      });
      Object.assign(xr, { session, layer, floor, seat: local || floor, fbo: allocObj(layer.framebuffer), last: 0 });
      showVrButton();
      // The page may get no more frames of its own while the headset shows the game.
      wakePage?.();
    } catch (err) {
      console.warn('b2d: no headset:', err);
      session?.end().catch(() => {});
      if (xr.button) { xr.button.textContent = 'No headset answers'; setTimeout(() => { xr.button.textContent = 'Enter VR'; }, 2500); }
    }
    xr.starting = false;
  }
  const putPose = (f, at, t) => {
    const p = t.position, q = t.orientation;
    f[at] = p.x; f[at + 1] = p.y; f[at + 2] = p.z;
    f[at + 3] = q.x; f[at + 4] = q.y; f[at + 5] = q.z; f[at + 6] = q.w;
  };
  // A frame as `Now` in native/xr.c: 424 bytes.
  function putFrame(ptr, time, frame) {
    const at = ptr >>> 2, f = f32().subarray(at, at + 106), u = u32().subarray(at, at + 106), n = i32().subarray(at, at + 106);
    const { session, layer, floor } = xr;
    const sees = session.visibilityState === 'visible';
    const head = frame.getViewerPose(floor), seat = frame.getPose(xr.seat, floor);
    const dt = xr.last ? Math.max((time - xr.last) / 1000, 0) : 0;
    xr.last = time;
    u[0] = 2;
    u[1] = 4 | (sees ? 2 : 0) | (head ? 1 : 0);
    u[2] = xr.fbo;
    n[3] = layer.framebufferWidth; n[4] = layer.framebufferHeight;
    u[5] = xr.moved;
    f[6] = dt;
    f[7] = session.frameRate || (dt > 0 ? 1 / dt : 0);
    f[8] = xr.area[0]; f[9] = xr.area[1];
    if (seat) putPose(f, 10, seat.transform);
    if (head) {
      putPose(f, 17, head.transform);
      for (let i = 0; i < 2; i++) {
        const v = head.views[Math.min(i, head.views.length - 1)], e = 24 + i * 15, m = v.projectionMatrix, part = layer.getViewport(v);
        putPose(f, e, v.transform);
        f[e + 7] = (m[8] - 1) / m[0]; f[e + 8] = (m[8] + 1) / m[0];
        f[e + 9] = (m[9] - 1) / m[5]; f[e + 10] = (m[9] + 1) / m[5];
        n[e + 11] = part.x; n[e + 12] = part.y; n[e + 13] = part.width; n[e + 14] = part.height;
      }
    }
    for (let i = 0; i < 2; i++) putHand(f, u, 54 + i * 26, i, frame, dt, sees);
  }
  function putHand(f, u, at, side, frame, dt, sees) {
    let s = null, skin = null;
    if (sees) for (const k of xr.session.inputSources) {
      if (k.targetRayMode !== 'tracked-pointer' && k.targetRayMode !== 'transient-pointer') continue;
      // A hand that looks and pinches comes only for the time of a press, and its ray is the better one.
      if ((k.handedness === 'left' ? 0 : 1) !== side) continue;
      if (k.hand) skin = k.hand;
      if (!s || k.targetRayMode === 'transient-pointer') s = k;
    }
    const aim = s && frame.getPose(s.targetRaySpace, xr.floor), grip = (s?.gripSpace && frame.getPose(s.gripSpace, xr.floor)) || aim;
    u[at] = u[at + 1] = 0;
    f.fill(0, at + 16, at + 26);
    if (!aim) { xr.hands[side] = null; return; }
    putPose(f, at + 2, grip.transform);
    putPose(f, at + 9, aim.transform);
    const was = xr.hands[side], p = grip.transform.position, q = grip.transform.orientation;
    const now = { source: s, p: [p.x, p.y, p.z], q: [q.x, q.y, q.z, q.w], v: [0, 0, 0], w: [0, 0, 0], curl: 0 };
    if (grip.linearVelocity) now.v = [grip.linearVelocity.x, grip.linearVelocity.y, grip.linearVelocity.z];
    if (grip.angularVelocity) now.w = [grip.angularVelocity.x, grip.angularVelocity.y, grip.angularVelocity.z];
    if (was && dt > 0) {
      // Not every browser says how fast a hand is. Then the last frames tell it.
      if (!grip.linearVelocity) for (let i = 0; i < 3; i++) now.v[i] = was.v[i] * 0.5 + (now.p[i] - was.p[i]) / dt * 0.5;
      if (!grip.angularVelocity) {
        const [ax, ay, az, aw] = now.q, [bx, by, bz, bw] = was.q, k = (ax * bx + ay * by + az * bz + aw * bw < 0 ? -2 : 2) / dt;
        const turned = [bw * ax - aw * bx - ay * bz + az * by, bw * ay - aw * by - az * bx + ax * bz, bw * az - aw * bz - ax * by + ay * bx];
        for (let i = 0; i < 3; i++) now.w[i] = was.w[i] * 0.5 + turned[i] * k * 0.5;
      }
    }
    xr.hands[side] = now;
    u[at] = 1;
    f.set(now.v, at + 16);
    f.set(now.w, at + 19);
    const pad = s.gamepad, on = (i) => (pad?.buttons[i]?.pressed ? 1 : 0), pull = (i) => pad?.buttons[i]?.value || 0;
    f[at + 22] = s.targetRayMode === 'transient-pointer' ? 1 : pull(0);
    f[at + 23] = pull(1);
    if (pad) {
      const k = pad.axes.length >= 4 ? 2 : 0;
      f[at + 24] = pad.axes[k] || 0;
      f[at + 25] = -(pad.axes[k + 1] || 0);
      u[at + 1] = (pad.buttons.length > 4 ? on(4) : on(2)) | on(5) << 1 | on(3) << 2;
    }
    if (skin && frame.fillPoses(skin.values(), xr.floor, xr.joints)) {
      u[at] |= 2;
      // A closed hand brings the tips of the fingers to the palm.
      const j = (i) => [xr.joints[i * 16 + 12], xr.joints[i * 16 + 13], xr.joints[i * 16 + 14]];
      const a = j(10), b = j(11), far = (c) => Math.hypot(c[0] - (a[0] + b[0]) / 2, c[1] - (a[1] + b[1]) / 2, c[2] - (a[2] + b[2]) / 2);
      f[at + 23] = Math.max(pull(1), Math.min(Math.max((0.1 - (far(j(14)) + far(j(19)) + far(j(24))) / 3) / 0.05, 0), 1));
      now.bones = [[(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2], ...Array.from({ length: 25 }, (_, i) => j(i))];
    }
  }
  const vrTurn = (ptr) => {
    u32().fill(0, ptr >>> 2, (ptr >>> 2) + 2);
    u32()[ptr >>> 2] = xr.wants ? 1 : 0;
    if (!xr.session) return undefined;
    return new Promise((resolve) => {
      // A late call from a visit that is over must not touch the sleep of the next one.
      const done = () => { if (xr.wake === done) { xr.wake = null; resolve(); } };
      xr.wake = done;
      xr.session.requestAnimationFrame((time, frame) => {
        if (xr.wake !== done || !xr.session) return;
        pollGamepads();
        putFrame(ptr, time, frame);
        done();
      });
    });
  };

  // --- Wasm `env` imports ---
  const env = {
    // Math & logging for libc.c
    js_sin: Math.sin, js_cos: Math.cos, js_tan: Math.tan,
    js_asin: Math.asin, js_acos: Math.acos, js_atan: Math.atan, js_atan2: Math.atan2,
    js_pow: Math.pow, js_exp: Math.exp, js_log: Math.log,
    js_fmod: (a, b) => a % b,
    js_now_ms: () => performance.now(),
    js_random_u64: () => {
      const a = new BigUint64Array(1);
      crypto.getRandomValues(a);
      return a[0];
    },
    js_log_str: (ptr, len) => console.log(readStr(ptr, len)),

    // Fonts
    js_face: (ptr, len) => {
      const id = faces.length;
      const name = `b2d_font_${id}`;
      const f = { name, family: 'sans-serif', ready: false };
      faces.push(f);
      try {
        const copy = u8().slice(ptr >>> 0, (ptr >>> 0) + Number(len));
        const ff = new FontFace(name, copy);
        ff.load().then((loaded) => {
          document.fonts.add(loaded);
          f.family = `"${name}", sans-serif`;
          f.ready = true;
        }).catch(() => {});
      } catch (_) {}
      return BigInt(id);
    },
    js_face_done: (at) => { const id = Number(at); if (id > 0 && id < faces.length) faces[id] = null; },
    js_face_info: (_at, ascPtr, linePtr, kernPtr) => {
      f32()[(ascPtr >>> 2)] = 0.82;
      f32()[(linePtr >>> 2)] = 1.22;
      i32()[(kernPtr >>> 2)] = 0;
    },
    js_kern: () => 0.0,
    js_letter: (at, pixels, code, sub, drawnPtr, outPtr, cap) => {
      const f = faces[Number(at)] || { family: 'sans-serif' };
      const px = Math.max(1, Math.min(256, pixels >>> 0));
      const ch = String.fromCodePoint(code >>> 0);
      gctx.font = `${px}px ${f.family}`;
      gctx.textBaseline = 'alphabetic';
      const m = gctx.measureText(ch);
      const adv = m.width / px;
      const left = Math.floor(-(m.actualBoundingBoxLeft || 0));
      const top = Math.ceil(m.actualBoundingBoxAscent || px * 0.8);
      const bottom = Math.ceil(m.actualBoundingBoxDescent || px * 0.2);
      const w = Math.min(480, Math.max(0, Math.ceil((m.actualBoundingBoxLeft || 0) + (m.actualBoundingBoxRight || m.width)) + 2));
      const h = Math.min(480, Math.max(0, top + bottom + 2));
      // Drawn { index: u32, w: i32, h: i32, left: i32, top: i32, advance: f32 }
      const d = drawnPtr >>> 2;
      u32()[d + 0] = code >>> 0;
      i32()[d + 1] = w;
      i32()[d + 2] = h;
      i32()[d + 3] = left - 1;
      i32()[d + 4] = top + 1;
      f32()[d + 5] = adv;
      if (w > 0 && h > 0 && w * h <= Number(cap)) {
        gctx.clearRect(0, 0, w + 4, h + 4);
        gctx.fillStyle = '#fff';
        gctx.font = `${px}px ${f.family}`;
        gctx.textBaseline = 'alphabetic';
        gctx.fillText(ch, 1 - left + (sub & 3) * 0.25, top + 1);
        const img = gctx.getImageData(0, 0, w, h).data;
        const dst = u8().subarray(outPtr >>> 0, (outPtr >>> 0) + w * h);
        for (let i = 0; i < w * h; i++) dst[i] = img[i * 4 + 3];
      }
      return 1;
    },

    // Files & localStorage saves (on-demand JSPI fetch when incremental manifest is active)
    js_file: (typeof WebAssembly.Suspending === 'function')
      ? new WebAssembly.Suspending(async (pathPtr, n, sizePtr) => {
          const path = readStr(pathPtr, n);
          let bytes = assetFiles.get(path);
          if (!bytes && assetStatus.manifest.has(path)) {
            try {
              const r = await fetch(assetStatus.manifest.get(path));
              if (r.ok) {
                bytes = new Uint8Array(await r.arrayBuffer());
                assetFiles.set(path, bytes);
                assetStatus.loaded++;
                assetStatus.bytesLoaded += bytes.length;
                await decodeAudioBytes(path, bytes);
              }
            } catch (_) {}
          }
          if (!bytes && path.startsWith('b2d:')) {
            try {
              const b64 = localStorage.getItem(path);
              if (b64 !== null) {
                const bin = atob(b64);
                bytes = new Uint8Array(bin.length);
                for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
              }
            } catch (_) {}
          }
          const sBase = sizePtr >>> 2;
          if (!bytes) { u32()[sBase] = 0; u32()[sBase + 1] = 0; return 0n; }
          const p = allocCopy(bytes);
          if (!p) { u32()[sBase] = 0; u32()[sBase + 1] = 0; return 0n; }
          u32()[sBase] = bytes.length >>> 0;
          u32()[sBase + 1] = Math.floor(bytes.length / 4294967296) >>> 0;
          return BigInt(p);
        })
      : (pathPtr, n, sizePtr) => {
          const path = readStr(pathPtr, n);
          let bytes = assetFiles.get(path);
          const sBase = sizePtr >>> 2;
          if (!bytes) { u32()[sBase] = 0; u32()[sBase + 1] = 0; return 0n; }
          const p = allocCopy(bytes);
          if (!p) { u32()[sBase] = 0; u32()[sBase + 1] = 0; return 0n; }
          u32()[sBase] = bytes.length >>> 0;
          u32()[sBase + 1] = Math.floor(bytes.length / 4294967296) >>> 0;
          return BigInt(p);
        },
    js_save: (pathPtr, n, dataPtr, size) => {
      try {
        const key = readStr(pathPtr, n);
        const bytes = u8().subarray(dataPtr >>> 0, (dataPtr >>> 0) + Number(size));
        let bin = '';
        for (let i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
        localStorage.setItem(key, btoa(bin));
        return 1;
      } catch (_) { return 0; }
    },
    js_remove: (pathPtr, n) => {
      try {
        const key = readStr(pathPtr, n);
        if (localStorage.getItem(key) === null) return 0;
        localStorage.removeItem(key);
        return 1;
      } catch (_) { return 0; }
    },
    js_list: (dirPtr, n, toPtr, cap) => {
      try {
        const pfx = readStr(dirPtr, n);
        let out = '';
        for (let i = 0; i < localStorage.length; i++) {
          const k = localStorage.key(i);
          if (k && k.startsWith(pfx)) out += k.slice(pfx.length) + '\n';
        }
        return BigInt(writeStr(toPtr, cap, out));
      } catch (_) { return 0n; }
    },
    js_decode_audio: (ptr, n, ratePtr, chPtr, pcmOutPtr, lenOutPtr) => {
      const data = u8().subarray(ptr >>> 0, (ptr >>> 0) + Number(n));
      const sig = `${data.length}:${Array.from(data.subarray(0, 16)).join(',')}`;
      const decA = decodedAudio.get(sig);
      if (!decA) return 0;
      const p = allocCopy(new Uint8Array(decA.pcm.buffer));
      if (!p) return 0;
      i32()[(ratePtr >>> 2)] = decA.rate;
      i32()[(chPtr >>> 2)] = decA.channels;
      u32()[(pcmOutPtr >>> 2)] = p;
      u32()[(lenOutPtr >>> 2)] = decA.pcm.length;
      return 1;
    },

    // SDL3 window, input, audio & timing
    SDL_InitSubSystem: () => 1,
    SDL_Quit: () => {},
    SDL_GL_SetAttribute: () => 1,
    b2d_window: (titlePtr, n, w, h) => {
      document.title = readStr(titlePtr, n);
      winW = w || 1280;
      winH = h || 720;
      if (!canvas.style.width) { canvas.style.width = '100vw'; canvas.style.height = '100vh'; }
      resizeCanvas();
      return 1n;
    },
    b2d_retitle: (_w, titlePtr, n) => { document.title = readStr(titlePtr, n); return 1; },
    b2d_is_fullscreen: () => (document.fullscreenElement ? 1 : 0),
    b2d_resize: (_w, w, h) => { winW = w; winH = h; resizeCanvas(); },
    b2d_set_icon: () => 1,
    b2d_set_cursor: (k) => { canvas.style.cursor = CURSORS[k] || 'default'; },
    b2d_clipboard: (toPtr, cap) => BigInt(writeStr(toPtr, cap, clipboardText)),
    b2d_set_clipboard: (ptr, n) => {
      clipboardText = readStr(ptr, n);
      if (navigator.clipboard?.writeText) navigator.clipboard.writeText(clipboardText).catch(() => {});
      return 1;
    },
    b2d_dropped_take: (toPtr, cap) => {
      if (droppedQueue.length === 0) return 0n;
      return BigInt(writeStr(toPtr, cap, droppedQueue.shift()));
    },
    b2d_displays: (toPtr, cap) => {
      if (!cap) return 0n;
      const b = toPtr >>> 2;
      u32()[b + 0] = 1;
      i32()[b + 1] = 0; i32()[b + 2] = 0;
      i32()[b + 3] = window.screen?.width || canvas.width;
      i32()[b + 4] = window.screen?.height || canvas.height;
      f32()[b + 5] = 60.0;
      f32()[b + 6] = Math.max(window.devicePixelRatio || 1, 1);
      return 1n;
    },
    b2d_set_display: () => 1,
    b2d_locale: (toPtr, cap) => BigInt(writeStr(toPtr, cap, navigator.language || 'en-US')),
    b2d_sensors: (aPtr, gPtr) => {
      const fa = aPtr >>> 2, fg = gPtr >>> 2;
      f32()[fa] = sensorAccel[0]; f32()[fa + 1] = sensorAccel[1]; f32()[fa + 2] = sensorAccel[2];
      f32()[fg] = sensorGyro[0]; f32()[fg + 1] = sensorGyro[1]; f32()[fg + 2] = sensorGyro[2];
    },
    b2d_pick_file: () => 0n,
    b2d_file_mtime: (pathPtr, n) => {
      const p = readStr(pathPtr, n);
      return BigInt(fileMtimes.get(p) || 0);
    },
    // Non-blocking browser fetch() HTTP client
    b2d_http_start: (mPtr, mLen, uPtr, uLen, hPtr, hLen, bPtr, bLen) => {
      const id = nextHttpId++;
      const method = readStr(mPtr, mLen) || 'GET';
      const url = readStr(uPtr, uLen);
      const hdrText = readStr(hPtr, hLen);
      const headers = {};
      for (const line of hdrText.split('\r\n')) {
        const idx = line.indexOf(':');
        if (idx > 0) headers[line.slice(0, idx).trim()] = line.slice(idx + 1).trim();
      }
      const init = { method, headers };
      if (Number(bLen) > 0 && method !== 'GET' && method !== 'HEAD') {
        init.body = u8().slice(bPtr >>> 0, (bPtr >>> 0) + Number(bLen));
      }
      const job = { done: false, cancelled: false, status: 0, body: new Uint8Array(0), err: '' };
      httpJobs.set(id, job);
      fetch(url, init).then(async (res) => {
        job.status = res.status;
        job.body = new Uint8Array(await res.arrayBuffer());
        job.done = true;
        if (job.cancelled) httpJobs.delete(id);
      }).catch((e) => {
        job.err = String(e?.message || e || 'fetch failed');
        job.done = true;
        if (job.cancelled) httpJobs.delete(id);
      });
      return BigInt(id);
    },
    b2d_http_poll: (id, stPtr, blPtr, elPtr) => {
      const job = httpJobs.get(Number(id));
      if (!job || !job.done) return 0;
      i32()[stPtr >>> 2] = job.status;
      const errBytes = new TextEncoder().encode(job.err);
      new BigUint64Array(memory.buffer)[blPtr >>> 3] = BigInt(job.body.length);
      new BigUint64Array(memory.buffer)[elPtr >>> 3] = BigInt(errBytes.length);
      return 1;
    },
    b2d_http_take: (id, bPtr, bCap, ePtr, eCap) => {
      const num = Number(id);
      const job = httpJobs.get(num);
      if (!job) return;
      if (job.body.length && Number(bCap) > 0) {
        const n = Math.min(job.body.length, Number(bCap));
        u8().set(job.body.subarray(0, n), bPtr >>> 0);
      }
      if (job.err.length && Number(eCap) > 0) writeStr(ePtr, eCap, job.err);
      httpJobs.delete(num);
    },
    b2d_http_cancel: (id) => {
      const num = Number(id);
      const job = httpJobs.get(num);
      if (!job) return;
      job.cancelled = true;
      if (job.done) httpJobs.delete(num);
    },
    // WebSocket multiplayer relay bridge (`js_net_*`)
    js_net_open: () => {
      const id = nextNetId++;
      netSockets.set(id, { endpoints: new Map(), rx: [], seq: 1 });
      return BigInt(id);
    },
    js_net_close: (netId) => {
      const st = netSockets.get(Number(netId));
      if (!st) return;
      for (const ep of st.endpoints.values()) { try { ep.ws?.close(); } catch (_) {} }
      netSockets.delete(Number(netId));
    },
    js_net_resolve: (netId, textPtr, len, ipPtr, portPtr) => {
      const st = netSockets.get(Number(netId));
      if (!st) return 0;
      const raw = readStr(textPtr, len).trim();
      if (!raw) return 0;
      let url = raw;
      if (!/^wss?:\/\//i.test(url)) {
        const proto = (location.protocol === 'https:') ? 'wss://' : 'ws://';
        url = proto + url;
      }
      let port = 28710;
      try { const u = new URL(url); if (u.port) port = parseInt(u.port, 10) || 28710; else port = u.protocol === 'wss:' ? 443 : 80; } catch (_) { return 0; }
      for (const ep of st.endpoints.values()) {
        if (ep.url === url) { u32()[ipPtr >>> 2] = ep.ip; u32()[portPtr >>> 2] = ep.port; return 1; }
      }
      const ip = (0xC6130000 | (st.seq++ & 0xFFFF)) >>> 0;
      const ep = { ip, port, url, ws: null, tx: [] };
      const connect = () => {
        try {
          const ws = new WebSocket(url);
          ws.binaryType = 'arraybuffer';
          ws.onopen = () => {
            while (ep.tx.length > 0 && ws.readyState === 1) ws.send(ep.tx.shift());
          };
          ws.onmessage = (ev) => {
            if (ev.data instanceof ArrayBuffer && st.rx.length < 256) {
              st.rx.push({ ip: ep.ip, port: ep.port, data: new Uint8Array(ev.data) });
            }
          };
          ep.ws = ws;
        } catch (_) {}
      };
      connect();
      st.endpoints.set(`${ip}:${port}`, ep);
      u32()[ipPtr >>> 2] = ip;
      u32()[portPtr >>> 2] = port;
      return 1;
    },
    js_net_send: (netId, ip, port, dataPtr, len) => {
      const st = netSockets.get(Number(netId));
      if (!st || !len) return;
      const ep = st.endpoints.get(`${ip >>> 0}:${port >>> 0}`);
      if (!ep || !ep.ws) return;
      const pkt = u8().slice(dataPtr >>> 0, (dataPtr >>> 0) + Number(len));
      if (ep.ws.readyState === 1) ep.ws.send(pkt);
      else if (ep.ws.readyState === 0 && ep.tx.length < 64) ep.tx.push(pkt);
    },
    js_net_recv: (netId, ipPtr, portPtr, toPtr, cap) => {
      const st = netSockets.get(Number(netId));
      if (!st || st.rx.length === 0) return 0;
      const item = st.rx.shift();
      const n = Math.min(item.data.length, Number(cap));
      u8().set(item.data.subarray(0, n), toPtr >>> 0);
      u32()[ipPtr >>> 2] = item.ip;
      u32()[portPtr >>> 2] = item.port;
      return n;
    },
    b2d_key_name: (code, toPtr, cap) => {
      for (const [k, v] of Object.entries(CODE_TO_SDL)) {
        if (v === code) return BigInt(writeStr(toPtr, cap, k.replace(/^Key|^Digit|^Arrow/, '')));
      }
      return 0n;
    },
    b2d_phone: () => (navigator.maxTouchPoints > 0 && window.innerWidth < 900 ? 1 : 0),
    b2d_thumb: () => Math.max(window.devicePixelRatio || 1, 1),
    b2d_safe: (_w, xPtr, yPtr, wPtr, hPtr) => {
      f32()[(xPtr >>> 2)] = 0; f32()[(yPtr >>> 2)] = 0;
      f32()[(wPtr >>> 2)] = canvas.width; f32()[(hPtr >>> 2)] = canvas.height;
    },
    b2d_shake: (_s, ms) => (navigator.vibrate ? (navigator.vibrate(ms), 1) : 0),
    b2d_rumble: (which, low, high, ms) => {
      const p = navigator.getGamepads?.()[which - 1];
      if (p?.vibrationActuator?.playEffect) {
        p.vibrationActuator.playEffect('dual-rumble', { duration: ms, strongMagnitude: low, weakMagnitude: high }).catch(() => {});
        return 1;
      }
      return 0;
    },
    b2d_poll: (evPtr) => {
      if (evQueue.length === 0) return 0;
      const e = evQueue.shift();
      const base = evPtr >>> 2;
      u32()[base + 0] = e.kind;
      u32()[base + 1] = e.code;
      u32()[base + 2] = e.down;
      u32()[base + 3] = e.which;
      f32()[base + 4] = e.x;
      f32()[base + 5] = e.y;
      f32()[base + 6] = e.dx;
      f32()[base + 7] = e.dy;
      if (e.text) {
        const len = writeStr(evPtr + 32, 32, e.text);
        u32()[base + 1] = len;
      }
      return 1;
    },
    SDL_GL_CreateContext: () => {
      gl = canvas.getContext('webgl2', {
        alpha: false, antialias: true, depth: true, stencil: true,
        preserveDrawingBuffer: shotFrame > 0,
        // The right graphics card for the headset, on a computer with two.
        xrCompatible: xr.wants && xr.there,
      });
      if (!gl) return 0n;
      gl.getExtension('EXT_color_buffer_float');
      return 1n;
    },
    SDL_GL_DestroyContext: () => 1,
    SDL_DestroyWindow: () => {},
    SDL_GL_SetSwapInterval: () => 1,
    SDL_GL_SwapWindow,
    SDL_GetWindowSizeInPixels: (_w, xPtr, yPtr) => {
      i32()[(xPtr >>> 2)] = canvas.width;
      i32()[(yPtr >>> 2)] = canvas.height;
      return 1;
    },
    SDL_GetWindowPixelDensity: () => Math.max(window.devicePixelRatio || 1, 1),
    SDL_SetWindowFullscreen: (_w, on) => {
      if (on) canvas.requestFullscreen?.().catch(() => {});
      else if (document.fullscreenElement) document.exitFullscreen?.().catch(() => {});
      return 1;
    },
    SDL_ShowCursor: () => { canvas.style.cursor = 'default'; return 1; },
    SDL_HideCursor: () => { canvas.style.cursor = 'none'; return 1; },
    SDL_SetWindowRelativeMouseMode: (_w, on) => {
      if (on) canvas.requestPointerLock?.();
      else if (document.pointerLockElement) document.exitPointerLock?.();
      return 1;
    },
    SDL_StartTextInput: () => { textInputOn = true; imeInput.focus({ preventScroll: true }); return 1; },
    SDL_StopTextInput: () => { textInputOn = false; canvas.focus(); return 1; },
    SDL_GetTicksNS: () => BigInt(Math.round(performance.now() * 1e6)),
    SDL_DelayPrecise: () => {},

    // WebAudio streams & loops
    b2d_voice: (rate, channels) => {
      if (!ensureAudio()) return 0n;
      const id = nextStreamId++;
      const gain = actx.createGain();
      gain.connect(masterFilter);
      streams.set(id, { rate, channels, gain, vol: 1.0, ratio: 1.0, chunks: [], endTime: 0, src: null, loop: false, paused: false });
      return BigInt(id);
    },
    SDL_PutAudioStreamData: (v, dataPtr, bytes) => {
      const s = streams.get(Number(v));
      if (!s || !actx || bytes <= 0) return 1;
      const count = bytes >> 1;
      const pcm = i16().slice((dataPtr >>> 1), (dataPtr >>> 1) + count);
      const frames = Math.floor(count / s.channels);
      if (frames <= 0) return 1;
      const ab = actx.createBuffer(s.channels, frames, s.rate);
      for (let c = 0; c < s.channels; c++) {
        const ch = ab.getChannelData(c);
        for (let i = 0; i < frames; i++) ch[i] = pcm[i * s.channels + c] / 32768.0;
      }
      const src = actx.createBufferSource();
      src.buffer = ab;
      src.playbackRate.value = s.ratio;
      src.connect(s.gain);
      const now = actx.currentTime;
      const startAt = Math.max(now, s.endTime);
      src.start(startAt);
      s.endTime = startAt + ab.duration / Math.max(s.ratio, 0.01);
      s.src = src;
      return 1;
    },
    SDL_FlushAudioStream: () => 1,
    SDL_ClearAudioStream: (v) => { const s = streams.get(Number(v)); if (s) s.endTime = 0; return 1; },
    SDL_GetAudioStreamAvailable: (v) => {
      const s = streams.get(Number(v));
      if (!s || !actx) return 0;
      const rem = Math.max(0, s.endTime - actx.currentTime);
      return Math.round(rem * s.rate * s.channels * 2);
    },
    SDL_GetAudioStreamQueued: (v) => {
      const s = streams.get(Number(v));
      if (!s || !actx) return 0;
      const rem = Math.max(0, s.endTime - actx.currentTime);
      return Math.round(rem * s.rate * s.channels * 2);
    },
    SDL_SetAudioStreamGain: (v, g) => { const s = streams.get(Number(v)); if (s) { s.vol = g; if (!s.paused) s.gain.gain.value = g; } return 1; },
    SDL_SetAudioStreamFrequencyRatio: (v, r) => {
      const s = streams.get(Number(v));
      if (s) { s.ratio = r; if (s.src) s.src.playbackRate.value = r; }
      return 1;
    },
    SDL_DestroyAudioStream: (v) => {
      const id = Number(v);
      const s = streams.get(id);
      if (s) { try { s.src?.stop(); } catch (_) {} s.gain.disconnect(); streams.delete(id); }
    },
    b2d_hold: (v, on) => {
      const s = streams.get(Number(v));
      if (s) { s.paused = !!on; s.gain.gain.value = s.paused ? 0 : s.vol; }
    },
    b2d_loop_start: (rate, channels, dataPtr, n, left, right) => {
      if (!ensureAudio() || !n) return 0n;
      const id = nextStreamId++;
      const frames = Number(n);
      const ab = soundBuffer(rate, channels, dataPtr, frames);
      const gain = actx.createGain();
      const panner = actx.createStereoPanner ? actx.createStereoPanner() : null;
      const lp = actx.createBiquadFilter();
      lp.type = 'lowpass'; lp.frequency.value = 22000;
      const vol = Math.max(left, right);
      gain.gain.value = vol;
      if (panner) panner.pan.value = vol > 1e-4 ? Math.max(-1, Math.min(1, (right - left) / vol)) : 0;
      const src = actx.createBufferSource();
      src.buffer = ab; src.loop = true;
      src.connect(lp);
      if (panner) { lp.connect(panner); panner.connect(gain); }
      else lp.connect(gain);
      gain.connect(masterFilter);
      src.start();
      streams.set(id, { rate, channels, gain, panner, lp, vol, ratio: 1.0, src, endTime: 1e12, loop: true, paused: false });
      return BigInt(id);
    },
    b2d_loop_side: (v, left, right) => {
      const s = streams.get(Number(v));
      if (!s) return;
      const vol = Math.max(left, right);
      s.vol = vol;
      if (!s.paused) s.gain.gain.value = vol;
      if (s.panner) s.panner.pan.value = vol > 1e-4 ? Math.max(-1, Math.min(1, (right - left) / vol)) : 0;
    },
    b2d_loop_filter: (v, alpha) => {
      const s = streams.get(Number(v));
      if (s?.lp) s.lp.frequency.value = alpha >= 0.99 ? 22000 : Math.max(200, alpha * 16000);
    },
    b2d_loop_end: (v) => {
      const id = Number(v);
      const s = streams.get(id);
      if (s) { try { s.src?.stop(); } catch (_) {} s.gain.disconnect(); streams.delete(id); }
    },
    // Sounds with a direction: the browser has the measurements of a head too.
    b2d_ear_to: (v, x, y, z) => {
      const s = streams.get(Number(v));
      if (!s || !actx) return;
      if (!s.head) {
        // A loop that had a side gets a direction now.
        s.head = headPanner();
        s.lp.disconnect(); s.panner?.disconnect(); s.panner = null;
        s.lp.connect(s.head); s.head.connect(s.gain);
      }
      headWay(s.head, x, y, z);
    },
    b2d_ear_play: (v, rate, channels, dataPtr, n, x, y, z, alpha) => {
      if (!ensureAudio() || !n) return 0n;
      let id = Number(v), s = streams.get(id);
      if (!s) {
        id = nextStreamId++;
        const gain = actx.createGain(), lp = actx.createBiquadFilter(), head = headPanner();
        lp.type = 'lowpass';
        lp.connect(head); head.connect(gain); gain.connect(masterFilter);
        s = { gain, lp, head, panner: null, vol: 1.0, ratio: 1.0, loop: false, paused: false };
        streams.set(id, s);
      }
      if (s.src) { s.src.onended = null; try { s.src.stop(); } catch (_) {} s.src.disconnect(); }
      s.rate = rate; s.channels = channels; s.endTime = 1e12; s.over = false;
      s.lp.frequency.value = alpha >= 0.99 ? 22000 : Math.max(200, alpha * 16000);
      headWay(s.head, x, y, z);
      const src = actx.createBufferSource();
      src.buffer = soundBuffer(rate, channels, dataPtr, Number(n));
      src.playbackRate.value = s.ratio;
      src.connect(s.lp);
      src.onended = () => { s.over = true; };
      src.start();
      s.src = src;
      return BigInt(id);
    },
    b2d_ear_over: (v) => { const s = streams.get(Number(v)); return !s || s.over ? 1 : 0; },
    b2d_audio_filter: (hz) => {
      if (masterFilter) masterFilter.frequency.value = (hz > 0 && hz < 20000) ? hz : 22000;
    },
    b2d_audio_reverb: (on, longS, echo, soft) => {
      if (!ensureAudio() || !reverbNode || !reverbWet) return;
      if (!on || echo <= 0) { reverbWet.gain.value = 0; return; }
      reverbNode.buffer = makeImpulse(actx.sampleRate, longS, soft);
      reverbWet.gain.value = Math.max(0, Math.min(1.5, echo));
    },
    b2d_audio_delay: (on, seconds, feedback, mix) => {
      if (!ensureAudio() || !delayNode || !delayFeedback || !delayWet) return;
      if (!on || seconds <= 0.001 || mix <= 0) { delayWet.gain.value = 0; delayFeedback.gain.value = 0; return; }
      delayNode.delayTime.value = Math.max(0.005, Math.min(2.0, seconds));
      delayFeedback.gain.value = Math.max(0, Math.min(0.92, feedback));
      delayWet.gain.value = Math.max(0, Math.min(1.0, mix));
    },
    b2d_mic_open: (rate) => {
      if (!navigator.mediaDevices?.getUserMedia || !ensureAudio()) return 0n;
      const hz = (rate >= 8000 && rate <= 96000) ? rate : 16000;
      const id = nextMicId++;
      const state = { ring: new Int16Array(Math.max(hz, 16000) * 2), r: 0, w: 0, rate: hz, stream: null, node: null, src: null };
      mics.set(id, state);
      navigator.mediaDevices.getUserMedia({ audio: true }).then((stream) => {
        if (!mics.has(id)) { stream.getTracks().forEach((t) => t.stop()); return; }
        state.stream = stream;
        state.src = actx.createMediaStreamSource(stream);
        const proc = actx.createScriptProcessor(1024, 1, 1);
        const step = actx.sampleRate / state.rate;
        let frac = 0;
        proc.onaudioprocess = (ev) => {
          const inp = ev.inputBuffer.getChannelData(0);
          while (frac < inp.length) {
            const s = Math.max(-1, Math.min(1, inp[frac | 0]));
            state.ring[state.w] = (s * 32767) | 0;
            state.w = (state.w + 1) % state.ring.length;
            if (state.w === state.r) state.r = (state.r + 1) % state.ring.length;
            frac += step;
          }
          frac -= inp.length;
        };
        state.src.connect(proc);
        proc.connect(actx.destination);
        state.node = proc;
      }).catch(() => { mics.delete(id); });
      return BigInt(id);
    },
    b2d_mic_read: (h, toPtr, cap) => {
      const m = mics.get(Number(h));
      if (!m || !cap) return 0n;
      const dst = i16();
      const off = toPtr >>> 1;
      let n = 0;
      const lim = Number(cap);
      while (n < lim && m.r !== m.w) {
        dst[off + n++] = m.ring[m.r];
        m.r = (m.r + 1) % m.ring.length;
      }
      return BigInt(n);
    },
    b2d_mic_close: (h) => {
      const id = Number(h);
      const m = mics.get(id);
      if (!m) return;
      try { m.node?.disconnect(); m.src?.disconnect(); m.stream?.getTracks().forEach((t) => t.stop()); } catch (_) {}
      mics.delete(id);
    },

    // --- The headset ---
    // `?vr=on` shows any game in the headset, and `?vr=off` none.
    b2d_vr_want: () => ({ on: 1, off: 4 })[params.get('vr')] || 0,
    b2d_vr_early: () => { xr.wants = true; },
    b2d_vr_start: () => {
      if (!xr.there) return 0;
      xr.wants = true;
      showVrButton();
      // A game with its own button for this needs no second click.
      if (frameCount > 0 && navigator.userActivation?.isActive) enterVr();
      return 1;
    },
    b2d_vr_stop: () => {
      xr.wants = false;
      showVrButton();
      xr.session?.end().catch(() => {});
      return 1;
    },
    b2d_vr_close: () => { xr.wants = false; showVrButton(); xr.session?.end().catch(() => {}); },
    b2d_vr_turn: typeof WebAssembly.Suspending === 'function' ? new WebAssembly.Suspending(vrTurn) : () => {},
    b2d_vr_mirror: () => {},
    b2d_vr_ready: () => {},
    b2d_vr_rumble: (side, strength, ms) => {
      const pad = xr.hands[side]?.source.gamepad, motor = pad?.hapticActuators?.[0];
      if (motor?.pulse) motor.pulse(strength, ms)?.catch?.(() => {});
      else pad?.vibrationActuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: strength, weakMagnitude: strength }).catch(() => {});
    },
    b2d_vr_joints: (side, ptr, n) => {
      const bones = xr.hands[side]?.bones;
      if (!bones || n < 26) return 0;
      f32().set(bones.flat(), ptr >>> 2);
      return 1;
    },
    b2d_vr_name: (ptr, cap) => BigInt(xr.there ? writeStr(ptr, cap, 'WebXR') : 0),

    // --- WebGL2 API bridge ---
    glEnable: (c) => gl.enable(c),
    glDisable: (c) => gl.disable(c),
    glGetIntegerv: (name, outPtr) => {
      let val = 0;
      if (name === 0x821B) val = 3; // GL_MAJOR_VERSION
      else if (name === 0x821C) val = 1; // GL_MINOR_VERSION
      else {
        const p = gl.getParameter(name);
        val = typeof p === 'number' ? p : 0;
      }
      i32()[(outPtr >>> 2)] = val;
    },
    glGetFloatv: (name, outPtr) => {
      const p = gl.getParameter(name);
      f32()[(outPtr >>> 2)] = typeof p === 'number' ? p : 1.0;
    },
    glGetString: (name) => {
      if (glStringCache.has(name)) return glStringCache.get(name);
      const p = allocCopy(enc.encode(String(gl.getParameter(name) || 'WebGL2') + '\0'));
      glStringCache.set(name, p);
      return p;
    },
    glClear: (m) => gl.clear(m),
    glClearColor: (r, g, b, a) => gl.clearColor(r, g, b, a),
    glColorMask: (r, g, b, a) => gl.colorMask(!!r, !!g, !!b, !!a),
    glClearStencil: (s) => gl.clearStencil(s),
    glStencilMask: (m) => gl.stencilMask(m >>> 0),
    glStencilFunc: (f, r, m) => gl.stencilFunc(f, r, m >>> 0),
    glStencilOp: (a, b, c) => gl.stencilOp(a, b, c),
    glBlendEquation: (m) => gl.blendEquation(m),
    glBlendFunc: (s, d) => gl.blendFunc(s, d),
    glScissor: (x, y, w, h) => gl.scissor(x, y, w, h),
    glViewport: (x, y, w, h) => gl.viewport(x, y, w, h),
    glDepthMask: (on) => gl.depthMask(!!on),
    glDepthFunc: (f) => gl.depthFunc(f),
    glFrontFace: (w) => gl.frontFace(w),
    glPolygonOffset: (f, u) => gl.polygonOffset(f, u),
    glPixelStorei: (p, v) => gl.pixelStorei(p, v),
    glFinish: () => gl.finish(),

    glGenBuffers: (n, outPtr) => { for (let i = 0; i < n; i++) u32()[(outPtr >>> 2) + i] = allocObj(gl.createBuffer()); },
    glDeleteBuffers: (n, ptr) => { for (let i = 0; i < n; i++) { const id = u32()[(ptr >>> 2) + i]; gl.deleteBuffer(getObj(id)); freeObj(id); } },
    glBindBuffer: (t, id) => { if (t === 0x8892) boundArrayBuffer = id; boundBufByTarget.set(t, id); gl.bindBuffer(t, getObj(id)); },
    js_bound_buf: (t) => boundBufByTarget.get(t) || 0,
    glBindBufferBase: (t, idx, id) => gl.bindBufferBase(t, idx, getObj(id)),
    glBindBufferRange: (t, idx, id, off, sz) => gl.bindBufferRange(t, idx, getObj(id), Number(off), Number(sz)),
    glBufferData: (t, sz, dataPtr, usage) => {
      const n = Number(sz);
      const p = Number(dataPtr) >>> 0;
      if (!p) gl.bufferData(t, n, usage);
      else gl.bufferData(t, u8().subarray(p, p + n), usage);
    },
    glBufferSubData: (t, off, sz, dataPtr) => {
      const n = Number(sz);
      const p = Number(dataPtr) >>> 0;
      if (n > 0) gl.bufferSubData(t, Number(off), u8().subarray(p, p + n));
    },

    glGenVertexArrays: (n, outPtr) => { for (let i = 0; i < n; i++) u32()[(outPtr >>> 2) + i] = allocObj(gl.createVertexArray()); },
    glBindVertexArray: (id) => { currentVao = id; gl.bindVertexArray(getObj(id)); },
    glEnableVertexAttribArray: (i) => gl.enableVertexAttribArray(i),
    glVertexAttribFormat: (idx, size, type, norm, relOff) => {
      const st = getVao(currentVao);
      const cur = st.attribs.get(idx) || { binding: idx };
      st.attribs.set(idx, { ...cur, size, type, normalized: !!norm, relOffset: relOff >>> 0, integer: false });
      st.dirty = true;
    },
    glVertexAttribIFormat: (idx, size, type, relOff) => {
      const st = getVao(currentVao);
      const cur = st.attribs.get(idx) || { binding: idx };
      st.attribs.set(idx, { ...cur, size, type, normalized: false, relOffset: relOff >>> 0, integer: true });
      st.dirty = true;
    },
    glVertexAttribBinding: (idx, binding) => {
      const st = getVao(currentVao);
      const cur = st.attribs.get(idx) || { size: 4, type: 0x1406, normalized: false, relOffset: 0, integer: false };
      cur.binding = binding;
      st.attribs.set(idx, cur);
      st.dirty = true;
    },
    glVertexBindingDivisor: (binding, div) => {
      const st = getVao(currentVao);
      const cur = st.bindings.get(binding) || { buf: 0, offset: 0, stride: 0, divisor: 0 };
      cur.divisor = div >>> 0;
      st.bindings.set(binding, cur);
      st.dirty = true;
    },
    glBindVertexBuffer: (binding, buf, off, stride) => {
      const st = getVao(currentVao);
      const cur = st.bindings.get(binding) || { buf: 0, offset: 0, stride: 0, divisor: 0 };
      cur.buf = buf; cur.offset = Number(off); cur.stride = stride;
      st.bindings.set(binding, cur);
      st.dirty = true;
    },
    glDrawArraysInstanced: (mode, first, count, inst) => { flushVao(0); gl.drawArraysInstanced(mode, first, count, inst); },
    glDrawElementsInstanced: (mode, count, type, off, inst) => { flushVao(0); gl.drawElementsInstanced(mode, count, type, Number(off), inst); },
    js_draw_one: (kind, count, off, inst, base) => {
      flushVao(base >>> 0);
      gl.drawElementsInstanced(4, count, kind, Number(off), inst);
      const st = vaoStates.get(currentVao);
      if (st) st.dirty = true;
    },
    glDrawElementsBaseVertex: (mode, count, type, off, base) => {
      flushVao(base);
      gl.drawElements(mode, count, type, Number(off));
      const st = vaoStates.get(currentVao);
      if (st) st.dirty = true;
    },

    glFenceSync: (c, f) => BigInt(allocObj(gl.fenceSync(c, f))),
    glClientWaitSync: (s, f, t) => gl.clientWaitSync(getObj(Number(s)), f, Math.min(Number(t), 0)),
    glDeleteSync: (s) => { const id = Number(s); gl.deleteSync(getObj(id)); freeObj(id); },

    glGenTextures: (n, outPtr) => { for (let i = 0; i < n; i++) u32()[(outPtr >>> 2) + i] = allocObj(gl.createTexture()); },
    glDeleteTextures: (n, ptr) => {
      for (let i = 0; i < n; i++) {
        const id = u32()[(ptr >>> 2) + i];
        for (let u = 0; u < 32; u++) {
          if (wantedTex2D[u] === id) wantedTex2D[u] = 0;
          if (actualTex2D[u] === id) actualTex2D[u] = 0;
        }
        gl.deleteTexture(getObj(id)); freeObj(id);
      }
    },
    glActiveTexture: (u) => { activeTexUnit = u - 0x84C0; gl.activeTexture(u); },
    glBindTexture: (t, id) => {
      if (t === 0x0DE1 && activeTexUnit >= 0 && activeTexUnit < 32) {
        wantedTex2D[activeTexUnit] = id;
        const att = currentFbo ? (fboColorTex.get(currentFbo) || 0) : 0;
        const bindId = (att && id === att && activeTexUnit < 16) ? 0 : id;
        actualTex2D[activeTexUnit] = bindId;
        gl.bindTexture(t, bindId ? getObj(bindId) : null);
        return;
      }
      gl.bindTexture(t, getObj(id));
    },
    glTexStorage2D: (t, lv, form, w, h) => gl.texStorage2D(t, lv, form, w, h),
    glTexStorage3D: (t, lv, form, w, h, d) => gl.texStorage3D(t, lv, form, w, h, d),
    glTexSubImage2D: (t, lv, x, y, w, h, fmt, type, ptr) => {
      const p = Number(ptr) >>> 0;
      const comps = fmt === 0x1903 ? 1 : fmt === 0x8227 ? 2 : fmt === 0x1907 ? 3 : 4;
      const view = type === 0x1406 ? f32().subarray(p >> 2, (p >> 2) + w * h * comps)
        : (type === 0x1403 || type === 0x140B) ? new Uint16Array(memory.buffer, p, w * h * comps)
        : u8().subarray(p, p + w * h * comps);
      gl.texSubImage2D(t, lv, x, y, w, h, fmt, type, view);
    },
    glTexSubImage3D: (t, lv, x, y, z, w, h, d, fmt, type, ptr) => {
      const p = Number(ptr) >>> 0;
      const comps = fmt === 0x8D99 ? 4 : 4;
      const view = type === 0x1405 ? u32().subarray(p >> 2, (p >> 2) + w * h * d * comps)
        : u8().subarray(p, p + w * h * d * comps);
      gl.texSubImage3D(t, lv, x, y, z, w, h, d, fmt, type, view);
    },
    glTexParameteri: (t, p, v) => gl.texParameteri(t, p, v),
    glGenerateMipmap: (t) => gl.generateMipmap(t),

    glGenFramebuffers: (n, outPtr) => { for (let i = 0; i < n; i++) u32()[(outPtr >>> 2) + i] = allocObj(gl.createFramebuffer()); },
    glDeleteFramebuffers: (n, ptr) => {
      for (let i = 0; i < n; i++) {
        const id = u32()[(ptr >>> 2) + i];
        fboColorTex.delete(id);
        if (currentFbo === id) currentFbo = 0;
        gl.deleteFramebuffer(getObj(id)); freeObj(id);
      }
    },
    glBindFramebuffer: (t, id) => {
      if (t === 0x8D40 || t === 0x8CA9) {
        currentFbo = id;
        syncFeedbackTextures();
      }
      gl.bindFramebuffer(t, getObj(id));
    },
    glFramebufferTexture2D: (t, a, tt, id, lv) => {
      if ((t === 0x8D40 || t === 0x8CA9) && a === 0x8CE0 && currentFbo) {
        if (id) fboColorTex.set(currentFbo, id);
        else fboColorTex.delete(currentFbo);
        syncFeedbackTextures();
      }
      gl.framebufferTexture2D(t, a, tt, getObj(id), lv);
    },
    glFramebufferTextureLayer: (t, a, id, lv, lay) => gl.framebufferTextureLayer(t, a, getObj(id), lv, lay),
    glCheckFramebufferStatus: (t) => gl.checkFramebufferStatus(t),
    glGetFramebufferAttachmentParameteriv: (t, a, p, outPtr) => {
      i32()[(outPtr >>> 2)] = (a === 0x1801 && p === 0x8216) ? 24 : 0;
    },
    glInvalidateFramebuffer: (t, n, ptr) => {
      const arr = [];
      for (let i = 0; i < n; i++) arr.push(u32()[(ptr >>> 2) + i]);
      gl.invalidateFramebuffer(t, arr);
    },
    glDrawBuffers: (n, ptr) => {
      const arr = [];
      for (let i = 0; i < n; i++) arr.push(u32()[(ptr >>> 2) + i]);
      gl.drawBuffers(arr);
    },
    glBlitFramebuffer: (a, b, c, d, e, f, g, h, m, filt) => gl.blitFramebuffer(a, b, c, d, e, f, g, h, m, filt),
    glReadPixels: (x, y, w, h, fmt, type, ptr) => {
      const p = Number(ptr) >>> 0;
      gl.readPixels(x, y, w, h, fmt, type, u8().subarray(p, p + w * h * 4));
    },

    glGenRenderbuffers: (n, outPtr) => { for (let i = 0; i < n; i++) u32()[(outPtr >>> 2) + i] = allocObj(gl.createRenderbuffer()); },
    glDeleteRenderbuffers: (n, ptr) => { for (let i = 0; i < n; i++) { const id = u32()[(ptr >>> 2) + i]; gl.deleteRenderbuffer(getObj(id)); freeObj(id); } },
    glBindRenderbuffer: (t, id) => gl.bindRenderbuffer(t, getObj(id)),
    glRenderbufferStorage: (t, form, w, h) => gl.renderbufferStorage(t, form, w, h),
    glRenderbufferStorageMultisample: (t, s, form, w, h) => gl.renderbufferStorageMultisample(t, s, form, w, h),
    glFramebufferRenderbuffer: (t, a, rt, id) => gl.framebufferRenderbuffer(t, a, rt, getObj(id)),

    glCreateShader: (k) => allocObj(gl.createShader(k)),
    glShaderSource: (id, count, strsPtr, lensPtr) => {
      let raw = '';
      for (let i = 0; i < count; i++) {
        const sp = u32()[(strsPtr >>> 2) + i];
        const ln = lensPtr ? i32()[(lensPtr >>> 2) + i] : -1;
        raw += ln >= 0 ? readStr(sp, ln) : readCStr(sp);
      }
      const { code, meta } = translateShader(raw);
      shaderMeta.set(id, meta);
      gl.shaderSource(getObj(id), code);
    },
    glCompileShader: (id) => {
      gl.compileShader(getObj(id));
      if (!gl.getShaderParameter(getObj(id), gl.COMPILE_STATUS)) {
        console.error('b2d WebGL2 shader compile error:', gl.getShaderInfoLog(getObj(id)));
      }
    },
    glGetShaderiv: (id, p, outPtr) => {
      const v = gl.getShaderParameter(getObj(id), p);
      i32()[(outPtr >>> 2)] = v ? 1 : 0;
    },
    glGetShaderInfoLog: (id, cap, lenPtr, outPtr) => {
      const log = gl.getShaderInfoLog(getObj(id)) || '';
      const n = writeStr(outPtr, cap, log);
      if (lenPtr) i32()[(lenPtr >>> 2)] = n;
    },
    glDeleteShader: (id) => { gl.deleteShader(getObj(id)); shaderMeta.delete(id); freeObj(id); },

    glCreateProgram: () => {
      const id = allocObj(gl.createProgram());
      progMeta.set(id, { uniforms: new Map(), ubos: new Map(), samplers: new Map(), locCache: new Map() });
      return id;
    },
    glAttachShader: (pid, sid) => {
      gl.attachShader(getObj(pid), getObj(sid));
      const pm = progMeta.get(pid), sm = shaderMeta.get(sid);
      if (pm && sm) {
        for (const [k, v] of sm.uniforms) pm.uniforms.set(k, v);
        for (const [k, v] of sm.ubos) pm.ubos.set(k, v);
        for (const [k, v] of sm.samplers) pm.samplers.set(k, v);
      }
    },
    glLinkProgram: (pid) => {
      const glProg = getObj(pid);
      gl.linkProgram(glProg);
      if (!gl.getProgramParameter(glProg, gl.LINK_STATUS)) {
        console.error('b2d WebGL2 link error:', gl.getProgramInfoLog(glProg));
        return;
      }
      const pm = progMeta.get(pid);
      if (!pm) return;
      pm.locCache.clear();
      // Wire UBO bindings & sampler texture units from stripped GLES 3.1 layout(binding=N).
      for (const [name, bind] of pm.ubos) {
        const idx = gl.getUniformBlockIndex(glProg, name);
        if (idx !== 0xFFFFFFFF) gl.uniformBlockBinding(glProg, idx, bind);
      }
      withProgram(pid, () => {
        for (const [name, info] of pm.samplers) {
          const loc = gl.getUniformLocation(glProg, name);
          if (!loc) continue;
          if (info.count === 1) gl.uniform1i(loc, info.base);
          else {
            const arr = new Int32Array(info.count);
            for (let i = 0; i < info.count; i++) arr[i] = info.base + i;
            gl.uniform1iv(loc, arr);
          }
        }
      });
    },
    glGetProgramiv: (id, p, outPtr) => {
      const v = gl.getProgramParameter(getObj(id), p);
      i32()[(outPtr >>> 2)] = v ? 1 : 0;
    },
    glGetProgramInfoLog: (id, cap, lenPtr, outPtr) => {
      const log = gl.getProgramInfoLog(getObj(id)) || '';
      const n = writeStr(outPtr, cap, log);
      if (lenPtr) i32()[(lenPtr >>> 2)] = n;
    },
    glDeleteProgram: (id) => { gl.deleteProgram(getObj(id)); progMeta.delete(id); freeObj(id); },
    glUseProgram: (id) => { currentProgram = id; gl.useProgram(getObj(id)); },
    glProgramUniform1i: (pid, loc, v) => withProgram(pid, () => { const u = resolveUniformLoc(pid, loc); if (u) gl.uniform1i(u, v); }),
    glProgramUniform4f: (pid, loc, x, y, z, w) => withProgram(pid, () => { const u = resolveUniformLoc(pid, loc); if (u) gl.uniform4f(u, x, y, z, w); }),
    glProgramUniform4ui: (pid, loc, x, y, z, w) => withProgram(pid, () => { const u = resolveUniformLoc(pid, loc); if (u) gl.uniform4ui(u, x >>> 0, y >>> 0, z >>> 0, w >>> 0); }),
    glProgramUniform4fv: (pid, loc, n, ptr) => withProgram(pid, () => {
      const u = resolveUniformLoc(pid, loc);
      if (u) gl.uniform4fv(u, f32().subarray((ptr >>> 2), (ptr >>> 2) + n * 4));
    }),
  };

  // --- Instantiate & launch game.wasm (JSPI with Asyncify fallback for browsers without JSPI) ---
  await lookForHeadset();
  navigator.xr?.addEventListener?.('devicechange', lookForHeadset);
  const hasJspi = typeof WebAssembly.Suspending === 'function' && typeof WebAssembly.promising === 'function';

  if (hasJspi) {
    const wasmBytes = await (await fetch(wasmUrl)).arrayBuffer();
    const { instance } = await WebAssembly.instantiate(wasmBytes, { env });
    exports = instance.exports;
    memory = exports.memory;
    if (typeof exports.__wasm_call_ctors === 'function') exports.__wasm_call_ctors();
    const hud = document.getElementById('b2d-loading');
    if (hud) hud.remove();
    const runMain = WebAssembly.promising(exports.main);
    await runMain();
  } else {
    // Non-JSPI browser fallback: try loading Asyncify-instrumented `game.async.wasm` built via `tools/web.py --compat`.
    const asyncUrl = wasmUrl.replace(/\.wasm$/, '.async.wasm');
    const resp = await fetch(asyncUrl).catch(() => null);
    if (!resp || !resp.ok) {
      throw new Error('This browser lacks WebAssembly JSPI and no Asyncify fallback (game.async.wasm) was bundled. Rebuild with `python3 tools/web.py --compat` or use Chrome 137+, Edge 137+, or Firefox 139+.');
    }
    let asyncState = 0; // 0 = normal, 1 = unwinding, 2 = rewinding
    let asyncBufPtr = 0;
    const asyncEnv = {
      ...env,
      SDL_GL_SwapWindow: () => {
        if (asyncState === 2) {
          exports.asyncify_stop_rewind();
          asyncState = 0;
          pollGamepads();
          return 1;
        }
        frameCount++;
        if (shotFrame > 0 && frameCount === shotFrame) {
          window.__B2D_SHOT = canvas.toDataURL('image/png');
          window.__B2D_DONE = true;
          pushEv(1);
        }
        asyncState = 1;
        exports.asyncify_start_unwind(asyncBufPtr);
        return 1;
      },
    };
    const wasmBytes = await resp.arrayBuffer();
    const { instance } = await WebAssembly.instantiate(wasmBytes, { env: asyncEnv });
    exports = instance.exports;
    memory = exports.memory;
    if (typeof exports.__wasm_call_ctors === 'function') exports.__wasm_call_ctors();
    asyncBufPtr = exports.malloc(65536) >>> 0;
    if (!asyncBufPtr) throw new Error('Out of memory allocating Asyncify stack buffer');
    u32()[asyncBufPtr >>> 2] = asyncBufPtr + 8;
    u32()[(asyncBufPtr + 4) >>> 2] = asyncBufPtr + 65536;
    const hud = document.getElementById('b2d-loading');
    if (hud) hud.remove();

    await new Promise((resolve, reject) => {
      const pump = () => {
        try {
          if (asyncState === 2) exports.asyncify_start_rewind(asyncBufPtr);
          exports.main();
          if (asyncState === 1) {
            exports.asyncify_stop_unwind();
            asyncState = 2;
            requestAnimationFrame(pump);
          } else {
            resolve();
          }
        } catch (err) {
          reject(err);
        }
      };
      pump();
    });
  }
}
