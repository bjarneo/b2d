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
    /// Give the window a depth buffer. A game that draws 3D on the window is quicker with it. A 2D game does not need it.
    depth: bool = false
    /// Smooth the edges of meshes on the window: 4 is good, and 0 is off. It works only with `depth`.
    samples: i32 = 0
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
    /// The triangles of all scenes in 3D, and their orders to the graphics card. `quads` and `draws` do not count them.
    triangles: u64
    draws_3d: u64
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

## 3D: points, turns and places

```text
/// A point in space, or a direction.
struct V3 { x: f32 = 0.0, y: f32 = 0.0, z: f32 = 0.0 }

/// A point from its three numbers.
fn v3(x: f32, y: f32, z: f32) -> V3

/// The sum of two points.
fn V3.add(a: V3, b: V3) -> V3

/// The way from `b` to this point.
fn V3.sub(a: V3, b: V3) -> V3

/// This point, `k` times as far away from the middle of the world.
fn V3.mul(a: V3, k: f32) -> V3

/// This point and `k` times another one: `at.plus(speed, dt)`.
fn V3.plus(a: V3, b: V3, k: f32) -> V3

/// How much two directions go the same way. For directions of length 1, it is the cosine of the angle between them.
fn V3.dot(a: V3, b: V3) -> f32

/// The direction that stands on both of these: the thumb of the right hand, when its fingers go from `a` to `b`.
fn V3.cross(a: V3, b: V3) -> V3

/// How long it is.
fn V3.len(a: V3) -> f32

/// How far it is to another point.
fn V3.far(a: V3, b: V3) -> f32

/// The same direction with length 1. A direction without length stays as it is.
fn V3.unit(a: V3) -> V3

/// A point between this one (0) and another (1).
fn V3.mix(a: V3, b: V3, k: f32) -> V3

/// How a thing is turned. It is a quaternion: four numbers that work well for turns in space.
/// `b2d.Turn {}` does not turn at all.
struct Turn { x: f32 = 0.0, y: f32 = 0.0, z: f32 = 0.0, w: f32 = 1.0 }

/// A turn by an angle around a direction. When the direction comes to you, it goes against the clock.
fn Turn.around(axis: V3, angle: f32) -> Turn

/// A turn from three angles: `yaw` turns to the left, `pitch` turns the front down, and `roll` leans to the right.
/// The front of a thing is where z goes. First comes the roll, then the pitch, then the yaw.
fn Turn.angles(yaw: f32, pitch: f32, roll: f32) -> Turn

/// The turn that brings the front of a thing, which is where z goes, to `front`, with its head as near to `up` as it can be.
fn Turn.facing(front: V3, up: V3) -> Turn

/// The turn that brings the direction `a` to the direction `b` on the shortest way.
fn Turn.between(a: V3, b: V3) -> Turn

/// First this turn, then another one.
fn Turn.then(a: Turn, b: Turn) -> Turn

/// The turn that takes this one back.
fn Turn.back(a: Turn) -> Turn

/// Turn a point or a direction.
fn Turn.apply(a: Turn, v: V3) -> V3

/// The same turn with length 1. Many turns after each other lose a little of it.
fn Turn.unit(a: Turn) -> Turn

/// A turn between this one (0) and another (1), on the short way.
fn Turn.mix(a: Turn, b: Turn, k: f32) -> Turn

/// How large the turn is, in radians: 0 to half a turn.
fn Turn.angle(a: Turn) -> f32

/// Where a thing is, how it is turned and how large it is. Leave out what is fine as it is.
struct Place3 {
    at: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
    turn: Turn = Turn { x: 0.0, y: 0.0, z: 0.0, w: 1.0 }
    /// Its size against the mesh.
    size: f32 = 1.0
    /// Its size on each of its sides, for a box that is wider than high.
    stretch: V3 = V3 { x: 1.0, y: 1.0, z: 1.0 }
    /// Its colour, from `Color.bits`. White leaves the mesh as it is.
    tint: u32 = 0xFFFFFFFF
}

/// The matrix that brings a thing to this place.
fn Place3.matrix(p: Place3) -> Mat4

/// A matrix with four rows and four columns. The numbers lie column by column, as OpenGL wants them.
struct Mat4 { m: [f32; 16] }

/// The matrix that changes nothing.
fn Mat4.none() -> Mat4

/// First this matrix, then another one.
fn Mat4.then(a: Mat4, b: Mat4) -> Mat4

/// Where a point goes.
fn Mat4.point(a: Mat4, v: V3) -> V3

/// Where a direction goes: the place of the matrix does not count.
fn Mat4.arrow(a: Mat4, v: V3) -> V3

/// The place of the matrix: where the point (0, 0, 0) goes.
fn Mat4.at(a: Mat4) -> V3

/// Where a point goes with a matrix that makes far things small. The last number is how far the point is in front of the camera.
fn Mat4.project(a: Mat4, v: V3) -> (V3, f32)

/// The matrix that takes this one back. A matrix that makes everything flat has none, and gives `none`.
fn Mat4.inverse(a: Mat4) -> Mat4

/// The matrix of a camera at `eye` that looks at `target`.
fn Mat4.look(eye: V3, target: V3, up: V3) -> Mat4

/// The matrix of a lens: `fov` is the angle that it sees from the bottom to the top, and `wide` is its width against its height.
/// It sees things from `near` to `far`.
fn Mat4.lens(fov: f32, wide: f32, near: f32, far: f32) -> Mat4

/// The matrix of a lens that shows near and far things in the same size: `w` and `h` are what it sees.
fn Mat4.flat(w: f32, h: f32, near: f32, far: f32) -> Mat4

/// A box around something: its middle, and how far it goes to each side.
struct Box3 { middle: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }, half: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 } }

/// The box between two corners.
fn Box3.of(low: V3, high: V3) -> Box3

/// How far its corners are from its middle.
fn Box3.reach(r: Box3) -> f32

/// A box around this one after a matrix.
fn Box3.moved(r: Box3, m: Mat4) -> Box3

/// A line from a point into a direction, for `hit`.
struct Ray { from: V3, way: V3 }

/// What a ray hits first: the point, the direction that stands on the surface there, and how far away it is.
struct Hit { at: V3, normal: V3, far: f32 }
```

