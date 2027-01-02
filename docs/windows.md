# Make a Windows program

Your game also runs on 64-bit Windows 10 and 11. You do not change the code: one command makes a Windows program of it, on your Linux computer.

```sh
python3 tools/windows.py catch.main --files art -o catch.zip
```

The archive holds a folder with `Catch.exe`, two libraries (`SDL3.dll` and `libmpg123-0.dll`) and the licences of what is inside. A player unpacks it and starts the program. There is nothing to install.

Blood calls its Windows part experimental, and this part of b2d is new too. So try your game on a real Windows computer before you share it.

## Get the tools one time

You need Python 3, and these things:

1. **clang, LLVM and lld.** On Arch Linux: `sudo pacman -S --needed clang llvm lld`.
2. **The headers and libraries of Windows.** They belong to Microsoft, and they come from there, under the [licence of the Visual Studio Build Tools](https://go.microsoft.com/fwlink/?LinkId=2086102). Read it. If you accept it, add `--accept-microsoft-licence` to your first command. The tool then gets them with [xwin](https://github.com/Jake-Shadle/xwin): about 1 GB. If you have them already, tell the tool where: `--microsoft FOLDER`.
3. **The tool of b2d.** It is one file. Put it in the folder of your game:

   ```sh
   mkdir -p tools
   curl -L -o tools/windows.py https://github.com/bjarneo/b2d/raw/v0.17.1/tools/windows.py
   ```

The first run also downloads SDL, FreeType, Vorbis and mpg123. That takes a minute. After that, a Windows program takes about as long as a normal build.

## Make the program

```sh
python3 tools/windows.py catch.main --files art --name "Catch" --icon icon.png --version 1.2 -o catch.zip
```

- `catch.main` is what you give to `blood build`.
- `--files art` puts the folder `art` in the program, as in [a `.b2d` file](sharing.md). Load files with the same names as before: `g.load_image("art/hero.png")`.
- `--icon` is an `.ico` file, or a square PNG of at most 256 by 256 pixels. An `.ico` file can hold a picture for each size.
- `--licences art/LICENCES.md` puts your own licences next to those of b2d.
- `-o` can also be a folder. That is good for tests.

Your game needs b2d v0.16.0 or newer. Blood builds no C code of a package from the net for Windows, because the headers of Windows contain assembly. So the tool copies your game to a temporary folder, with the b2d of your `package.lock` beside it, and builds both there. Another package from the net with C code does not work on Windows.

`python3 tools/windows.py --help` shows the rest.

## Try it

[Wine](https://www.winehq.org) starts many Windows programs on Linux, and also a game with b2d:

```sh
python3 tools/windows.py catch.main --files art -o try && wine try/Catch.exe
```

Wine is not Windows. It uses the graphics driver of your Linux computer, so it does not tell you how a driver on Windows does.

## What the player needs

- 64-bit Windows 10 or 11.
- A processor with AVX2. That is most PCs since 2013. For all 64-bit processors, build with `BLOOD_CPU=generic`.
- A graphics driver with OpenGL 4.5. The drivers of NVIDIA, AMD and Intel have it. If a computer does not, the player sees a small window that tells why the game cannot start.
- For a game with [`vr: true`](vr.md), a headset and its software, such as SteamVR. Without it, the game starts in its window.

Windows does not know who made your program. So it can show "Windows protected your PC" at the first start. The player clicks **More info** and then **Run anyway**. Only a program with a paid signature starts without that question.

## What is different on Windows

| | |
|---|---|
| Text that a game prints | A game has no window for text. What it prints, and why it stopped, is in `%TEMP%\Catch.log`: the name of the program, and `.log`. With `--console`, the game opens a window for text |
| Saved files | `%APPDATA%`, in a folder with the title of the game |
| Network | Games on Windows, Linux and Android play together. Windows asks the player one time if the game can use the network |
| A laptop with two graphics chips | The game asks for the fast one |
| `Http` with `https://` | Supported through Windows WinHTTP and the system certificate store |
| `g.touchpad_always` | It does nothing: Windows has its own setting for the touchpad |

## Work on a Windows computer

You can also build and play on Windows itself, without Linux. `tools\windows.ps1` runs `blood` with the libraries of b2d. Install these one time:

1. **[Blood](https://blood-lang.org) 0.0.22.** Download its [`install.ps1`](https://blood-lang.org/install.ps1), read it, and run it with `-Version 0.0.22`.
2. **The headers and libraries of Windows**, from the Visual Studio Build Tools:

   ```powershell
   winget install Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.22621"
   ```

3. **[MSYS2](https://www.msys2.org)**, and in its window:

   ```sh
   pacman -S --needed mingw-w64-ucrt-x86_64-{clang,lld,sdl3,freetype,libvorbis,mpg123}
   ```

   If MSYS2 is not in `C:\msys64`, set `B2D_MSYS2` to its folder.

Then play, in the folder of b2d:

```powershell
powershell -ExecutionPolicy Bypass -File tools\windows.ps1 pkg fetch
powershell -ExecutionPolicy Bypass -File tools\windows.ps1 run swarm.main --release
powershell -ExecutionPolicy Bypass -File tools\windows.ps1 build swarm.main --release -o out\swarm.exe
```

After a `build` with `-o`, the DLL files that the program needs are next to it. After an update of MSYS2, `tools\windows.ps1 libraries` takes the new ones. `tools\windows.ps1 test b2d` runs the tests of b2d. One of them opens the window of Windows to choose a file: close it, or the test fails after 30 seconds.

To share a game, `tools\windows_zip.ps1` makes the same archive as `tools/windows.py` does on Linux, with only two DLL files. The first time it downloads and builds the libraries:

```powershell
powershell -ExecutionPolicy Bypass -File ..\b2d\tools\windows_zip.ps1 catch.main -Files art -Name Catch -Icon icon.ico -Version 1.2 -Out catch.zip
```
