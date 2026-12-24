# Package your game

## One file: `.b2d`

```sh
b2d --pack mygame
```

This makes `mygame.b2d` in the current folder. To select another name, add it:

```sh
b2d --pack mygame releases/mygame-1.0.b2d
```

Start it with `b2d mygame.b2d`.

`main.lua` must be at the top of the folder. b2d leaves out files and folders with a name that starts with a dot, such as `.git`.
The same files always give exactly the same `.b2d` file.

A `.b2d` file is a zip archive. You can open it with each zip program, and you can also make it with one:

```sh
cd mygame && zip -9 -r ../mygame.b2d .
```

b2d also starts `.love` files, which have the same format.

## One program

```sh
b2d --fuse mygame
./mygame.run
```

This makes a program with b2d and the game inside. The player does not need b2d, but these libraries must be on the computer:
SDL3, FreeType, libvorbis, libtheora, mpg123 and libglvnd. Most desktop systems have them, or have packages for them.

A fused game keeps its saves in `~/.local/share/<identity>`, not in `~/.local/share/love/<identity>`.

The folder can also be a `.b2d` or `.love` file: `b2d --fuse mygame.b2d`.

## Before you share

- Set `c.identity` and `c.window.title` in `conf.lua`.
- Start the packed file, not only the folder.
- Start it from another folder. This finds paths that work only on your computer.
- Look at the size. Images as PNG and music as Ogg make a small file.
- Include the licences of the fonts, pictures and sounds that you use.
- If you share a fused program, include the file `NOTICE` from b2d.
