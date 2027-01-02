#!/usr/bin/env python3
"""Build a b2d game for the web (WebAssembly + WebGL2 + WebAudio).

    python3 tools/web.py hello.main --files art -o dist/

Run it in the folder of the game (or the b2d workspace). Needs `blood`, `clang`, and `wasm-ld`.
Produces `index.html`, `b2d.js`, `game.wasm`, and (when `--files` is given) `assets.pack`.
"""
import argparse, hashlib, html, http.server, os, shutil, socketserver, struct, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WEB_DIR = ROOT / 'native' / 'web'
CACHE = Path(os.environ.get('XDG_CACHE_HOME') or Path.home() / '.cache') / 'b2d' / 'web'
# Platform-specific native C files replaced by `native/web/shim.c` on wasm32.
SKIP_C = {'shim.c', 'files.c', 'android.c', 'net.c', 'http.c', 'play.c', 'share.c', 'xr.c'}


def stop(why):
    sys.exit(f'web.py: {why}')


def run(*cmd, **kw):
    r = subprocess.run([str(c) for c in cmd], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **kw)
    if r.returncode:
        print(r.stdout[-6000:], file=sys.stderr)
        stop(f'{Path(str(cmd[0])).name} failed')
    return r.stdout


def web_runtime():
    """Compile `native/web/libc.c` and `native/web/shim.c` to wasm32 objects, cached by content hash."""
    sources = [WEB_DIR / 'libc.c', WEB_DIR / 'shim.c', WEB_DIR.parent / 'crypto.h']
    headers = sorted((WEB_DIR / 'include').rglob('*.h'))
    h = hashlib.sha256()
    for f in sources + headers:
        h.update(f.read_bytes())
    tag = h.hexdigest()[:12]
    out = CACHE / f'rt-{tag}'
    if (out / 'libweblibc.a').exists() and (out / 'shim.o').exists() and (out / 'empty.c').exists():
        return out
    out.mkdir(parents=True, exist_ok=True)
    flags = [
        'clang', '--target=wasm32-unknown-unknown', '-O3', '-msimd128', '-mbulk-memory',
        '-ffunction-sections', '-fdata-sections', '-fno-builtin', '-w',
        f'-I{WEB_DIR / "include"}',
    ]
    run(*flags, '-c', WEB_DIR / 'libc.c', '-o', out / 'libc.o')
    ar = shutil.which('llvm-ar') or shutil.which('ar') or stop('no `llvm-ar` or `ar` found in PATH')
    run(ar, 'rcs', out / 'libweblibc.a', out / 'libc.o')
    run(*flags, '-c', WEB_DIR / 'shim.c', '-o', out / 'shim.o')
    empty_c = out / 'empty.c'
    empty_c.write_text('/* replaced by native/web/shim.c */\n')
    run(*flags, '-c', empty_c, '-o', out / 'empty.o')
    return out


def make_wrappers(rt, tmp):
    """Create BLOOD_CC and BLOOD_WASM_LD wrapper scripts that redirect platform C sources and link wasm32 cleanly."""
    inc = str(WEB_DIR / 'include')
    cc_path = tmp / 'web-cc.py'
    ld_path = tmp / 'web-ld.py'
    cc_path.write_text(f'''#!/usr/bin/env python3
import os, shutil, subprocess, sys
args = sys.argv[1:]
if any(a in ('--version', '-v') for a in args):
    sys.exit(subprocess.call(['clang', *args]))
src = next((a for a in args if a.endswith(('.c', '.ll', '.s', '.S'))), '')
if src.endswith('.c'):
    base = os.path.basename(src)
    clean = [a for a in args if not a.startswith(('-I/usr/include', '-DB2_SIMD_WIDTH='))]
    if base in {sorted(SKIP_C)!r}:
        clean = [{str(rt / "empty.c")!r} if a == src else a for a in clean]
    cmd = ['clang', '--target=wasm32-unknown-unknown', '-DB2_SIMD_WIDTH=4', '-msimd128', '-mbulk-memory', '-fno-builtin', '-w', '-I{inc}', *clean]
    sys.exit(subprocess.call(cmd))
sys.exit(subprocess.call(['clang', *args]))
''')
    ld_path.write_text(f'''#!/usr/bin/env python3
import subprocess, sys
args = []
skip = False
for a in sys.argv[1:]:
    if skip: skip = False; continue
    if a.startswith(('-l', '-L')): continue
    if a in ('--entry', '-e'): skip = True; continue
    args.append(a)
cmd = [
    'wasm-ld', '--no-entry', '--allow-undefined', '--export-memory',
    '--export=main', '--export=malloc', '--export=free', '--export=blood_alloc', '--export=blood_free', '--export=__wasm_call_ctors',
    '-z', 'stack-size=2097152', '--gc-sections',
    *args, {str(rt / "shim.o")!r}, {str(rt / "libweblibc.a")!r},
]
sys.exit(subprocess.call(cmd))
''')
    cc_path.chmod(0o755)
    ld_path.chmod(0o755)
    return cc_path, ld_path


