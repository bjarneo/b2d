#!/bin/sh
# Compile LuaJIT, Box2D, tinyexr and their interfaces into build/native, if they changed.
set -e
cd "$(dirname "$0")/.."
out=build/native
if [ -f $out/libb2dbox.a ] && [ -f $out/libb2dlua.a ] && [ -z "$(find native vendor -newer $out/libb2dbox.a -print -quit)" ]; then exit 0; fi
mkdir -p $out
# The same CPUs as the rest of b2d. Without fused operations results stay the same as in LÖVE.
flags="-std=c++17 -O3 -DNDEBUG -march=x86-64-v3 -fPIC -fno-stack-protector -fvisibility=hidden -Ivendor -I$out/luajit/src"
if command -v llvm-ar > /dev/null; then ar=llvm-ar; else ar=ar; fi

# LuaJIT builds inside its own folder, so give it a copy.
lua() {
	rm -rf $out/luajit
	cp -r vendor/luajit $out/luajit
	make -C $out/luajit/src -j"$(nproc)" PREFIX=/usr BUILDMODE=static CC=clang HOST_CC=clang \
		CCOPT="-O3 -fomit-frame-pointer -march=x86-64-v3 -fPIC" XCFLAGS="$B2D_LUA_FLAGS" libluajit.a > $out/luajit.log 2>&1 || { tail -20 $out/luajit.log >&2; exit 1; }
	cp $out/luajit/src/libluajit.a $out/libb2dlua.a
	# A program exports what a shared library beside it asks for. This one asks for the
	# whole Lua API, so that Lua modules written in C find it in b2d. Nothing loads it.
	nm -g --defined-only $out/libb2dlua.a | awk '$3 ~ /^lua(L|JIT|open)?_/ { print "extern char " $3 "[];" ; n[++k] = $3 } END { printf "void *b2d_wants[] = {"; for (i = 1; i <= k; i++) printf "%s,", n[i]; print "};" }' > $out/wants.c
	clang -shared -fPIC -w -fuse-ld=lld -Wl,-soname,libb2dasks.so $out/wants.c -o $out/libb2dasks.so
	echo 'INPUT(AS_NEEDED(-lb2dasks))' > $out/libb2dwants.so
}
clang++ $flags -w -c native/exr.cpp -o $out/exr.o &
exr=$!
# Box2D's interface needs luajit.h, which this makes.
lua
clang++ $flags -fno-rtti -ffp-contract=off -ftls-model=initial-exec -c native/box2d.cpp -o $out/box2d.o
wait $exr
rm -f $out/libb2dbox.a
$ar rcs $out/libb2dbox.a $out/box2d.o $out/exr.o
