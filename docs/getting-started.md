# Get started

In this page you make a small game: catch the falling stars. First [install](../README.md#install) the compiler and the libraries.

## 1. Make the project

```sh
mkdir -p catch/src
cd catch
```

Make the file `package.blood`:

```text
Package {
    name: "catch"
    src: "src"
    entry: "catch.main"
    deps: [
        Dep {
            name: "b2d"
            source: .Git { url: "https://github.com/bjarneo/b2d.git", tag: "v0.14.0" }
            caps: []
            allow_ffi: true
        }
    ]
}
```

`allow_ffi` lets b2d use the system libraries for windows, graphics and sound.

## 2. Open a window

Make the file `src/main.blood`:

```blood
namespace catch

pub fn main() fails { b2d.Error } {
    provide { b2d.Host } {
        let g = b2d.open(b2d.Setup { title: "Catch" })?
        defer g.close()

        while g.next() {
            g.text("It works.", 20.0, 20.0)
        }
    }
}
```

`blood pkg lock` gets b2d. Do it one time, and again when you change `package.blood`. Then start the game:

```sh
blood pkg lock
blood run
```

- `provide { b2d.Host }` lets the game use the system. You write it one time, in `main`.
- `g.next()` shows the frame and starts the next one. It returns `false` when the player closes the window.
- `defer g.close()` closes the window at the end, also after an error.

## 3. Make the game

Replace the file with this:

```blood
namespace catch

@derive(Copy)
struct Star { x: f32, y: f32, speed: f32 }

fn new_star(mut g: b2d.Game) -> Star {
    Star { x: g.random(40.0, g.width() - 40.0), y: -20.0, speed: g.random(150.0, 350.0) }
}

pub fn main() fails { b2d.Error } {
    provide { b2d.Host } {
        let g = b2d.open(b2d.Setup { title: "Catch" })?
        defer g.close()
        let stars: Vec<Star> = []
        for _ in 0..5u32 { stars.push(new_star(mut g)) }
        let player = g.width() / 2.0
        let score: u32 = 0

        while g.next() {
            let floor = g.height() - 60.0
            if g.down(.Left) { player -= 600.0 * g.dt() }
            if g.down(.Right) { player += 600.0 * g.dt() }

            for i in 0..stars.len() {
                stars[i].y += stars[i].speed * g.dt()
                let caught = stars[i].y > floor && std.f32.abs(stars[i].x - player) < 70.0
                if caught { score += 1 }
                if caught || stars[i].y > g.height() { stars[i] = new_star(mut g) }
            }

            g.color(b2d.hex(0xFFD23B))
            for s in stars { g.circle(s.x, s.y, 14.0) }
            g.color(b2d.hex(0xFF3B4E))
            g.round_rect(player - 60.0, floor, 120.0, 20.0, 10.0)
            g.color(b2d.hex(0xFFFFFF))
            g.font_size(28.0)
            g.text("Score ${score}", 20.0, 20.0)
        }
    }
}
```

Move with the left and right arrow keys.

A function that calls b2d and draws, loads or plays must say `needs { b2d.Host }`:

```blood
fn draw_score(mut g: b2d.Game, score: u32) needs { b2d.Host } {
    g.text("Score ${score}", 20.0, 20.0)
}
```

`new_star` does not need it, because it only asks for numbers. The compiler tells you when it is missing.

## 4. Make it quick

`blood run` builds quickly. For the full speed, add `--release`:

```sh
blood run --release
```

## Change the version of b2d

Write another `tag` in `package.blood`. Then run `blood pkg lock` again. Keep the file `package.lock` with your game, so that everyone builds the same version.

## Next

- See the [examples](../examples/README.md). `tumble` has physics and particles in about 70 lines, and ten larger games show the rest.
- Learn about [the game loop](game-loop.md).