## 3D: scenes, light and meshes

```text
/// Where you look from in 3D. Leave out what is fine as it is.
struct Camera3 {
    /// Where the camera is.
    eye: V3 = V3 { x: 0.0, y: 2.0, z: 8.0 }
    /// The point that goes to the middle of the picture.
    target: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
    /// The way to the top of the picture. Lean it to roll the camera.
    up: V3 = V3 { x: 0.0, y: 1.0, z: 0.0 }
    /// The angle that it sees from the bottom to the top of the picture, in radians.
    fov: f32 = 1.0
    /// It sees nothing that is nearer than this. Do not make it smaller than you need: far things then get wrong edges.
    near: f32 = 0.25
    /// It sees nothing that is farther than this.
    far: f32 = 1000.0
}

/// The light of the day.
struct Sun {
    /// The way to the sun.
    way: V3 = V3 { x: 0.45, y: 0.8, z: 0.4 }
    color: Color = Color { r: 0.76, g: 0.7, b: 0.58, a: 1.0 }
    /// What comes from the sky, also in the shade: blue makes soft blue shadows. Together, both can be more than white.
    sky: Color = Color { r: 0.38, g: 0.44, b: 0.55, a: 1.0 }
    /// What comes back from the ground, for sides that look down.
    ground: Color = Color { r: 0.27, g: 0.25, b: 0.24, a: 1.0 }
    /// How far the light goes around things: 0 is a stone, 0.5 is snow or a cloud.
    soft: f32 = 0.0
    /// The light on the edges of figures that have a `rim` in their `Look`.
    rim: Color = Color { r: 0.7, g: 0.85, b: 1.0, a: 1.0 }
}

/// Air that hides far things. Give it the colour of the sky at the horizon.
struct Fog {
    color: Color = Color { r: 0.75, g: 0.82, b: 0.9, a: 1.0 }
    /// It starts this far away, and is complete at `end`.
    start: f32 = 40.0
    end: f32 = 400.0
    /// How thick it gets at `end`: with 0.8, a part of a far mountain stays.
    most: f32 = 1.0
    /// Mist that lies in valleys: complete below `low`, and nothing above `high`. The same number for both is no mist.
    low: f32 = 0.0
    high: f32 = 0.0
    /// How far you see into the mist.
    deep: f32 = 60.0
}

/// A light at a place, such as a street lamp.
struct Lamp {
    at: V3
    color: Color = Color { r: 1.0, g: 0.8, b: 0.5, a: 1.0 }
    /// Its light ends this far away.
    reach: f32 = 10.0
}

/// How a mesh goes over what is behind it.
enum Cover {
    /// It hides everything. This is the quickest way.
    Solid
    /// The empty parts of its image are holes: leaves, fences. It costs more than `Solid` on a small graphics chip.
    Holes
    /// You see through it as far as its colour and its image say: glass, smoke, marks on the ground.
    Clear
    /// Light on light: fire and glow.
    Add
}

/// How a mesh looks. Leave out what is fine as it is.
struct Look {
    color: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 1.0 }
    /// The image around it. `make_texture` makes one that repeats.
    image: Option<Image> = .None
    cover: Cover = .Solid
    /// Show also the back of its triangles: leaves, flags.
    both_sides: bool = false
    /// How much it shines by itself: 1 needs no light.
    glow: f32 = 0.0
    /// Light on its edges, to lift a figure from the background.
    rim: f32 = 0.0
    /// How much it throws the sun back, such as ice. It needs `fine`.
    gloss: f32 = 0.0
    /// Grains that sparkle in the sun, such as snow.
    glitter: f32 = 0.0
    /// Work out the light for each pixel, and not only for each corner. It costs more.
    fine: bool = false
    /// It lies on the ground, such as a trail: never let the ground hide it.
    on_ground: bool = false
    /// It throws a shadow, when the scene has `shadows`.
    shadow: bool = true
    /// Fog hides it when it is far away. Turn this off for a far mountain that goes with the camera.
    fog: bool = true
    /// A shader of the game, from `make_shader_3d`.
    shader: Option<Shader3> = .None
}

/// A mesh on the graphics card. It is small, so copy it freely.
struct Mesh { .. }

/// Bring a shape to the graphics card. Do this before the loop. `look` is how it looks when you draw it with `mesh`.
fn Game.make_mesh(mut g: Game, s: Shape3, look: Look) -> Mesh

/// Give a mesh another shape, such as a trail that grows. This is quick enough for each frame.
fn Game.change_mesh(mut g: Game, m: Mesh, s: Shape3)

/// Give the memory of a mesh back. After that, it draws nothing.
fn Game.free_mesh(mut g: Game, m: Mesh)

/// The box around a mesh.
fn Game.mesh_box(g: Game, m: Mesh) -> Box3

/// Start a scene in 3D. Everything until `end_3d` belongs to it. It starts with a plain sun, without fog and without lamps.
/// What you draw in 2D before it lies behind it, and what you draw after `end_3d` lies on top.
fn Game.begin_3d(mut g: Game, c: Camera3)

/// Where a point of the world is in the picture, in the units of 2D, and how far away it is. A point behind the camera has no place.
/// It works at any time, for names over figures and for arrows at the edge.
fn Game.to_screen(g: Game, c: Camera3, at: V3) -> Option<(f32, f32, f32)>

/// The ray from the camera through a point of the picture, such as the mouse. `Heights.hit` and `Shape3.hit` say what it meets.
fn Game.ray(g: Game, c: Camera3, x: f32, y: f32) -> Ray

/// The sun of this scene, and the light that comes from the sky and from the ground. Set it before the first mesh.
/// Its colours can change later in the scene, and the last ones count for all of it. With `shadows`, its way must stay the same.
fn Game.sun(mut g: Game, s: Sun)

/// The fog of this scene.
fn Game.fog(mut g: Game, f: Fog)

/// Put a lamp into this scene. The first four count.
fn Game.lamp(mut g: Game, l: Lamp)

/// Draw a mesh at a place, as it looks since `make_mesh`.
fn Game.mesh(mut g: Game, m: Mesh, p: Place3)

/// Draw a mesh at a place with another look.
fn Game.mesh_as(mut g: Game, m: Mesh, p: Place3, look: Look)

/// Show the scene. After it, you draw in 2D again.
fn Game.end_3d(mut g: Game)
```

