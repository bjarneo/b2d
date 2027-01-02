#!/usr/bin/env python3
"""Make an Android app of a b2d game.

    python3 tools/android.py catch.main --files art -o catch.apk
    python3 tools/android.py catch.main --files art --vr -o catch-vr.apk

Run it in the folder of the game. It needs the Android SDK with an NDK, and Java. docs/android.md tells more."""
import argparse, concurrent.futures, hashlib, os, re, shutil, struct, subprocess, sys, tarfile, tempfile, urllib.request, zipfile, zlib
from pathlib import Path
from xml.sax.saxutils import quoteattr

CACHE = Path(os.environ.get('XDG_CACHE_HOME') or Path.home() / '.cache') / 'b2d' / 'android'
MIN, TARGET = 28, 36
# The store for Quest takes apps for Android 14 and no later one.
VR_MIN, VR_TARGET = 29, 34

# The libraries that b2d stands on, from their makers.
FROM = {
    'sdl.zip': ('https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-android.zip',
                '803fe14168ce74c638b16a1188d845e893cc52f934795af4cd934861907c3907'),
    'freetype.tar.xz': ('https://download.savannah.gnu.org/releases/freetype/freetype-2.13.3.tar.xz',
                        '0550350666d427c74daeb85d5ac7bb353acba5f76956395995311a9c6f063289'),
    'ogg.tar.xz': ('https://downloads.xiph.org/releases/ogg/libogg-1.3.5.tar.xz',
                   'c4d91be36fc8e54deae7575241e03f4211eb102afb3fc0775fbbc1b740016705'),
    'vorbis.tar.xz': ('https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.xz',
                      'b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b'),
    'mpg123.tar.bz2': ('https://www.mpg123.de/download/mpg123-1.32.9.tar.bz2',
                       '03b61e4004e960bacf2acdada03ed94d376e6aab27a601447bd4908d8407b291'),
}
# A change here makes the libraries anew.
EDITION = hashlib.sha256(('2' + ''.join(h for _, h in FROM.values())).encode()).hexdigest()[:12]
# Only for a headset: the library that finds its OpenXR.
FROM['openxr.aar'] = ('https://repo1.maven.org/maven2/org/khronos/openxr/openxr_loader_for_android/1.1.67/openxr_loader_for_android-1.1.67.aar',
                      '0922d6c2ab25191437cc67658e853abae85d4e7e8987730b2f334e8053ba712e')
# Only for Google Play.
FROM['bundletool.jar'] = ('https://github.com/google/bundletool/releases/download/1.18.3/bundletool-all-1.18.3.jar',
                          'a099cfa1543f55593bc2ed16a70a7c67fe54b1747bb7301f37fdfd6d91028e29')


def stop(why):
    sys.exit(f'android.py: {why}')


def run(*command, **more):
    done = subprocess.run([str(c) for c in command], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **more)
    if done.returncode:
        print(done.stdout[-6000:], file=sys.stderr)
        stop(f'{Path(str(command[0])).name} failed')
    return done.stdout


def newest(folder, wanted='*'):
    """The folder with the highest version number. A preview comes only after all others."""
    found = [p for p in Path(folder).glob(wanted) if p.is_dir()]
    return max(found, key=lambda p: ('rc' not in p.name, [int(n) for n in re.findall(r'\d+', p.name)]), default=None)


