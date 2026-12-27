# Function reference

Every public name in b2d. `tools/api.py` writes this page from the source.

A function that starts with `Game.` is called on the game: `Game.circle` is `g.circle(x, y, r)`.
You do not write `mut` before `g`. Put `?` after a call that `fails`.

## Game and window

```text
/// What a game asks for when it opens. Leave out what is fine as it is.
struct Setup {
    /// The text on the window.
    title: str = "b2d"
    /// The size of the window.
    width: i32 = 1280
    height: i32 = 720
    /// How the picture fits the window.
    fit: Fit = Fit.Window
    /// How images look when they are larger or smaller than their files.
    filter: Filter = Filter.Smooth
    /// The colour behind everything.
    background: Color = Color { r: 0.05, g: 0.05, b: 0.07, a: 1.0 }
    /// With `.Scale`: also show what the game draws outside its size, where the window has another form.
    spill: bool = false
    /// Show one frame for each picture of the screen.
    vsync: bool = true
    resizable: bool = true
    fullscreen: bool = false
}

/// How the picture fits the window.
enum Fit {
    /// One unit is one pixel of the window, whatever its size.
    Window
    /// The game always sees the same size, and b2d scales the picture to the window.
    Scale { width: f32, height: f32 }
}

/// How images look in another size: soft, or with square pixels as pixel art wants.
enum Filter { Smooth, Sharp }

/// How a colour goes over what is there.
enum Blend {
    /// Over it, as paint does.
    Alpha
    /// Light on light: for glows and fire.
    Add
    /// Darker, as a shadow or a stained glass does.
    Multiply
    /// Lighter, but softer than `Add`.
    Screen
    /// In its place, transparency included.
    Replace
    /// Only on what a canvas already holds: marks on a wall, light on a figure. Empty places stay empty.
    Inside
}

/// An open game. Everything that b2d does goes through it.
linear struct Game { .. }

/// Open the window.
fn open(move set: Setup) -> Game fails

/// Close the window and give everything back.
fn Game.close(move g: Game)

/// Show the frame and start the next one. Returns `false` when the player closes the window, or after `quit`.
fn Game.next(mut g: Game) -> bool

/// End the loop: the next `next` returns `false`.
fn Game.quit(mut g: Game)

/// Seconds since the last frame, at most 0.1.
fn Game.dt(g: Game) -> f32

/// Seconds that the game has run.
fn Game.time(g: Game) -> f64

/// Frames in a second, measured twice a second.
fn Game.fps(g: Game) -> f32

/// The width of the picture in the game's units.
fn Game.width(g: Game) -> f32

/// The height of the picture in the game's units.
fn Game.height(g: Game) -> f32

/// How many pixels of the screen one unit of the game has. On a small screen it is less than 1:
/// text of 14 / g.pixels() is always 14 pixels high.
fn Game.pixels(g: Game) -> f32

/// The smallest size of text that people can read on this screen: 13 pixels on a monitor. The pixels of a phone
/// are much smaller, so there it is the same size in the hand.
fn Game.readable(g: Game) -> f32

/// What the last frame cost.
struct Stats {
    /// Images, letters and shapes.
    quads: u64
    /// Orders to the graphics card. Fewer is faster.
    draws: u64
    /// The milliseconds that the game and the engine worked for it.
    work: f32
    /// The milliseconds from the picture before it to this one.
    took: f32
}

/// What the last frame cost.
fn Game.stats(g: Game) -> Stats

/// Show at most this many frames in a second, to save power. 0 follows the display.
fn Game.frame_rate(mut g: Game, most: f32)

/// The name of the graphics card, for reports of problems.
fn Game.graphics(g: Game) -> str

/// Change the text on the window.
fn Game.set_title(mut g: Game, title: str)

/// Fill the screen, or go back to a window. On a phone, a game always fills the screen.
fn Game.set_fullscreen(mut g: Game, on: bool)

/// Wait until the graphics card has drawn everything. A game does not need this: it is for measuring.
fn Game.finish(mut g: Game)

/// The picture so far, as a PNG file.
fn Game.screenshot(mut g: Game, path: str) fails
```