## 3D: shapes

```text
/// One corner of a mesh. Leave out what is fine as it is.
struct Vertex {
    x: f32 = 0.0
    y: f32 = 0.0
    z: f32 = 0.0
    /// The direction that stands on the surface. The light needs it.
    nx: f32 = 0.0
    ny: f32 = 1.0
    nz: f32 = 0.0
    /// The point of the image that goes here: (0, 0) is its top left, (1, 1) its bottom right.
    u: f32 = 0.0
    v: f32 = 0.0
    /// Its colour, from `Color.bits`. White leaves the image as it is.
    color: u32 = 0xFFFFFFFF
}

/// Where the corner is.
fn Vertex.at(v: Vertex) -> V3

/// The direction that stands on the surface.
fn Vertex.normal(v: Vertex) -> V3

/// A corner from points: where it is, and the direction that stands on the surface.
fn corner(at: V3, normal: V3, u: f32, v: f32, color: u32) -> Vertex

/// A shape in the memory of the game. `make_mesh` brings it to the graphics card.
/// The front of a triangle is the side where its corners go against the clock.
struct Shape3 {
    points: Vec<Vertex> = []
    /// Three numbers for each triangle: places in `points`.
    order: Vec<u32> = []
}

/// Add a corner, and get its number for `face`.
fn Shape3.point(mut s: Shape3, v: Vertex) -> u32

/// Add a triangle between three corners. Seen from its front, they go against the clock.
fn Shape3.face(mut s: Shape3, a: u32, b: u32, c: u32)

/// Add a flat surface between four points. Seen from its front, they go against the clock, from the bottom left.
fn Shape3.quad(mut s: Shape3, a: V3, b: V3, c: V3, d: V3, color: u32)

/// Add a flat triangle between three points. Seen from its front, they go against the clock.
fn Shape3.triangle(mut s: Shape3, a: V3, b: V3, c: V3, color: u32)

/// A box of this width, height and depth around (0, 0, 0).
fn Shape3.box(w: f32, h: f32, d: f32) -> Shape3

/// A ball around (0, 0, 0). `parts` is how many sides it has around: 12 is good for small ones.
fn Shape3.ball(r: f32, parts: u32) -> Shape3

/// A cylinder around (0, 0, 0) with one radius at the bottom and one at the top. With 0 at the top, it is a cone.
fn Shape3.cylinder(bottom: f32, top: f32, h: f32, parts: u32) -> Shape3

/// Flat ground of this width and depth around (0, 0, 0), in `parts` by `parts` pieces. The image goes over it one time.
fn Shape3.plane(w: f32, d: f32, parts: u32) -> Shape3

/// The same shape in another colour.
fn Shape3.painted(move s: Shape3, c: Color) -> Shape3

/// The same shape at another place: moved, turned or stretched.
fn Shape3.placed(s: Shape3, p: Place3) -> Shape3

/// Add another shape to this one, at a place. The tint of the place multiplies its colours.
fn Shape3.add(mut s: Shape3, other: Shape3, p: Place3)

/// Work out the directions of the surface again, from the triangles around each corner. Triangles that share a corner look round there.
fn Shape3.smooth(mut s: Shape3)

/// The box around the shape.
fn Shape3.bounds(s: Shape3) -> Box3

/// Where a ray hits a shape first, when the shape is at this place.
fn Shape3.hit(s: Shape3, p: Place3, r: Ray) -> Option<Hit>
```

## 3D: textures

```text
/// How a texture covers a mesh. Leave out what is fine as it is.
struct Coat {
    /// It starts again at its edges, such as snow or bricks. Without this, its edges go on for ever.
    repeat: bool = true
    /// Square pixels, as pixel art wants.
    sharp: bool = false
    /// How clean it stays when you look along it, from 1 to 16. More costs more, and a chip can have a smaller limit.
    slant: f32 = 4.0
    /// It has empty parts, and its look has the cover `Holes`: leaves, fences. This keeps thin parts visible from far away.
    holes: bool = false
}

/// Load a texture for meshes from an image file.
fn Game.load_texture(mut g: Game, path: str, how: Coat) -> Image fails

/// A texture for meshes from its pixels: 4 bytes each, red, green, blue and alpha.
fn Game.make_texture(mut g: Game, w: u32, h: u32, move pixels: Vec<u8>, how: Coat) -> Image
```

## 3D: ground

