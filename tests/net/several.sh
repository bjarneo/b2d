#!/bin/sh
# One game with a program for each player, over a bad network of this computer: one host, four guests and one who comes late.
# Then the host is stopped without a word, and another player takes over. Give it the program `net`.
set -e
export B2D_NET=${B2D_NET:-here,loss=20,delay=60,jitter=20,double=5}
"$1" host & host=$!
# Nothing of this test stays behind, also when it fails.
trap 'kill -9 $(jobs -p) 2> /dev/null || true' EXIT
guests=
for i in 1 2 3 4; do "$1" guest & guests="$guests $!"; done
sleep 4
"$1" guest & guests="$guests $!"
sleep 4
kill -9 $host
for guest in $guests; do wait "$guest"; done
echo "several programs ok"