## Drawing

```text
/// A colour. Each part goes from 0 to 1, and `a` is how solid it is.
struct Color { r: f32, g: f32, b: f32, a: f32 = 1.0 }

/// A colour from its hexadecimal number, such as `0xFF3B4E`.
fn hex(rgb: u32) -> Color

/// The same colour, more or less solid.
fn Color.with_alpha(c: Color, a: f32) -> Color

/// A colour between this one (0) and another (1).
fn Color.mix(c: Color, to: Color, k: f32) -> Color

/// Draw in this colour from now on. Images are tinted by it.
fn Game.color(mut g: Game, c: Color)

/// How colours go over what is there, from now on.
fn Game.blend(mut g: Game, b: Blend)

/// The width of outlines and lines from now on.
fn Game.line_width(mut g: Game, w: f32)

/// Keep the transform, to come back to it with `pop`.
fn Game.push(mut g: Game)

/// Go back to the transform that the last `push` kept.
fn Game.pop(mut g: Game)

/// Move everything that is drawn after this.
fn Game.move_by(mut g: Game, x: f32, y: f32)

/// Turn everything that is drawn after this, clockwise, in radians.
fn Game.turn(mut g: Game, angle: f32)

/// Make everything that is drawn after this larger or smaller.
fn Game.scale(mut g: Game, x: f32, y: f32)

/// Look at a point: it goes to the middle of the picture.
fn Game.camera(mut g: Game, x: f32, y: f32, zoom: f32, angle: f32)

/// Back to the plain picture, for scores and menus over the world.
fn Game.reset(mut g: Game)

/// Where a point of the picture is in the world, as the transform is now.
fn Game.to_world(g: Game, x: f32, y: f32) -> (f32, f32)

/// An image, or a part of one. It is small, so copy it freely.
struct Image {
    // The order matters: numbers that are read together lie together, also after a copy of 32 bytes at a time.
    /// Its size.
    w: f32
    h: f32
}

/// How to place an image. Leave out what is fine as it is.
struct Place {
    x: f32 = 0.0
    y: f32 = 0.0
    /// Clockwise, in radians.
    angle: f32 = 0.0
    /// Its size against the file's. A negative number mirrors it.
    sx: f32 = 1.0
    sy: f32 = 1.0
}

/// The pixels of an image file: red, green, blue and alpha, 4 bytes each.
struct Pixels { pub w: u32, pub h: u32, pub bytes: Vec<u8> }

/// Read an image file without a texture, so that the game can change its pixels before `make_image`.
fn read_pixels(path: str) -> Pixels fails

/// Load an image: PNG, JPEG, WebP, GIF or BMP.
fn Game.load_image(mut g: Game, path: str) -> Image fails

/// An image from its pixels: 4 bytes each, red, green, blue and alpha.
fn Game.make_image(mut g: Game, w: u32, h: u32, move pixels: Vec<u8>) -> Image

/// Replace a part of an image with `w` by `h` new pixels. The top left of the part is at `x` and `y`.
/// Do this before you draw in a frame. Each call in the middle of a frame costs one more draw call.
fn Game.update_image(mut g: Game, i: Image, x: u32, y: u32, w: u32, h: u32, pixels: [u8])

/// The same as `update_image` for a part that no picture in this frame has shown yet, such as a free place on a page of pictures.
/// It costs no draw call in the middle of a frame.
fn Game.fill_image(mut g: Game, i: Image, x: u32, y: u32, w: u32, h: u32, pixels: [u8])

/// A part of the image, such as one picture of a sheet.
fn Image.part(i: Image, x: f32, y: f32, w: f32, h: f32) -> Image

/// Picture number `n` of a sheet with pictures of this size, from the top left, row by row.
fn Image.cell(i: Image, n: u32, w: f32, h: f32) -> Image

/// The same image, placed and turned by another point of it: (0, 0) is its top left, (1, 1) its bottom right.
fn Image.anchored(i: Image, x: f32, y: f32) -> Image

/// The same image, placed and turned by its middle.
fn Image.centered(i: Image) -> Image

/// Draw an image at a point.
fn Game.image(mut g: Game, i: Image, x: f32, y: f32)

/// Draw an image turned or scaled.
fn Game.place(mut g: Game, i: Image, p: Place)

/// A corner for `quad`: its place, the point of the image that goes there in pixels, and its colour.
struct Corner { x: f32, y: f32, u: f32 = 0.0, v: f32 = 0.0, color: Color = Color { r: 1.0, g: 1.0, b: 1.0 } }

/// Draw a part of an image between four corners, in a circle. Colours flow from corner to corner.
/// Use it for ground with hills, for shadows and for anything that bends. It does not use `Game.color`.
fn Game.quad(mut g: Game, i: Image, p: Corner, q: Corner, r: Corner, s: Corner)

/// A filled rectangle.
fn Game.rect(mut g: Game, x: f32, y: f32, w: f32, h: f32)

/// A filled rectangle with round corners.
fn Game.round_rect(mut g: Game, x: f32, y: f32, w: f32, h: f32, radius: f32)

/// The outline of a rectangle. A radius makes the corners round. Every outline stays inside its shape.
fn Game.rect_line(mut g: Game, x: f32, y: f32, w: f32, h: f32, radius: f32)

/// A filled circle.
fn Game.circle(mut g: Game, x: f32, y: f32, r: f32)

/// The outline of a circle.
fn Game.circle_line(mut g: Game, x: f32, y: f32, r: f32)

/// A filled ellipse: `rx` is half its width, and `ry` half its height.
fn Game.ellipse(mut g: Game, x: f32, y: f32, rx: f32, ry: f32)

/// The outline of an ellipse.
fn Game.ellipse_line(mut g: Game, x: f32, y: f32, rx: f32, ry: f32)

/// A slice of a circle, from one angle to another, clockwise from the right.
fn Game.pie(mut g: Game, x: f32, y: f32, r: f32, from: f32, to: f32)

/// A part of the outline of a circle.
fn Game.arc(mut g: Game, x: f32, y: f32, r: f32, from: f32, to: f32)

/// A line with round ends.
fn Game.line(mut g: Game, x0: f32, y0: f32, x1: f32, y1: f32)

/// Lines from point to point. The list holds x and y in turn.
fn Game.lines(mut g: Game, points: [f32])

/// A filled triangle.
fn Game.triangle(mut g: Game, x0: f32, y0: f32, x1: f32, y1: f32, x2: f32, y2: f32)

/// A filled shape with corners at these points: x and y in turn. It must not have dents.
fn Game.polygon(mut g: Game, points: [f32])
```