class Tools:
    """The Android SDK of this computer."""
    def __init__(self):
        env = os.environ.get
        places = [env('ANDROID_HOME'), env('ANDROID_SDK_ROOT'), Path.home() / 'Android' / 'Sdk', '/opt/android-sdk']
        sdk = next((Path(p) for p in places if p and Path(p).is_dir()), None)
        if not sdk: stop('no Android SDK found. Install it and set ANDROID_HOME. See docs/android.md.')
        ndk = env('ANDROID_NDK_HOME') or env('ANDROID_NDK_ROOT') or newest(sdk / 'ndk')
        parts = newest(sdk / 'build-tools')
        platform = newest(sdk / 'platforms', 'android-[0-9]*')
        missing = [name for name, there in ((f'platforms;android-{TARGET}', platform), ('build-tools;36.1.0', parts), ('ndk;30.0.16248370', ndk)) if not there]
        if missing: stop('the Android SDK is not complete. Run: sdkmanager ' + ' '.join(f'"{m}"' for m in missing))
        self.bin = Path(ndk) / 'toolchains/llvm/prebuilt/linux-x86_64/bin'
        if not (self.bin / 'clang').exists(): stop(f'no compiler in {ndk}')
        self.parts, self.jar = parts, platform / 'android.jar'
        self.adb = next((p for p in (sdk / 'platform-tools/adb', Path(shutil.which('adb') or '/none')) if p.exists()), None)
        home = env('JAVA_HOME')
        self.java = str(Path(home) / 'bin/java') if home else shutil.which('java')
        if not self.java or not Path(self.java).exists(): stop('no Java found. Install a JDK, for example: sudo pacman -S jdk-openjdk')
        self.jdk = Path(os.path.realpath(self.java)).parent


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
    with tarfile.open(fetch(name)) as t:
        t.extractall(to, filter='data')
    return next(Path(to).glob(name.split('.')[0] + '*' if name[0] in 'fm' else 'lib' + name.split('.')[0] + '*'))


def libraries(tools):
    """SDL, FreeType, Vorbis and mpg123 for Android, built once."""
    out = CACHE / f'lib-{EDITION}'
    if out.exists(): return out
    print('building the libraries for Android, only this time')
    CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        tmp = Path(tmp)
        new = tmp / 'new'
        for d in ('include', 'lib', 'app', 'licences'): (new / d).mkdir(parents=True)
        cc = [tools.bin / 'clang', f'--target=aarch64-linux-android{MIN}', '-O2', '-fPIC', '-ffunction-sections', '-fdata-sections', '-w']

        def build(name, files, flags):
            objects = [tmp / f'{name}-{i}.o' for i in range(len(files))]
            with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as many:
                list(many.map(lambda p: run(*cc, *flags, '-c', p[0], '-o', p[1]), zip(files, objects)))
            run(tools.bin / 'llvm-ar', 'rcs', new / 'lib' / f'lib{name}.a', *objects)

        # SDL is ready in its archive: the library, its headers and its Java part.
        with zipfile.ZipFile(fetch('sdl.zip')) as z: z.extractall(tmp / 'sdl')
        with zipfile.ZipFile(next((tmp / 'sdl').glob('*.aar'))) as z: z.extractall(tmp / 'aar')
        shutil.copytree(tmp / 'aar/prefab/modules/SDL3-Headers/include/SDL3', new / 'include/SDL3')
        shared = tmp / 'aar/prefab/modules/SDL3-shared'
        for f in (shared / 'include').rglob('*.h'): shutil.copy(f, new / 'include/SDL3')
        run(tools.bin / 'llvm-strip', '--strip-unneeded', '-o', new / 'lib/libSDL3.so', shared / 'libs/android.arm64-v8a/libSDL3.so')
        run(tools.java, '-cp', tools.parts / 'lib/d8.jar', 'com.android.tools.r8.D8', '--release', '--min-api', MIN, '--lib', tools.jar, '--output', new / 'app', tmp / 'aar/classes.jar')
        shutil.copy(tmp / 'sdl/LICENSE.txt', new / 'licences/SDL.txt')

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
        kinds = ''.join(f'typedef {"u" if u else ""}int{n}_t ogg_{"u" if u else ""}int{n}_t;\n' for n in (16, 32, 64) for u in (0, 1))
        (new / 'include/ogg/config_types.h').write_text('#include <stdint.h>\n' + kinds)
        parts = 'mdct smallft block envelope window lsp lpc analysis synthesis psy info floor1 floor0 res0 mapping0 registry codebook sharedbook lookup bitrate vorbisfile'
        build('vorbisfile', [o / 'src/framing.c', o / 'src/bitwise.c'] + [v / f'lib/{p}.c' for p in parts.split()], [f'-I{new}/include', f'-I{v}/lib'])
        shutil.copy(v / 'COPYING', new / 'licences/Ogg and Vorbis.txt')

        m = unpack('mpg123.tar.bz2', tmp)
        env = {**os.environ, 'CC': ' '.join(map(str, cc[:2])), 'CFLAGS': '-O2 -fPIC -w', 'AR': str(tools.bin / 'llvm-ar'), 'RANLIB': str(tools.bin / 'llvm-ranlib'),
               'STRIP': str(tools.bin / 'llvm-strip'), 'NM': str(tools.bin / 'llvm-nm'), 'LD': str(tools.bin / 'ld.lld')}
        run('./configure', '--host=aarch64-linux-android', '--with-cpu=aarch64', '--disable-shared', '--enable-static', '--disable-components', '--enable-libmpg123', '--disable-largefile', cwd=m, env=env)
        run('make', f'-j{os.cpu_count()}', cwd=m, env=env)
        # Its licence, the LGPL, wants a library that people can change. So it is not a part of the game.
        run(*cc, '-shared', '-Wl,-soname,libmpg123.so', '-Wl,-s', '-Wl,--whole-archive', next(m.rglob('libmpg123.a')), '-Wl,--no-whole-archive', '-lm', '-o', new / 'lib/libmpg123.so')
        for h in m.glob('src/include/*.h'): shutil.copy(h, new / 'include')
        shutil.copy(m / 'COPYING', new / 'licences/mpg123.txt')

        # b2d asks for the OpenGL of a PC. Here that is OpenGL ES.
        (new / 'lib/libOpenGL.a').write_text('INPUT(-lGLESv3 -lEGL -llog)\n')
        try: new.rename(out)
        except OSError:
            if not out.exists(): raise
    return out