```text
/// The height of a point without ground. `make_ground` leaves out each triangle that has such a corner, and `height` gives this number there.
/// Ground can have holes and edges with it, such as an island in the air.
const NO_GROUND: f32 = -1.0e9

/// A grid of heights. The game writes into it, asks it for heights, and `make_ground` shows it.
struct Heights {
    /// How many points it has in the direction of x, and in the direction of z.
    w: u32
    d: u32
    /// How far it is from one point to the next.
    cell: f32
    /// Where its first point is.
    x: f32
    z: f32
    /// The height of each point, row by row: the point (i, j) is number `j * w + i`.
    at: Vec<f32>
    /// The colour of each point, from `Color.bits`.
    colors: Vec<u32>
}

/// Flat ground with `w` by `d` points, and with its middle at (0, 0).
fn Heights.new(w: u32, d: u32, cell: f32) -> Heights

/// Give each point its height: `heights.fill { x, z => b2d.noise(x * 0.1, z * 0.1, 7) * 5.0 }`.
fn Heights.fill(mut h: Heights, f: (f32, f32) -> f32)

/// Give each point its colour. The function gets the point and the direction that stands on the ground.
fn Heights.paint(mut h: Heights, f: (V3, V3) -> Color)

/// The point (i, j) of the grid.
fn Heights.point(h: Heights, i: u32, j: u32) -> V3

/// The direction that stands on the ground at the point (i, j) of the grid.
fn Heights.lean(h: Heights, i: u32, j: u32) -> V3

/// The height of the ground at a place. It is the height that you see: a thing at this height stands on the ground.
fn Heights.height(h: Heights, x: f32, z: f32) -> f32

/// The direction that stands on the ground at a place. It changes softly from place to place.
fn Heights.normal(h: Heights, x: f32, z: f32) -> V3

/// Whether a place lies over the grid.
fn Heights.has(h: Heights, x: f32, z: f32) -> bool

/// Where a ray hits the ground first, up to `far` away.
fn Heights.hit(h: Heights, r: Ray, far: f32) -> Option<Hit>

/// A part of the ground as a shape: `n` by `m` cells from the point (i, j). With a `step` of 2, it takes only every second point.
/// `tile` is how much ground the image covers. `skirt` lets a wall hang down from the edges, so that no gap shows beside a part with another step.
fn Heights.shape(h: Heights, i: u32, j: u32, n: u32, m: u32, step: u32, tile: f32, skirt: f32) -> Shape3

/// How to show ground. Leave out what is fine as it is.
struct Tiles {
    /// How much ground the image of the look covers.
    tile: f32 = 4.0
    /// The ground is in pieces of this many cells, and b2d skips pieces that are not in the picture.
    piece: u32 = 32
    /// Farther away than this, four pieces join to one with a quarter of their triangles. At each double distance, four of those join again.
    fine: f32 = 120.0
}

/// Ground on the graphics card. `g.ground` draws it.
struct Ground { .. }

/// Bring a grid of heights to the graphics card.
fn Game.make_ground(mut g: Game, h: Heights, look: Look, how: Tiles) -> Ground

/// Draw the ground.
fn Game.ground(mut g: Game, ground: Ground)

/// Give the memory of the ground back.
fn Game.free_ground(mut g: Game, move ground: Ground)
```

## 3D: many things

```text
/// What b2d shows instead of a mesh that is far away.
struct Far {
    /// A mesh with fewer triangles, or none.
    mesh: Option<Mesh> = .None
    /// It takes the place of the mesh from this distance on.
    from: f32 = 60.0
    /// Nothing is there from this distance on. 0 is no limit.
    end: f32 = 0.0
}

/// Tell b2d what to show when a mesh is far away. The simpler mesh can have a simpler one again.
/// Do this before `make_copies`.
fn Game.far(mut g: Game, m: Mesh, how: Far)

/// Draw a mesh at many places, all in one order to the graphics card. For things that stay where they are, `make_copies` costs less.
fn Game.meshes(mut g: Game, m: Mesh, places: [Place3])

/// Copies of a mesh that stay where they are, such as trees. Put them into a `Copies` once, and draw all of them with `g.copies`.
/// They lie on the graphics card, and the processor only looks at groups of them.
struct Copies { .. }

/// Get many copies of a mesh ready.
fn Game.make_copies(mut g: Game, m: Mesh, places: [Place3]) -> Copies

/// How many copies there are.
fn Copies.len(c: Copies) -> u64

/// Give the memory of copies back.
fn Game.free_copies(mut g: Game, move c: Copies)

/// Draw all copies that are in the picture.
fn Game.copies(mut g: Game, c: Copies)

/// A picture in the world that always looks at the camera.
struct Spot3 {
    /// Where the anchor of the image goes: `image.anchored(0.5, 1.0)` stands on this point.
    at: V3
    /// Its height. The width follows from the image.
    size: f32 = 1.0
    /// Clockwise, in radians.
    angle: f32 = 0.0
    tint: u32 = 0xFFFFFFFF
}

/// How to show pictures that look at the camera.
enum Facing {
    /// Always the front, from each side and from above: snow, sparks, smoke.
    Camera
    /// It turns to the camera, but it stays upright: far trees, people at the edge of the road.
    Upright
}

/// Draw many pictures that look at the camera, all in one order to the graphics card. `look` needs an image.
/// Without `Solid` and `Holes`, the far ones come first. The graphics card turns them.
fn Game.sprites(mut g: Game, look: Look, how: Facing, spots: [Spot3])
```

## 3D: files

```text
/// Another colour for a material of a file, such as the jacket of one rider.
struct Dye {
    /// The name of the material, as Blender shows it.
    name: str
    color: Color
}

/// Read all triangles of a `.glb` file as one shape, at rest. A game can add it to another shape, or let a ray hit it.
fn load_shape(path: str) -> Shape3 fails
```

## 3D: models and figures

