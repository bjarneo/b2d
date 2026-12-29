#!/usr/bin/env python3
"""Make a Windows program of a b2d game, on Linux.

    python3 tools/windows.py catch.main --files art -o catch.zip

Run it in the folder of the game. It needs clang and lld. docs/windows.md tells more."""
import argparse, concurrent.futures, hashlib, os, re, shutil, struct, subprocess, sys, tarfile, tempfile, urllib.request, zipfile
from pathlib import Path

CACHE = Path(os.environ.get('XDG_CACHE_HOME') or Path.home() / '.cache') / 'b2d' / 'windows'

# The libraries that b2d stands on, from their makers.
FROM = {
    'sdl.zip': ('https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip',
                '8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b'),
    'freetype.tar.xz': ('https://download.savannah.gnu.org/releases/freetype/freetype-2.13.3.tar.xz',
                        '0550350666d427c74daeb85d5ac7bb353acba5f76956395995311a9c6f063289'),
    'ogg.tar.xz': ('https://downloads.xiph.org/releases/ogg/libogg-1.3.5.tar.xz',
                   'c4d91be36fc8e54deae7575241e03f4211eb102afb3fc0775fbbc1b740016705'),
    'vorbis.tar.xz': ('https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.xz',
                      'b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b'),
    'mpg123.zip': ('https://www.mpg123.de/download/win64/1.32.9/mpg123-1.32.9-x86-64.zip',
                   'af99df0955bd4e030c056efa7be4d17e86342a46773586281f5877c9bbbf927e'),
}
# A change here makes the libraries anew.
EDITION = hashlib.sha256(('2' + ''.join(h for _, h in FROM.values())).encode()).hexdigest()[:12]
# Only to get the libraries of Microsoft.
FROM['xwin.tar.gz'] = ('https://github.com/Jake-Shadle/xwin/releases/download/0.10.0/xwin-0.10.0-x86_64-unknown-linux-musl.tar.gz',
                       'd870eb4b2f390878af6da1ccd3cf321d22fcb72720984853b4be732ae597fc88')


def stop(why):
    sys.exit(f'windows.py: {why}')


def run(*command, **more):
    done = subprocess.run([str(c) for c in command], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **more)
    if done.returncode:
        print(done.stdout[-6000:], file=sys.stderr)
        stop(f'{Path(str(command[0])).name} failed')
    return done.stdout


def tool(*names):
    """A program of LLVM, whatever this Linux calls it."""
    for name in names:
        if at := shutil.which(name): return at
    stop(f'{names[0]} not found. Install clang, llvm and lld, for example: sudo pacman -S clang llvm lld')


def fetch(name):
    """A file of the net, once, and only if it is what we expect."""
    url, digest = FROM[name]
    to = CACHE / 'from' / f'{digest[:12]}-{name}'
    if not to.exists():
        print(f'fetching {url}')
        to.parent.mkdir(parents=True, exist_ok=True)
        part = to.with_name(to.name + '.part')
        ask = urllib.request.Request(url, headers={'User-Agent': 'b2d'})
        with urllib.request.urlopen(ask, timeout=60) as get, open(part, 'wb') as out: shutil.copyfileobj(get, out)
        part.rename(to)
    if hashlib.sha256(to.read_bytes()).hexdigest() != digest:
        to.unlink()
        stop(f'{url} is not the file that it should be. Try again.')
    return to


def unpack(name, to):
    """The one folder in an archive."""
    to = Path(to) / name.split('.')[0]
    if name.endswith('.zip'):
        with zipfile.ZipFile(fetch(name)) as z: z.extractall(to)
    else:
        with tarfile.open(fetch(name)) as t: t.extractall(to, filter='data')
    return next(p for p in to.iterdir() if p.is_dir())


def microsoft(a):
    """The headers and libraries of Windows. They belong to Microsoft, so they come from there, and only after a yes to their licence."""
    here = Path(a.microsoft or os.environ.get('B2D_MICROSOFT') or CACHE / 'microsoft').resolve()
    if (here / 'crt/include').is_dir() and (here / 'sdk/include').is_dir(): return here
    if a.microsoft: stop(f'there is no crt and no sdk in {here}')
    if not a.accept_microsoft_licence:
        stop('the headers and libraries of Windows are not here yet. They come from Microsoft, about 1 GB, under the licence of the\n'
             'Visual Studio Build Tools: https://go.microsoft.com/fwlink/?LinkId=2086102\n'
             'If you accept that licence, run this again with --accept-microsoft-licence.')
    print('fetching the headers and libraries of Windows, only this time')
    CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        with tarfile.open(fetch('xwin.tar.gz')) as t: t.extractall(tmp, filter='data')
        run(next(Path(tmp).glob('*/xwin')), '--accept-license', '--cache-dir', Path(tmp) / 'cache', '--http-retry', 3, '--timeout', '300s', 'splat', '--output', Path(tmp) / 'out')
        (Path(tmp) / 'out').rename(here)
    return here


