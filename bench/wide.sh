#!/bin/sh
# wide.sh b2d love [tests...]: how many times faster b2d is than LÖVE, for many kinds of work.
b2d=$1; love=$2; shift 2; dir=$(cd "$(dirname "$0")" && pwd)/wide
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_AUDIODRIVER=dummy ALSOFT_DRIVERS=null
out=$(mktemp -d); trap 'rm -r "$out"' EXIT
[ -n "$BASE" ] && [ -f "$BASE" ] && [ $# -eq 0 ] && cp "$BASE" "$out/l" || timeout 100 "$love" "$dir" "$@" > "$out/l" 2> /dev/null
[ -n "$BASE" ] && [ $# -eq 0 ] && cp "$out/l" "$BASE"
timeout 100 "$b2d" "$dir" "$@" > "$out/b"
awk 'NR==FNR { v[substr($0, 1, 16)] = $NF; next } { n = substr($0, 1, 16); if (n in v) printf "%s %12.1f %12.1f %8.1fx%s\n", n, v[n], $NF, v[n] / $NF, v[n] < $NF ? "  SLOWER" : ""; else print n, "only in b2d", $NF }' "$out/l" "$out/b"
