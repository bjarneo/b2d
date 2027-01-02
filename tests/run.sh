#!/bin/sh
# Build and run every test without a window or speakers. Give it a folder to keep the pictures.
set -e
cd "$(dirname "$0")/.."
export SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy
plays=$PWD/tests/menus/plays.sh
make_maps=$PWD/tests/maps/make.py
play_vr=$PWD/tests/vr/play.sh
tunes_said=$PWD/tests/tunes/said.txt
play_shared=$PWD/tests/share/play.py
rider=$PWD/examples/snow3d/data/rider.glb
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
export XDG_DATA_HOME="$out/data"
python3 tools/check_c.py
python3 tests/android_manifest.py
blood test b2d b2d_rpg b2d_dialogue b2d_procgen
for t in pictures crowds shaders space lights sounds world solid3 files things tunes menus maps nights models net vr share; do blood build $t.main --lto thin -o "$out/$t"; done
games='hello prowl orbs tumble swarm horde koi cavern dunes drift siege hop pulse gems hello3d snow3d wreck3d floe cans'
# A headset for the test of OpenXR.
cc -shared -fPIC -O1 -Wall -Werror -Ivendor/openxr/include tests/vr/runtime.c -o "$out/headset.so" -lm
echo '{ "file_format_version": "1.0.0", "runtime": { "library_path": "./headset.so" } }' > "$out/headset.json"
# Nothing goes to the network: only from program to program on this computer.
export B2D_NET=here
several=$PWD/tests/net/several.sh
for e in $games; do blood build $e.main --lto thin -o "$out/$e"; done
cd "$out"
cp "$rider" .
mkdir -p art/deep
ffmpeg -loglevel error -f lavfi -i sine=frequency=440:duration=0.7 -ar 44100 tone.wav
ffmpeg -loglevel error -i tone.wav tone.ogg
ffmpeg -loglevel error -i tone.wav tone.mp3
ffmpeg -loglevel error -f lavfi -i color=red:size=32x16 -frames:v 1 art/deep/a.png
cp tone.wav art/
echo "not a sound" > workspace.blood
B2D_PACK=art:files.b2d ./files
# What is where, in a film: only for a program that asks. The line has no change that another tool sees.
B2D_THINGS=1 B2D_FILM=1:things.y4m ./things
sed -n '2p;2q' things.y4m > said
echo 'FRAME XPlain=50,25,100,40 X50%25%20%3D%20%C3%B6=0,0,1,1 XEdge=-10,-10,20,20 XCamera=310,170,20,20 XTurned=95,100,5,20 XMirror=80,100,20,5 XCanvas=20,20,40,40 XCanvas%20camera=320,180,40,40 XCanvas%20reset=20,20,40,40' | cmp - said
B2D_FILM=1:things.y4m ./things
test "$(sed -n '2p;2q' things.y4m)" = FRAME
# Numbers that change while the program runs, and time that stands still: by the frame, from a file, and from a pipe.
B2D_KEYS="1:tune:Ada%27s%20slime:%20push=900.5 2:+W 3:tune:Size=9 4:hold 6:step 8:go 8:-W 10:tune:Size= 10:tune:Size=x 10:tune:Size=nan 10:tune:Nobody=4" B2D_FILM=12:/dev/null ./tunes > said
cmp "$tunes_said" said
B2D_THINGS=1 B2D_KEYS="1:tune:Size=1.25" B2D_FILM=1:tunes.y4m ./tunes > said
test "$(sed -n '2p;2q' tunes.y4m)" = 'FRAME XSize=1.25:0.5:2 XAda%27s%20slime:%20push=820:200:2000'
printf 'tune:Size=1.5 +W\nhold\nstep\nstep\ntune:Size=2' > words
B2D_LIVE=words B2D_FILM=4:/dev/null ./tunes > said
test "$(sed -n '4p' said)" = '4 820.0 1.5 2.0 W'
mkfifo live
(exec 3<> live; echo 'tune:Size=1.75' >&3; B2D_LIVE=live B2D_FILM=2:/dev/null ./tunes > said)
test "$(sed -n '1p' said)" = '1 820.0 1.75 1.0 -'
# A game that another program shows and plays.
python3 "$play_shared" ./share
B2D_GL=es python3 "$play_shared" ./share
rm -r art
pids=""
bg() { "$@" & pids="$pids $!"; }
bg ./files.b2d
bg "$plays" ./menus
(mkdir tiled && cd tiled && python3 "$make_maps" maps > /dev/null && ../maps) & pids="$pids $!"
bg ./nights
(mkdir nightes && cd nightes && B2D_GL=es ../nights) & pids="$pids $!"
bg ./world
bg ./solid3
bg ./pictures
bg ./crowds
bg ./shaders
(mkdir es && cd es && B2D_GL=es ../crowds && B2D_GL=es ../shaders 2> log && ! grep -A3 'a short shader' log) & pids="$pids $!"
bg ./sounds
# 3D on both kinds of OpenGL. The driver looks for mistakes in the calls.
(mkdir space45 && cd space45 && cp "$rider" . && B2D_CHECK=1 B2D_GL=45 ../space 2> log && B2D_CHECK=1 B2D_GL=45 ../lights 2>> log && ! grep 'has a mistake\|a program for' log) & pids="$pids $!"
(mkdir spacees && cd spacees && cp "$rider" . && B2D_CHECK=1 B2D_GL=es ../space 2> log && B2D_CHECK=1 B2D_GL=es ../lights 2>> log && ! grep 'has a mistake\|a program for' log) & pids="$pids $!"
# And as a chip that cannot take a list of orders.
(mkdir spaceplain && cd spaceplain && cp "$rider" . && B2D_CHECK=1 B2D_GL=es B2D_LISTS=0 ../space 2> log && B2D_CHECK=1 B2D_GL=es B2D_LISTS=0 ../lights 2>> log && ! grep 'has a mistake\|a program for' log) & pids="$pids $!"
(mkdir models45 && cd models45 && cp "$rider" . && B2D_CHECK=1 B2D_GL=45 ../models 2> log && ! grep 'has a mistake\|a program for' log) & pids="$pids $!"
(mkdir modelses && cd modelses && cp "$rider" . && B2D_CHECK=1 B2D_GL=es ../models 2> log && ! grep 'has a mistake\|a program for' log) & pids="$pids $!"
# For both eyes of a headset: on the screen, and through OpenXR with images of both kinds.
for way in '45 1' 'es 1' 'es 0'; do
    set -- $way
    (mkdir "vr$1$2" && cd "vr$1$2" && B2D_CHECK=1 B2D_GL=$1 B2D_LISTS=$2 "$play_vr" ../vr 2> log && ! grep 'has a mistake\|a program for' log) & pids="$pids $!"