def compiler(tools, lib):
    """A compiler for `blood` that knows the libraries. A game is a program with `main`. Android wants a library
    with `SDL_main`, so the last step makes that. Its folder has the form of an NDK: `blood` lets a package from the net
    read the headers in there, and no others."""
    text = f'''#!/bin/sh
for a in "$@"; do case "$a" in -c|-S|-E|-fsyntax-only|--version|-v|-dump*|-print*) exec '{tools.bin}/clang' '-I{lib}/include' "$@" ;; esac; done
exec '{tools.bin}/clang' "$@" -shared -Wl,-z,defs '-L{lib}/lib' -Wl,-soname,libmain.so -Wl,--defsym=SDL_main=main "-Wl,--version-script=${{0%/*}}/../names"
'''
    # `blood` keeps its work for one compiler at one place, so this has a place that stays.
    folder = CACHE / f'cc-{hashlib.sha256(text.encode()).hexdigest()[:12]}'
    if not folder.exists():
        new = Path(tempfile.mkdtemp(dir=CACHE))
        for d in ('bin', 'lib'): (new / d).mkdir()
        (new / 'names').write_text('{ global: SDL_main; local: *; };\n')
        (new / 'bin/clang').write_text(text)
        (new / 'bin/clang').chmod(0o755)
        for at, to in (('bin/ld.lld', tools.bin / 'ld.lld'), ('lib/clang', tools.bin.parent / 'lib/clang'), ('sysroot', tools.bin.parent / 'sysroot'), ('include', lib / 'include')):
            (new / at).symlink_to(to)
        try: new.rename(folder)
        except OSError: shutil.rmtree(new)
    return folder / 'bin/clang'


