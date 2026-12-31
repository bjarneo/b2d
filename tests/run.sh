#!/bin/sh
# Build and run every test without a window or speakers. Give it a folder to keep the pictures.
set -e
cd "$(dirname "$0")/.."
export SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy
plays=$PWD/tests/menus/plays.sh
make_maps=$PWD/tests/maps/make.py
rider=$PWD/examples/snow3d/data/rider.glb
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
export XDG_DATA_HOME="$out/data"
python3 tools/check_c.py
blood test b2d
for t in pictures crowds shaders space lights sounds world solid3 files things menus maps nights models net; do blood build $t.main --lto thin -o "$out/$t"; done
games='hello prowl orbs tumble swarm horde koi cavern dunes drift siege hop pulse gems hello3d snow3d wreck3d floe'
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
for e in $games; do B2D_SHOT=60:$e.png ./$e & pids="$pids $!"; done
for job in $pids; do wait "$job"; done
# These measure time, so they run alone.
./net
"$several" ./net
if [ -n "$1" ]; then cp ./*.png "$1"; fi
echo "all tests passed"