done
for way in '45 srgb' 'es srgb' '45 rgba8' 'es rgba8'; do
    set -- $way
    (mkdir "xr$1$2" && cd "xr$1$2" && XR_RUNTIME_JSON="$out/headset.json" B2D_CHECK=1 B2D_GL=$1 B2D_TEST_FORM=$2 ../vr 2> log && test "$(grep -c 'sees E03040 ahead\|sees 30C060 above' log)" = 8 && test "$(grep -c 'shakes hand [01], 25 of 100, for 40 ms' log)" = 2 && ! grep 'has a mistake\|a program for\|does not work' log) & pids="$pids $!"
done
for e in $games; do B2D_SHOT=60:$e.png ./$e & pids="$pids $!"; done
for job in $pids; do wait "$job"; done
# These measure time, so they run alone.
./net
"$several" ./net
# A program that starts the game can say that there is no network.
B2D_NET=none ./net 2>&1 | grep -q NoNetwork
if [ -n "$1" ]; then cp ./*.png "$1"; fi
# Run automated browser and WebXR tests when wasm-ld, node, and Chromium are present.
cd - > /dev/null
if [ "${B2D_SKIP_BROWSER:-0}" != "1" ] && command -v wasm-ld >/dev/null 2>&1 && command -v node >/dev/null 2>&1 && (command -v chromium >/dev/null 2>&1 || command -v google-chrome >/dev/null 2>&1 || [ -n "$CHROME" ]); then
    python3 tools/web.py hello.main --dev -o "$out/web-hello"
    node tests/web/browser.mjs "$out/web-hello"
    python3 tools/web.py vr.main --dev -o "$out/web-vr"
    node tests/vr/browser.mjs "$out/web-vr"
fi
# Run Android device/emulator suite automatically when an adb device is attached.
if [ "${B2D_RUN_ANDROID:-0}" = "1" ] && command -v adb >/dev/null 2>&1 && adb devices | awk 'NR>1 && $2=="device"{found=1} END{exit !found}'; then
    sh tests/android.sh
fi
echo "all tests passed"