def flags_of(ms):
    """What clang needs to know to write for Windows. Its own headers come before those of Microsoft."""
    return ['--target=x86_64-pc-windows-msvc', *(x for p in ('crt/include', 'sdk/include/ucrt', 'sdk/include/shared', 'sdk/include/um') for x in ('-idirafter', f'{ms}/{p}')),
            '-D_CRT_SECURE_NO_WARNINGS', '-D_USE_MATH_DEFINES', '-Wno-deprecated-declarations']


def libraries(ms):
    """SDL, FreeType, Vorbis and mpg123 for Windows, built once."""
    out = CACHE / f'lib-{EDITION}'
    if out.exists(): return out
    print('building the libraries for Windows, only this time')
    CACHE.mkdir(parents=True, exist_ok=True)
    clang, pack = tool('clang'), tool('llvm-lib', 'lld-link')
    archive = [pack] if 'llvm-lib' in pack else [pack, '/lib']
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        tmp = Path(tmp)
        new = tmp / 'new'
        for d in ('include', 'lib', 'beside', 'licences'): (new / d).mkdir(parents=True)

        def build(name, files, flags):
            objects = [tmp / f'{name}-{i}.o' for i in range(len(files))]
            with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as many:
                list(many.map(lambda p: run(clang, *flags_of(ms), '-O2', '-w', *flags, '-c', p[0], '-o', p[1]), zip(files, objects)))
            run(*archive, f'/out:{new}/lib/{name}.lib', *objects)

        s = unpack('sdl.zip', tmp)
        shutil.copytree(s / 'include/SDL3', new / 'include/SDL3')
        shutil.copy(s / 'lib/x64/SDL3.lib', new / 'lib')
        shutil.copy(s / 'lib/x64/SDL3.dll', new / 'beside')
        shutil.copy(s / 'LICENSE.txt', new / 'licences/SDL.txt')

        f = unpack('freetype.tar.xz', tmp)
        shutil.copytree(f / 'include', new / 'include', dirs_exist_ok=True)
        base = [f / 'src/base' / f'ft{n}.c' for n in ('base', 'bbox', 'bitmap', 'debug', 'glyph', 'init', 'mm', 'stroke', 'synth', 'system')]
        rest = [f / 'src' / p for p in ('autofit/autofit.c', 'bdf/bdf.c', 'cff/cff.c', 'cid/type1cid.c', 'gzip/ftgzip.c', 'lzw/ftlzw.c', 'pcf/pcf.c', 'pfr/pfr.c', 'psaux/psaux.c',
                                        'pshinter/pshinter.c', 'psnames/psnames.c', 'raster/raster.c', 'sdf/sdf.c', 'sfnt/sfnt.c', 'smooth/smooth.c', 'svg/svg.c', 'truetype/truetype.c',
                                        'type1/type1.c', 'type42/type42.c', 'winfonts/winfnt.c')]
        build('freetype', base + rest, ['-DFT2_BUILD_LIBRARY', f'-I{f}/include'])
        shutil.copy(f / 'docs/FTL.TXT', new / 'licences/FreeType.txt')

        o, v = unpack('ogg.tar.xz', tmp), unpack('vorbis.tar.xz', tmp)
        shutil.copytree(o / 'include/ogg', new / 'include/ogg')
        shutil.copytree(v / 'include/vorbis', new / 'include/vorbis')
        parts = 'mdct smallft block envelope window lsp lpc analysis synthesis psy info floor1 floor0 res0 mapping0 registry codebook sharedbook lookup bitrate vorbisfile'
        build('vorbisfile', [o / 'src/framing.c', o / 'src/bitwise.c'] + [v / f'lib/{p}.c' for p in parts.split()], [f'-I{new}/include', f'-I{v}/lib'])
        shutil.copy(v / 'COPYING', new / 'licences/Ogg and Vorbis.txt')

        # mpg123 is ready in its archive. Its licence, the LGPL, wants a library that people can change, so it stays a file of its own.
        m = unpack('mpg123.zip', tmp)
        for h in ('mpg123.h', 'fmt123.h'): shutil.copy(m / h, new / 'include')
        shutil.copy(m / 'libmpg123-0.dll', new / 'beside')
        shutil.copy(m / 'COPYING.txt', new / 'licences/mpg123.txt')
        (tmp / 'mpg123.def').write_text('LIBRARY libmpg123-0.dll\n' + (m / 'libmpg123-0.def').read_text())
        run(*archive, f'/def:{tmp}/mpg123.def', '/machine:x64', f'/out:{new}/lib/mpg123.lib')

        # Two names that only Linux needs: here they are empty.
        (tmp / 'empty.c').write_text('typedef int empty;\n')
        for name in ('m', 'OpenGL'): build(name, [tmp / 'empty.c'], [])
        try: new.rename(out)
        except OSError:
            if not out.exists(): raise
    return out


