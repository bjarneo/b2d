# Solve problems

## Messages

| Message | What to do |
|---|---|
| `NoWindow` | The system could not open a window. The message has its reason. |
| `OldDriver` | Update the graphics driver. b2d needs OpenGL 4.5 or OpenGL ES 3.1. |
| `NoFile` | Check the name and the folder. Large and small letters are different. |
| `BadFile` | Save the file in another format, such as PNG or Ogg. |
| `BadModel` | The message has the reason, such as a file that is missing next to a `.gltf` file. For `KHR_draco_mesh_compression`, export the model without compression. See [Models from files](models.md). |
| `BadShader` | The message tells the line and the mistake. |
| `service_wiring`, from the compiler | Add `needs { b2d.Host }` to the function. |
| `linear_not_consumed`, from the compiler | Write `defer g.close()` after `open`. Do the same for a `World`. |

## The game does not build

| Message | What to do |
|---|---|
| `blood: command not found` | Add the compiler to your path. See [Install](../README.md#install). |
| `could not start clang` | Install `clang` and `lld`. |
| `external dependency needs blood pkg lock` | Run `blood pkg lock` in the folder of the game. |
| `source was superseded by a newer owner` | Two builds ran in one folder at the same time. Build again. |

## Nothing is on the screen

- Set the colour before you draw. A colour with alpha 0 cannot be seen.
- Check the order. A large box that you draw last hides everything.
- Call `g.reset()` after `g.camera`, before you draw the score.
- Check that `pop` comes after each `push`.

## The picture is wrong on one computer

b2d draws with OpenGL 4.5. If the driver does not have it, b2d draws with OpenGL ES 3.1. The pictures are the same. To find the driver that has the mistake, try each of them:

```sh
B2D_GL=45 ./mygame
B2D_GL=es ./mygame
```

## The program stops with `Illegal instruction`

The processor is older than the one that the game was built for. Build it for [all processors](sharing.md#build-for-other-computers).

## Images are blurred

Use `filter: .Sharp` in `b2d.Setup` for pixel art.

## The headset shows nothing

Read [When it does not work](vr.md#when-it-does-not-work).

## Players do not find each other

Both must be on the same network, and a guest Wi-Fi often keeps its devices apart. A firewall can stop them too. Read [When players do not find each other](multiplayer.md#when-players-do-not-find-each-other).

## The game is slow

Use `blood run --release`. Then read [Make it fast](performance.md).

## Take a picture without playing

This starts the game, saves frame 60 as a picture, and stops:

```sh
B2D_SHOT=60:frame.png ./catch
```

Each frame is then exactly 1/60 second, and the random numbers are the same each time. Add `SDL_VIDEO_DRIVER=offscreen` to do it without a window. This is good for tests.

## Report a problem

Open an issue on GitHub. Add the text of `g.graphics()`, your Linux version, and a small game that shows the problem.
