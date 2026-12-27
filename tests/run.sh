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
blood test b2d
for t in pictures crowds shaders space lights sounds world solid3 files; do blood build $t.main --lto thin -o "$out/$t"; done
games='hello orbs tumble swarm horde koi cavern dunes drift siege hop pulse gems hello3d snow3d wreck3d'
# Nothing goes to the network: only from program to program on this computer.
export B2D_NET=here
for t in pictures crowds shaders space sounds world files net; do blood build $t.main --lto thin -o "$out/$t"; done
games='hello orbs tumble swarm horde koi cavern dunes drift siege hop pulse gems hello3d snow3d floe'
several=$PWD/tests/net/several.sh
for t in pictures crowds shaders space lights sounds world files models; do blood build $t.main --lto thin -o "$out/$t"; done
games='hello orbs tumble swarm horde koi cavern dunes drift siege hop pulse gems hello3d snow3d'
for t in pictures crowds shaders space sounds world files menus maps nights; do blood build $t.main --lto thin -o "$out/$t"; done
games='hello prowl orbs tumble swarm horde koi cavern dunes drift siege hop pulse gems hello3d snow3d'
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
rm -r art
./files.b2d & ./world & ./solid3 & ./pictures & ./crowds & ./shaders & (mkdir es && cd es && B2D_GL=es ../crowds && B2D_GL=es ../shaders 2> log && ! grep -A3 'a short shader' log) & ./sounds &
./files.b2d & "$plays" ./menus & (mkdir tiled && cd tiled && python3 "$make_maps" maps > /dev/null && ../maps) & ./nights & (mkdir nightes && cd nightes && B2D_GL=es ../nights) & ./world & ./pictures & ./crowds & ./shaders & (mkdir es && cd es && B2D_GL=es ../crowds && B2D_GL=es ../shaders 2> log && ! grep -A3 'a short shader' log) & ./sounds &
# 3D on both kinds of OpenGL. The driver looks for mistakes in the calls.
(mkdir space45 && cd space45 && cp "$rider" . && B2D_CHECK=1 B2D_GL=45 ../space 2> log && B2D_CHECK=1 B2D_GL=45 ../lights 2>> log && ! grep 'has a mistake\|a program for' log) &
(mkdir spacees && cd spacees && cp "$rider" . && B2D_CHECK=1 B2D_GL=es ../space 2> log && B2D_CHECK=1 B2D_GL=es ../lights 2>> log && ! grep 'has a mistake\|a program for' log) &
# And as a chip that cannot take a list of orders.
(mkdir spaceplain && cd spaceplain && cp "$rider" . && B2D_CHECK=1 B2D_GL=es B2D_LISTS=0 ../space 2> log && B2D_CHECK=1 B2D_GL=es B2D_LISTS=0 ../lights 2>> log && ! grep 'has a mistake\|a program for' log) &
(mkdir models45 && cd models45 && cp "$rider" . && B2D_CHECK=1 B2D_GL=45 ../models 2> log && ! grep 'has a mistake\|a program for' log) &
(mkdir modelses && cd modelses && cp "$rider" . && B2D_CHECK=1 B2D_GL=es ../models 2> log && ! grep 'has a mistake\|a program for' log) &
for e in $games; do B2D_SHOT=60:$e.png ./$e & done
for job in $(jobs -p); do wait "$job"; done
# These measure time, so they run alone.
./net
"$several" ./net
if [ -n "$1" ]; then cp ./*.png "$1"; fi
echo "all tests passed"