```text
/// A model on the graphics card. `g.model` draws it at rest, and `g.figure` draws it in a stance.
struct Model { .. }

/// A movement of a model, such as a walk. It is small, so copy it freely.
struct Clip {
    /// How long it is, in seconds.
    length: f32
}

/// How a figure stands in one moment. Make it once for each figure with `stance`, and change it in each frame.
struct Stance { .. }

/// Load a `.glb` file, for example from Blender. `look` is for all of it: its colour goes over the colours of the file.
/// An image, holes and glow come from the file.
fn Game.load_model(mut g: Game, path: str, look: Look) -> Model fails

/// The same as `load_model`, with other colours for materials: `[b2d.Dye { name: "jacket", color: b2d.hex(0x2060E0) }]`.
fn Game.load_dyed(mut g: Game, path: str, look: Look, dyes: [Dye]) -> Model fails

/// Make a model from the bytes of a `.glb` file. The name is for the message when the file is broken.
fn Game.make_model(mut g: Game, name: str, move bytes: Vec<u8>, look: Look) -> Model fails

/// The clip with this name, as Blender shows it.
fn Model.clip(m: Model, name: str) -> Option<Clip>

/// The names of all clips.
fn Model.clips(m: Model) -> Vec<str>

/// The number of the bone or the part with this name.
fn Model.bone(m: Model, name: str) -> Option<u32>

/// The names of all bones and parts. Their places in the list are their numbers.
fn Model.bones(m: Model) -> Vec<str>

/// The model as it is in the file, ready to move.
fn Model.stance(m: Model) -> Stance

/// Go back to how the model is in the file.
fn Stance.rest(mut s: Stance, m: Model)

/// Go to another stance: 0 is no change, and 1 is the other one.
fn Stance.mix(mut s: Stance, other: Stance, k: f32)

/// Go to a moment of a clip. `k` says how far: 1 is only the clip, and 0.5 is half way between the stance before and the clip.
/// A clip starts again at its end. For a clip that runs one time, use `std.f32.min(time, clip.length)`.
fn Stance.play(mut s: Stance, m: Model, c: Clip, time: f32, k: f32)

/// The same as `play`, but only for one bone and everything that hangs on it, such as an arm that waves while the figure walks.
fn Stance.play_on(mut s: Stance, m: Model, bone: u32, c: Clip, time: f32, k: f32)

/// Turn a bone by hand, on top of what the clip does. The turn is in the directions of the model: x is its left side, y is up and z is its front.
/// Everything that hangs on the bone follows.
fn Stance.turn(mut s: Stance, m: Model, bone: u32, t: Turn)

/// Turn a bone around its own directions: in files from Blender, y goes along the bone.
fn Stance.twist(mut s: Stance, bone: u32, t: Turn)

/// Move a bone by hand, in the directions of the model.
fn Stance.move_by(mut s: Stance, m: Model, bone: u32, by: V3)

/// Make a bone and everything that hangs on it larger or smaller.
fn Stance.scale(mut s: Stance, bone: u32, k: f32)

/// Where a bone starts, in the space of the model.
fn Stance.bone_at(s: Stance, m: Model, bone: u32) -> V3

/// Bring the end of a leg or an arm to a point in the space of the model, such as a hand to a board. `bone` is the foot or the hand.
/// The two bones above it turn for that, and the knee or the elbow goes to the side of `knee`.
fn Stance.reach(mut s: Stance, m: Model, bone: u32, to: V3, knee: V3)

/// Where something goes that a figure at `p` holds with a bone, such as a board at a foot. When the model is at rest, the thing looks in the same direction as the model.
fn Stance.hold(s: Stance, m: Model, bone: u32, p: Place3) -> Place3

/// Draw a model as it is in the file.
fn Game.model(mut g: Game, m: Model, p: Place3)

/// Draw a model in a stance.
fn Game.figure(mut g: Game, m: Model, s: Stance, p: Place3)

/// Get many copies of a model ready that do not move, such as houses or trees.
fn Game.copies_of(mut g: Game, m: Model, places: [Place3]) -> Copies

/// Tell b2d what to show when a model is far away: a model with the same parts and fewer triangles, or nothing.
fn Game.far_model(mut g: Game, m: Model, other: Option<Model>, from: f32, end: f32)
```

## 3D: shadows

```text
/// Real shadows from the sun, for a part of the world. Leave out what is fine as it is.
struct Shadows {
    /// The middle of the part with shadows. Without it, the part lies in front of the camera.
    at: Option<V3> = .None
    /// How far shadows go from there to each side. A small part has sharper shadows.
    reach: f32 = 30.0
    /// The size of the shadow map in pixels: 512, 1024 or 2048.
    size: u32 = 1024
    /// Soft edges. They cost three more looks at the map for each pixel.
    soft: bool = true
    /// How much of the sun a shadow takes away.
    dark: f32 = 1.0
}

/// Let the sun throw shadows in this scene. Call it before the first mesh, and after `sun`.
fn Game.shadows(mut g: Game, how: Shadows)

/// A soft dark mark on the ground, such as the shadow below a figure. It costs almost nothing.
struct Shade {
    /// The point on the ground.
    at: V3
    /// The direction that stands on the ground there: `heights.normal(x, z)`.
    normal: V3 = V3 { x: 0.0, y: 1.0, z: 0.0 }
    /// How wide it is, and how long.
    wide: f32 = 1.0
    long: f32 = 1.0
    /// The direction of its long side.
    way: V3 = V3 { x: 0.0, y: 0.0, z: 1.0 }
    color: Color = Color { r: 0.10, g: 0.14, b: 0.26, a: 0.55 }
}

/// Draw a soft dark mark on the ground. All marks of a scene are one draw.
fn Game.shade(mut g: Game, s: Shade)

/// A white dot with a soft edge, for `sprites`: sparks, glow, snow.
fn Game.soft_dot(mut g: Game) -> Image
```

## 3D: sky, snow and shaders

