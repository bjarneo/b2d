# Share your game

A `.b2d` file is your whole game in one file: the program, the images, the sounds and the fonts. A player starts it. There is nothing to unpack.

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

- Linux with an x86-64 processor that has AVX2.
- A graphics driver with OpenGL 4.5.
- The libraries SDL 3, FreeType, libvorbis and mpg123.

On Arch Linux:

```sh
sudo pacman -S --needed sdl3 freetype2 libvorbis mpg123 libglvnd
```

Tell your players this command.

A program also needs a C library that is not older than the one on your computer. Build on the oldest system that you want to support.