## Text

```text
/// A font in a size. It is small, so copy it freely.
struct Font {
    size: f32
}

/// The same font in another size.
fn Font.sized(f: Font, size: f32) -> Font

/// Where the lines of a text start and end.
enum Align { Left, Center, Right }

/// Load a font: TrueType or OpenType.
fn Game.load_font(mut g: Game, path: str, size: f32) -> Font fails

/// Use this font from now on. Every frame starts with b2d's own font.
fn Game.font(mut g: Game, f: Font)

/// Use b2d's own font in this size from now on.
fn Game.font_size(mut g: Game, size: f32)

/// Draw text. The point is its top left. `\n` starts a new line.
fn Game.text(mut g: Game, s: str, x: f32, y: f32)

/// Draw text in a column of this width. Lines that are too long continue on the next one.
fn Game.text_in(mut g: Game, s: str, x: f32, y: f32, width: f32, align: Align)

/// The height of one line of the font in use.
fn Game.line_height(mut g: Game) -> f32

/// The width of the longest line of a text.
fn Game.text_width(mut g: Game, s: str) -> f32

/// The height of a text in a column of this width.
fn Game.text_height(mut g: Game, s: str, width: f32) -> f32
```

## Canvases, clipping and shaders

```text
/// A picture that you can draw on, and then draw as an image. It is small, so copy it freely.
struct Canvas {
    /// What was drawn on it.
    image: Image
}

/// Make a canvas of this size in pixels. It starts empty.
fn Game.make_canvas(mut g: Game, w: u32, h: u32) -> Canvas

/// Draw on a canvas from now on, until `end_canvas`. The canvas has its own transform, which starts plain.
fn Game.begin_canvas(mut g: Game, c: Canvas)

/// Draw on the window again.
fn Game.end_canvas(mut g: Game)

/// Fill everything with one colour.
fn Game.clear(mut g: Game, c: Color)

/// Only draw inside this rectangle from now on. It follows the transform, but it does not turn.
fn Game.clip(mut g: Game, x: f32, y: f32, w: f32, h: f32)

/// Draw everywhere again.
fn Game.no_clip(mut g: Game)

/// A program for the graphics card that decides the colour of each pixel.
struct Shader { .. }

/// Make a shader from GLSL with this function: `vec4 pixel(vec4 color, vec2 uv)`.
/// It gets the colour that b2d would use, and returns another one. `look(uv)` reads the image,
/// and `value(0)` to `value(31)` are the numbers that the game sets.
///
/// A shader for a small graphics chip has this function instead: `vec4 raw_pixel(vec4 image, vec4 brush, vec2 uv)`.
/// It gets the pixel of the image and the colour of `Game.color` before they are mixed. In these colours and in its result, red, green
/// and blue are multiplied by alpha already. `raw_look(uv)` reads the image in the same form.
fn Game.make_shader(mut g: Game, code: str) -> Shader fails

/// Give a shader four numbers, which it reads as `value(i)`.
fn Game.shader_value(mut g: Game, s: Shader, i: u32, x: f32, y: f32, z: f32, w: f32)

/// Draw with this shader from now on.
fn Game.shader(mut g: Game, s: Shader)

/// Draw without a shader of your own again.
fn Game.no_shader(mut g: Game)
```