```text
/// A sky behind a scene. Leave out what is fine as it is.
struct Sky {
    /// The colour above you.
    top: Color = Color { r: 0.16, g: 0.38, b: 0.72, a: 1.0 }
    /// The colour at the horizon and below it. Use the colour of the fog.
    horizon: Color = Color { r: 0.75, g: 0.82, b: 0.9, a: 1.0 }
    /// How high the colour of the horizon goes: 1 is up to the top.
    high: f32 = 0.6
    /// How bright the sun and the light around it are. 0 is no sun.
    sun: f32 = 1.0
}

/// Draw a sky. It is behind everything in the scene, and it costs only the pixels that nothing else covers.
fn Game.sky(mut g: Game, s: Sky)

/// Snow or rain that falls everywhere around the camera. Leave out what is fine as it is.
struct Snow {
    /// How many flakes are around the camera.
    amount: u32 = 800
    /// They fill a box of this size, which goes with the camera.
    room: f32 = 24.0
    /// The size of a flake.
    size: f32 = 0.06
    /// Where they move in one second.
    fall: V3 = V3 { x: 0.6, y: -1.6, z: 0.3 }
    /// How the camera moves in one second. Flakes become lines when it is quick.
    speed: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
    color: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 0.9 }
}

/// Let it snow. All flakes are one draw, and the graphics card moves them.
fn Game.snow(mut g: Game, s: Snow)

/// A shader of the game for meshes. Put it into a `Look`.
struct Shader3 { .. }

/// Make a shader for meshes from GLSL. It has two parts, and an empty text leaves a part out.
///
/// `vec3 bend(vec3 place, vec3 base, vec2 uv)` moves the corners: `place` is a corner in the world, and `base` is where the mesh stands. Use it for flags and trees in the wind.
///
/// `vec4 pixel(vec4 color, vec2 uv)` returns the colour of a pixel. It gets the colour with light and shadow, and fog comes after it.
/// This part can use `here`, the place in the world, `facing`, the direction of the surface, and `look(uv)`, which reads the image.
///
/// Both can use `value(0)` to `value(31)`, the numbers that the game sets, `seconds` and `camera`.
fn Game.make_shader_3d(mut g: Game, bend: str, pixel: str) -> Shader3 fails

/// Give a shader for meshes four numbers, which it reads as `value(i)`. All meshes of a scene see the last numbers before `end_3d`.
fn Game.shader_value_3d(mut g: Game, s: Shader3, i: u32, x: f32, y: f32, z: f32, w: f32)
```

## 3D: trails

```text
/// A track that grows behind a thing. The old end goes away when it is longer than it may be.
struct Trail { .. }

/// Make a trail that is `wide` and at most `long`. Its image goes from the left to the right side of the trail, and repeats along it.
fn Game.make_trail(mut g: Game, wide: f32, long: f32, look: Look) -> Trail

/// Let the trail go on to a point on the ground. `normal` stands on the ground there, and `much` says how strong the track is: 0 is nothing, and 1 is all of it.
/// Call it in each frame. b2d keeps a point after each step that is as long as the trail is wide.
fn Trail.add(mut t: Trail, at: V3, normal: V3, much: f32)

/// End the track here, such as before a jump. The next `add` starts a new one.
fn Trail.lift(mut t: Trail)

/// Remove the whole track.
fn Trail.clear(mut t: Trail)

/// Draw a trail.
fn Game.trail(mut g: Game, mut t: Trail)
```

## Network play

