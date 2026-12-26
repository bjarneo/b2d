#!/bin/sh
# Get the films and pictures of the page. They live in a release, so that a clone of b2d stays small.
set -e
cd "$(dirname "$0")/.."
mkdir -p public/media
curl -fsSL https://github.com/bjarneo/b2d/releases/download/v0.6.0/site-media.tar | tar x -C public/media
ls public/media | wc -l
