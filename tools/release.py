#!/usr/bin/env python3
"""Build, test, and verify b2d release artifacts across supported platforms.

    python3 tools/release.py verify
    python3 tools/release.py package hello.main --out dist/release/
"""
import argparse
import hashlib
import os
import platform
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def run(cmd, env=None, cwd=None):
    print('+', ' '.join(str(c) for c in cmd))
    r = subprocess.run([str(c) for c in cmd], cwd=cwd or ROOT, env=env)
    if r.returncode != 0:
        sys.exit(r.returncode)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(65536), b''):
            h.update(chunk)
    return h.hexdigest()


def cmd_verify(args):
    env = {**os.environ, 'SDL_VIDEO_DRIVER': 'offscreen', 'SDL_AUDIO_DRIVER': 'dummy', 'B2D_NET': 'here'}
    run(['python3', 'tools/check_c.py'], env=env)
    run(['python3', 'tests/android_manifest.py'], env=env)
    run(['python3', 'tools/api.py'], env=env)
    if args.strict_git:
        run(['git', 'diff', '--exit-code', 'docs/api.md'], env=env)
    run(['blood', 'test', 'b2d'], env=env)
    if not args.quick:
        run(['sh', 'tests/run.sh'], env=env)
        run(['python3', 'tools/check_docs.py'], env=env)
    with tempfile.TemporaryDirectory(prefix='b2d-rel-web-') as tmp:
        run(['python3', 'tools/web.py', 'hello.main', '--dev', '-o', tmp], env=env)
        if shutil.which('node') and (shutil.which('chromium') or shutil.which('google-chrome') or os.environ.get('CHROME')):
            run(['node', 'tests/web/browser.mjs', tmp], env=env)
    print('release verification passed')


def cmd_package(args):
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    short = args.entry.split('.')[0]
    arch = platform.machine() or 'unknown'
    caller_cwd = Path.cwd()
    checksums = []

    # 1. Portable Linux bundle.
    linux_tar = out / f'{short}-linux-{arch}.tar.gz'
    cmd = ['python3', str(ROOT / 'tools' / 'linux_bundle.py'), args.entry, '--format', 'tar', '-o', str(linux_tar)]
    if args.dev:
        cmd.append('--dev')
    for f in args.files:
        cmd += ['--files', f]
    run(cmd, cwd=caller_cwd)
    checksums.append((linux_tar.name, sha256_file(linux_tar)))

    # 2. WebAssembly bundle.
    web_dir = out / f'{short}-web'
    cmd = ['python3', str(ROOT / 'tools' / 'web.py'), args.entry, '-o', str(web_dir)]
    if args.dev:
        cmd.append('--dev')
    for f in args.files:
        cmd += ['--files', f]
    run(cmd, cwd=caller_cwd)
    web_zip = shutil.make_archive(str(out / f'{short}-web'), 'zip', web_dir)
    checksums.append((Path(web_zip).name, sha256_file(web_zip)))

    # Write SHA256SUMS manifest.
    sums_path = out / 'SHA256SUMS.txt'
    sums_path.write_text(''.join(f'{digest}  {name}\n' for name, digest in checksums), encoding='utf-8')
    print(f'release packages written to {out}')
    print(sums_path.read_text(encoding='utf-8'), end='')


def main():
    p = argparse.ArgumentParser(description='Verify and package b2d releases across supported platforms.')
    sub = p.add_subparsers(dest='cmd', required=True)

    pv = sub.add_parser('verify', help='Run C ABI, unit, integration, docs, and WebAssembly browser checks.')
    pv.add_argument('--quick', action='store_true', help='Skip full integration and docs compile suite')
    pv.add_argument('--strict-git', action='store_true', help='Fail if docs/api.md differs from git HEAD')
    pv.set_defaults(func=cmd_verify)

    pp = sub.add_parser('package', help='Build and checksum Linux and WebAssembly release packages.')
    pp.add_argument('entry', help='Blood entry module such as hello.main')
    pp.add_argument('--files', action='append', default=[], help='Asset directory or file to bundle')
    pp.add_argument('--dev', action='store_true', help='Use fast dev builds for smoke packaging')
    pp.add_argument('-o', '--out', type=Path, required=True, help='Output directory for packages and SHA256SUMS.txt')
    pp.set_defaults(func=cmd_package)

    args = p.parse_args()
    args.func(args)


if __name__ == '__main__':
    main()