## Input

```text
/// A key by its place on the keyboard: `W` is above `S` on every layout.
enum Key {
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z
    N1, N2, N3, N4, N5, N6, N7, N8, N9, N0
    Enter, Escape, Backspace, Tab, Space, Minus, Equals, LeftBracket, RightBracket, Backslash
    Semicolon, Quote, Backquote, Comma, Period, Slash
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12
    Insert, Home, PageUp, Delete, End, PageDown, Right, Left, Down, Up
    LeftCtrl, LeftShift, LeftAlt, RightCtrl, RightShift, RightAlt
}

/// The buttons of a mouse.
enum Button { Left, Middle, Right, Back, Forward }

/// Whether a key is down now.
fn Game.down(g: Game, k: Key) -> bool

/// Whether a key went down since the last frame.
fn Game.pressed(g: Game, k: Key) -> bool

/// Whether a key went up since the last frame.
fn Game.released(g: Game, k: Key) -> bool

/// The mouse in this frame, in the game's units.
struct Mouse { x: f32, y: f32, dx: f32, dy: f32, wheel: f32 }

/// Where the mouse is, how far it moved, and how far its wheel turned.
fn Game.mouse(g: Game) -> Mouse

/// Whether a mouse button is down now.
fn Game.mouse_down(g: Game, b: Button) -> bool

/// Whether a mouse button went down since the last frame.
fn Game.mouse_pressed(g: Game, b: Button) -> bool

/// Whether a mouse button went up since the last frame.
fn Game.mouse_released(g: Game, b: Button) -> bool

/// Hide the arrow over the window, or show it again.
fn Game.show_mouse(mut g: Game, on: bool)

/// Keep the mouse inside the window and hidden, for games that only use its movement.
fn Game.capture_mouse(mut g: Game, on: bool)

/// Whether the player types text now. Then `typed` has what they typed since the last frame.
fn Game.type_text(mut g: Game, on: bool)

/// The text that the player typed since the last frame.
fn Game.typed(g: Game) -> str

/// The buttons of a gamepad, with the names of an Xbox controller.
enum PadButton { A, B, X, Y, Back, Guide, Start, LeftStick, RightStick, LeftShoulder, RightShoulder, Up, Down, Left, Right }

/// Which stick or trigger.
enum Side { Left, Right }

/// Whether gamepad `p`, from 0 to 3, is there.
fn Game.has_pad(g: Game, p: u64) -> bool

/// Whether a button of gamepad `p` is down now.
fn Game.pad_down(g: Game, p: u64, b: PadButton) -> bool

/// Whether a button of gamepad `p` went down since the last frame.
fn Game.pad_pressed(g: Game, p: u64, b: PadButton) -> bool

/// Whether a button of gamepad `p` went up since the last frame.
fn Game.pad_released(g: Game, p: u64, b: PadButton) -> bool

/// Where a stick is: x and y from -1 to 1. A stick that nobody touches is at 0.
fn Game.stick(g: Game, p: u64, side: Side) -> (f32, f32)

/// How far a trigger is pulled, from 0 to 1.
fn Game.trigger(g: Game, p: u64, side: Side) -> f32

/// Shake a gamepad for a time in seconds. With the controls of `touch_pad`, the phone itself shakes.
fn Game.rumble(mut g: Game, p: u64, strength: f32, seconds: f32)
```