def our_licences(to):
    """The licence of b2d, and those of the parts from other people in it. They are where b2d is: in this folder, above it, or with the packages of the game."""
    here = Path.cwd()
    up = [here, *here.parents]
    places = up + [p.parent for q in up for p in q.glob('.blood/pkgs/*/package.blood')]
    ours = next((p for p in places if (p / 'native/shim.c').is_file() and (p / 'NOTICE').is_file() and (p / 'LICENSE').is_file()), None)
    if not ours: return print('the licence of b2d was not found: put the files LICENSE and NOTICE of b2d in the folder `licences` yourself')
    shutil.copy(ours / 'LICENSE', to / 'b2d.txt')
    shutil.copy(ours / 'NOTICE', to / 'b2d, parts from others.txt')


def plain_icon():
    """A red ball, for a game without an icon."""
    n = 432
    rows = b''
    for y in range(n):
        rows += b'\0'
        for x in range(n):
            far = ((x - n / 2 + .5) ** 2 + (y - n / 2 + .5) ** 2) ** .5
            rows += bytes((255, 59, 78, max(0, min(255, int((150.5 - far) * 255)))))
    part = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    return b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + part(b'IDAT', zlib.compress(rows)) + part(b'IEND', b'')


def detect_permissions(symbols):
    """Detect required Android permissions from undefined ELF symbols."""
    network = bool(re.search(r'\brecvmmsg\b', symbols))
    internet = network or bool(re.search(r'\bgetaddrinfo\b', symbols))
    mic = bool(re.search(r'\bSDL_OpenAudioDeviceStream\b', symbols))
    return {'network': network, 'internet': internet, 'mic': mic}


def manifest(a):
    env = ''.join(f'\n    <meta-data android:name={quoteattr("SDL_ENV." + e.split("=", 1)[0])} android:value={quoteattr(e.split("=", 1)[1])} />' for e in a.env)
    # Multiplayer needs multicast and wake locks. HTTP clients need INTERNET independently of multiplayer. Mic needs RECORD_AUDIO.
    wants = ['VIBRATE']
    if getattr(a, 'internet', a.network) or getattr(a, 'ads', False):
        wants.append('INTERNET')
    if a.network:
        wants += ['CHANGE_WIFI_MULTICAST_STATE', 'WAKE_LOCK']
    if getattr(a, 'mic', False):
        wants.append('RECORD_AUDIO')
    if getattr(a, 'notifications', False):
        wants.append('POST_NOTIFICATIONS')
    extra_perms = []
    if getattr(a, 'billing', False):
        extra_perms.append('com.android.vending.BILLING')
    if getattr(a, 'ads', False):
        extra_perms.append('com.google.android.gms.permission.AD_ID')
    permissions = '\n  '.join(
        [f'<uses-permission android:name="android.permission.{w}" />' for w in wants]
        + [f'<uses-permission android:name="{w}" />' for w in extra_perms]
    )
    mic_feature = '\n  <uses-feature android:name="android.hardware.microphone" android:required="false" />' if getattr(a, 'mic', False) else ''
    changes = 'layoutDirection|locale|grammaticalGender|fontScale|fontWeightAdjustment|orientation|uiMode|screenLayout|screenSize|smallestScreenSize|keyboard|keyboardHidden|navigation'
    return f'''<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package={quoteattr(a.id)}
    android:versionCode="{a.number}" android:versionName={quoteattr(a.version)}>
  <uses-feature android:glEsVersion="0x00030001" android:required="true" />
  <uses-feature android:name="android.hardware.touchscreen" android:required="false" />
  <uses-feature android:name="android.hardware.gamepad" android:required="false" />{mic_feature}
  {permissions}
  <application android:label={quoteattr(a.name)} android:icon="@mipmap/icon" android:theme="@android:style/Theme.NoTitleBar.Fullscreen"
      android:appCategory="game" android:allowBackup="true" android:extractNativeLibs="false" android:hardwareAccelerated="true">{env}
    <activity android:name="org.libsdl.app.SDLActivity" android:exported="true" android:launchMode="singleInstance" android:alwaysRetainTaskState="true"
        android:preferMinimalPostProcessing="true" android:screenOrientation="{'sensorPortrait' if a.portrait else 'sensorLandscape'}" android:configChanges="{changes}">
      <intent-filter>
        <action android:name="android.intent.action.MAIN" />
        <category android:name="android.intent.category.LAUNCHER" />
      </intent-filter>
    </activity>
  </application>
</manifest>
'''


