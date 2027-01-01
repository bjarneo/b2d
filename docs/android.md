# Make an Android app

Your game also runs on phones and tablets with Android 9 or later. You do not change the code: one command makes an app of it.

![The game Hop on a phone: arrows at the left thumb, a jump button at the right thumb](images/android.jpg)

```sh
python3 tools/android.py catch.main --files art -o catch.apk
```

## Get the tools one time

You make the app on Linux. You need Python 3, and these three things:

1. **Java.** On Arch Linux: `sudo pacman -S --needed jdk-openjdk`.
2. **The Android SDK.** Install [Android Studio](https://developer.android.com/studio), or only its [command line tools](https://developer.android.com/studio#command-line-tools-only). Set `ANDROID_HOME` to the folder of the SDK. Then get these parts:

   ```sh
   sdkmanager "platforms;android-36" "build-tools;36.1.0" "ndk;30.0.16248370" "platform-tools"
   ```

3. **The tool of b2d.** It is one file. Put it in the folder of your game:

   ```sh
   mkdir -p tools
   curl -L -o tools/android.py https://github.com/bjarneo/b2d/raw/v0.16.0/tools/android.py
   ```

The first run downloads SDL, FreeType, Vorbis and mpg123 and builds them. That takes a minute. After that, an app takes about as long as a normal build.

## Make the app

```sh
python3 tools/android.py catch.main --files art --name "Catch" --id org.example.catch --icon icon.png -o catch.apk
```

- `catch.main` is what you give to `blood build`.
- `--files art` puts the folder `art` in the app. Load files with the same names as before: `g.load_image("art/hero.png")`. For more folders, write `--files` more than once.
- `--id` is the name of the app for Android. No two apps can have the same one. Turn your web address around: `example.org` becomes `org.example.catch`.
- `--icon` is a square PNG of 432 by 432 pixels. Leave some room at its edge, because each phone cuts icons into its own form.
- `--portrait` is for a game that is higher than wide.
- `--vr` makes an app for a headset, such as a Quest. It is a second app. Read [An app for headsets](vr.md#an-app-for-headsets).

`python3 tools/android.py --help` shows the rest.

## Try it on your phone

1. Turn on [USB debugging](https://developer.android.com/studio/debug/dev-options) on the phone, and connect it.
2. Add `--run` to the command. The tool installs the app and starts it.
3. To see what the game writes, and its errors: `adb logcat -s b2d`.

You can also copy the `.apk` to a phone and open it there.

The emulator of Android Studio also works. Take an image with "Google APIs" and Android 11 or later, because the app is made for ARM processors. If the game stops with `OldDriver`, start the emulator with `-gpu host -feature GuestAngle`: its usual driver has only OpenGL ES 3.0.

## Play with fingers

The first finger is also the mouse. A game that needs only the mouse is ready.

For other games, b2d can draw a stick and buttons on the screen. One line is enough, because they act as gamepad 0:

```blood
g.touch_pad(b2d.TouchPad { buttons: [.A, .B] })
```

[Input](input.md#touch-screens) tells more. All ten [example games](../examples/README.md) have controls for fingers.

A real gamepad works also. The controls on the screen go away when the player uses it.

The button Back of the phone is `.Escape`.

## Fit the screen

- With [`fit: .Scale`](game-loop.md), the picture keeps its form, and there are bars beside it. The controls stand on them when there is room.
- Without it, the game gets the whole screen. The pixels of a phone are very small, so b2d makes everything larger: `g.width()` and `g.height()` are never less than the size in your `Setup`, and one of them is more.
- A game that is wider than high stays wide when the player turns the phone.
- `g.readable()` is the smallest size of text that people can read on this screen: `g.font_size(std.f32.max(16.0, g.readable()))`.
- `g.safe_area()` is the part of the picture without a camera hole. Put the score there:

```blood
let (left, top, wide, high) = g.safe_area()
g.text("Score ${score}", left + 16.0, top + 16.0)
```

## When the player leaves

Android stops a game when the player goes to another app, and it can end the game later without a word. `g.leaves()` is true in the last frame before that. Pause and save there:

```blood
if g.leaves() { g.save("best.txt", "${score}")? }
```

Everything that you loaded is still there when the player comes back.

## Give it to players

Android remembers who made an app: each update needs the same key. Without `--key`, the tool uses a key that is only for tests. Make your own key one time:

```sh
keytool -genkeypair -keystore my.keystore -alias me -keyalg RSA -keysize 4096 -validity 10000
```

Keep `my.keystore` and its password in a safe place, outside of your repository. If you lose them, you cannot update your app.

```sh
python3 tools/android.py catch.main --files art --key my.keystore --key-name me --version 1.1 --number 2 -o catch.apk
```

`--version` is what players see. `--number` must be higher for each update.

Google Play wants a bundle. End the name with `.aab`, and the tool makes one:

```sh
python3 tools/android.py catch.main --files art --key my.keystore --key-name me --number 2 -o catch.aab
```

The licences of the libraries are in the app, in the folder `licences`.

## What is different on Android

| | |
|---|---|
| The window | It always fills the screen. `set_title` and `set_fullscreen` do nothing. |
| Graphics | OpenGL ES 3.1. Google Play does not show the app on a phone without it. |
| Processor | 64-bit ARM, as in almost every phone since 2017. |
| Files | They are in the app. The game can only write with `save`. |
| Speed | A phone is slower than a PC. Read [Small graphics chips](performance.md#small-graphics-chips). |
| Network | `tools/android.py` gives the app the permissions for [multiplayer](multiplayer.md#on-android) when the game uses it. |
| Services of Android | b2d has no functions for payments, ads or messages. |
