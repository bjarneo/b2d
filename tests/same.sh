#!/bin/sh
# Compare b2d with LÖVE 11.5: tests/same.sh path/to/b2d path/to/love [parts]
# Prints the lines that differ. '<' is LÖVE's, '>' is b2d's.
here=$(cd "$(dirname "$0")" && pwd)
b2d=$1 love=$2; shift 2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ALSOFT_DRIVERS=null
XDG_DATA_HOME=$tmp/l timeout 50 "$love" "$here/same" "$@" > "$tmp/love.txt" 2>&1 &
XDG_DATA_HOME=$tmp/n timeout 50 "$b2d" "$here/same" "$@" > "$tmp/b2d.txt" 2>&1
wait
wc -l < "$tmp/love.txt"
diff "$tmp/love.txt" "$tmp/b2d.txt" && echo same
