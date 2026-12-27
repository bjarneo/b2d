#!/bin/sh
# Get the films and pictures of the page. They live in a release, so that a clone of b2d stays small.
set -e
cd "$(dirname "$0")/.."
mkdir -p public/media
# knut-media.tar has the film of Kanada Knut, and the game itself for Android and Linux.
for f in site-media knut-media; do
  curl -fsSL "https://github.com/bjarneo/b2d/releases/download/v0.6.0/$f.tar" | tar x -C public/media
done
ls public/media | wc -l
