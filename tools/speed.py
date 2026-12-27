#!/usr/bin/env python3
"""Compare the speed of 3D scenes in two versions of b2d.

    python3 tools/speed.py OLD NEW [45|es]

OLD and NEW are names of commits or branches. The benchmark of the working copy measures both.
The two programs run by turns, and the best of three runs counts. Close other programs first.
"""
import os, re, shutil, subprocess, sys, tempfile

LINE = re.compile(r'(.*): ([\d.]+) us, a frame in ([\d.]+) us, (\d+) triangles in (\d+) draws')
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def build(name, folder):
    """Put this version into a folder of its own and build the benchmark there."""
    os.mkdir(folder)
    files = subprocess.run(['git', '-C', root, 'archive', name], check=True, capture_output=True).stdout
    subprocess.run(['tar', '-x', '-C', folder], input=files, check=True)
    for f in ('bench/src/scene.blood', 'bench/package.blood'):
        shutil.copy(f'{root}/{f}', f'{folder}/{f}')
    subprocess.run(['blood', 'build', 'bench.scene.main', '--opt', '3', '--lto', 'full', '-o', f'{folder}/scene'], cwd=folder, check=True)
    return f'{folder}/scene'


def main():
    if len(sys.argv) < 3: sys.exit(__doc__)
    env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy')
    if len(sys.argv) > 3: env['B2D_GL'] = sys.argv[3]
    with tempfile.TemporaryDirectory() as tmp:
        programs = [build(sys.argv[1], f'{tmp}/old'), build(sys.argv[2], f'{tmp}/new')]
        best = [{}, {}]
        for _ in range(3):
            for i, p in enumerate(programs):
                # The benchmark loads a figure from the examples of the working copy.
                out = subprocess.run([p], cwd=root, env=env, capture_output=True, text=True, check=True).stdout
                for m in map(LINE.match, out.splitlines()):
                    if not m: continue
                    now = (float(m[2]), float(m[3]), int(m[5]))
                    was = best[i].get(m[1], now)
                    best[i][m[1]] = (min(was[0], now[0]), min(was[1], now[1]), now[2])
    print(f'{"microseconds":34}{"processor":>24}{"whole frame":>28}{"draws":>16}')
    for k, b in best[1].items():
        a = best[0].get(k)
        if a: print(f'{k:34}{a[0]:>9}{b[0]:>8}{a[0] / b[0]:>6.1f}x{a[1]:>12}{b[1]:>9}{a[1] / b[1]:>6.1f}x{a[2]:>9}{b[2]:>7}')


main()