def headset_manifest(a):
    """The same for a headset with Android inside. Each maker has a word of its own for an app that fills the room."""
    env = ''.join(f'\n    <meta-data android:name={quoteattr("SDL_ENV." + e.split("=", 1)[0])} android:value={quoteattr(e.split("=", 1)[1])} />' for e in a.env)
    wants = ['android.permission.VIBRATE', 'com.oculus.permission.HAND_TRACKING', 'org.khronos.openxr.permission.OPENXR', 'org.khronos.openxr.permission.OPENXR_SYSTEM']
    if getattr(a, 'internet', a.network) or getattr(a, 'ads', False):
        wants.append('android.permission.INTERNET')
    if a.network:
        wants += ['android.permission.CHANGE_WIFI_MULTICAST_STATE', 'android.permission.WAKE_LOCK']
    if getattr(a, 'mic', False):
        wants.append('android.permission.RECORD_AUDIO')
    if getattr(a, 'notifications', False):
        wants.append('android.permission.POST_NOTIFICATIONS')
    if getattr(a, 'billing', False):
        wants.append('com.android.vending.BILLING')
    if getattr(a, 'ads', False):
        wants.append('com.google.android.gms.permission.AD_ID')
    permissions = '\n  '.join(f'<uses-permission android:name="{w}" />' for w in wants)
    mic_feature = '\n  <uses-feature android:name="android.hardware.microphone" android:required="false" />' if getattr(a, 'mic', False) else ''
    rooms = '\n        '.join(f'<category android:name="{c}" />' for c in ('com.oculus.intent.category.VR', 'org.khronos.openxr.intent.category.IMMERSIVE_HMD', 'com.picovr.intent.category.VR', 'com.htc.intent.category.VRAPP'))
    return f'''<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package={quoteattr(a.id)}
    android:versionCode="{a.number}" android:versionName={quoteattr(a.version)} android:installLocation="auto">
  <uses-feature android:glEsVersion="0x00030001" android:required="true" />
  <uses-feature android:name="android.hardware.vr.headtracking" android:required="true" android:version="1" />
  <uses-feature android:name="android.software.xr.api.openxr" android:required="false" android:version="0x00010000" />
  <uses-feature android:name="oculus.software.handtracking" android:required="false" />
  <uses-feature android:name="android.hardware.touchscreen" android:required="false" />
  <uses-feature android:name="android.hardware.gamepad" android:required="false" />{mic_feature}
  {permissions}
  <queries>
    <provider android:authorities="org.khronos.openxr.runtime_broker;org.khronos.openxr.system_runtime_broker" />
    <intent><action android:name="org.khronos.openxr.OpenXRRuntimeService" /></intent>
    <intent><action android:name="org.khronos.openxr.OpenXRApiLayerService" /></intent>
  </queries>
  <application android:label={quoteattr(a.name)} android:icon="@mipmap/icon" android:theme="@android:style/Theme.Black.NoTitleBar.Fullscreen"
      android:appCategory="game" android:allowBackup="true" android:extractNativeLibs="false" android:hardwareAccelerated="true">{env}
    <meta-data android:name="com.oculus.supportedDevices" android:value="quest2|questpro|quest3|quest3s|vrglasses" />
    <meta-data android:name="com.oculus.vr.focusaware" android:value="true" />
    <meta-data android:name="pvr.app.type" android:value="vr" />
    <uses-native-library android:name="libopenxr.google.so" android:required="false" />
    <property android:name="android.window.PROPERTY_XR_ACTIVITY_START_MODE" android:value="XR_ACTIVITY_START_MODE_FULL_SPACE_UNMANAGED" />
    <activity android:name="org.libsdl.app.SDLActivity" android:exported="true" android:launchMode="singleTask" android:alwaysRetainTaskState="true"
        android:resizeableActivity="false" android:screenOrientation="landscape" android:configChanges="density|keyboard|keyboardHidden|navigation|orientation|screenLayout|screenSize|smallestScreenSize|uiMode|layoutDirection|locale|fontScale">
      <intent-filter>
        <action android:name="android.intent.action.MAIN" />
        <category android:name="android.intent.category.LAUNCHER" />
        {rooms}
      </intent-filter>
    </activity>
  </application>
</manifest>
'''