```text
/// Who you are, and which game you play. Leave out what is fine as it is.
struct Lan {
    /// The name of the game. Only games with the same name find each other.
    game: str = "b2d"
    /// Make it higher when your messages change. Then an old game sees the new one, but cannot join it.
    version: u32 = 1
    /// The name of the player, at most 32 bytes.
    name: str = "Player"
    /// So many seconds without a word from somebody, and the connection is lost.
    patience: f32 = 8.0
    /// The most bytes in one safe message, at most 256 MB. When more than four of these wait for one player, that player is too slow, and lost.
    biggest: u64 = 4194304
    /// The first of the 8 ports that games use. The first program on a device takes this one.
    port: u32 = 28700
    /// Also ask each address of the network when you look for games. That finds games where a firewall or the Wi-Fi stops
    /// questions to all.
    knock: bool = true
}

/// A game that you host: what others see in their list.
struct Party {
    /// The name in the list, at most 48 bytes.
    name: str = "Game"
    /// Free text, such as the map: at most 120 bytes.
    about: str = ""
    /// The most players, you included: 2 to 64.
    most: u32 = 8
    /// Whether others can join now.
    open: bool = true
    /// Whether players can send to each other. The host passes these messages on.
    talk: bool = true
    /// When the host goes, another player becomes the host and the game goes on. Your game must be able to do that: read
    /// `News.NewHost`. Without it, the game ends for everybody.
    pass_on: bool = false
}

/// A game on the network.
struct Found {
    name: str
    about: str
    players: u32
    most: u32
    /// Whether it lets people in.
    open: bool
    /// Whether it has your version. If not, you cannot join.
    fits: bool
    version: u32
    /// The seconds that a question and its answer take.
    ping: f32
    /// Where it is, such as 192.168.1.20:28700.
    address: str
}

/// What you do on the network.
enum Status {
    /// Nothing, or you look for games.
    Alone
    /// You asked a host, and wait for its answer.
    Joining
    /// You play in the game of a host.
    Guest
    /// You are the host.
    Host
}

/// What happened, from `Net.next`. Players are numbers: 0 to 63. A number is free again when its player leaves.
enum News {
    /// You are in the game. `Net.me` is your number. News about each player who is there comes next.
    Ready
    /// A player came.
    Joined { who: u32 }
    /// A player went, and why.
    Left { who: u32, why: Why }
    /// A message is ready to read.
    Message { from: u32 }
    /// You could not join, and why.
    Refused { why: Why }
    /// The game is over for you, and why.
    Ended { why: Why }
    /// The host went, and this player is the host now. It can be you.
    NewHost { who: u32 }
}

/// Why somebody is not in the game.
enum Why {
    /// The player left.
    Left
    /// Nothing came for too long.
    Lost
    /// The host sent the player away.
    Kicked
    /// The host ended the game.
    Closed
    /// All places are taken.
    Full
    /// The host lets nobody in now.
    Shut
    /// The host has another version of the game.
    OtherVersion
    /// There is another game at this address.
    OtherGame
    /// Nobody answers at this address.
    NoAnswer
    /// The other program sent something that it should not.
    Broken
}

/// A bad network, for tests: `Net.pretend`. The numbers are for what this program sends.
struct BadNet {
    /// The part of the packets that get lost: 0.2 is one in five.
    loss: f32 = 0.0
    /// The part that arrives two times.
    twice: f32 = 0.0
    /// The part that arrives with a wrong bit.
    harm: f32 = 0.0
    /// How many seconds each packet takes, and at most how many more.
    delay: f32 = 0.0
    jitter: f32 = 0.0
    /// The most bytes in a second, or 0 for no limit.
    rate: f32 = 0.0
}

/// What went through the network in the last second.
struct Traffic { bytes_in: u64, bytes_out: u64, packets_in: u64, packets_out: u64 }

/// Your place on the network. Open it one time, call `update` in each frame, and `close` it at the end.
linear struct Net { .. }

/// Go to the network. It fails only if the system does not let this program use it.
fn Net.open(move set: Lan) -> Net fails

/// Leave the network. The others know it at once.
fn Net.close(move n: Net)

/// Start a game that others can find and join. You are player 0.
fn Net.host(mut n: Net, move party: Party)

/// Change what others see in their list, how many can join, or whether they can join at all. Only the host can do this.
fn Net.set_party(mut n: Net, move party: Party)

/// The game that you play in.
fn Net.party(n: Net) -> view Party

/// Look for games from now on. `games` has the list, and `update` keeps it new.
fn Net.find(mut n: Net)

/// Look for games no more. The list stays as it is.
fn Net.stop_finding(mut n: Net)

/// The games on the network, the first one that answered first.
fn Net.games(n: Net) -> [Found]

/// Ask a game from the list to let you in: 0 is the first of `games`. `News.Ready` or `News.Refused` tells what came of it.
/// It gives `false` if there is no such game.
fn Net.join(mut n: Net, i: u64) -> bool

/// Ask the game at an address to let you in, such as `192.168.1.20` or `192.168.1.20:28700`. It gives `false` if this is no address.
fn Net.join_at(mut n: Net, address: str) -> bool

/// The address of this computer on the network, to tell to others: they can give it to `join_at`. It is empty without a network,
/// and the host looks again every two seconds.
fn Net.address(n: Net) -> str

/// Leave the game, or end it if you are the host. The others know it at once.
fn Net.leave(mut n: Net)

/// Send a player away. Only the host can do this.
fn Net.kick(mut n: Net, who: u32)

/// What you do now.
fn Net.status(n: Net) -> Status

/// Whether you are the host.
fn Net.is_host(n: Net) -> bool

/// Whether you are in a game, as its host or as a guest.
fn Net.in_game(n: Net) -> bool

/// Your number.
fn Net.me(n: Net) -> u32

/// The number of the host.
fn Net.host_player(n: Net) -> u32

/// Whether there is a player with this number. You are one too.
fn Net.has(n: Net, who: u32) -> bool

/// The numbers of all players, you included.
fn Net.players(n: Net) -> Vec<u32>

/// How many players there are, you included.
fn Net.count(n: Net) -> u32

/// The name of a player, or empty text.
fn Net.name(n: Net, who: u32) -> str

/// Take another name. The others learn it.
fn Net.set_name(mut n: Net, name: str)

/// How many seconds a packet takes from a player to the host and back. For the host it is 0.
fn Net.ping(n: Net, who: u32) -> f32

/// The part of the packets that get lost between a player and the host: 0 is none, 1 is all.
fn Net.loss(n: Net, who: u32) -> f32

/// The bytes and packets of the last second.
fn Net.traffic(n: Net) -> Traffic

/// The shared time in seconds: it is the same for all players, and starts at 0 when the host starts the game.
/// It stays the same during a frame.
fn Net.time(n: Net) -> f64

/// When the message that you read now was sent, in the shared time. For a safe message it is the time of this frame.
fn Net.sent(n: Net) -> f64

/// Make the network worse, for tests. The variable B2D_NET does the same without a change in the game.
fn Net.pretend(mut n: Net, b: BadNet)

/// Send a safe message to one player. It arrives, one time, and in the order in which you sent. It can be large:
/// quick messages do not wait for it.
fn Net.send(mut n: Net, to: u32, m: Message)

/// Send a safe message to all other players.
fn Net.send_all(mut n: Net, m: Message)

/// Send a safe message to all other players but one.
fn Net.send_but(mut n: Net, but: u32, m: Message)

/// Send a quick message to one player. It can get lost, and one that is older than the last one never arrives. Use it for
/// what you send again and again, such as where a player is. The most is 35,000 bytes, and below 1,100 is best.
fn Net.quick(mut n: Net, to: u32, m: Message)

/// Send a quick message to all other players.
fn Net.quick_all(mut n: Net, m: Message)

/// Send a quick message to all other players but one.
fn Net.quick_but(mut n: Net, but: u32, m: Message)

/// What happened since you asked last, one thing at a time. A message goes into `m`, ready to read.
/// Ask in each frame until it gives `.None`.
fn Net.next(mut n: Net, mut m: Message) -> Option<News>

/// Take what came, and send what waits. Call it one time at the start of each frame. It never waits.
fn Net.update(mut n: Net)

/// Send what waits now. `update` does it too, one frame later: call this at the end of a frame, and the others get your
/// messages sooner.
fn Net.flush(mut n: Net)
```

## Messages