# Joins two .res files. The version of the second one is the one that stays.
JOIN = '''import struct, sys
from pathlib import Path
def parts(path):
    data, at = Path(path).read_bytes(), 0
    while at + 8 <= len(data):
        size, head = struct.unpack_from('<II', data, at)
        end = (at + head + size + 3) & ~3
        yield struct.unpack_from('<HH', data, at + 8), data[at:end].ljust(end - at, b'\\0')
        at = end
one, two = (list(parts(p)) for p in sys.argv[1:3])
Path(sys.argv[1]).write_bytes(b''.join(d for kind, d in one if kind != (0xFFFF, 16)) + b''.join(d for kind, d in two if kind != (0xFFFF, 0)))
'''


def compiler(ms, lib):
    """A compiler for `blood` that knows the libraries. The part of the C library that is not in Windows itself goes into
    the program, so a player needs no other download."""
    clang = tool('clang')
    head = ' '.join(f"'{f}'" for f in flags_of(ms))
    text = f'''#!/bin/bash
# b2d: clang for Windows
made=; to=()
for a in "$@"; do
	case "$a" in
	-c|-S|-E|-fsyntax-only|--version|-v|-dump*|-print*) made=1; to+=("$a") ;;
	-I/usr/include*|-Wl,/NODEFAULTLIB:libcmt) ;;
	-lmsvcrt) to+=(-llibcmt) ;;
	-lvcruntime) to+=(-llibvcruntime) ;;
	*) to+=("$a") ;;
	esac
done
[ $made ] && exec '{clang}' {head} '-I{lib}/include' "${{to[@]}}"
# Blood puts a file with its own version next to the program. The one of the game takes its place.
for ((i = 0; i < ${{#to[@]}}; i++)); do [ "${{to[i]}}" = -o ] && beside=$(dirname "${{to[i + 1]}}")/blood-embed.res; done
[ "$B2D_WINDOWS_RES" ] && if [ -f "$beside" ]; then python3 "$0.py" "$beside" "$B2D_WINDOWS_RES" || exit 1; else to+=("$B2D_WINDOWS_RES"); fi
exec '{clang}' "${{to[@]}}" '-Wl,/libpath:{lib}/lib' '-Wl,/libpath:{ms}/crt/lib/x86_64' '-Wl,/libpath:{ms}/sdk/lib/um/x86_64' '-Wl,/libpath:{ms}/sdk/lib/ucrt/x86_64' \\
	-Wl,/nodefaultlib:msvcrt -Wl,/nodefaultlib:vcruntime -Wl,/nodefaultlib:libucrt $B2D_WINDOWS_LINK
'''
    # `blood` keeps its work for one compiler at one place, so this has a place that stays.
    folder = CACHE / f'cc-{hashlib.sha256((text + JOIN).encode()).hexdigest()[:12]}'
    if not folder.exists():
        new = Path(tempfile.mkdtemp(dir=CACHE))
        for d in ('bin', 'lib'): (new / d).mkdir()
        (new / 'bin/clang').write_text(text)
        (new / 'bin/clang').chmod(0o755)
        (new / 'bin/clang.py').write_text(JOIN)
        for at, to in (('bin/lld-link', tool('lld-link')), ('sysroot', ms), ('include', lib / 'include')): (new / at).symlink_to(to)
        try: new.rename(folder)
        except OSError: shutil.rmtree(new)
    return folder / 'bin/clang'


