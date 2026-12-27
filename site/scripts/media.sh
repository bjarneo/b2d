#!/bin/sh
# Get the films and pictures of the page. They live in a release, so that a clone of b2d stays small.
set -e
cd "$(dirname "$0")/.."
mkdir -p public/media
# The other two have the films of Kanada Knut, RÅLUDO and Cannon, and these games themselves for Android and Linux.
for f in v0.11.0/site-media v0.6.0/knut-media v0.11.0/raludo-cannon-media; do
  curl -fsSL "https://github.com/bjarneo/b2d/releases/download/$f.tar" | tar x -C public/media
done
ls public/media | wc -l
