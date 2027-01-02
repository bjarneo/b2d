#!/usr/bin/env python3
"""Bundle a b2d Linux game and its runtime shared libraries into a portable AppDir, AppImage, or Flatpak manifest.

    python3 tools/linux_bundle.py hello.main --files art --name "Hello" -o dist/hello-linux.tar.gz
    python3 tools/linux_bundle.py hello.main --files art --format appimage -o dist/Hello.AppImage
    python3 tools/linux_bundle.py hello.main --files art --format flatpak -o dist/flatpak/
"""
import argparse
import os
import re
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

# Core system libraries that must stay on the host (glibc, GL loader, X11/Wayland/ALSA/kernel ABIs).
HOST_PREFIXES = (
    'libc.so', 'libm.so', 'libdl.so', 'librt.so', 'libpthread.so', 'libresolv.so',
    'ld-linux', 'libgcc_s.so', 'libstdc++.so', 'libGL.so', 'libGLX.so', 'libGLdispatch.so',
    'libOpenGL.so', 'libEGL.so', 'libGLESv2.so', 'libdrm.so', 'libgbm.so',
    'libX11.so', 'libXext.so', 'libXcursor.so', 'libXi.so', 'libXrandr.so', 'libXfixes.so',
    'libwayland-client.so', 'libwayland-egl.so', 'libwayland-cursor.so', 'libxkbcommon.so',
    'libasound.so', 'libpulse.so', 'libpipewire-', 'libdbus-1.so', 'libudev.so',
)


def stop(msg):
    sys.exit(f'linux_bundle.py: {msg}')


def run(*cmd, **kw):
    r = subprocess.run([str(c) for c in cmd], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **kw)
    if r.returncode != 0:
        print(r.stdout[-4000:], file=sys.stderr)
        stop(f'{cmd[0]} failed with exit code {r.returncode}')
    return r.stdout


def collect_libs(binary):
    """Return non-host shared libraries resolved by ldd for `binary`."""
    out = run('ldd', str(binary))
    libs = []
    for line in out.splitlines():
        if '=> not found' in line:
            stop(f'unresolved shared library in ldd output: {line.strip()}')
        m = re.search(r'^\s*(\S+)\s+=>\s+(\S+)\s+\(0x', line)
        if not m:
            continue
        soname, path = Path(m.group(1)).name, Path(m.group(2))
        if any(soname.startswith(p) for p in HOST_PREFIXES):
            continue
        if path.is_file():
            libs.append((soname, path.resolve()))
    return libs


def make_desktop(app_id, name, exe_name):
    return f"""[Desktop Entry]
Type=Application
Name={name}
Exec={exe_name}
Icon={exe_name}
Categories=Game;
Terminal=false
"""


def make_apprun(exe_name):
    return f"""#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$HERE/usr/lib${{LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}}"
cd "$HERE/usr/share/game" 2>/dev/null || cd "$HERE"
exec "$HERE/usr/bin/{exe_name}" "$@"
"""


def make_flatpak_manifest(app_id, name, exe_name):
    return f"""app-id: {app_id}
runtime: org.freedesktop.Platform
runtime-version: '24.08'
sdk: org.freedesktop.Sdk
command: {exe_name}-run
finish-args:
  - --share=ipc
  - --socket=wayland
  - --socket=fallback-x11
  - --socket=pulseaudio
  - --device=dri
  - --share=network
modules:
  - name: {exe_name}
    buildsystem: simple
    build-commands:
      - install -Dm755 usr/bin/{exe_name} /app/bin/{exe_name}
      - printf '#!/bin/sh\\ncd /app/share/game && exec /app/bin/{exe_name} "$@"\\n' > /app/bin/{exe_name}-run
      - chmod 755 /app/bin/{exe_name}-run
      - cp -a usr/lib/. /app/lib/ || true
      - mkdir -p /app/share/game /app/share/applications /app/share/icons/hicolor/256x256/apps
      - cp -a usr/share/game/. /app/share/game/ || true
      - sed 's/^Exec=.*/Exec={exe_name}-run/; s/^Icon=.*/Icon={app_id}/' {exe_name}.desktop > /app/share/applications/{app_id}.desktop
      - test ! -f {exe_name}.png || install -Dm644 {exe_name}.png /app/share/icons/hicolor/256x256/apps/{app_id}.png
    sources:
      - type: dir
        path: AppDir
"""