## Touch screens

```text
/// A finger on the screen, in the game's units.
struct Finger {
    /// The same number as long as the finger stays on the screen.
    id: u32
    x: f32
    y: f32
    /// How far it moved since the last frame.
    dx: f32
    dy: f32
    /// It came since the last frame.
    pressed: bool
    /// It left since the last frame. This is the last time that you see it.
    released: bool
}

/// The controls that b2d draws on a touch screen. They act as gamepad 0.
struct TouchPad {
    /// The left stick, on the left half of the screen. Its middle is where the thumb lands.
    left_stick: bool = true
    /// Four arrows on the left half instead, for a game that goes in steps.
    arrows: bool = false
    /// The right stick, on the right half.
    right_stick: bool = false
    /// The buttons A, B, X and Y that the game needs. They stand as on a gamepad. With a right stick they stand around it: the first one of the
    /// list is above it, and the next ones are more to the left.
    buttons: Vec<PadButton> = []
    /// A small button at the top that is `Start`.
    start: bool = true
}

/// Draw these controls on a touch screen. They act as gamepad 0: `has_pad`, `stick` and `pad_pressed` know no
/// difference. They go away when the player uses a real gamepad, and come back with a touch. A finger next to them is the mouse.
fn Game.touch_pad(mut g: Game, move p: TouchPad)

/// Without controls, for a menu: every finger is free, and the first one is the mouse.
fn Game.no_touch_pad(mut g: Game)

/// Whether the player uses a touch screen: on a phone from the start, elsewhere after the first touch.
/// It ends when the player uses a gamepad.
fn Game.has_touch(g: Game) -> bool

/// Whether the player goes to another app now, on a phone. This is the last frame before the game stops, and the
/// system can end it while it is away: save here. The game goes on after this frame when the player comes back.
fn Game.leaves(g: Game) -> bool

/// The fingers on the screen, without those on the controls of `touch_pad`.
fn Game.fingers(g: Game) -> Vec<Finger>

/// The part of the picture that no camera hole and no round corner covers: x, y, width and height.
fn Game.safe_area(g: Game) -> (f32, f32, f32, f32)
```

## Sound