def pack(tools, lib, game, a, tmp):
    """The app: the game, the libraries, the files and the icon."""
    shop = a.out.suffix == '.aab'
    res, files = tmp / 'res', tmp / 'assets'
    for d in ('mipmap-xxxhdpi', 'mipmap-anydpi-v26', 'values'): (res / d).mkdir(parents=True)
    art = a.icon.read_bytes() if a.icon else plain_icon()
    for f in ('icon', 'art'): (res / f'mipmap-xxxhdpi/{f}.png').write_bytes(art)
    # New launchers cut the icon into their own form. The inset keeps the whole picture in the part that they show.
    (res / 'mipmap-anydpi-v26/icon.xml').write_text('<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android"><background android:drawable="@color/back" />'
                                                    '<foreground><inset android:drawable="@mipmap/art" android:inset="16.7%" /></foreground></adaptive-icon>')
    (res / 'values/colors.xml').write_text(f'<resources><color name="back">{a.color}</color></resources>')
    files.mkdir()
    for f in a.files:
        if f.is_absolute() or '..' in f.parts: stop(f'{f}: name the files as the game does, such as `art`')
        if f.is_dir(): shutil.copytree(f, files / f)
        elif f.is_file():
            (files / f).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(f, files / f)
        else: stop(f'there is no {f}')
    shutil.copytree(lib / 'licences', files / 'licences', dirs_exist_ok=True)
    our_licences(files / 'licences')
    if a.vr:
        with zipfile.ZipFile(fetch('openxr.aar')) as z:
            (tmp / 'openxr.so').write_bytes(z.read('jni/arm64-v8a/libopenxr_loader.so'))
            (files / 'licences/OpenXR loader.txt').write_bytes(z.read('META-INF/LICENSE'))
    (tmp / 'AndroidManifest.xml').write_text(headset_manifest(a) if a.vr else manifest(a))
    least, best = (VR_MIN, VR_TARGET) if a.vr else (MIN, TARGET)
    run(tools.parts / 'aapt2', 'compile', '--dir', res, '-o', tmp / 'res.zip')
    run(tools.parts / 'aapt2', 'link', '-I', tools.jar, '--manifest', tmp / 'AndroidManifest.xml', '--min-sdk-version', least, '--target-sdk-version', best, '-A', files, '-o', tmp / 'app.zip', tmp / 'res.zip',
        *(['--debug-mode'] if a.debug else []), *(['--proto-format'] if shop else []))
    code = [(lib / 'lib/libSDL3.so', 'lib/arm64-v8a/libSDL3.so'), (lib / 'lib/libmpg123.so', 'lib/arm64-v8a/libmpg123.so'), (game, 'lib/arm64-v8a/libmain.so')]
    if a.vr: code.append((a.loader or tmp / 'openxr.so', 'lib/arm64-v8a/libopenxr_loader.so'))
    if shop: bundle(tools, lib, code, tmp)
    else:
        with zipfile.ZipFile(tmp / 'app.zip', 'a') as z:
            z.write(lib / 'app/classes.dex', 'classes.dex', zipfile.ZIP_DEFLATED)
            # Android maps these straight from the app, so they are not compressed.
            for f, name in code: z.write(f, name, zipfile.ZIP_STORED)
        run(tools.parts / 'zipalign', '-f', '-P', 16, 4, tmp / 'app.zip', tmp / 'even.apk')
    sign(tools, a, tmp, shop)
    a.out.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(tmp / ('done.aab' if shop else 'done.apk'), a.out)


