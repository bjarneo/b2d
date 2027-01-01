# Share your game

A `.b2d` file is your whole game in one file: the program, the images, the sounds and the fonts. A player starts it. There is nothing to unpack.

For Windows, [make a Windows program](windows.md). For phones and tablets, [make an Android app](android.md). For a headset with Android inside, [make an app for headsets](vr.md#an-app-for-headsets).

## Make the file

Build the game. Then let it pack itself with the folder of its files:

```sh
blood build catch.main --opt 3 --lto full -o catch
B2D_PACK=art:catch.b2d ./catch
```

`art` is the folder and `catch.b2d` is the new file. Start it to test it:

```sh
./catch.b2d
```

Test it in another folder. Then you know that no file is missing.

Load files with the same names as before: `g.load_image("art/hero.png")` works in both.

A game without files needs only the program.

## What the player needs

- Linux with the kind of processor that you built for.
- A graphics driver with OpenGL 4.5 or OpenGL ES 3.1. b2d takes the one that is there.
- The libraries SDL 3, FreeType, libvorbis and mpg123.

On Arch Linux:

```sh
sudo pacman -S --needed sdl3 freetype2 libvorbis mpg123 libglvnd
```

Tell your players this command.

A program also needs a C library that is not older than the one on your computer. Build on the oldest system that you want to support.

## Build for other computers

Without a setting, the compiler makes a program for processors with AVX2. That is most PCs since 2013. For all x86-64 processors, set `BLOOD_CPU`:

```sh
BLOOD_CPU=generic blood build catch.main --release -o catch
```

## Handhelds and other ARM computers

b2d also runs on 64-bit ARM. Many handhelds have such a processor, and their drivers have OpenGL ES 3.1.

You can build on the ARM computer itself. The commands are the same. Set `BLOOD_CPU=generic` there also, because small handhelds have an older kind of ARM.

You can also build on your PC. For that you need `clang`, `lld` and a folder with the headers and libraries of the ARM system. Make a small script `arm-cc`:

```sh
#!/bin/sh
exec clang --sysroot=/path/to/arm-system --gcc-toolchain=/path/to/arm-system/usr -fuse-ld=lld "$@"
```

Then:

```sh
BLOOD_CC=./arm-cc BLOOD_CPU=generic blood build catch.main --target linux-arm64 --release -o catch-arm
```

Pack the files on the ARM computer, or on your PC with [QEMU](https://www.qemu.org):

```sh
B2D_PACK=art:catch-arm.b2d qemu-aarch64 -L /path/to/arm-system ./catch-arm
```

A handheld has a small screen and no mouse or keyboard:

- Let the player do everything with the gamepad. Ask `g.has_pad(0)` which keys to show.
- Keep text large enough. `g.readable()` is the smallest size that people can read on this screen: `g.font_size(std.f32.max(16.0, g.readable()))`.
- Look at the game in that size: `B2D_SIZE=640x480 ./catch`.
