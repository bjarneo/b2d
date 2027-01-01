#!/bin/sh
# Run the tests that need no computer on the phone or the emulator at `adb`. Turn its screen on first.
set -e
cd "$(dirname "$0")/.."
trap 'rm -rf art tone.wav tone.ogg tone.mp3' EXIT
mkdir -p art/deep
ffmpeg -y -loglevel error -f lavfi -i sine=frequency=440:duration=0.7 -ar 44100 tone.wav
ffmpeg -y -loglevel error -i tone.wav tone.ogg
ffmpeg -y -loglevel error -i tone.wav tone.mp3
ffmpeg -y -loglevel error -f lavfi -i color=red:size=32x16 -frames:v 1 art/deep/a.png
cp tone.wav art/
out=$(mktemp -d)

# A game gets b2d from the net, where Blood has stricter rules. The last commit stands in for that here.
if [ -d .git ]; then
	mkdir -p "$out/catch/src"
	git clone -q --bare . "$out/b2d.git"
	git -C "$out/b2d.git" tag -f now HEAD > /dev/null
	python3 - "$out" <<- 'end'
		import re, sys
		out = sys.argv[1]
		code = [c for _, c in re.findall(r'```(\w+)\n(.*?)```', open('docs/getting-started.md').read(), re.S)]
		package = next(c for c in code if c.startswith('Package'))
		package = re.sub(r'url: ".*?", tag: ".*?"', f'url: "file://{out}/b2d.git", tag: "now"', package)
		open(f'{out}/catch/package.blood', 'w').write(package)
		open(f'{out}/catch/src/main.blood', 'w').write([c for c in code if c.startswith('namespace')][-1])
	end
	tool=$PWD/tools/android.py
	(cd "$out/catch" && blood pkg lock > /dev/null && python3 "$tool" catch.main -o catch.apk)
	echo "the game of Get started passed"
fi

check() { # the test, its last words, and its files
	t=$1 words=$2 id=org.b2d.test.$1
	shift 2
	python3 tools/android.py "$t.main" --id "$id" --debug "$@" -o "$out/$t.apk"
	adb install -r "$out/$t.apk" > /dev/null
	adb logcat -c
	adb shell am start -S -W -n "$id/org.libsdl.app.SDLActivity" > /dev/null
	n=0
	until adb logcat -d -s SDL b2d | grep -qE 'Finished main|blood trap'; do
		n=$((n + 1)); [ $n -lt 120 ] || break
		sleep 1
	done
	adb logcat -d -s b2d > "$out/$t.txt"
	adb uninstall "$id" > /dev/null
	if ! grep -q "$words" "$out/$t.txt"; then cat "$out/$t.txt"; echo "$t failed"; exit 1; fi
	if grep -A3 'a short shader' "$out/$t.txt"; then echo "$t: the driver refused a short shader"; exit 1; fi
	echo "$t passed"
}
check files 'files ok' --files art
check sounds 'sound ok' --files tone.wav --files tone.ogg --files tone.mp3 --files workspace.blood
check world 'physics ok'
check solid3 'physics in 3D ok'
check crowds 'crowds ok'
check shaders 'shaders ok'
# Only inside the phone: nothing goes to the network.
check net 'net ok' --env B2D_NET=here
# The app for a headset, on a device that is none: a strict stand-in takes the place of the library that finds headsets.
clang=$(ls "${ANDROID_HOME:-$HOME/Android/Sdk}"/ndk/*/toolchains/llvm/prebuilt/*/bin/aarch64-linux-android29-clang | tail -1)
"$clang" -shared -fPIC -O1 -Wall -Werror -Ivendor/openxr/include tests/vr/runtime.c -o "$out/headset.so" -lm -llog -lEGL
for form in srgb rgba8; do
	check vr 'vr ok' --vr --loader "$out/headset.so" --env B2D_VR=on --env B2D_TEST_FORM=$form
	if grep 'has a mistake\|does not work' "$out/vr.txt" || [ "$(grep -c 'sees E03040 ahead\|sees 30C060 above' "$out/vr.txt")" != 8 ]; then cat "$out/vr.txt"; echo "the pictures for the headset are wrong"; exit 1; fi
done
rm -r "$out"
echo "all tests for Android passed"