def bundle(tools, lib, code, tmp):
    """Google Play wants the parts of an app, and makes the apps for each phone itself."""
    with zipfile.ZipFile(tmp / 'app.zip') as old, zipfile.ZipFile(tmp / 'base.zip', 'w', zipfile.ZIP_DEFLATED) as new:
        for name in old.namelist(): new.writestr('manifest/' + name if name == 'AndroidManifest.xml' else name, old.read(name))
        new.write(lib / 'app/classes.dex', 'dex/classes.dex')
        for f, name in code: new.write(f, name)
    (tmp / 'bundle.json').write_text('{"optimizations": {"uncompressNativeLibraries": {"enabled": true, "alignment": "PAGE_ALIGNMENT_16K"}}}')
    run(tools.java, '-jar', fetch('bundletool.jar'), 'build-bundle', f'--modules={tmp}/base.zip', f'--output={tmp}/done.aab', f'--config={tmp}/bundle.json')


def sign(tools, a, tmp, shop):
    """Android takes no app without a signature. An update needs the same key as the app before it."""
    key, more = a.key, []
    if not key:
        key = Path.home() / '.android/debug.keystore'
        more = ['--ks-pass', 'pass:android', '--key-pass', 'pass:android', '--ks-key-alias', 'androiddebugkey']
        if not key.exists():
            key.parent.mkdir(exist_ok=True)
            run(tools.jdk / 'keytool', '-genkeypair', '-keystore', key, '-storepass', 'android', '-keypass', 'android', '-alias', 'androiddebugkey', '-keyalg', 'RSA', '-keysize', 2048, '-validity', 10000, '-dname', 'CN=Android Debug,O=Android,C=US')
    elif a.key_name: more = ['--ks-key-alias', a.key_name]
    if shop: order = [tools.jdk / 'jarsigner', '-keystore', key, *([] if a.key else ['-storepass', 'android']), tmp / 'done.aab', a.key_name if a.key else 'androiddebugkey']
    else: order = [tools.java, '-jar', tools.parts / 'lib/apksigner.jar', 'sign', '--ks', key, *more, '--out', tmp / 'done.apk', tmp / 'even.apk']
    # With a key of your own, the program asks for the password here.
    if a.key:
        if subprocess.run([str(c) for c in order]).returncode: stop('the app has no signature')
    else: run(*order)


