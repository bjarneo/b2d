#!/bin/sh
# Draw enough to go around the vertex ring many times, with meshes in between, and check
# that every picture is the same: tests/ring.sh path/to/b2d
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
dir=$(cd "$(dirname "$0")" && pwd)/ring
for n in 100 1000 3000 9000 30000 70000; do timeout 20 "$1" "$dir" $n || exit 1; done
