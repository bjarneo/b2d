// Up to a million dots in one draw. Each dot finds its own place on a spiral, so the page sends no data.
import { moving, onMotion, watch } from './motion';

const root = document.querySelector<HTMLElement>('[data-speed]')!;
const canvas = root.querySelector<HTMLCanvasElement>('[data-dots]')!;
const many = root.querySelector<HTMLInputElement>('[data-many]')!;
const put = (q: string, text: string) => (root.querySelector(q)!.textContent = text);

const NS = 5; // g.image, measured
const FRAME = 1000 / 60;
let count = 100000;
let shown = 100000;

function read() {
  count = Math.round(10 ** Number(many.value));
  const places = 10 ** Math.max(0, Math.floor(Math.log10(count)) - 1);
  count = Math.round(count / places) * places;
  const ms = (count * NS) / 1e6;
  const share = (ms / FRAME) * 100;
  put('[data-count]', count.toLocaleString('en-US'));
  put('[data-ms]', ms < 0.1 ? ms.toFixed(3) : ms < 1 ? String(Number(ms.toFixed(2))) : ms.toFixed(1));
  put('[data-share]', share < 1 ? share.toFixed(share < 0.1 ? 2 : 1) : share.toFixed(0));
  root.querySelector<HTMLElement>('[data-part]')!.style.width = `${share}%`;
  many.setAttribute('aria-valuetext', `${count.toLocaleString('en-US')} images, ${ms} milliseconds`);
  run();
}

const gl = canvas.getContext('webgl2', { alpha: false, antialias: false, powerPreference: 'high-performance' });
const VERTEX = `#version 300 es
precision highp float;
uniform vec2 size, eye, touch;
uniform float time, count, radius, push, dot_size;
out vec3 tint;
const vec3 inks[6] = vec3[6](vec3(1.0,.231,.306), vec3(1.0,.788,.231), vec3(1.0), vec3(.247,.89,.784), vec3(.616,.545,1.0), vec3(1.0,.48,.9));
void main() {
  float i = float(gl_VertexID);
  float k = sqrt((i + .5) / count);
  // The golden angle in whole numbers, so that a million dots stay exact.
  // A slow breath away from it makes the arms.
  float part = float(uint(gl_VertexID) * 1640531527u) / 4294967296.;
  float breath = sin(time * .07) * 32. * i / max(count, 1.);
  float a = part * 6.283185307179586 + breath - time * (.05 + .1 * (1. - k));
  float wave = sin(k * 16. - time * 1.1) * .5 + .5;
  float r = k * radius * (1. + .035 * sin(a * 3. + time * .6) + .02 * wave);
  vec2 p = eye + vec2(cos(a), sin(a)) * r;
  vec2 to = p - touch;
  float far = length(to);
  p += to / max(far, 1.) * push * 95. * exp(-far * far / 22000.);
  gl_Position = vec4(p / size * 2. - 1., 0., 1.);
  gl_Position.y = -gl_Position.y;
  gl_PointSize = dot_size * (.75 + .75 * wave);
  float band = k * 7. - time * .12;
  int n = int(mod(floor(band), 6.));
  tint = inks[n] * (.42 + .58 * wave);
}`;
const PIXEL = `#version 300 es
precision mediump float;
in vec3 tint;
out vec4 color;
void main() {
  if (dot(gl_PointCoord - .5, gl_PointCoord - .5) > .25) discard;
  color = vec4(tint, 1.);
}`;

let u: Record<string, WebGLUniformLocation | null> = {};
if (gl) {
  const make = (type: number, text: string) => {
    const s = gl.createShader(type)!;
    gl.shaderSource(s, text);
    gl.compileShader(s);
    return s;
  };
  const program = gl.createProgram()!;
  gl.attachShader(program, make(gl.VERTEX_SHADER, VERTEX));
  gl.attachShader(program, make(gl.FRAGMENT_SHADER, PIXEL));
  gl.linkProgram(program);
  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) console.warn(gl.getProgramInfoLog(program));
  gl.useProgram(program);
  gl.bindVertexArray(gl.createVertexArray());
  for (const name of ['size', 'eye', 'touch', 'time', 'count', 'radius', 'push', 'dot_size']) u[name] = gl.getUniformLocation(program, name);
}

let seen = false;
let on = false;
let time = 8;
let last = 0;
let touch = { x: -9999, y: -9999 };
let push = 0;
let wants = 0;

function frame(t: number) {
  const dt = Math.min(0.05, (t - last) / 1000);
  last = t;
  if (moving()) {
    time += dt;
    shown += (count - shown) * (1 - Math.exp(-dt * 7));
    push += (wants - push) * (1 - Math.exp(-dt * 6));
  } else {
    shown = count;
    push = 0;
  }
  const scale = Math.min(devicePixelRatio, 2);
  const [w, h] = [canvas.clientWidth, canvas.clientHeight];
  if (canvas.width !== Math.round(w * scale) || canvas.height !== Math.round(h * scale)) {
    canvas.width = Math.round(w * scale);
    canvas.height = Math.round(h * scale);
  }
  const wide = w >= 1024;
  const grow = Math.min(1.12, 0.72 + 0.28 * (shown / 100000) ** 0.3);
  const radius = (wide ? Math.min(w * 0.4, h * 0.62) : Math.min(w * 0.62, h * 0.5)) * grow;
  const area = (Math.PI * radius * radius) / shown;
  gl!.viewport(0, 0, canvas.width, canvas.height);
  gl!.clearColor(0.055, 0.051, 0.071, 1);
  gl!.clear(gl!.COLOR_BUFFER_BIT);
  gl!.uniform2f(u.size, w, h);
  gl!.uniform2f(u.eye, wide ? w * 0.78 : w * 0.5, wide ? h * 0.42 : h * 0.47);
  gl!.uniform2f(u.touch, touch.x, touch.y);
  gl!.uniform1f(u.time, time);
  gl!.uniform1f(u.count, shown);
  gl!.uniform1f(u.radius, radius);
  gl!.uniform1f(u.push, push);
  gl!.uniform1f(u.dot_size, Math.max(1, Math.min(26, Math.sqrt(area) * 0.62) * scale));
  gl!.drawArrays(gl!.POINTS, 0, Math.round(shown));
  on = seen && moving() && !document.hidden;
  if (on) requestAnimationFrame(frame);
}
function run() {
  if (!gl || on || !seen) return;
  on = true;
  last = performance.now();
  requestAnimationFrame(frame);
}

root.addEventListener('pointermove', (e) => {
  const r = canvas.getBoundingClientRect();
  touch = { x: e.clientX - r.left, y: e.clientY - r.top };
  wants = 1;
});
root.addEventListener('pointerleave', () => (wants = 0));
many.addEventListener('input', read);
watch(canvas, (s) => ((seen = s), run()));
onMotion(run);
document.addEventListener('visibilitychange', run);
read();