def main():
    p = argparse.ArgumentParser(description='Make an Android app of a b2d game.')
    p.add_argument('entry', help='what you give to `blood build`, such as catch.main')
    p.add_argument('-o', dest='out', type=Path, help='the app to write, such as catch.apk. For Google Play, end it with .aab')
    p.add_argument('--files', type=Path, action='append', default=[], metavar='FOLDER', help='a folder or a file that the game loads. You can give this more than once')
    p.add_argument('--name', help='the name under the icon')
    p.add_argument('--id', help='the name of the app for Android: your web address turned around, such as org.example.catch')
    p.add_argument('--icon', type=Path, help='a square PNG, best 432 by 432')
    p.add_argument('--color', default='#0E0D12', help='the colour behind the icon')
    p.add_argument('--version', default='1.0', help='the version that players see')
    p.add_argument('--number', type=int, default=1, help='the version for Android: a higher number for each update')
    p.add_argument('--portrait', action='store_true', help='for a game that is higher than wide')
    p.add_argument('--vr', action='store_true', help='an app for a headset with Android inside, such as a Quest. Make a second one without this for phones')
    p.add_argument('--billing', action='store_true', help='opt in to Android in-app billing permission')
    p.add_argument('--ads', action='store_true', help='opt in to Android ad identifier and network permissions')
    p.add_argument('--notifications', action='store_true', help='opt in to Android POST_NOTIFICATIONS permission')
    p.add_argument('--loader', type=Path, help='with --vr: another library that finds the headset, for tests')
    p.add_argument('--key', type=Path, help='a keystore of your own, for an app that you give to players')
    p.add_argument('--key-name', help='the key in it')
    p.add_argument('--debug', action='store_true', help='let `adb` look into the app')
    p.add_argument('--env', action='append', default=[], metavar='NAME=VALUE', help='set a variable for the game, such as B2D_SHOT=60:a.png')
    p.add_argument('--run', action='store_true', help='install the app on the device at the USB cable, and start it')
    a = p.parse_args()
    short = a.entry.split('.')[0]
    a.name = a.name or short.replace('_', ' ').capitalize()
    a.id = a.id or f'org.example.{short}'
    a.out = a.out or Path(f'{short}-vr.apk' if a.vr else f'{short}.apk')
    if not re.fullmatch(r'[A-Za-z]\w*(\.[A-Za-z]\w*)+', a.id): stop(f'{a.id} is not a name for an app. It needs two or more words with points between them, such as org.example.catch')
    if not re.fullmatch(r'#[0-9A-Fa-f]{6}', a.color): stop(f'{a.color} is not a colour such as #0E0D12')
    if any('=' not in e for e in a.env): stop('write --env NAME=VALUE')
    if a.loader and not (a.vr and a.loader.is_file()): stop('--loader needs --vr and a file')
    if a.vr and a.portrait: stop('a headset has no upright screen, so --vr and --portrait do not go together')
    # Such an app has no window, so each game in it shows itself in the headset.
    if a.vr and not any(e.startswith('B2D_VR=') for e in a.env): a.env.append('B2D_VR=on')
    if a.icon and (not a.icon.is_file() or a.icon.read_bytes()[:4] != b'\x89PNG'): stop(f'{a.icon} is not a PNG file')
    if a.key and not a.key.is_file(): stop(f'there is no {a.key}')
    if a.out.suffix not in ('.apk', '.aab'): stop(f'{a.out} must end with .apk or .aab')
    if a.out.suffix == '.aab' and a.run: stop('an .aab is only for Google Play. Make an .apk to run the game')
    if a.out.suffix == '.aab' and a.key and not a.key_name: stop('an .aab with your key also needs --key-name')
    if not shutil.which('blood'): stop('no `blood` found. See https://blood-lang.org')
    tools = Tools()
    lib = libraries(tools)
    with tempfile.TemporaryDirectory(prefix='b2d-') as tmp:
        tmp = Path(tmp)
        game = tmp / 'libmain.so'
        env = {**os.environ, 'BLOOD_CC': str(compiler(tools, lib)), 'BLOOD_CPU': 'generic'}
        if subprocess.run(['blood', 'build', a.entry, '--target', 'android-arm64', '--opt', '3', '--lto', 'full', '-o', str(game)], env=env).returncode: stop('the game does not build')
        # Code that a game does not use is not in it. Inspect undefined symbols for permissions.
        syms = run(tools.bin / 'llvm-nm', '-D', '--undefined-only', game)
        perms = detect_permissions(syms)
        a.network = perms['network']
        a.internet = perms['internet']
        a.mic = perms['mic']
        pack(tools, lib, game, a, tmp)
    print(f'{a.out}: {a.out.stat().st_size / 1e6:.1f} MB')
    if a.run:
        if not tools.adb: stop('no adb found. Run: sdkmanager "platform-tools"')
        run(tools.adb, 'install', '-r', a.out)
        run(tools.adb, 'shell', 'am', 'start', '-n', f'{a.id}/org.libsdl.app.SDLActivity')
        print('it runs. To read what it writes: adb logcat -s b2d')


if __name__ == '__main__':
    main()