```text
/// A sound in memory. It is small, so copy it freely.
struct Sound { .. }

/// How to play a sound. Leave out what is fine as it is.
struct Play {
    /// From 0 to 1, and higher if a file is too quiet.
    volume: f32 = 1.0
    /// Its speed: 2 is an octave higher, 0.5 an octave lower.
    pitch: f32 = 1.0
    /// From the left (-1) to the right (1).
    pan: f32 = 0.0
}

/// A sound that plays over and over. It is small, so copy it freely.
struct Loop { .. }

/// The echo of a room. Leave out what is fine as it is.
struct Room {
    /// The seconds until the echo is gone.
    long: f32 = 1.6
    /// How loud the echo is: 1 is as loud as the sound.
    echo: f32 = 0.35
    /// How soft the walls are: 0 is stone, 1 is cloth.
    soft: f32 = 0.4
}

/// How to play music. Leave out what is fine as it is.
struct Song {
    /// Where it starts, in seconds.
    from: f32 = 0.0
    /// Where it goes on after its end, in seconds. A number below 0 plays it one time.
    again: f32 = 0.0
    /// The seconds in which the music before it gets quiet. Both play in this time.
    fade: f32 = 0.0
}

/// Load a sound: WAV, Ogg Vorbis or MP3.
fn Game.load_sound(mut g: Game, path: str) -> Sound fails

/// A sound from its numbers: `rate` a second for each channel, left and right in turn if there are two.
fn Game.make_sound(mut g: Game, rate: i32, channels: u32, move data: Vec<i16>) -> Sound

/// Play a sound now.
fn Game.play(mut g: Game, s: Sound)

/// Play a sound with another loudness, speed or direction.
fn Game.play_with(mut g: Game, s: Sound, how: Play)

/// Play a sound over and over until `stop_loop`: rain, an engine or a fire. It does not count as one of the 64 sounds.
fn Game.play_loop(mut g: Game, s: Sound, how: Play) -> Loop

/// Change the loudness, the speed or the direction of a loop while it plays. A new direction starts when the sound repeats.
fn Game.change_loop(mut g: Game, l: Loop, how: Play)

/// Hold a loop where it is, or let it go on.
fn Game.pause_loop(mut g: Game, l: Loop, pause: bool)

/// Stop a loop.
fn Game.stop_loop(mut g: Game, l: Loop)

/// How loud all sounds that start after this are, from 0 to 1.
fn Game.sound_volume(mut g: Game, volume: f32)

/// Play music from a file, over and over. Other music stops.
fn Game.play_music(mut g: Game, path: str) fails

/// Read music in the background. Call it in each frame until it returns true. Then `play_music` starts this file without a long frame.
fn Game.prepare_music(mut g: Game, path: str) -> bool

/// Play music from a place in its file, one time or over and over. The music before it can get quiet slowly.
fn Game.play_music_with(mut g: Game, path: str, how: Song) fails

/// Stop the music.
fn Game.stop_music(mut g: Game)

/// How loud the music is, from 0 to 1.
fn Game.music_volume(mut g: Game, volume: f32)

/// Hold the music, or let it go on from the same place.
fn Game.pause_music(mut g: Game, pause: bool)

/// Where the music is in its file, in seconds.
fn Game.music_time(g: Game) -> f32

/// Whether music plays. Music that plays one time stops by itself.
fn Game.music_plays(g: Game) -> bool

/// The same sound in a room, with its echo. This is slow work, so do it once for each sound.
fn Game.echo_sound(mut g: Game, s: Sound, room: Room) -> Sound
```

## Physics