def pack_assets(paths, out_file):
    entries = []
    for p in paths:
        if p.is_absolute() or '..' in p.parts:
            stop(f'{p}: name asset paths relative to the project folder, such as `art`')
        if p.is_dir():
            for f in sorted(p.rglob('*')):
                if f.is_file():
                    entries.append((f.as_posix(), f.read_bytes()))
        elif p.is_file():
            entries.append((p.as_posix(), p.read_bytes()))
        else:
            stop(f'there is no {p}')
    buf = bytearray(b'B2DW')
    buf += struct.pack('<I', len(entries))
    for name, data in entries:
        nb = name.encode('utf-8')
        buf += struct.pack('<I', len(nb)) + nb + struct.pack('<I', len(data)) + data
    out_file.write_bytes(buf)


def index_html(title):
    safe = html.escape(title)
    return f'''<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no" />
  <title>{safe} — b2d</title>
  <style>
    html, body {{ margin: 0; padding: 0; width: 100%; height: 100%; overflow: hidden; background: #0e0d12; color: #f4f2ee; font: 600 14px/1.4 system-ui, -apple-system, sans-serif; }}
    canvas {{ display: block; width: 100vw; height: 100vh; touch-action: none; outline: none; }}
    #b2d-loading, #b2d-err {{ position: fixed; inset: 0; display: grid; place-items: center; text-align: center; padding: 24px; background: #0e0d12; }}
    #b2d-err {{ display: none; }}
    #b2d-err p {{ max-width: 44ch; margin: 12px auto 0; color: #b7b4c2; font-weight: 500; }}
    #b2d-err a {{ display: inline-block; margin-top: 18px; padding: 10px 18px; background: #ff4238; color: #0e0d12; text-decoration: none; font-weight: 700; }}
    #b2d-bar {{ position: fixed; top: 10px; right: 10px; z-index: 20; display: flex; gap: 6px; opacity: 0.35; transition: opacity 0.2s; }}
    #b2d-bar:hover, #b2d-bar:focus-within {{ opacity: 1; }}
    #b2d-bar a, #b2d-bar button {{ appearance: none; border: 1px solid rgba(255,255,255,0.18); background: rgba(14,13,18,0.82); color: #f4f2ee; padding: 6px 11px; font: 600 12px/1 system-ui, sans-serif; text-decoration: none; cursor: pointer; }}
    #b2d-bar a:hover, #b2d-bar button:hover {{ background: #f4f2ee; color: #0e0d12; }}
  </style>
</head>
<body>
  <canvas id="b2d" tabindex="0"></canvas>
  <div id="b2d-loading">Loading {safe}…</div>
  <div id="b2d-err"><div><strong>Could not start {safe} in this browser</strong><p id="b2d-err-msg"></p><a href="../../games/">Back to games</a></div></div>
  <div id="b2d-bar">
    <a href="../../games/">All games</a>
    <button type="button" id="b2d-fs">Fullscreen</button>
  </div>
  <script type="module">
    import {{ startB2D }} from './b2d.js';
    const canvas = document.getElementById('b2d');
    const bar = document.getElementById('b2d-bar');
    if (new URLSearchParams(location.search).has('shot')) bar.remove();
    if (!location.pathname.includes('/play/')) bar?.querySelector('a')?.remove();
    document.getElementById('b2d-fs')?.addEventListener('click', () => {{
      if (document.fullscreenElement) document.exitFullscreen?.();
      else canvas.requestFullscreen?.().catch(() => {{}});
      canvas.focus();
    }});
    canvas.focus();
    startB2D(canvas, 'game.wasm', 'assets.pack').catch((err) => {{
      console.error('b2d web error:', err);
      window.__B2D_ERR = String(err);
      document.getElementById('b2d-loading')?.remove();
      const box = document.getElementById('b2d-err');
      const msg = document.getElementById('b2d-err-msg');
      if (msg) msg.textContent = String(err?.message || err);
      if (box) box.style.display = 'grid';
    }});
  </script>
</body>
</html>
'''


