#!/bin/sh
# Get the films, pictures, and playable WebAssembly games of the page. They live in releases so a clone of b2d stays small.
set -e
cd "$(dirname "$0")/.."
mkdir -p public/media public/play
# The other two have the films of Kanada Knut, RÅLUDO and Cannon, and these games themselves for Android and Linux.
for f in v0.11.0/site-media v0.6.0/knut-media v0.11.0/raludo-cannon-media; do
  curl -fsSL "https://github.com/bjarneo/b2d/releases/download/$f.tar" | tar x -C public/media
done
if curl -fsSL "https://github.com/bjarneo/b2d/releases/download/v0.14.0/web-games.tar" -o /tmp/web-games.tar; then
  tar x -C public/play -f /tmp/web-games.tar
  rm -f /tmp/web-games.tar
else
  echo "media.sh: v0.14.0/web-games.tar not published yet; skipping public/play"
fi
ls public/media | wc -l
ls public/play | wc -l