```text
/// A body in a world. It is small, so copy it freely. After `remove` it is nothing, and no longer moves.
struct Body { .. }

/// How a body moves.
enum Motion {
    /// It falls, and others push it.
    Free
    /// It never moves: ground and walls.
    Fixed
    /// It moves with the speed that you give it, and nothing stops it: lifts and doors.
    Driven
}

/// What a body is made of. Leave out what is fine as it is.
struct Solid {
    motion: Motion = Motion.Free
    angle: f32 = 0.0
    density: f32 = 1.0
    friction: f32 = 0.6
    /// How much it bounces: 0 is not at all, 1 is for ever.
    bounce: f32 = 0.0
    /// How round the corners of a box are.
    round: f32 = 0.0
    /// How quickly it loses speed, and how quickly it stops turning.
    drag: f32 = 0.0
    spin_drag: f32 = 0.0
    /// How much gravity it feels.
    gravity: f32 = 1.0
    /// It never turns, as most heroes do not.
    upright: bool = false
    /// It does not stop others, but you hear who touches it: coins and doors.
    sensor: bool = false
    /// It is small and quick, and must not pass through others.
    bullet: bool = false
    /// Its group, 0 to 31, and a bit for each group that it hits.
    group: u32 = 0
    hits: u32 = 0xFFFFFFFF
}

/// Two bodies that began to touch.
struct Touch {
    a: Body
    b: Body
    /// Where, and how quickly they came together.
    x: f32
    y: f32
    speed: f32
}

/// What a ray hit first: the place, and the direction away from the surface.
struct Seen { body: Body, x: f32, y: f32, nx: f32, ny: f32 }
linear struct World { .. }

/// Make a world with this gravity. 900 downwards feels right for a game where a hero is 64 units high.
fn World.open(gravity_x: f32, gravity_y: f32) -> World

/// The same for worlds with thousands of bodies: several cores work on it.
fn World.open_wide(gravity_x: f32, gravity_y: f32, cores: i32) -> World

/// Give the world and its bodies back.
fn World.close(move w: World)

/// Add a box with its middle at a point.
fn World.add_box(mut w: World, x: f32, y: f32, width: f32, height: f32, s: Solid) -> Body

/// Add a ball.
fn World.add_circle(mut w: World, x: f32, y: f32, r: f32, s: Solid) -> Body

/// Add a shape without dents. The points, 3 to 8, are x and y in turn, seen from the body's own point.
fn World.add_polygon(mut w: World, x: f32, y: f32, points: [f32], s: Solid) -> Body

/// Add ground: lines from point to point, x and y in turn. It never moves.
fn World.add_ground(mut w: World, points: [f32], s: Solid) -> Body

/// Whether a body is still in the world.
fn World.has(w: World, b: Body) -> bool

/// Take a body out of the world, with everything that holds it.
fn World.remove(mut w: World, b: Body)

/// Let time pass: give it `game.dt()`. Then ask what happened with `touches`.
fn World.step(mut w: World, dt: f32)

/// Who began to touch whom in the last `step`.
fn World.touches(w: World) -> Vec<Touch>

/// Where to draw a body, which is between two steps. Give it to `game.place`.
fn World.place(w: World, b: Body) -> Place

/// Where the middle of a body is, from left to right.
fn World.x(w: World, b: Body) -> f32

/// Where the middle of a body is, from top to bottom.
fn World.y(w: World, b: Body) -> f32

/// How far a body is turned, in radians.
fn World.angle(w: World, b: Body) -> f32

/// Put a body somewhere else at once.
fn World.move_to(mut w: World, b: Body, x: f32, y: f32, angle: f32)

/// The speed of a body in units a second.
fn World.speed(w: World, b: Body) -> (f32, f32)

/// Set the speed of a body, in units a second.
fn World.set_speed(mut w: World, b: Body, x: f32, y: f32)

/// How quickly a body turns, in radians a second.
fn World.spin(w: World, b: Body) -> f32

/// Set how fast a body turns, in radians a second.
fn World.set_spin(mut w: World, b: Body, spin: f32)

/// Hit a body: its speed changes at once by this much. Heavy and light bodies change the same.
fn World.kick(mut w: World, b: Body, x: f32, y: f32)

/// Push a body for this step: call it in every frame, as wind and rockets do. The numbers are
/// what gravity is measured in, so `0, -900` lifts what a gravity of `0, 900` pulls.
fn World.push(mut w: World, b: Body, x: f32, y: f32)

/// Change the gravity of the world.
fn World.set_gravity(mut w: World, x: f32, y: f32)

/// What a line from one point to another meets first.
fn World.ray(w: World, x0: f32, y0: f32, x1: f32, y1: f32) -> Option<Seen>

/// The body at a point, such as under the mouse.
fn World.find(w: World, x: f32, y: f32) -> Option<Body>

/// How two bodies hold on to each other.
enum Joint {
    /// They turn around this point, as a wheel or a hinge does.
    Pin { x: f32, y: f32 }
    /// They become one, held together at this point.
    Weld { x: f32, y: f32 }
    /// Their middles never get further apart than now.
    Rope
    /// Their middles keep the distance of now.
    Rod
    /// The same, but it gives: swings in a second.
    Spring { hertz: f32 }
}

/// Join two bodies. The joint goes when one of them is removed.
fn World.join(mut w: World, a: Body, b: Body, how: Joint)
```