def main():
    p = argparse.ArgumentParser(description='Build a b2d game for the browser (WebAssembly + WebGL2).')
    p.add_argument('entry', help='what you give to `blood build`, such as hello.main')
    p.add_argument('-o', dest='out', type=Path, default=Path('dist'), help='output folder (default: dist/)')
    p.add_argument('--files', type=Path, action='append', default=[], metavar='FOLDER', help='asset folder or file to pack')
    p.add_argument('--incremental', action='store_true', help='write assets.manifest.json and loose files for incremental background download')
    p.add_argument('--compat', action='store_true', help='also emit game.async.wasm via wasm-opt --asyncify for browsers without WebAssembly JSPI')
    p.add_argument('--title', help='HTML page title')
    p.add_argument('--dev', action='store_true', help='faster dev build instead of --opt 3 --lto full')
    p.add_argument('--serve', action='store_true', help='start a local HTTP server after building')
    p.add_argument('--port', type=int, default=8080, help='port for --serve (default: 8080)')
    a = p.parse_args()

    for tool in ('blood', 'clang', 'wasm-ld'):
        if not shutil.which(tool):
            stop(f'no `{tool}` found in PATH')

    short = a.entry.split('.')[0]
    title = a.title or short.replace('_', ' ').capitalize()
    rt = web_runtime()
    a.out.mkdir(parents=True, exist_ok=True)
    wasm_out = a.out / 'game.wasm'

    with tempfile.TemporaryDirectory(prefix='b2d-web-') as tmp:
        cc, ld = make_wrappers(rt, Path(tmp))
        env = {**os.environ, 'BLOOD_CC': str(cc), 'BLOOD_WASM_LD': str(ld)}
        opt_flags = ['--dev'] if a.dev else ['--release']
        cmd = ['blood', 'build', a.entry, '--target', 'wasm32-unknown', *opt_flags, '-o', str(wasm_out)]
        if subprocess.run(cmd, env=env).returncode:
            stop('the game did not build for wasm32')

    shutil.copy(ROOT / 'tools' / 'web' / 'b2d.js', a.out / 'b2d.js')
    (a.out / 'index.html').write_text(index_html(title))
    if a.compat:
        wasm_opt = shutil.which('wasm-opt')
        if wasm_opt:
            run(wasm_opt, '--asyncify', '--pass-arg=asyncify-imports@env.SDL_GL_SwapWindow', '-O2', wasm_out, '-o', a.out / 'game.async.wasm')
            print(f'{a.out}/game.async.wasm: {(a.out / "game.async.wasm").stat().st_size / 1e6:.2f} MB (non-JSPI fallback)')
        else:
            print('web.py: warning: --compat requested but `wasm-opt` (Binaryen) was not found in PATH', file=sys.stderr)
    if a.files:
        if a.incremental:
            import json as _json
            manifest_files = []
            assets_root = a.out / 'assets'
            if assets_root.exists():
                shutil.rmtree(assets_root)
            for p_in in a.files:
                if p_in.is_absolute() or '..' in p_in.parts:
                    stop(f'{p_in}: name asset paths relative to the project folder')
                if not p_in.exists():
                    stop(f'there is no {p_in}')
                files_list = sorted(p_in.rglob('*')) if p_in.is_dir() else [p_in]
                for f in files_list:
                    if not f.is_file():
                        continue
                    rel = f.as_posix()
                    dst = assets_root / rel
                    dst.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(f, dst)
                    manifest_files.append({'path': rel, 'url': f'assets/{rel}', 'size': f.stat().st_size})
            (a.out / 'assets.manifest.json').write_text(_json.dumps({'version': 1, 'files': manifest_files}, indent=2))
            if (a.out / 'assets.pack').exists():
                (a.out / 'assets.pack').unlink()
        else:
            pack_assets(a.files, a.out / 'assets.pack')
            if (a.out / 'assets.manifest.json').exists():
                (a.out / 'assets.manifest.json').unlink()
            if (a.out / 'assets').is_dir():
                shutil.rmtree(a.out / 'assets')
    else:
        for stale in ('assets.pack', 'assets.manifest.json'):
            if (a.out / stale).exists():
                (a.out / stale).unlink()
        if (a.out / 'assets').is_dir():
            shutil.rmtree(a.out / 'assets')

    print(f'{a.out}/game.wasm: {wasm_out.stat().st_size / 1e6:.2f} MB')
    if a.serve:
        os.chdir(a.out)
        with socketserver.TCPServer(('127.0.0.1', a.port), http.server.SimpleHTTPRequestHandler) as srv:
            print(f'serving http://127.0.0.1:{a.port}/')
            try:
                srv.serve_forever()
            except KeyboardInterrupt:
                pass


if __name__ == '__main__':
    main()