```text
/// Bytes that you write from the start and read from the start. Keep one and `clear` it, instead of a new one each time.
///
/// A read never goes outside the bytes. If there is nothing left, it gives 0 or empty text, and `ok` is false from then on.
/// So you can read a whole message first and then ask `ok` one time.
struct Message { .. }

/// An empty message.
fn Message.new() -> Message

/// A message from bytes, such as those of a file.
fn Message.of(bytes: [u8]) -> Message

/// Make it empty. It keeps its memory, so this costs nothing.
fn Message.clear(mut m: Message)

/// Read from the start again.
fn Message.rewind(mut m: Message)

/// How many bytes it has.
fn Message.len(m: Message) -> u64

/// How many bytes are left to read.
fn Message.left(m: Message) -> u64

/// Whether every read so far found what it wanted.
fn Message.ok(m: Message) -> bool

/// All its bytes, for example to write them into a file.
fn Message.bytes(m: Message) -> [u8]

/// Write yes or no: 1 byte.
fn Message.put_bool(mut m: Message, v: bool)

/// Write a whole number from 0 to 255: 1 byte.
fn Message.put_u8(mut m: Message, v: u8)

/// Write a whole number from 0 to 65535: 2 bytes.
fn Message.put_u16(mut m: Message, v: u16)

/// Write a whole number from 0: 4 bytes.
fn Message.put_u32(mut m: Message, v: u32)

/// Write a large whole number from 0: 8 bytes.
fn Message.put_u64(mut m: Message, v: u64)

/// Write a whole number that can be below 0: 4 bytes.
fn Message.put_i32(mut m: Message, v: i32)

/// Write a number: 4 bytes.
fn Message.put_f32(mut m: Message, v: f32)

/// Write a time or another number that needs many digits: 8 bytes.
fn Message.put_f64(mut m: Message, v: f64)

/// Write a whole number that is mostly small, such as how many things follow: 1 byte below 128, 2 below 16384, at most 10.
fn Message.put_count(mut m: Message, v: u64)

/// Write a number between two others with 2 bytes: read it with the same two. It is exact to 1/65535 of the way between them.
fn Message.put_between(mut m: Message, v: f32, lo: f32, hi: f32)

/// Write an angle with 2 bytes. It comes back between minus half a turn and half a turn.
fn Message.put_angle(mut m: Message, v: f32)

/// Write a point in space: 12 bytes.
fn Message.put_point(mut m: Message, v: V3)

/// Write a turn in space with 4 bytes. It comes back with an error below a quarter of a degree.
fn Message.put_turn(mut m: Message, v: Turn)

/// Write text: 1 or 2 bytes more than the text has.
fn Message.put_text(mut m: Message, v: str)

/// Write bytes as they are. The reader must know how many there are.
fn Message.put_bytes(mut m: Message, v: [u8])

/// Read what `put_bool` wrote.
fn Message.bool(mut m: Message) -> bool

/// Read what `put_u8` wrote.
fn Message.u8(mut m: Message) -> u8

/// Read what `put_u16` wrote.
fn Message.u16(mut m: Message) -> u16

/// Read what `put_u32` wrote.
fn Message.u32(mut m: Message) -> u32

/// Read what `put_u64` wrote.
fn Message.u64(mut m: Message) -> u64

/// Read what `put_i32` wrote.
fn Message.i32(mut m: Message) -> i32

/// Read what `put_f32` wrote. A number without end, or one that is no number, comes as 0, so you can count with it.
fn Message.f32(mut m: Message) -> f32

/// Read what `put_f64` wrote. A number without end, or one that is no number, comes as 0.
fn Message.f64(mut m: Message) -> f64

/// Read what `put_count` wrote.
fn Message.count(mut m: Message) -> u64

/// Read what `put_count` wrote, if it is below `n`. A larger number makes the message bad and gives 0. Use it for a
/// place in a list, or for how many things follow.
fn Message.below(mut m: Message, n: u64) -> u64

/// Read what `put_between` wrote, with the same two numbers.
fn Message.between(mut m: Message, lo: f32, hi: f32) -> f32

/// Read what `put_angle` wrote.
fn Message.angle(mut m: Message) -> f32

/// Read what `put_point` wrote.
fn Message.point(mut m: Message) -> V3

/// Read what `put_turn` wrote. It always has length 1.
fn Message.turn(mut m: Message) -> Turn

/// Read what `put_text` wrote. Bytes that are no text become a sign for that.
fn Message.text(mut m: Message) -> str

/// Read `n` bytes as they are. It is empty if there are not so many.
fn Message.take(mut m: Message, n: u64) -> Vec<u8>
```

## Smooth movement of others

```text
/// A thing in 2D that another computer moves. Tell it each state that arrives with `hear`, and ask in each frame with `at`
/// where to draw it.
struct Glide {
    /// A step that is longer than this is a jump: the thing is there at once.
    leap: f32
}

/// A thing that has no place yet.
fn Glide.new() -> Glide

/// A state came: when it was sent, `net.sent()`, what time it is, `net.time()`, and the state.
fn Glide.hear(mut g: Glide, sent: f64, now: f64, x: f32, y: f32, angle: f32)

/// Where to draw it now: give it `net.time()`. The place has the size 1.
fn Glide.at(mut g: Glide, now: f64) -> Place

/// How quickly it moves, in units a second: for the animation of a walk.
fn Glide.speed(g: Glide) -> (f32, f32)

/// How many seconds old the newest state is. It is a large number before the first one.
fn Glide.age(g: Glide, now: f64) -> f32

/// How many seconds the picture is behind.
fn Glide.delay(g: Glide) -> f32

/// A thing in 3D that another computer moves: the same as `Glide`, with a point and a turn.
struct Glide3 {
    /// A step that is longer than this is a jump: the thing is there at once.
    leap: f32
}

/// A thing that has no place yet.
fn Glide3.new() -> Glide3

/// A state came: when it was sent, `net.sent()`, what time it is, `net.time()`, and the state.
fn Glide3.hear(mut g: Glide3, sent: f64, now: f64, point: V3, turn: Turn)

/// Where to draw it now: give it `net.time()`. The place has the size 1.
fn Glide3.at(mut g: Glide3, now: f64) -> Place3

/// How quickly it moves, in units a second: for the animation of a walk.
fn Glide3.speed(g: Glide3) -> V3

/// How many seconds old the newest state is. It is a large number before the first one.
fn Glide3.age(g: Glide3, now: f64) -> f32

/// How many seconds the picture is behind.
fn Glide3.delay(g: Glide3) -> f32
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
bundle Host = { Gl, Sdl, Shim, Box, Wire }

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
    /// The model cannot be used, and why.
    BadModel { path: str, why: str }
    /// The system gives no way to the network: the number of its reason.
    NoNetwork { number: i32 }
    /// The shader has a mistake: the message of the graphics driver.
    BadShader { why: str }
}

/// Read a whole file of the game. b2d looks inside the program if it was packed, then in the folder
/// where the player is, then in the folder of the program.
fn read_file(path: str) -> Vec<u8> fails

/// Write a whole file.
fn write_file(path: str, data: [u8]) fails
```