## Particles

```text
/// What particles are like. Leave out what is fine as it is.
struct Spray {
    /// New particles in a second.
    rate: f32 = 50.0
    /// How long each lives, in seconds: a random time between the two.
    life: f32 = 1.0
    life_most: f32 = 1.0
    /// The direction and how far to both sides of it, in radians.
    angle: f32 = 0.0
    spread: f32 = 3.1415927
    speed: f32 = 50.0
    speed_most: f32 = 100.0
    /// New ones start in a box of this size around the place.
    width: f32 = 0.0
    height: f32 = 0.0
    /// What pulls them, and how quickly they slow down.
    pull_x: f32 = 0.0
    pull_y: f32 = 0.0
    drag: f32 = 0.0
    /// The size at the start and at the end.
    size: f32 = 8.0
    size_end: f32 = 0.0
    color: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 1.0 }
    color_end: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 0.0 }
    /// The most particles at one time.
    most: u64 = 10000
}

/// A source of particles. Change `x`, `y` and `spray` at any time.
struct Particles {
    /// You can change this at any time.
    spray: Spray
    x: f32
    y: f32
}

/// Make a source of particles.
fn Particles.new(s: Spray) -> Particles

/// How many there are now.
fn Particles.count(p: Particles) -> u64

/// Add this many at once: an explosion.
fn Particles.burst(mut p: Particles, n: u64)

/// Let time pass: give it `game.dt()`.
fn Particles.update(mut p: Particles, dt: f32)

/// Draw particles as soft circles.
fn Game.particles(mut g: Game, p: Particles)

/// Draw particles as an image.
fn Game.particles_as(mut g: Game, p: Particles, i: Image)
```

## Random numbers

```text
/// A row of random numbers. The same seed always gives the same row.
struct Random { .. }

/// A row of random numbers. The same seed gives the same row.
fn Random.new(seed: u64) -> Random

/// A number from `lo` up to `hi`.
fn Random.range(mut r: Random, lo: f32, hi: f32) -> f32

/// A whole number from 0 up to, but not including, `n`: a place in a list.
fn Random.below(mut r: Random, n: u64) -> u64

/// True this often: 0.25 is one time in four.
fn Random.chance(mut r: Random, p: f32) -> bool

/// A random number from `lo` up to `hi`. For a row that you can repeat, use `b2d.Random`.
fn Game.random(mut g: Game, lo: f32, hi: f32) -> f32

/// A random whole number from 0 up to, but not including, `n`.
fn Game.random_below(mut g: Game, n: u64) -> u64

/// True this often: 0.25 is one time in four.
fn Game.chance(mut g: Game, p: f32) -> bool

/// Smooth noise from 0 to 1, for hills, clouds and shaking: near points give near numbers.
fn noise(x: f32, y: f32, seed: u32) -> f32
```

## Saved files

```text
/// Keep text in a file, in the player's folder for games with this title. If the computer stops
/// halfway, the old file is still there.
fn Game.save(mut g: Game, name: str, text: str) fails

/// The text that `save` kept, or `.None` if there is no such file.
fn Game.load(g: Game, name: str) -> Option<str> fails
```

## Files and errors

```text
/// What b2d uses of the system. `main` provides it one time; a function that calls b2d needs it.
bundle Host = { Gl, Sdl, Shim, Box }

/// What can go wrong when a game opens a window or loads something.
enum Error {
    /// No window: the reason that the system gave.
    NoWindow { why: str }
    /// The graphics driver has no OpenGL 4.5 and no OpenGL ES 3.1.
    OldDriver
    /// There is no such file, or it cannot be read.
    NoFile { path: str }
    /// The file is not in a format that b2d reads.
    BadFile { path: str }
    /// The shader has a mistake: the message of the graphics driver.
    BadShader { why: str }
}

/// Read a whole file of the game. b2d looks inside the program if it was packed, then in the folder
/// where the player is, then in the folder of the program.
fn read_file(path: str) -> Vec<u8> fails

/// Write a whole file.
fn write_file(path: str, data: [u8]) fails
```
