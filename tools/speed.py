#!/usr/bin/env python3
"""Compare the speed of two versions of b2d.

    python3 tools/speed.py OLD NEW [45|es|engine]

OLD and NEW are names of commits or branches. The benchmark of the working copy measures both.
Pass `45` or `es` to compare 3D scenes on OpenGL 4.5 or ES 3.1, or `engine` to compare CPU subsystems.
The two programs run by turns, and the best of three runs counts. Close other programs first.
"""
import os, re, shutil, subprocess, sys, tempfile

SCENE_LINE = re.compile(r'(.*): ([\d.]+) us, a frame in ([\d.]+) us, (\d+) triangles in (\d+) draws')
ENGINE_LINE = re.compile(r'^([a-z0-9_.]+): ([\d.]+) (ns|us)')
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def build(name, folder, target):
    """Put this version into a folder of its own and build the benchmark there."""
    os.mkdir(folder)
    files = subprocess.run(['git', '-C', root, 'archive', name], check=True, capture_output=True).stdout
    subprocess.run(['tar', '-x', '-C', folder], input=files, check=True)
    src = 'bench/src/engine.blood' if target == 'engine' else 'bench/src/scene.blood'
    for f in (src, 'bench/package.blood'):
        shutil.copy(f'{root}/{f}', f'{folder}/{f}')
    entry = 'bench.engine.main' if target == 'engine' else 'bench.scene.main'
    subprocess.run(['blood', 'build', entry, '--opt', '3', '--lto', 'full', '-o', f'{folder}/bench.bin'], cwd=folder, check=True)
    return f'{folder}/bench.bin'


def main():
    if len(sys.argv) < 3: sys.exit(__doc__)
    mode = sys.argv[3] if len(sys.argv) > 3 else ''
    env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy')
    if mode in ('45', 'es'): env['B2D_GL'] = mode
    target = 'engine' if mode == 'engine' else 'scene'
    with tempfile.TemporaryDirectory() as tmp:
        programs = [build(sys.argv[1], f'{tmp}/old', target), build(sys.argv[2], f'{tmp}/new', target)]
        best = [{}, {}]
        for _ in range(3):
            for i, p in enumerate(programs):
                # The benchmark loads a figure from the examples of the working copy.
                out = subprocess.run([p], cwd=root, env=env, capture_output=True, text=True, check=True).stdout
                if target == 'engine':
                    for m in map(ENGINE_LINE.match, out.splitlines()):
                        if not m: continue
                        now = (float(m[2]), m[3])
                        was = best[i].get(m[1], now)
                        best[i][m[1]] = (min(was[0], now[0]), now[1])
                else:
                    for m in map(SCENE_LINE.match, out.splitlines()):
                        if not m: continue
                        now = (float(m[2]), float(m[3]), int(m[5]))
                        was = best[i].get(m[1], now)
                        best[i][m[1]] = (min(was[0], now[0]), min(was[1], now[1]), now[2])
    if target == 'engine':
        print(f'{"benchmark":30}{"old":>12}{"new":>12}{"speedup":>10}')
        for k, (b, unit) in best[1].items():
            a = best[0].get(k)
            if a and b > 0:
                print(f'{k:30}{a[0]:>9.2f} {unit}{b:>9.2f} {unit}{a[0] / b:>9.2f}x')
    else:
        print(f'{"microseconds":34}{"processor":>24}{"whole frame":>28}{"draws":>16}')
        for k, b in best[1].items():
            a = best[0].get(k)
            if a: print(f'{k:34}{a[0]:>9}{b[0]:>8}{a[0] / b[0]:>6.1f}x{a[1]:>12}{b[1]:>9}{a[1] / b[1]:>6.1f}x{a[2]:>9}{b[2]:>7}')


main()
