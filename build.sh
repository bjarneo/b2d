#!/bin/sh
# Build b2d into build/b2d. Other flags go to `blood build`, such as --symbols.
set -e
cd "$(dirname "$0")"
export PATH="$PATH:$HOME/.blood/bin"
for tool in luajit blood clang clang++ ld.lld; do
	command -v "$tool" > /dev/null || { echo "b2d needs $tool to build." >&2; exit 1; }
done
mkdir -p build
luajit tools/gen.lua
native/build.sh
blood build b2d.main --opt 3 --lto full -o build/b2d "$@"