def workspace(a, env, tmp):
    """Where to build. `blood` builds no C code of a package from the net for Windows: such code may have no assembly, and the
    headers of Windows and of clang have some. So a game that gets b2d from the net is built in a copy, with that b2d as a
    package of its own beside it. Other packages from the net stay as they are."""
    about = Path('package.blood')
    if not about.is_file(): return None
    text = about.read_text(encoding='utf-8')
    new = re.sub(r'(name:\s*"b2d"\s*,\s*)source:\s*\.Git\s*\{[^}]*\}\s*,?\s*', r'\1', text)
    if new == text: return None
    for step in ([] if Path('package.lock').is_file() else ['lock']) + ['fetch']:
        if subprocess.run(['blood', 'pkg', step], env=env).returncode: stop('the packages of the game did not come')
    ours = [p.parent for p in Path('.blood/pkgs').glob('*/package.blood') if re.search(r'^\s*name:\s*"b2d"', p.read_text(encoding='utf-8'), re.M)]
    if not ours: stop('b2d is not in .blood/pkgs')
    # The last one that came is the one in package.lock.
    lock = Path('package.lock').read_text(encoding='utf-8') if Path('package.lock').is_file() else ''
    engine = next((p for p in ours if p.name in lock), max(ours, key=lambda p: p.stat().st_mtime))
    if not (engine / 'native/windows.c').is_file(): stop('this version of b2d does not know Windows. Take a newer one: change `tag` in package.blood')
    print('b2d is built from its source, beside the game')
    work, skip = tmp / 'work', {Path(p).resolve() for p in (a.files, a.out) if p}
    away = lambda folder, names: [n for n in names if n in ('.git', '.blood', 'target') or (Path(folder) / n).resolve() in skip]
    shutil.copytree('.', work / 'game', ignore=away)
    shutil.copytree(engine, work / 'b2d', ignore=shutil.ignore_patterns('.git', '.blood', 'examples', 'tests', 'docs', 'site', 'package.lock', 'workspace.blood'))
    for f in ('package.lock', 'workspace.blood'): (work / 'game' / f).unlink(missing_ok=True)
    (work / 'game/package.blood').write_text(new, encoding='utf-8')
    (work / 'workspace.blood').write_text('Workspace { members: ["b2d", "game"] }\n')
    if subprocess.run(['blood', 'pkg', 'lock'], env=env, cwd=work).returncode: stop('the packages of the game do not fit together')
    return work


def our_licences(to):
    """The licence of b2d, and those of the parts from other people in it. They are where b2d is: in this folder, above it, or with the packages of the game."""
    here = Path.cwd()
    up = [here, *here.parents]
    places = up + [p.parent for q in up for p in q.glob('.blood/pkgs/*/package.blood')]
    ours = next((p for p in places if (p / 'native/shim.c').is_file() and (p / 'NOTICE').is_file() and (p / 'LICENSE').is_file()), None)
    if not ours: return print('the licence of b2d was not found: put the files LICENSE and NOTICE of b2d in the folder `licences` yourself')
    shutil.copy(ours / 'LICENSE', to / 'b2d.txt')
    shutil.copy(ours / 'NOTICE', to / 'b2d, parts from others.txt')


def icon_of(path):
    """The bytes of an .ico file. A PNG goes into one as it is."""
    data = Path(path).read_bytes()
    if data[:4] == b'\0\0\1\0': return data
    if data[:8] != b'\x89PNG\r\n\x1a\n': stop(f'{path} is no .ico and no PNG')
    w, h = struct.unpack('>II', data[16:24])
    if w != h or w > 256: stop(f'the icon has to be a square of at most 256 pixels, and {path} is {w} x {h}')
    return struct.pack('<HHHBBBBHHII', 0, 1, 1, w % 256, h % 256, 0, 0, 1, 32, len(data), 22) + data


def resources(a, tmp):
    """The icon, and what Windows shows about the program."""
    lines = []
    if a.icon:
        (tmp / 'icon.ico').write_bytes(icon_of(a.icon))
        lines.append('1 ICON "icon.ico"')
    n = ([int(x) for x in re.findall(r'\d+', a.version)] + [0] * 4)[:4]
    quote = lambda s: '"' + s.replace('"', '""') + '"'
    values = {'ProductName': a.name, 'FileDescription': a.name, 'ProductVersion': a.version, 'FileVersion': a.version, 'OriginalFilename': a.file + '.exe'}
    lines.append(f'1 VERSIONINFO\nFILEVERSION {n[0]},{n[1]},{n[2]},{n[3]}\nPRODUCTVERSION {n[0]},{n[1]},{n[2]},{n[3]}\nFILEOS 0x40004\nFILETYPE 1\nBEGIN\n'
                 ' BLOCK "StringFileInfo"\n BEGIN\n  BLOCK "040904b0"\n  BEGIN\n' + ''.join(f'   VALUE "{k}", {quote(v)}\n' for k, v in values.items())
                 + '  END\n END\n BLOCK "VarFileInfo"\n BEGIN\n  VALUE "Translation", 0x409, 1200\n END\nEND')
    (tmp / 'game.rc').write_text('#pragma code_page(65001)\n' + '\n'.join(lines) + '\n', encoding='utf-8')
    run(tool('llvm-rc'), '/no-preprocess', '/C', '65001', '/fo', tmp / 'game.res', tmp / 'game.rc', cwd=tmp)
    return tmp / 'game.res'


