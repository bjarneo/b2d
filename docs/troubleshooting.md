# Solve problems

## Messages

| Message | What to do |
|---|---|
| `NoWindow` | The system could not open a window. The message has its reason. |
| `OldDriver` | Update the graphics driver. b2d needs OpenGL 4.5. |
| `NoFile` | Check the name and the folder. Large and small letters are different. |
| `BadFile` | Save the file in another format, such as PNG or Ogg. |
| `BadShader` | The message tells the line and the mistake. |
| `service_wiring`, from the compiler | Add `needs { b2d.Host }` to the function. |
| `linear_not_consumed`, from the compiler | Write `defer g.close()` after `open`. Do the same for a `World`. |

## The game does not build

| Message | What to do |
|---|---|
| `blood: command not found` | Add the compiler to your path. See [Install](../README.md#install). |
| `could not start clang` | Install `clang` and `lld`. |
| `unable to get password from user` | Git cannot open the repository. If you use the GitHub program `gh`, run `gh auth setup-git`. |
| `external dependency needs blood pkg lock` | Run `blood pkg lock` in the folder of the game. |
| `source was superseded by a newer owner` | Two builds ran in one folder at the same time. Build again. |

## Nothing is on the screen

- Set the colour before you draw. A colour with alpha 0 cannot be seen.
- Check the order. A large box that you draw last hides everything.
- Call `g.reset()` after `g.camera`, before you draw the score.
- Check that `pop` comes after each `push`.

## Images are blurred

Use `filter: .Sharp` in `b2d.Setup` for pixel art.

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