def build_appdir(binary, appdir, args):
    exe_name = re.sub(r'[^a-zA-Z0-9_-]', '', args.name.lower().replace(' ', '-')) or 'game'
    bin_dir = appdir / 'usr' / 'bin'
    lib_dir = appdir / 'usr' / 'lib'
    data_dir = appdir / 'usr' / 'share' / 'game'
    bin_dir.mkdir(parents=True, exist_ok=True)
    lib_dir.mkdir(parents=True, exist_ok=True)
    data_dir.mkdir(parents=True, exist_ok=True)

    dst_bin = bin_dir / exe_name
    shutil.copy2(binary, dst_bin)
    dst_bin.chmod(dst_bin.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)

    # Preserve relative asset paths so `g.load_image("assets/hero.png")` resolves identically.
    if args.files:
        for f in args.files:
            src = Path(f)
            if src.is_absolute() or '..' in src.parts:
                stop(f'{src}: asset paths must be relative to the project folder')
            if not src.exists():
                stop(f'asset path does not exist: {src}')
            dst = data_dir / src
            if src.is_dir():
                shutil.copytree(src, dst, dirs_exist_ok=True)
            else:
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, dst)

    libs = collect_libs(dst_bin)
    for soname, real_path in libs:
        shutil.copy2(real_path, lib_dir / soname)

    apprun = appdir / 'AppRun'
    apprun.write_text(make_apprun(exe_name), encoding='utf-8')
    apprun.chmod(0o755)
    (appdir / f'{exe_name}.desktop').write_text(make_desktop(args.id, args.name, exe_name), encoding='utf-8')
    if args.icon and args.icon.is_file():
        shutil.copy2(args.icon, appdir / f'{exe_name}.png')
    return exe_name, len(libs)


def main():
    p = argparse.ArgumentParser(description='Bundle a b2d Linux game into a portable AppDir, AppImage, tar.gz, or Flatpak layout.')
    p.add_argument('entry', help='Blood entry module (for example hello.main) or existing ELF binary with --binary')
    p.add_argument('--binary', action='store_true', help='Treat entry as a pre-built ELF binary path')
    p.add_argument('--files', action='append', default=[], help='Asset directory or file to include')
    p.add_argument('--name', default='', help='Display name of the game')
    p.add_argument('--id', default='org.example.b2dgame', help='Reverse-DNS application ID')
    p.add_argument('--icon', type=Path, help='Optional PNG icon')
    p.add_argument('--format', choices=['tar', 'appdir', 'appimage', 'flatpak'], default='tar')
    p.add_argument('--dev', action='store_true', help='Use dev build instead of release build')
    p.add_argument('-o', '--out', type=Path, required=True, help='Output file or directory path')
    args = p.parse_args()

    if not args.name:
        args.name = Path(args.entry).stem.split('.')[0].replace('_', ' ').capitalize()

    with tempfile.TemporaryDirectory(prefix='b2d-linux-') as tmp_s:
        tmp = Path(tmp_s)
        if args.binary:
            binary = Path(args.entry).resolve()
            if not binary.is_file():
                stop(f'binary not found: {binary}')
        else:
            binary = tmp / 'game'
            flags = ['--dev'] if args.dev else ['--opt', '3', '--lto', 'thin']
            run('blood', 'build', args.entry, *flags, '-o', str(binary))

        appdir = tmp / 'AppDir'
        exe_name, n_libs = build_appdir(binary, appdir, args)

        args.out.parent.mkdir(parents=True, exist_ok=True)
        if args.format == 'appdir':
            if args.out.exists():
                shutil.rmtree(args.out)
            shutil.copytree(appdir, args.out)
            print(f'AppDir created at {args.out} ({n_libs} bundled shared libraries)')
        elif args.format == 'tar':
            with tarfile.open(args.out, 'w:gz') as tf:
                tf.add(appdir, arcname=exe_name)
            print(f'Portable Linux bundle created at {args.out} ({n_libs} bundled shared libraries)')
        elif args.format == 'appimage':
            tool = shutil.which('appimagetool')
            if not tool:
                stop('appimagetool not found in PATH. Install appimagetool or use --format appdir / --format tar.')
            run(tool, str(appdir), str(args.out))
            print(f'AppImage created at {args.out} ({n_libs} bundled shared libraries)')
        elif args.format == 'flatpak':
            args.out.mkdir(parents=True, exist_ok=True)
            dst_ad = args.out / 'AppDir'
            if dst_ad.exists():
                shutil.rmtree(dst_ad)
            shutil.copytree(appdir, dst_ad)
            manifest = args.out / f'{args.id}.yml'
            manifest.write_text(make_flatpak_manifest(args.id, args.name, exe_name), encoding='utf-8')
            print(f'Flatpak bundle directory created at {args.out} (manifest: {manifest.name}, {n_libs} bundled libraries)')


if __name__ == '__main__':
    main()
