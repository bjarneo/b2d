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
check() { # the test, its last words, and its files
	t=$1 words=$2 id=org.b2d.test.$1
	shift 2
	python3 tools/android.py "$t.main" --id "$id" --debug "$@" -o "$out/$t.apk"
	adb install -r "$out/$t.apk" > /dev/null
	adb logcat -c
	adb shell am start -S -W -n "$id/org.libsdl.app.SDLActivity" > /dev/null
	n=0
	until adb logcat -d -s SDL b2d | grep -qE 'Finished main|blood trap'; do
		n=$((n + 1)); [ $n -lt 90 ] || break
		sleep 1
	done
	adb logcat -d -s b2d > "$out/$t.txt"
	adb uninstall "$id" > /dev/null
	if ! grep -q "$words" "$out/$t.txt"; then cat "$out/$t.txt"; echo "$t failed"; exit 1; fi
	echo "$t passed"
}
check files 'files ok' --files art
check sounds 'sound ok' --files tone.wav --files tone.ogg --files tone.mp3 --files workspace.blood
check world 'physics ok'
check crowds 'crowds ok'
rm -r "$out"
echo "all tests for Android passed"