def pack(exe, folder):
    """The program, then the files, then a list of them: as `B2D_PACK` makes it. `native/files.c` reads this."""
    files = sorted(p for p in Path(folder).rglob('*') if p.is_file())
    listed = b''
    with open(exe, 'ab') as to:
        for p in files:
            name, data = str(p).replace(os.sep, '/').encode(), p.read_bytes()
            listed += struct.pack('<QQQ', to.tell(), len(data), len(name)) + name
            to.write(data)
        at = to.tell()
        to.write(listed + struct.pack('<QQ', at, len(files)) + b'B2DPACK1')
    return len(files)


def main():
    p = argparse.ArgumentParser(description='Make a Windows program of a b2d game.')
    p.add_argument('entry', help='what `blood build` builds, for example catch.main')
    p.add_argument('-o', '--out', help='a .zip file or a folder. Default: the name of the game, .zip')
    p.add_argument('--files', help='the folder with the files of the game, for example art. They go into the program')
    p.add_argument('--name', help='the name that people see')
    p.add_argument('--icon', help='an .ico file, or a square PNG of at most 256 pixels')
    p.add_argument('--version', default='1.0', help='default: 1.0')
    p.add_argument('--opt', default='2', help='how hard the compiler works: 0, 1, 2 or 3. Default: 2')
    p.add_argument('--console', action='store_true', help='open a window with text too, to see what the game prints')
    p.add_argument('--licences', action='append', default=[], help='a file or folder with more licences, for example of your images. More than once is possible')
    p.add_argument('--microsoft', help='a folder with crt and sdk, as `xwin splat` makes it')
    p.add_argument('--accept-microsoft-licence', '--accept-microsoft-license', action='store_true', help='yes to the licence of the headers and libraries of Windows')
    a = p.parse_args()
    a.name = a.name or a.entry.split('.')[0].replace('_', ' ').capitalize()
    a.file = re.sub(r'[<>:"/\\|?*\x00-\x1f]', '', a.name).strip(' .') or 'game'
    out = Path(a.out or a.file + '.zip')
    if a.files and (not Path(a.files).is_dir() or Path(a.files).is_absolute() or '..' in Path(a.files).parts): stop(f'--files needs a folder in this folder, and {a.files} is none')
    if out.suffix != '.zip' and out.exists() and any(out.iterdir()): stop(f'{out} is there already, and it is not empty')
    if not shutil.which('blood'): stop('no blood found. See https://blood-lang.org.')

    ms = microsoft(a)
    lib = libraries(ms)
    CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        tmp = Path(tmp)
        folder = tmp / a.file
        folder.mkdir()
        exe = folder / f'{a.file}.exe'
        env = {**os.environ, 'BLOOD_CC': str(compiler(ms, lib)), 'B2D_WINDOWS_RES': str(resources(a, tmp)), 'B2D_WINDOWS_LINK': '' if a.console else '-Wl,/subsystem:windows -Wl,/entry:mainCRTStartup'}
        done = subprocess.run(['blood', 'build', a.entry, '--target', 'windows-x64', '--opt', a.opt, '-o', str(tmp / 'game.exe')], env=env, cwd=workspace(a, env, tmp))
        if done.returncode or not (tmp / 'game.exe').exists(): stop('the game did not build')
        shutil.copy(tmp / 'game.exe', exe)
        many = pack(exe, a.files) if a.files else 0
        for f in (lib / 'beside').iterdir(): shutil.copy(f, folder)
        shutil.copytree(lib / 'licences', folder / 'licences')
        our_licences(folder / 'licences')
        for more in map(Path, a.licences):
            if more.is_dir(): shutil.copytree(more, folder / 'licences', dirs_exist_ok=True)
            else: shutil.copy(more, folder / 'licences')
        size = exe.stat().st_size
        out.parent.mkdir(parents=True, exist_ok=True)
        if out.suffix == '.zip':
            part = out.with_name(out.name + '.part')
            with zipfile.ZipFile(part, 'w', zipfile.ZIP_DEFLATED) as z:
                for f in sorted(folder.rglob('*')):
                    if f.is_file(): z.write(f, f.relative_to(tmp))
            part.replace(out)
        else: shutil.copytree(folder, out, dirs_exist_ok=True)
    print(f'{out}: {a.file}.exe, {size / 1e6:.1f} MB with {many} files')


if __name__ == '__main__': main()
