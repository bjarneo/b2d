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
    /// Stable identifier for saved files. Independent of `title` changes.
    id: str = ""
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
    /// Show the game in a headset when there is one. Without a headset, it runs in the window as usual.
    vr: bool = false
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

/// The shape of the mouse pointer over the window.
enum Cursor { Arrow, Hand, Text, Cross, Move, ResizeH, ResizeV, NotAllowed }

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

/// Returns `true` during the frame after a graphics device reset or render target reset.
/// Games can re-render canvases or reload custom textures when this is true.
fn Game.graphics_reset(g: Game) -> bool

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

/// Whether the window fills the screen now.
fn Game.is_fullscreen(g: Game) -> bool

/// Whether the window currently has keyboard focus.
fn Game.has_focus(g: Game) -> bool

/// Let the touchpad work while keys are held. Desktops switch it off while somebody types, but a player always holds keys.
/// This works on Hyprland. The rule of the desktop comes back when the window is not in front any more, and at the end.
fn Game.touchpad_always(mut g: Game, on: bool)

/// Turn vertical sync on or off while the game runs.
fn Game.set_vsync(mut g: Game, on: bool)

/// Resize the window on desktop. Does nothing on a phone.
fn Game.set_size(mut g: Game, w: i32, h: i32)

/// Set the icon of the window from RGBA pixels (`w * h * 4` bytes).
fn Game.set_icon(mut g: Game, w: u32, h: u32, pixels: [u8])

/// Change the shape of the mouse pointer over the window.
fn Game.set_cursor(mut g: Game, c: Cursor)

/// Information about a connected monitor / display.
struct Display {
    /// OS display identifier (pass to `Game.set_display`).
    id: u32
    /// Top-left position in desktop coordinates.
    x: i32
    y: i32
    /// Resolution in desktop units.
    width: i32
    height: i32
    /// Refresh rate in Hz.
    hz: f32
    /// DPI content scale factor (e.g. `1.0`, `2.0`).
    scale: f32
}

/// Paths of files dragged and dropped onto the game window during this frame.
fn Game.dropped_files(g: Game) -> Vec<str>

/// All connected displays / monitors.
fn Game.displays(g: Game) -> Vec<Display>

/// Move the game window centered onto the display with identifier `id` (from `Game.displays`). Returns `true` on success.
fn Game.set_display(mut g: Game, id: u32) -> bool

/// The player's preferred OS language / locale tag (e.g. `"en-US"`, `"nb-NO"`, `"ja-JP"`).
fn Game.locale(g: Game) -> str

/// Live device accelerometer reading in m/s² (mobile / handheld / motion controllers), or `(0, 0, 0)` if unavailable.
fn Game.accel(g: Game) -> V3

/// Live device gyroscope reading in rad/s (mobile / handheld / motion controllers), or `(0, 0, 0)` if unavailable.
fn Game.gyro(g: Game) -> V3

/// Open a native OS "Open File" dialog with optional filter (e.g. `"Levels"`, `"json;b2d"`). Returns `.None` if cancelled or headless.
fn Game.pick_file(mut g: Game, filter_name: str, filter_ext: str) -> Option<str>

/// Open a native OS "Save File" dialog with optional filter (e.g. `"Save"`, `"sav"`). Returns `.None` if cancelled or headless.
fn Game.pick_save(mut g: Game, filter_name: str, filter_ext: str) -> Option<str>

/// Wait until the graphics card has drawn everything. A game does not need this: it is for measuring.
fn Game.finish(mut g: Game)

/// Say what is here: its name for the player, and the box around it. `g.here("Pink slime", x - 80.0, y - 110.0, 160.0, 120.0)`.
/// It draws nothing. A program that shows the game can then name the thing under the mouse, see `B2D_THINGS` in tools.md.
/// Call it where you draw the thing: the box moves, turns and grows with it. A thing that comes later lies on top.
/// On a canvas, the place counts as if the canvas fills the picture. A canvas of another form says nothing.
fn Game.here(mut g: Game, name: str, x: f32, y: f32, w: f32, h: f32)

/// A number that a person can change while the game runs: `let push = g.tune("Slime: push", 820.0, 200.0, 2000.0)`.
/// The numbers are the one of the game, the least and the most. It gives back the first one, until a program such as an editor sends another,
/// see `B2D_LIVE` in tools.md. In a game that somebody only plays, it costs nothing.
/// Ask for it again in each frame, and write the number itself into the call. Then an editor finds the place to keep a new one.
fn Game.tune(g: Game, name: str, value: f32, low: f32, high: f32) -> f32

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

/// Look at a point: it goes to the middle of the picture, or of the canvas that you draw on.
fn Game.camera(mut g: Game, x: f32, y: f32, zoom: f32, angle: f32)

/// Back to the plain picture, for scores and menus over the world. On a canvas, one unit is one pixel of the canvas again.
fn Game.reset(mut g: Game)

/// Where a point of the picture is in the world, as the transform is now. On a canvas, the point counts in its pixels.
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

/// Give the memory of an image back, such as when a level ends. All its parts go with it. Do not draw them after that, also not
/// in a layer or on a mesh. This is for images and textures, and not for the image of a canvas.
fn Game.free_image(mut g: Game, i: Image)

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

/// Which corners of a rectangle are cut.
enum Cut {
    /// The top left and the bottom right.
    Across
    /// The top right and the bottom left.
    Back
    All
}

/// A filled rectangle with corners that are cut straight. `size` is how much each cut takes from a side.
fn Game.cut_rect(mut g: Game, x: f32, y: f32, w: f32, h: f32, size: f32, which: Cut)

/// The outline of such a rectangle.
fn Game.cut_rect_line(mut g: Game, x: f32, y: f32, w: f32, h: f32, size: f32, which: Cut)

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

/// A dashed line from `(x0, y0)` to `(x1, y1)` with segment length `dash` and blank length `gap`.
fn Game.dashed_line(mut g: Game, x0: f32, y0: f32, x1: f32, y1: f32, dash: f32, gap: f32)

/// A smooth quadratic Bezier curve from `(x0, y0)` through control point `(cx, cy)` to `(x1, y1)`.
fn Game.bezier(mut g: Game, x0: f32, y0: f32, cx: f32, cy: f32, x1: f32, y1: f32)

/// A smooth cubic Bezier curve from `(x0, y0)` with control points `(c0x, c0y)` and `(c1x, c1y)` to `(x1, y1)`.
fn Game.cubic_bezier(mut g: Game, x0: f32, y0: f32, c0x: f32, c0y: f32, c1x: f32, c1y: f32, x1: f32, y1: f32)

/// A filled rectangle with smooth hardware-interpolated corner colours (top-left, top-right, bottom-right, bottom-left).
fn Game.rect_gradient(mut g: Game, x: f32, y: f32, w: f32, h: f32, top_left: Color, top_right: Color, bottom_right: Color, bottom_left: Color)

/// A filled circle with a smooth radial gradient from `inner` at the centre to `outer` at radius `r`.
fn Game.circle_gradient(mut g: Game, x: f32, y: f32, r: f32, inner: Color, outer: Color)

/// A filled triangle.
fn Game.triangle(mut g: Game, x0: f32, y0: f32, x1: f32, y1: f32, x2: f32, y2: f32)

/// A filled shape with corners at these points: x and y in turn. Works for both convex and concave polygons.
fn Game.polygon(mut g: Game, points: [f32])
```

## 2D textures, atlases, skeletons, normal lights and particles

```text
/// Parsed texture format inside a KTX2 file.
enum Ktx2Format {
    Rgba8
    Srgb8Alpha8
    Rgb8
    Rg8
    R8
    BasisEtc1s
    BasisUastc
    Bc1
    Bc3
    Bc7
    Etc2
    Unknown
}

/// Decoded KTX2 container metadata and mip level payloads.
struct Ktx2Texture {
    width: u32
    height: u32
    levels: u32
    format: Ktx2Format
    supercompression: u32
    /// Raw or decompressed level 0 payload bytes.
    level0: Vec<u8>
    /// RGBA8 pixels decoded for immediate upload to `Game.make_image` or `Game.make_texture`.
    rgba: Vec<u8>
}

/// Parse a KTX2 / Basis Universal texture from bytes. Supports uncompressed, Zstd-supercompressed, BC1, and Basis Universal metadata/transcode fallback.
fn parse_ktx2(bytes: [u8]) -> Option<Ktx2Texture>

/// Encode RGBA8 pixels into a Zstd-supercompressed KTX2 byte buffer.
fn encode_ktx2_rgba(w: u32, h: u32, rgba: [u8], compress: bool) -> Vec<u8>

/// Load a KTX2 / Basis Universal texture as a 2D `Image`.
fn Game.load_ktx2(mut g: Game, path: str) -> Image fails

/// Load a KTX2 / Basis Universal texture as a repeating 3D texture via `make_texture`.
fn Game.load_ktx2_texture(mut g: Game, path: str, how: Coat) -> Image fails

/// Entry describing one packed sprite inside a `PackedAtlas`.
struct AtlasRegion {
    name: str
    page: u32
    x: u32
    y: u32
    w: u32
    h: u32
    image: Image
}

/// Multi-page texture atlas created by `AtlasPacker.build`.
struct PackedAtlas {
    pages: Vec<Image>
    regions: Vec<AtlasRegion>
    used_pixels: u64
    total_pixels: u64
}

/// Look up a packed sprite sub-image by `name` in O(1).
fn PackedAtlas.get(a: PackedAtlas, name: str) -> Option<Image>

/// Return packing efficiency in `0.0..1.0`.
fn PackedAtlas.occupancy(a: PackedAtlas) -> f32

/// Free all GPU atlas page textures owned by this `PackedAtlas`.
fn PackedAtlas.free(move a: PackedAtlas, mut g: Game)

/// Automatic texture atlas packer that combines sprites from multiple files or pixel buffers with edge extrusion.
struct AtlasPacker {
    max_size: u32
    padding: u32
}

/// Create an `AtlasPacker` with maximum page size `max_size` (e.g. `2048`) and pixel `padding` (e.g. `2`).
fn AtlasPacker.new(max_size: u32, padding: u32) -> AtlasPacker

/// Add raw RGBA8 sprite pixels under `name`. Rejects sprites exceeding `max_size - 2 * padding`.
fn AtlasPacker.add_pixels(mut p: AtlasPacker, name: str, w: u32, h: u32, pixels: [u8])

/// Add a sprite loaded from image file `path` under `name`.
fn AtlasPacker.add_file(mut p: AtlasPacker, name: str, path: str) fails

/// Pack all added sprites into GPU texture atlas pages and return a `PackedAtlas`.
fn AtlasPacker.build(mut p: AtlasPacker, mut g: Game) -> PackedAtlas

/// One bone in a 2D skeleton hierarchy.
struct Bone2D {
    name: str
    /// Parent bone index, or `-1` for a root bone.
    parent: i32
    /// Rest local offset from parent.
    x: f32
    y: f32
    /// Rest local angle in radians.
    angle: f32
    /// Bone length along local +X.
    length: f32
    sx: f32
    sy: f32
}

/// World-space transform of a solved 2D bone.
struct WorldBone2D {
    x: f32
    y: f32
    angle: f32
    sx: f32
    sy: f32
    tip_x: f32
    tip_y: f32
}

/// Keyframe on one bone in a `Clip2D`.
struct BoneKey2D {
    bone: u32
    time: f32
    dx: f32
    dy: f32
    angle: f32
    sx: f32
    sy: f32
}

/// Named 2D skeletal animation clip.
struct Clip2D {
    name: str
    duration: f32
    looping: bool
    keys: Vec<BoneKey2D>
}

/// Sprite attachment bound to a bone in a `Skeleton2D`.
struct Slot2D {
    bone: u32
    image: Image
    ox: f32
    oy: f32
    angle: f32
}

/// 2D skeleton with forward kinematics, 2-bone IK, animation clip playback, blending, and sprite attachments.
struct Skeleton2D {
    bones: Vec<Bone2D>
    slots: Vec<Slot2D>
    local_dx: Vec<f32>
    local_dy: Vec<f32>
    local_ang: Vec<f32>
    local_sx: Vec<f32>
    local_sy: Vec<f32>
    world: Vec<WorldBone2D>
}

/// Create an empty `Skeleton2D`.
fn Skeleton2D.new() -> Skeleton2D

/// Add a bone with parent index (`-1` for root) and return its bone index.
fn Skeleton2D.add_bone(mut sk: Skeleton2D, name: str, parent: i32, x: f32, y: f32, angle: f32, length: f32) -> u32

/// Attach sprite `image` to `bone` at local offset `(ox, oy)` and rotation `angle`.
fn Skeleton2D.attach(mut sk: Skeleton2D, bone: u32, image: Image, ox: f32, oy: f32, angle: f32)

/// Reset all bones to their rest pose.
fn Skeleton2D.reset_pose(mut sk: Skeleton2D)

/// Sample `clip` at `time` seconds and blend into the current pose with `weight` in `0.0..1.0`.
fn Skeleton2D.play_clip(mut sk: Skeleton2D, clip: Clip2D, time: f32, weight: f32)

/// Solve forward kinematics for all bones anchored at world `(root_x, root_y)` with optional horizontal flip.
fn Skeleton2D.solve(mut sk: Skeleton2D, root_x: f32, root_y: f32, flip_x: bool)

/// Solve 2-bone analytical 2D inverse kinematics for `upper` and `lower` bones to reach `(tx, ty)`.
fn Skeleton2D.solve_ik(mut sk: Skeleton2D, upper: u32, lower: u32, tx: f32, ty: f32, bend_sign: f32)

/// Draw all attached sprites for the solved `Skeleton2D`.
fn Skeleton2D.draw(sk: Skeleton2D, mut g: Game)

/// Draw wireframe bone segments and joint dots for debugging a `Skeleton2D`.
fn Skeleton2D.debug_draw(sk: Skeleton2D, mut g: Game)

/// One point light for 2D normal-mapped sprites (`draw_normal_lit`).
struct NormalLight2D {
    x: f32 = 0.0
    y: f32 = 0.0
    /// Height above the 2D sprite plane (positive lifts light toward viewer).
    z: f32 = 60.0
    reach: f32 = 300.0
    color: Color = Color { r: 1.0, g: 0.92, b: 0.8, a: 1.0 }
    power: f32 = 1.2
}

/// Generate a tangent-space RGBA8 normal map from a grayscale/RGBA height image using Sobel gradients.
fn normal_map_from_height(p: Pixels, strength: f32) -> Pixels

/// Evaluate CPU-side 2D normal-mapped lighting for a surface normal `(nx, ny, nz)` at `(wx, wy)` against `lights`.
fn eval_normal_lights_2d(wx: f32, wy: f32, normal: V3, ambient: Color, lights: [NormalLight2D]) -> Color

/// Create the built-in 2D normal-mapped lighting shader for `Game.draw_normal_lit`.
fn Game.make_normal_light_shader(mut g: Game) -> Shader fails

/// Draw a 2D image shaded with up to 8 dynamic `NormalLight2D` lights using a shader from `make_normal_light_shader`.
fn Game.draw_normal_lit(mut g: Game, sh: Shader, img: Image, x: f32, y: f32, normal: V3, ambient: Color, lights: [NormalLight2D])

/// One emitter layer inside a reusable `ParticleDef`.
struct ParticleLayerDef {
    ox: f32 = 0.0
    oy: f32 = 0.0
    delay: f32 = 0.0
    burst: u32 = 0
    duration: f32 = 0.0
    blend: Blend = Blend.Alpha
    spray: Spray = Spray {}
}

/// Reusable multi-layer particle effect blueprint that can be instantiated anywhere.
struct ParticleDef {
    name: str
    layers: Vec<ParticleLayerDef>
}

/// Create an empty reusable `ParticleDef` named `name`.
fn ParticleDef.new(name: str) -> ParticleDef

/// Add an emitter layer to this particle effect blueprint.
fn ParticleDef.add_layer(mut d: ParticleDef, layer: ParticleLayerDef)

/// Built-in reusable explosion particle preset (flash + sparks + smoke).
fn ParticleDef.explosion() -> ParticleDef

/// Built-in reusable fire particle preset.
fn ParticleDef.fire() -> ParticleDef

/// Live spawned instance of a `ParticleDef`.
struct ParticleEffect {
    x: f32
    y: f32
}

/// Spawn a live `ParticleEffect` instance from `def` at `(x, y)` with RNG `seed`.
fn ParticleDef.spawn(def: ParticleDef, x: f32, y: f32, seed: u64) -> ParticleEffect

/// Advance all layers of a live `ParticleEffect` by `dt` seconds.
fn ParticleEffect.update(mut e: ParticleEffect, dt: f32)

/// Draw all layers of a live `ParticleEffect`.
fn ParticleEffect.draw(mut e: ParticleEffect, mut g: Game)
```

## Drawing: many things and layers

```text
/// One copy of a picture, for `many`. Leave out what is fine as it is.
struct Spot {
    /// Where its middle is.
    x: f32 = 0.0
    y: f32 = 0.0
    /// Clockwise, in radians.
    angle: f32 = 0.0
    /// Its size against the file's. A negative number mirrors it from left to right.
    size: f32 = 1.0
    /// Which picture of the sheet it shows.
    cell: u32 = 0
    /// Its colour, from `Color.bits`. White leaves the picture as it is.
    tint: u32 = 0xFFFFFFFF
}

/// The colour in one number, for `Spot.tint`.
fn Color.bits(c: Color) -> u32

/// Draw many copies of the pictures of a sheet, where each picture is `w` by `h`. This is the quickest way for a crowd:
/// the graphics card turns and places them. The colour in use tints them all.
fn Game.many(mut g: Game, sheet: Image, w: f32, h: f32, spots: [Spot])

/// Drawing that b2d keeps on the graphics card. It is small, so copy it freely.
struct Layer { .. }

/// Keep what is drawn from now on, until `end_layer`, instead of showing it. Use it for what does not change, such as
/// the ground of a level. A layer has its own transform, which starts plain.
fn Game.begin_layer(mut g: Game)

/// The layer is complete. Draw it with `layer`, as often as you want.
fn Game.end_layer(mut g: Game) -> Layer

/// Give the memory of a layer back. Do not draw it after that.
fn Game.free_layer(mut g: Game, l: Layer)

/// Draw a layer. The transform moves it, and the colour in use tints it. What is not on the screen costs almost nothing.
fn Game.layer(mut g: Game, l: Layer)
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

/// Register a fallback font (e.g. for CJK, Cyrillic, or symbols) tried automatically whenever the active font lacks a glyph.
fn Game.add_fallback_font(mut g: Game, f: Font)

/// Remove all registered fallback fonts.
fn Game.clear_fallback_fonts(mut g: Game)

/// Give the memory of a loaded font back. b2d's built-in font stays. Do not use the font after that.
fn Game.free_font(mut g: Game, f: Font)

/// Use this font for the whole game: each frame starts with it, `font_size` keeps it, and menus have it if their style has no other one.
/// Without this call, it is b2d's own font. Its size does not count here.
fn Game.main_font(mut g: Game, f: Font)

/// Use this font from now on, until the end of the frame.
fn Game.font(mut g: Game, f: Font)

/// Use the font of the game in this size from now on: b2d's own one, or that of `main_font`.
fn Game.font_size(mut g: Game, size: f32)

/// The font of titles in this size: `title_font` of the menu style, or else the font of the game.
fn Game.title_font(g: Game, size: f32) -> Font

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

/// Outline and drop-shadow styling for `text_styled` and `text_in_styled`. Leave out what is fine as it is.
struct TextStyle {
    /// Drop shadow horizontal offset in game units.
    shadow_x: f32 = 0.0
    /// Drop shadow vertical offset in game units.
    shadow_y: f32 = 0.0
    /// Colour of the drop shadow.
    shadow_color: Color = Color { r: 0.0, g: 0.0, b: 0.0, a: 0.65 }
    /// Outline thickness around letters in game units (`0.0` disables outline).
    outline: f32 = 0.0
    /// Colour of the outline.
    outline_color: Color = Color { r: 0.0, g: 0.0, b: 0.0, a: 1.0 }
}

/// Draw text with optional drop shadow and crisp 8-way outline, using the cached quad path.
fn Game.text_styled(mut g: Game, s: str, x: f32, y: f32, style: TextStyle)

/// Draw aligned, wrapped text with optional drop shadow and crisp 8-way outline.
fn Game.text_in_styled(mut g: Game, s: str, x: f32, y: f32, width: f32, align: Align, style: TextStyle)

/// One coloured text segment for `rich_text` and `rich_text_in`.
struct Span {
    text: str
    color: Color = Color { r: 1.0, g: 1.0, b: 1.0 }
}

/// Draw inline multi-coloured text spans starting at `(x, y)` (supports `\n` line breaks).
fn Game.rich_text(mut g: Game, spans: [Span], x: f32, y: f32)

/// Draw inline multi-coloured text spans wrapped and aligned within `width`.
fn Game.rich_text_in(mut g: Game, spans: [Span], x: f32, y: f32, width: f32, align: Align)
```

## Localization, RTL, shaping, IME and accessibility

```text
/// CLDR cardinal plural category.
enum PluralForm { Zero, One, Two, Few, Many, Other }

/// Determine the CLDR cardinal plural category for integer `n` in BCP-47 `locale` (e.g. `"en-US"`, `"fr"`, `"ru"`, `"ar"`, `"ja"`).
fn plural_form(locale: str, n: i64) -> PluralForm

/// Extract lowercase primary language code before `'-'` or `'_'` (e.g. `"nb-NO"` -> `"nb"`).
fn primary_lang(tag: str) -> str

/// Multi-locale translation table with automatic language fallback, `{n}` plural rules, and `{0}` argument interpolation.
struct Translations {
    /// Active player locale tag (e.g. `"nb-NO"` or `"ar"`).
    active: str
    /// Fallback locale tag when a key is missing in `active` (default `"en"`).
    fallback: str
}

/// Create a `Translations` table with default fallback `"en"`.
fn Translations.new(active_locale: str) -> Translations

/// Set the active locale directly from the player's OS locale (`Game.locale()`).
fn Translations.use_game_locale(mut tr: Translations, g: Game)

/// Insert or replace a translation string for `locale` and `key` in O(1).
fn Translations.set(mut tr: Translations, locale: str, key: str, value: str)

/// Insert a pluralized translation string for `locale`, `key`, and `form`.
fn Translations.set_plural(mut tr: Translations, locale: str, key: str, form: PluralForm, value: str)

/// Parse simple `key = value` lines (ignoring `#` comments) into `locale`. Supports `\n` escapes.
fn Translations.load_text(mut tr: Translations, locale: str, text: str)

/// Look up `key` across `active` -> primary language -> `fallback` -> `key`.
fn Translations.t(tr: Translations, key: str) -> str

/// Look up a pluralized key for count `n` using the active locale's CLDR plural rules and replace `{n}` with `n`.
fn Translations.t_plural(tr: Translations, key: str, n: i64) -> str

/// Look up `key` and substitute `{0}`, `{1}`, ... with `args` in a single pass (so values containing `{1}` are never re-expanded).
fn Translations.t_args(tr: Translations, key: str, args: [str]) -> str

/// Base writing direction for text layout and UI mirroring.
enum TextDir { Ltr, Rtl, Auto }

/// Return `true` when `locale` uses right-to-left script (Arabic, Hebrew, Persian, Urdu, Pashto, Yiddish, Divehi).
fn is_rtl_locale(locale: str) -> bool

/// Return `true` when Unicode codepoint `cp` is a strong right-to-left character.
fn is_rtl_codepoint(cp: u32) -> bool

/// Mirror horizontal text alignment when rendering an RTL layout.
fn rtl_align(align: Align, rtl: bool) -> Align

/// Mirror an item's X coordinate inside a container `(box_x, box_w)` when `rtl` is true.
fn rtl_x(box_x: f32, box_w: f32, item_x: f32, item_w: f32, rtl: bool) -> f32

/// Apply Arabic contextual letter shaping and Lam-Alef ligatures (skipping transparent harakat diacritics).
fn shape_arabic(s: str) -> str

/// Reorder a single line of bidirectional text into visual left-to-right order while preserving embedded LTR/numeric runs and grapheme clusters.
fn reorder_bidi_visual(s: str, base_dir: TextDir) -> str

/// Return `true` when codepoint `cp` extends the preceding grapheme cluster (combining mark, Indic sign/virama, variation selector, skin tone modifier, or ZWJ).
fn is_cluster_extend(cp: u32) -> bool

/// Split UTF-8 string `s` into atomic extended grapheme clusters so line breaks never tear apart combining marks, Indic conjuncts, or ZWJ emoji.
fn grapheme_clusters(s: str) -> Vec<str>

/// Wrap text into lines of at most `max_width` pixels while keeping grapheme clusters intact, then shape and apply bidi visual ordering.
fn Game.text_in_shaped(mut g: Game, s: str, x: f32, y: f32, max_width: f32, align: Align, dir: TextDir)

/// Active IME pre-edit composition string (for CJK and dead-key input methods), or `""` when not composing.
fn Game.ime_text(g: Game) -> str

/// Caret offset in characters within `Game.ime_text()`.
fn Game.ime_cursor(g: Game) -> u32

/// Selected pre-edit length in characters within `Game.ime_text()`.
fn Game.ime_selection(g: Game) -> u32

/// Return `true` while an OS input method editor is composing text.
fn Game.ime_active(g: Game) -> bool

/// Tell the OS input method editor where the active text input rectangle lies in game units.
fn Game.set_ime_rect(mut g: Game, x: f32, y: f32, w: f32, h: f32)

/// Colour-vision deficiency compensation mode.
enum ColorBlindMode { None, Protanopia, Deuteranopia, Tritanopia }

/// Player accessibility settings spanning menus, text sizes, motion reduction, captions, and colour palettes.
struct Accessibility {
    /// UI text scale multiplier (`0.8` to `2.0`, default `1.0`).
    text_scale: f32 = 1.0
    /// Enable high-contrast UI colours and strong focus outlines.
    high_contrast: bool = false
    /// Reduce or disable camera shake, screen transitions, and animated UI motion.
    reduce_motion: bool = false
    /// Screen shake multiplier (`0.0` = off, `1.0` = full). Forced to `0.0` when `reduce_motion` is true.
    shake_scale: f32 = 1.0
    /// Show closed captions / sound descriptions.
    captions: bool = false
    /// Convert hold-to-sprint or hold-to-aim controls into toggles.
    hold_to_toggle: bool = false
    /// Optional colour-blind palette adjustment.
    color_blind: ColorBlindMode = ColorBlindMode.None
}

/// Effective camera shake multiplier respecting `reduce_motion`.
fn Accessibility.effective_shake(a: Accessibility) -> f32

/// Adjust a game colour for colour-vision accessibility when `mode` is active.
fn accessible_color(c: Color, mode: ColorBlindMode) -> Color

/// Apply `Accessibility` settings to `Game` menu styles (font scaling, high contrast, motion reduction).
fn Game.apply_accessibility(mut g: Game, a: Accessibility)

/// Timed closed-caption line for speech and important sound cues.
struct CaptionLine {
    speaker: str
    text: str
    time_left: f32
}

/// Queue of active closed captions drawn at the bottom of the screen when `Accessibility.captions` is enabled.
struct CaptionQueue {
    lines: Vec<CaptionLine>
}

/// Create an empty `CaptionQueue`.
fn CaptionQueue.new() -> CaptionQueue

/// Push a timed caption (e.g. `speaker = "SFX"`, `text = "[Door creaks open]"`, `duration = 3.0`).
fn CaptionQueue.push(mut q: CaptionQueue, speaker: str, text: str, duration: f32)

/// Advance caption timers by `dt` seconds and drop expired captions while preserving FIFO chronology.
fn CaptionQueue.update(mut q: CaptionQueue, dt: f32)

/// Draw active captions at the bottom center of the screen with high-contrast backing.
fn CaptionQueue.draw(q: CaptionQueue, mut g: Game, a: Accessibility)
```

## Canvases, clipping and shaders

```text
/// Options for `make_canvas_with`: depth/stencil buffer, MSAA edge smoothing, and 16-bit floating-point HDR colour.
struct CanvasSetup {
    /// Attach a 24-bit depth and 8-bit stencil buffer for 3D scenes and stencil masks.
    depth: bool = false
    /// Multisample anti-aliasing sample count (e.g. `4`). Automatically resolved on `end_canvas`.
    samples: i32 = 0
    /// Use 16-bit floating-point (`RGBA16F`) colour so values above 1.0 are preserved for custom HDR post-processing.
    hdr: bool = false
}

/// A picture that you can draw on, and then draw as an image. It is small, so copy it freely.
struct Canvas {
    /// What was drawn on it.
    image: Image
}

/// Make a canvas of this size in pixels. It starts empty.
fn Game.make_canvas(mut g: Game, w: u32, h: u32) -> Canvas

/// Make a canvas with optional depth/stencil buffer, MSAA samples, and HDR (`RGBA16F`) colour.
fn Game.make_canvas_with(mut g: Game, w: u32, h: u32, set: CanvasSetup) -> Canvas

/// Give the memory of a canvas back, including its image and any depth/MSAA buffers. Do not draw on it or draw its image after that.
fn Game.free_canvas(mut g: Game, c: Canvas)

/// Draw on a canvas from now on, until `end_canvas`. The canvas has its own transform, which starts plain.
fn Game.begin_canvas(mut g: Game, c: Canvas)

/// Draw on the window again. Resolves multisampling automatically for MSAA canvases.
fn Game.end_canvas(mut g: Game)

/// Fill everything with one colour.
fn Game.clear(mut g: Game, c: Color)

/// Only draw inside this rectangle from now on. It follows the transform, but it does not turn.
fn Game.clip(mut g: Game, x: f32, y: f32, w: f32, h: f32)

/// Draw everywhere again.
fn Game.no_clip(mut g: Game)

/// Start drawing an arbitrary stencil mask. Anything drawn before `use_mask` or `use_mask_out`
/// defines the masked area (including rotated shapes, circles, concave polygons, text, and images)
/// without changing the visible colours.
fn Game.begin_mask(mut g: Game)

/// Draw only inside the mask defined after `begin_mask`.
fn Game.use_mask(mut g: Game)

/// Draw only outside the mask defined after `begin_mask`.
fn Game.use_mask_out(mut g: Game)

/// Stop masking and draw everywhere again.
fn Game.end_mask(mut g: Game)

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

/// Give the memory of a shader back. Do not use it after that.
fn Game.free_shader(mut g: Game, s: Shader)

/// Give a shader four numbers, which it reads as `value(i)`.
fn Game.shader_value(mut g: Game, s: Shader, i: u32, x: f32, y: f32, z: f32, w: f32)

/// Draw with this shader from now on.
fn Game.shader(mut g: Game, s: Shader)

/// Draw without a shader of your own again.
fn Game.no_shader(mut g: Game)

/// Built-in 2D post-processing settings for `draw_post`: bloom, vignette, colour grading, chromatic aberration, scanlines, sepia, pixelation, film grain, blur, tint, and screen transitions.
struct Post2D {
    /// Soft glow strength around bright pixels (`0.0` disables bloom).
    bloom: f32 = 0.0
    /// Brightness threshold above which pixels glow (`0.0` to `1.0`).
    bloom_threshold: f32 = 0.72
    /// Darkening toward the corners of the picture (`0.0` disables vignette).
    vignette: f32 = 0.0
    /// Colour saturation (`1.0` = normal, `0.0` = greyscale).
    saturation: f32 = 1.0
    /// Contrast around mid-grey (`1.0` = normal).
    contrast: f32 = 1.0
    /// Subtle RGB edge separation in texels (`0.0` = off).
    chromatic: f32 = 0.0
    /// Retro CRT horizontal scanline strength (`0.0` = off).
    scanlines: f32 = 0.0
    /// Warm sepia tone blend (`0.0` = off, `1.0` = full sepia).
    sepia: f32 = 0.0
    /// Mosaic pixelation block size in texels (`0.0` = off).
    pixelate: f32 = 0.0
    /// Animated film grain noise strength (`0.0` = off).
    grain: f32 = 0.0
    /// Soft box blur radius in texels (`0.0` = off).
    blur: f32 = 0.0
    /// Time seed in seconds for animated grain.
    time: f32 = 0.0
    /// Multiplicative colour grade tint.
    tint: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 1.0 }
    /// Screen transition cover amount (`0.0` = open, `1.0` = closed).
    transition: f32 = 0.0
    /// Transition mode: `0` = fade, `1` = horizontal wipe, `2` = radial iris.
    transition_kind: u32 = 0
}

/// Draw a `Canvas` at `(x, y, w, h)` with built-in 2D post-processing (bloom, vignette, colour grading, chromatic aberration, scanlines, sepia, pixelation, film grain, blur, tint, and transitions).
fn Game.draw_post(mut g: Game, c: Canvas, x: f32, y: f32, w: f32, h: f32, p: Post2D)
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
struct Mouse { x: f32, y: f32, dx: f32, dy: f32, wheel: f32, wheel_x: f32 = 0.0 }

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

/// Read the current text from the system clipboard.
fn Game.clipboard(g: Game) -> str

/// Put text onto the system clipboard.
fn Game.set_clipboard(mut g: Game, text: str)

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

## Own keys

```text
/// One way to do something: a key, a button of the mouse, its wheel, or a part of a gamepad.
enum Press {
    Key(Key), Mouse(Button), WheelUp, WheelDown
    Pad(PadButton), StickLeft(Side), StickRight(Side), StickUp(Side), StickDown(Side), Trigger(Side)
}

/// An action of `Actions`. It is small, so copy it freely.
struct Action { .. }

/// What the player can do, and with what. Make one for each player.
struct Actions {
    /// The gamepad of this player, from 0 to 3.
    pad: u64
    /// The words on the page of `keys_page`, for other languages.
    ask_key: str
    ask_pad: str
    first_keys: str
}

/// No actions yet.
fn Actions.new() -> Actions

/// Add an action, with the keys and buttons that it has at first: at most two keys or mouse buttons, and two parts of a gamepad.
fn Actions.add(mut a: Actions, name: str, how: [Press]) -> Action

/// Give an action other keys and buttons, as `add` does.
fn Actions.set(mut a: Actions, act: Action, how: [Press])

/// The name of an action.
fn Actions.name(a: Actions, act: Action) -> str

/// Use the keys and buttons of the start again.
fn Actions.reset(mut a: Actions)

/// Whether the player does this now.
fn Game.does(g: Game, a: Actions, act: Action) -> bool

/// Whether the player began to do this since the last frame.
fn Game.begins(g: Game, a: Actions, act: Action) -> bool

/// Whether the player stopped doing this since the last frame.
fn Game.ends(g: Game, a: Actions, act: Action) -> bool

/// How much the player does this, from 0 to 1: a key has only 0 and 1, and a stick or a trigger has all between.
fn Game.much(g: Game, a: Actions, act: Action) -> f32

/// A direction from four actions. It is never longer than 1, so nobody runs faster from corner to corner.
fn Game.steer(g: Game, a: Actions, left: Action, right: Action, up: Action, down: Action) -> (f32, f32)

/// The keys of all actions as text, for `Game.save`.
fn Actions.text(a: Actions) -> str

/// Take over the keys that `text` wrote. Actions that are not in the text, and words that b2d does not know, change nothing.
fn Actions.read(mut a: Actions, text: str)

/// The name of a key or a button, as the player sees it: a letter of their own keyboard, or the sign on their own gamepad.
fn Game.press_name(g: Game, p: Press, pad: u64) -> str

/// The name of the key or the button for an action, for a help text: "Space", or "A" for a player with a gamepad.
fn Game.hint(g: Game, mut a: Actions, act: Action) -> str

/// Draw the key or the button for an action as a small picture with its top left at this place. Returns how wide it is.
fn Game.draw_hint(mut g: Game, mut a: Actions, act: Action, x: f32, y: f32, height: f32) -> f32

/// A page in a menu where the player changes the keys: a row for each action, and a button to go back to the first ones. Returns true when something
/// changed, so that the game can save it. While the page waits for a key, Escape stops it.
fn Game.keys_page(mut g: Game, mut a: Actions) -> bool
```

## Menus

```text
/// How a button looks. Leave out what is fine as it is.
struct Item {
    /// The most important button of a menu. It has the accent colour, and the focus when the menu opens.
    main: bool = false
    /// The player cannot use it now.
    off: bool = false
    /// It is the chosen one, such as a row of a list.
    on: bool = false
    /// An image at its left side.
    picture: Option<Image> = .None
    align: Align = Align.Center
    /// Text at its right side: a price, a number of players, a key.
    note: str = ""
    /// Its height in the unit of menus. 0 is the height of all buttons.
    height: f32 = 0.0
}

/// The numbers that a slider can have.
struct Range {
    from: f32 = 0.0
    to: f32 = 1.0
    /// The way from one number to the next. 0 allows all numbers.
    step: f32 = 0.0
    /// What stands behind the number. A slider from 0 to 1 without a unit shows percent.
    unit: str = ""
}

/// What a cell of a grid shows. Leave out what is fine as it is.
struct Slot {
    picture: Option<Image> = .None
    tint: Color = Color { r: 1.0, g: 1.0, b: 1.0 }
    /// How many there are. 0 and 1 show no number.
    count: u32 = 0
    /// A small bar at the bottom, from 0 to 1. Less than 0 is no bar.
    bar: f32 = -1.0
    /// It is the chosen one.
    on: bool = false
    /// Nothing can be put here.
    off: bool = false
    /// The colour of its ground, such as for rare things. Clear is the usual one.
    ground: Color = Color { r: 0.0, g: 0.0, b: 0.0, a: 0.0 }
}

/// What the player did with a cell.
struct Cell {
    /// A click or a tap.
    pressed: bool
    /// The second mouse button, X, or a finger that rests on it.
    second: bool
    /// The mouse is over it, or it has the focus. Use it to show what the thing is.
    hot: bool
}

/// How the menus look from now on.
fn Game.menu_style(mut g: Game, s: Style)

/// The sounds of the menus from now on.
fn Game.menu_sounds(mut g: Game, s: MenuSounds)

/// What the player did in the menus in this frame. Call it after the menus, to play sounds of your own in place of `menu_sounds`.
fn Game.menu_did(g: Game) -> MenuDid

/// Whether the mouse is on the part before this call, or the focus of the keys. Use it to tell the player more about it somewhere else.
fn Game.is_hot(g: Game) -> bool

/// What the player used last: the mouse, keys, a gamepad or a finger.
fn Game.hand(g: Game) -> Hand

/// One unit of menus in the units of the game: 1/720 of the height of the picture, and more on a small screen, so that people can read it
/// and a thumb finds the buttons.
fn Game.menu_unit(g: Game) -> f32

/// Whether the player wants to leave this menu: Escape, B, or the Back button of a phone. In a text field, and while the player carries
/// something, it only ends that.
fn Game.menu_back(g: Game) -> bool

/// Whether a menu has the keys now, or the mouse or the finger is on one. The game should not walk or shoot then.
fn Game.in_menu(g: Game) -> bool

/// Draw an image with nine parts in a rectangle. The colour in use tints it.
fn Game.patch(mut g: Game, p: Patch, x: f32, y: f32, w: f32, h: f32)

/// Start a menu. Its parts stand under each other until `end_menu`. The title is its name too: a menu with another title is another menu, with its
/// own focus. It can be empty.
fn Game.begin_menu(mut g: Game, title: str, p: Panel)

/// The menu is complete.
fn Game.end_menu(mut g: Game)

/// The next parts stand side by side. Each number is the weight of one part: `[1.0, 2.0]` gives the second one two thirds.
fn Game.row(mut g: Game, parts: [f32])

/// Start a column inside of a row: the next parts stand under each other in it, until `end_column`.
fn Game.begin_column(mut g: Game)

/// The column is complete.
fn Game.end_column(mut g: Game)

/// The next part stands in this rectangle of the picture, also outside of a menu: a button beside the map, a bar over the head of a foe.
fn Game.at(mut g: Game, x: f32, y: f32, w: f32, h: f32)

/// An empty place for the game's own drawing: x, y, width and height in the units of the game. `height` is in the unit of menus.
fn Game.blank(mut g: Game, height: f32) -> (f32, f32, f32, f32)

/// More space before the next part.
fn Game.space(mut g: Game, height: f32)

/// A thin line between two groups of parts.
fn Game.divider(mut g: Game)

/// A small title over a group of parts.
fn Game.heading(mut g: Game, text: str)

/// Text in as many lines as it needs.
fn Game.label(mut g: Game, text: str)

/// The same with its own place and colour.
fn Game.label_as(mut g: Game, text: str, align: Align, c: Color)

/// An image in the middle of the menu, this high.
fn Game.picture(mut g: Game, i: Image, height: f32)

/// A button. Returns true when the player pressed it.
fn Game.button(mut g: Game, label: str) -> bool

/// A button with more on it, such as the main button of a menu or a row of a list.
fn Game.button_with(mut g: Game, label: str, i: Item) -> bool

/// A switch. Returns true when the player changed it.
fn Game.toggle(mut g: Game, label: str, mut on: bool) -> bool

/// A slider for a number. Returns true in each frame in which the player changes it.
fn Game.slider(mut g: Game, label: str, mut v: f32, r: Range) -> bool

/// One of several words. Returns true when the player took another one.
fn Game.choice(mut g: Game, label: str, all: [str], mut at: u64) -> bool

/// The pages of a menu, side by side. Q and E or the shoulder buttons of a gamepad go from page to page. Returns true when another one opens.
fn Game.tabs(mut g: Game, all: [str], mut at: u64) -> bool

/// A bar for life, time or a download. `v` goes from 0 to 1.
fn Game.bar(mut g: Game, label: str, v: f32, c: Color)

/// A field for text, such as a name or an address, with at most `most` characters. A press on it starts writing.
/// Supports text selection (`Shift+arrows`, `Ctrl+A/C/X/V`) and opens an on-screen keyboard when activated with a gamepad.
/// Returns true when the player is done with Enter (or Done on a gamepad).
fn Game.field(mut g: Game, label: str, mut s: str, most: u64) -> bool

/// A multi-line text area with at most `most` characters and height `height` (in menu units).
/// Supports newlines (`Enter`), selection (`Shift+arrows`, `Ctrl+A/C/X/V`), scrolling, and gamepad keyboard.
/// Returns true when submitted with `Ctrl+Enter` (or Done on a gamepad).
fn Game.text_area(mut g: Game, label: str, mut s: str, height: f32, most: u64) -> bool

/// Start a list that scrolls, this high. 0 takes the rest of a menu with a fixed height.
fn Game.begin_list(mut g: Game, height: f32)

/// The rows of a long list, `height` each. Draw only those from the first number up to the second one: the others are not in sight. A list
/// with 100,000 rows then costs no more than a short one.
fn Game.rows(mut g: Game, n: u64, height: f32) -> (u64, u64)

/// The list is complete.
fn Game.end_list(mut g: Game)

/// Start a grid of cells, such as a bag. `bag` is its number, which `carried` tells. `size` is one cell in the unit of menus. 0 columns are as many as fit.
fn Game.begin_cells(mut g: Game, bag: u32, columns: u64, size: f32)

/// The next cell of the grid. The player can carry its thing to another cell: ask `carried` where it went.
fn Game.cell(mut g: Game, s: Slot) -> Cell

/// The grid is complete.
fn Game.end_cells(mut g: Game)

/// What the player carried from one cell to another in this frame. The game moves the thing in its own list.
fn Game.carried(g: Game) -> Option<Carried>

/// Show a short message at the top of the picture. It goes away after some seconds.
fn Game.note(mut g: Game, text: str)

/// The same with its own time and colour.
fn Game.note_as(mut g: Game, text: str, seconds: f32, c: Color)

/// Text beside the mouse or beside the part that has the focus, for this frame: what a thing is.
fn Game.tip(mut g: Game, text: str)

/// Show a floating tooltip when the immediately preceding menu widget is hovered or focused.
fn Game.tooltip(mut g: Game, text: str)

/// A collapsible dropdown selector inside a menu. Returns `true` when `chosen` changes.
fn Game.dropdown(mut g: Game, label: str, options: [str], mut chosen: u64) -> bool

/// An inline color picker widget showing a color swatch that expands into RGBA sliders on click.
/// Returns `true` when `color` changes.
fn Game.color_picker(mut g: Game, label: str, mut color: Color) -> bool

/// Draw a modal confirmation dialog centered over the screen.
/// Returns `1` when confirmed, `-1` when cancelled (or Escape/Back pressed), or `0` while still open.
fn Game.confirm(mut g: Game, title: str, message: str, ok_label: str, cancel_label: str) -> i32

/// A scrollable rich-colored text log (chat, combat feed, console) inside a menu.
fn Game.rich_log(mut g: Game, lines: [Vec<Span>], height: f32)
```

## Menus: look and place

```text
/// What the player used last.
enum Hand { Mouse, Keys, Pad, Touch }

/// An image with nine parts, for a frame in each size: the corners stay as they are, and the rest is stretched.
struct Patch {
    image: Image
    /// The width of its border, in pixels of the image.
    edge: f32
    /// How large the border is on the screen, against the image. In a menu, 1 grows with the menu.
    size: f32 = 1.0
    tint: Color = Color { r: 1.0, g: 1.0, b: 1.0 }
}

/// How all menus look. Leave out what is fine as it is. Sizes are in the unit of menus, see `menu_unit`.
struct Style {
    /// The font of all text, and another one for titles. Their sizes do not count here.
    font: Option<Font> = .None
    title_font: Option<Font> = .None
    /// Everything is this much larger. Give it to the player as a setting.
    size: f32 = 1.0
    /// The height of text, and of titles.
    text: f32 = 17.0
    title: f32 = 28.0
    /// The height of a button, the space between two, and the space around all of them.
    row: f32 = 46.0
    gap: f32 = 8.0
    pad: f32 = 26.0
    /// How round corners are.
    round: f32 = 11.0
    /// Text, and text that is less important.
    ink: Color = Color { r: 0.95, g: 0.945, b: 0.92 }
    soft: Color = Color { r: 0.66, g: 0.68, b: 0.75 }
    /// The colour that shows what is chosen, and the text on it.
    accent: Color = Color { r: 0.965, g: 0.745, b: 0.42 }
    on_accent: Color = Color { r: 0.10, g: 0.09, b: 0.12 }
    /// The card behind a menu. A button on it, and one under the mouse. What is cut into it, such as a list.
    card: Color = Color { r: 0.085, g: 0.098, b: 0.15, a: 0.95 }
    button: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 0.065 }
    button_hot: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 0.15 }
    well: Color = Color { r: 0.0, g: 0.0, b: 0.02, a: 0.30 }
    /// How dark the shadow of a card is.
    shadow: f32 = 0.45
    /// Images in place of the colours above.
    card_image: Option<Patch> = .None
    button_image: Option<Patch> = .None
    button_hot_image: Option<Patch> = .None
    cell_image: Option<Patch> = .None
    /// The form of all corners: `round` is their size.
    corners: Corners = Corners.Round
    /// The chosen page of `tabs` has a line under it and no field, and the words have the font of titles.
    tab_line: bool = false
    /// Things move softly. Without it they are there at once.
    motion: bool = true
}

/// The form of the corners of a menu.
enum Corners {
    Round
    /// Two corners are cut straight, and switches and sliders have sharp forms too.
    Cut
}

/// The sounds of all menus.
struct MenuSounds {
    /// The focus goes to another button.
    step: Option<Sound> = .None
    press: Option<Sound> = .None
    /// A switch, a slider or a choice changes.
    change: Option<Sound> = .None
    back: Option<Sound> = .None
    volume: f32 = 1.0
}

/// What the player did in the menus in this frame, for a game that plays its own sounds.
struct MenuDid {
    /// The mouse or the focus came to another part.
    step: bool
    /// Any press. `main` is a press on a button with `main`, and `on` and `off` are a switch.
    press: bool
    main: bool
    on: bool
    off: bool
    /// A choice has another word.
    change: bool
    /// A slider has another number, and where it is now, from 0 to 1.
    slide: bool
    at: f32
    /// Another page of `tabs`.
    page: bool
    back: bool
    /// The player wrote or erased a letter.
    key: bool
    /// A press on a button that is off.
    refused: bool
}

/// Where a menu stands. Leave out what is fine as it is.
struct Panel {
    /// Its place in the picture: 0 is left or at the top, 0.5 is the middle, 1 is right or at the bottom.
    x: f32 = 0.5
    y: f32 = 0.5
    /// Its size in the unit of menus. It is never wider than the screen. Without a height, it is as high as its content.
    /// What does not fit on the screen scrolls.
    width: f32 = 400.0
    height: f32 = 0.0
    /// The space to the sides of the screen.
    margin: f32 = 24.0
    /// How dark the picture behind it gets, from 0 to 1.
    dim: f32 = 0.0
    /// Draw a card behind it.
    card: bool = true
    /// Where its title stands.
    align: Align = Align.Center
    /// It is a part of the game's picture, and the game goes on: the mouse and fingers reach it, but keys and gamepads do not.
    aside: bool = false
}

/// The player carried a thing from one cell to another, or out of the menu.
struct Carried {
    /// The number of the grid and of the cell that it comes from.
    from: u32
    from_at: u64
    /// Where it goes to. This is `.None` if the player dropped it beside all menus.
    to: Option<u32>
    to_at: u64
    /// The player took it with the second button: half of a pile, if the game wants that.
    half: bool
}
```

## Animation and movement

```text
/// What a clip does at its end.
enum Repeat {
    /// It starts again: walking, a flame.
    Always
    /// It stays on its last picture: a jump, an explosion.
    Once
    /// Forward, then backward, and so on: breathing.
    BackAndForth
}

/// An image with many pictures, and the clips in it. Many sprites share one sheet.
struct Sheet { .. }

/// A clip of a sheet.
struct ClipId { .. }

/// One figure that plays the clips of a sheet. It is small, so a game can have many.
struct Sprite {
    /// The clip that plays.
    clip: ClipId
    /// How far the clip is, in seconds.
    time: f32
    /// 1 is the speed of the artist, 2 is twice as quick, 0 stands still.
    speed: f32
    /// Look to the other side.
    mirror: bool
    /// The clip came to its end, or its last round did.
    done: bool
}

/// A sheet from an image with pictures of the same size, row by row. The anchor of each picture is its middle: `anchored` changes it.
fn Sheet.new(i: Image, w: f32, h: f32) -> Sheet

/// Place and turn all pictures by another point: (0.5, 1) is the middle of the feet.
fn Sheet.anchored(mut s: Sheet, x: f32, y: f32)

/// How many pictures there are.
fn Sheet.len(s: Sheet) -> u32

/// One picture of the sheet.
fn Sheet.picture(s: Sheet, n: u32) -> Image

/// Make a clip of the pictures from `from` up to and with `to`, each one so many seconds. If `to` is lower, it plays backward.
fn Sheet.add(mut s: Sheet, name: str, from: u32, to: u32, seconds: f32, r: Repeat) -> ClipId

/// Make a clip of these pictures, in this order.
fn Sheet.add_list(mut s: Sheet, name: str, all: [u32], seconds: f32, r: Repeat) -> ClipId

/// Give one picture of a clip its own time. `at` counts from 0 in the clip.
fn Sheet.set_time(mut s: Sheet, c: ClipId, at: u32, seconds: f32)

/// The clip with this name. Ask one time and keep the answer: this call compares text.
fn Sheet.find(s: Sheet, name: str) -> Option<ClipId>

/// The names of all clips.
fn Sheet.names(s: Sheet) -> Vec<str>

/// How long a clip takes, in seconds.
fn Sheet.length(s: Sheet, c: ClipId) -> f32

/// Something happens at a picture of a clip: a step, a hit. Returns the bit that `Sprite.step` has when it comes. The same name has the same
/// bit in all clips. A sheet can have 32 names.
fn Sheet.mark(mut s: Sheet, c: ClipId, at: u32, name: str) -> u32

/// The bit of an event with this name, or 0 if there is none.
fn Sheet.event(s: Sheet, name: str) -> u32

/// A sprite that plays this clip.
fn Sheet.sprite(s: Sheet, c: ClipId) -> Sprite

/// Play a clip. If it plays already, it goes on, so call this in each frame.
fn Sprite.play(mut p: Sprite, s: Sheet, c: ClipId)

/// Play a clip from its start.
fn Sprite.start(mut p: Sprite, s: Sheet, c: ClipId)

/// Go on by `dt` seconds. Returns the bits of the events that came, see `Sheet.mark`. The event of the first picture comes when the clip
/// has started or starts again.
fn Sprite.step(mut p: Sprite, s: Sheet, dt: f32) -> u32

/// The picture that the sprite shows now, for `Game.place` and `Bunch.add`.
fn Sprite.picture(p: Sprite, s: Sheet) -> Image

/// The number of that picture in the sheet.
fn Sprite.number(p: Sprite) -> u32

/// A rectangle that the artist named, for the picture of now: x, y, width and height from the anchor of the sprite.
fn Sprite.slice(p: Sprite, s: Sheet, name: str) -> Option<(f32, f32, f32, f32)>

/// Draw a sprite. Its anchor goes to the point.
fn Game.sprite(mut g: Game, s: Sheet, p: Sprite, x: f32, y: f32)

/// Read the file that Aseprite writes for a sheet, and the image that it names. Tags become clips, and slices become named rectangles. A slice
/// with a pivot sets the anchor. The text that the artist gave to a cel is the name of an event.
fn Game.load_sheet(mut g: Game, path: str) -> Sheet fails

/// The same with the text of the file and an image that the game has.
fn read_sheet(text: str, i: Image) -> Option<Sheet>

/// How a movement begins and ends. `at` gives the way from 0 to 1.
enum Ease {
    /// The same speed all the time.
    Line
    /// It begins slowly.
    In
    /// It ends slowly. Good for most things that come into the picture.
    Out
    /// It begins and ends slowly.
    InOut
    /// It goes a little too far, and comes back.
    Back
    /// It jumps like a ball at the end.
    Bounce
    /// It swings like rubber at the end.
    Rubber
}

/// Where a movement is at the time `t`, from 0 to 1.
fn Ease.at(e: Ease, t: f32) -> f32

/// A number between `a` and `b`, at `t` from 0 to 1.
fn between(a: f32, b: f32, t: f32) -> f32

/// A movement from one number to another in a time.
struct Tween {
    from: f32
    to: f32
    seconds: f32
    ease: Ease
    /// How long it goes already.
    time: f32
}

/// A movement that starts now.
fn Tween.new(from: f32, to: f32, seconds: f32, e: Ease) -> Tween

/// Go on by `dt` seconds. Returns where it is.
fn Tween.step(mut t: Tween, dt: f32) -> f32

/// Where it is.
fn Tween.now(t: Tween) -> f32

/// Whether it is at its end.
fn Tween.done(t: Tween) -> bool

/// Go to another number from where it is now.
fn Tween.turn(mut t: Tween, to: f32)

/// A number that follows its goal like a weight on a spring: a camera, a needle, a button that somebody pressed.
struct Spring {
    at: f32
    goal: f32
    speed: f32
    /// How often it would swing in a second. More is quicker.
    quick: f32
    /// 1 goes to the goal without swinging. Less swings, and 0 never stops.
    calm: f32
}

/// A spring at rest at this number.
fn Spring.new(at: f32, quick: f32, calm: f32) -> Spring

/// Go on by `dt` seconds. Returns where it is. Every `dt` gives the same way: a slow computer sees no other movement.
fn Spring.step(mut s: Spring, dt: f32) -> f32

/// Whether it stands at its goal, as near as `near`.
fn Spring.rests(s: Spring, near: f32) -> bool

/// Go from `at` to `goal`, by at most `step`: `x = b2d.toward(x, 100.0, 40.0 * g.dt())`.
fn toward(at: f32, goal: f32, step: f32) -> f32

/// Go softly from `at` to `goal`: quick when it is far away, slow when it is near. After `half` seconds, half of the way is left. It looks the
/// same at every number of frames in a second.
fn follow(at: f32, goal: f32, half: f32, dt: f32) -> f32

/// The short way from one angle to another, in radians: from -pi to pi.
fn turn_between(from: f32, to: f32) -> f32
```

## Maps of tiles

```text
/// Small facts that somebody gave to a map, a layer, a tile or an object in the editor.
struct Facts { .. }

/// Whether there is a fact with this name.
fn Facts.has(f: Facts, name: str) -> bool

/// A fact as text. The field `b` of a fact `a` that has fields is `a.b`.
fn Facts.text(f: Facts, name: str) -> Option<str>

/// A fact as a number.
fn Facts.number(f: Facts, name: str) -> Option<f32>

/// Whether a fact is there and true.
fn Facts.flag(f: Facts, name: str) -> bool

/// A fact as a colour.
fn Facts.color(f: Facts, name: str) -> Option<Color>

/// The names of all facts.
fn Facts.names(f: Facts) -> Vec<str>

/// What an object on a map is.
enum Outline {
    Box
    Point
    Round
    /// A closed line: `points` has its corners.
    Polygon
    /// An open line, such as a way for a guard.
    Line
    /// Text to read.
    Text
    /// A picture: `tile` is its number.
    Picture
}

/// An object that somebody put on a map: a door, a foe, the place where the player starts.
struct MapObject {
    id: u32
    name: str
    /// The class that it has in the editor.
    kind: str
    /// The layer on which it is.
    layer: u64
    outline: Outline
    /// Its top left. For a turned one, the point that it turns around.
    x: f32
    y: f32
    w: f32
    h: f32
    /// Clockwise, in radians.
    angle: f32
    /// The corners of a line, x and y in turn, on the map.
    points: Vec<f32>
    text: str
    tile: u32
    visible: bool
    facts: Facts
}

/// The middle of an object.
fn MapObject.middle(o: MapObject) -> (f32, f32)

/// What a layer has.
enum LayerKind { Tiles, Objects, Picture }

/// One layer of a map.
struct MapLayer {
    name: str
    /// The class that it has in the editor.
    class: str
    kind: LayerKind
    visible: bool
    /// It tints the layer. Change `color.a` to fade a roof when the player goes in.
    color: Color
    /// How far it is moved, in pixels.
    x: f32
    y: f32
    /// How quickly it goes by when the camera moves: 0.5 is far away, 0 goes with the camera, and more than 1 is near.
    near_x: f32
    near_y: f32
    facts: Facts
    // Tiles: the first cell, and how many there are.
}

/// Cell grid geometry of a Tiled `TileMap`.
enum MapLayout { Orthogonal, Isometric, Staggered, Hexagonal }

/// A map: its layers, its objects and its tiles.
struct TileMap {
    /// How many cells there are. A map without an end has as many as somebody painted.
    w: u32
    h: u32
    /// The first cell. It is less than 0 only on maps without an end.
    left: i32
    top: i32
    /// The size of a cell in pixels.
    tile_w: f32
    tile_h: f32
    /// The cells are diamonds.
    diamond: bool
    /// Full Tiled map orientation (`Orthogonal`, `Isometric`, `Staggered`, or `Hexagonal`).
    layout: MapLayout
    /// True when staggered or hexagonal columns shift along X instead of rows along Y.
    stagger_x: bool
    /// True when odd rows or columns shift by half a tile (Tiled `staggerindex="odd"`).
    stagger_odd: bool
    /// Length of a hexagonal side along the stagger axis (`hexsidelength`).
    hex_side: f32
    back: Option<Color>
    layers: Vec<MapLayer>
    objects: Vec<MapObject>
    facts: Facts
}

/// A tile is mirrored from left to right, from top to bottom, or its sides change places.
const TILE_MIRROR: u32 = 0x80000000
const TILE_FLIP: u32 = 0x40000000
const TILE_TURN: u32 = 0x20000000

/// An empty map for a game that makes its own. Add tiles, then layers.
fn TileMap.new(w: u32, h: u32, tile_w: f32, tile_h: f32) -> TileMap

/// Add the pictures of a sheet, row by row. Returns the number of the first tile: the others follow it.
fn TileMap.add_tiles(mut m: TileMap, mut g: Game, sheet: Pixels, w: u32, h: u32) -> u32

/// Say that a tile stops things. `boxes` and `is_solid` use it.
fn TileMap.set_solid(mut m: TileMap, tile: u32, solid: bool)

/// Add an empty layer of tiles over the others. Returns its number.
fn TileMap.add_layer(mut m: TileMap, name: str) -> u64

/// The number of the layer with this name.
fn TileMap.layer(m: TileMap, name: str) -> Option<u64>

/// The number of the first object with this name.
fn TileMap.object(m: TileMap, name: str) -> Option<u64>

/// The numbers of all objects of this kind.
fn TileMap.objects_of(m: TileMap, kind: str) -> Vec<u64>

/// The tile in a cell of a layer. 0 is no tile. The upper bits tell how it is turned: `TILE_MIRROR`, `TILE_FLIP` and `TILE_TURN`.
fn TileMap.tile(m: TileMap, layer: u64, x: i32, y: i32) -> u32

/// Put another tile into a cell. 0 takes the tile away.
fn TileMap.set_tile(mut m: TileMap, layer: u64, x: i32, y: i32, tile: u32)

/// The class that a tile has in the editor.
fn TileMap.tile_kind(m: TileMap, tile: u32) -> str

/// The facts of a tile.
fn TileMap.tile_facts(m: TileMap, tile: u32) -> view Facts from

/// The picture of a tile, as it is without a turn.
fn TileMap.tile_image(m: TileMap, tile: u32) -> Option<Image>

/// The cell at a point of the map.
fn TileMap.cell_at(m: TileMap, x: f32, y: f32) -> (i32, i32)

/// The top left of a cell on the map. For diamonds, staggered, and hexagonal maps, the top left of the tile bounding box.
fn TileMap.place_of(m: TileMap, x: i32, y: i32) -> (f32, f32)

/// Whether a cell stops things. A tile is solid when it has the fact `solid`, when its layer has it, or when the editor gave it a shape that
/// fills it. Outside of the map nothing is solid.
fn TileMap.is_solid(mut m: TileMap, x: i32, y: i32) -> bool

/// All solid cells, joined to few large boxes: x, y, width and height on the map.
fn TileMap.boxes(mut m: TileMap) -> Vec<(f32, f32, f32, f32)>

/// Give the solid parts of the map to a world: few large boxes, and the shapes of tiles that are only partly solid. Returns the bodies.
fn TileMap.add_to(mut m: TileMap, mut world: World, s: Solid) -> Vec<Body>

/// Draw a map with the transform in use: move and scale the camera before. What is not on the screen costs nothing.
fn Game.map(mut g: Game, mut m: TileMap)

/// Draw one layer of a map. Use it to draw your figures between two layers.
fn Game.map_layer(mut g: Game, mut m: TileMap, layer: u64)

/// Give the memory of a map on the graphics card back. Do not draw it after that.
fn Game.free_map(mut g: Game, move m: TileMap)

/// Load a map of Tiled: `.tmx`, `.tmj` or `.json`, with the tilesets and the images that it names.
fn Game.load_map(mut g: Game, path: str) -> TileMap fails
```

## Find ways

```text
/// A flat grid with walls, for finding ways. Cells can also be slow: mud, or a place with danger.
struct Paths {
    /// How many cells there are.
    w: u32
    h: u32
    /// The first cell. It is less than 0 for a map without an end.
    left: i32
    top: i32
    /// Go from corner to corner too. A figure never cuts the corner of a wall.
    across: bool
    /// How much room a figure needs on each side of its middle, in cells: from 0 to 0.45. Straight ways keep so far away from walls.
    room: f32
    // One more cell on each side, which is always a wall.
}

/// A grid without walls. It has at most 8192 by 8192 cells.
fn Paths.new(w: u32, h: u32) -> Paths

/// A grid from the walls of a map.
fn TileMap.paths(mut m: TileMap) -> Paths

/// What it costs to go over a cell: 0 is a wall, 1 is usual, and 5 is five times as slow.
fn Paths.set(mut p: Paths, x: i32, y: i32, cost: u8)

/// What it costs to go over a cell. 0 is a wall, also outside of the grid.
fn Paths.cost(p: Paths, x: i32, y: i32) -> u8

/// Whether there is any way between two cells. It costs almost nothing.
fn Paths.joined(mut p: Paths, x0: i32, y0: i32, x1: i32, y1: i32) -> bool

/// The best way from one cell to another: the cells where the figure turns, from the start to the goal. It is straight where nothing is between.
/// It is empty when there is no way.
fn Paths.find(mut p: Paths, x0: i32, y0: i32, x1: i32, y1: i32) -> Vec<(i32, i32)>

/// The same into a list that the game has, for many ways in each frame. Returns whether there is a way.
fn Paths.find_to(mut p: Paths, mut out: Vec<(i32, i32)>, x0: i32, y0: i32, x1: i32, y1: i32) -> bool

/// The nearest free cell that a figure can reach from here, when the goal is a wall or on an island.
fn Paths.nearest(mut p: Paths, x0: i32, y0: i32, x1: i32, y1: i32) -> Option<(i32, i32)>

/// Whether a figure can go straight from the middle of one cell to the middle of another, over cells that cost the same.
fn Paths.sees(p: Paths, x0: i32, y0: i32, x1: i32, y1: i32) -> bool

/// The way to one goal from everywhere. Make it one time, and any number of figures can follow it: each one only looks at its own cell.
struct Flow {
    // The next field, while it is made.
}

/// A field without a goal.
fn Flow.new() -> Flow

/// Find the ways to these goals from everywhere, at once. Each figure goes to the goal that is nearest to it.
fn Flow.aim(mut f: Flow, p: Paths, goals: [(i32, i32)])

/// Begin to find the ways, and do the rest with `work` in the next frames. Until it is done, all figures still follow the old ways.
fn Flow.begin(mut f: Flow, p: Paths, goals: [(i32, i32)])

/// Look at so many cells more. Returns whether the field is complete.
fn Flow.work(mut f: Flow, p: Paths, cells: u64) -> bool

/// Where a figure in this cell goes: a direction with the length 1. It is (0, 0) at the goal, and where there is no way.
fn Flow.way(f: Flow, x: i32, y: i32) -> (f32, f32)

/// Where a figure at this point goes, in cells: a direction with the length 1. It goes to the middle of the next cell, so it does not stay behind at
/// a corner.
fn Flow.steer(f: Flow, x: f32, y: f32) -> (f32, f32)

/// How far it is to the goal, in cells. It is less than 0 where there is no way.
fn Flow.far(f: Flow, x: i32, y: i32) -> f32

/// How a figure walks in a world of blocks.
struct Legs {
    /// How many blocks high it is.
    high: u32 = 2
    /// So many blocks it climbs with one step. It is never more than its own height.
    climb: u32 = 1
    /// So many blocks it falls without harm.
    fall: u32 = 3
    /// How much room it needs on each side of its middle, in blocks: from 0 to 0.45.
    room: f32 = 0.3
}

/// The solid blocks of a world, for finding ways. `x` and `z` lie flat, and `y` goes up.
struct Blocks { .. }

/// An empty world: `w` and `d` lie flat, and `h` goes up. Every figure that asks for a way has these legs. It has at most 4096 by 256 by 4095 blocks.
fn Blocks.new(w: u32, h: u32, d: u32, legs: Legs) -> Blocks

/// Ask for each block of the world whether it is solid.
fn Blocks.fill(mut b: Blocks, solid: |u32, u32, u32| -> bool)

/// Give one column as bits, from the bottom to the top: the quickest way to take over a world. A list that is too short ends with air.
fn Blocks.set_column(mut b: Blocks, x: u32, z: u32, bits: [u64])

/// A block came or went.
fn Blocks.set(mut b: Blocks, x: i32, y: i32, z: i32, solid: bool)

/// Whether a block is solid. Outside of the world there is only air.
fn Blocks.is_solid(b: Blocks, x: i32, y: i32, z: i32) -> bool

/// Whether the figure can stand with its feet in this block.
fn Blocks.can_stand(b: Blocks, x: i32, y: i32, z: i32) -> bool

/// The place where a figure at this point stands, or falls to. `.None` is outside of the world, or in the middle of rock.
fn Blocks.floor(b: Blocks, x: i32, y: i32, z: i32) -> Option<(i32, i32, i32)>

/// Whether a figure can go straight over flat ground.
fn Blocks.sees(b: Blocks, from: (i32, i32, i32), to: (i32, i32, i32)) -> bool

/// The best way for a figure: the places where it turns, climbs or falls, from the start to the goal. It is straight where the ground is flat and
/// nothing is between. It is empty when there is no way. `most` is how many places it looks at before it gives up: 0 is all.
fn Blocks.find(mut b: Blocks, from: (i32, i32, i32), to: (i32, i32, i32), most: u64) -> Vec<(i32, i32, i32)>

/// The same into a list that the game has. Returns whether there is a way.
fn Blocks.find_to(mut b: Blocks, mut out: Vec<(i32, i32, i32)>, from: (i32, i32, i32), to: (i32, i32, i32), most: u64) -> bool

/// The way to one goal from everywhere in a world of blocks, for any number of figures.
struct BlockFlow {
    // The next field, while it is made.
}

/// A field without a goal.
fn BlockFlow.new() -> BlockFlow

/// Find the ways to these goals from everywhere, at once. Each figure goes to the goal that is nearest to it.
fn BlockFlow.aim(mut f: BlockFlow, mut b: Blocks, goals: [(i32, i32, i32)])

/// Begin to find the ways, and do the rest with `work` in the next frames. Until it is done, all figures still follow the old ways. The world can
/// change in the meantime: the field sees this only when it begins again.
fn BlockFlow.begin(mut f: BlockFlow, mut b: Blocks, goals: [(i32, i32, i32)])

/// Look at so many places more. Returns whether the field is complete.
fn BlockFlow.work(mut f: BlockFlow, places: u64) -> bool

/// The next place for a figure at this point, or `.None` at the goal and where there is no way.
fn BlockFlow.next(f: BlockFlow, x: i32, y: i32, z: i32) -> Option<(i32, i32, i32)>

/// How far it is to the goal, in blocks. It is less than 0 where there is no way.
fn BlockFlow.far(f: BlockFlow, x: i32, y: i32, z: i32) -> f32
```

## 3D: navigation meshes

```text
/// Settings for building a `NavMesh` from geometry. Leave out what is fine as it is.
struct NavBuild {
    /// Maximum walkable slope angle in radians from horizontal (default ~45 degrees).
    max_slope: f32 = 0.7853982
    /// Maximum vertical step height across aligned boundary edges (for stairs and curbs).
    step_height: f32 = 0.5
    /// Distance within which nearby triangle corners are welded into one vertex.
    weld: f32 = 0.02
    /// Minimum horizontal agent clearance radius from walkable boundary walls (`0.0` = no clearance erosion).
    agent_radius: f32 = 0.0
    /// Minimum vertical ceiling clearance above walkable triangles (`0.0` = no ceiling check).
    agent_height: f32 = 0.0
}

/// Kind of off-mesh navigation link connecting separated triangles.
enum OffMeshKind { Jump, Ladder, Drop, Teleport, Door }

/// Directed or bidirectional off-mesh navigation link between two points on a `NavMesh`.
struct OffMeshLink {
    id: u32
    from: V3
    to: V3
    from_tri: u32
    to_tri: u32
    kind: OffMeshKind
    bidirectional: bool
    cost: f32
}

/// A 3D navigation mesh over walkable triangles with O(1) spatial lookup, O(1) reachability,
/// A* path search, funnel string pulling, and navmesh raycasting.
struct NavMesh { .. }

/// Build a `NavMesh` from any 3D triangle mesh (`Shape3`), such as a level loaded with `load_shape`.
fn NavMesh.from_shape(s: Shape3, how: NavBuild) -> NavMesh

/// Build a `NavMesh` directly from a `Heights` terrain grid in O(W*D), respecting `NO_GROUND` holes and `max_slope`.
fn NavMesh.from_heights(h: Heights, how: NavBuild) -> NavMesh

/// How many walkable triangles the navmesh has.
fn NavMesh.triangles(m: NavMesh) -> u64

/// Closest point on the walkable surface to `at`.
fn NavMesh.nearest(m: NavMesh, at: V3) -> Option<V3>

/// Whether `a` and `b` lie on the same connected walkable region (including across off-mesh links).
fn NavMesh.joined(m: NavMesh, a: V3, b: V3) -> bool

/// Add an off-mesh link (jump, ladder, drop, teleport, or door) connecting `from` to `to`. Returns its link ID (`0` if either endpoint is off the navmesh).
fn NavMesh.add_offmesh_link(mut m: NavMesh, from: V3, to: V3, kind: OffMeshKind, bidirectional: bool, cost: f32) -> u32

/// Remove a previously added off-mesh link by `id`.
fn NavMesh.remove_offmesh_link(mut m: NavMesh, id: u32) -> bool

/// Return all registered off-mesh links on this `NavMesh`.
fn NavMesh.offmesh_links(m: NavMesh) -> Vec<OffMeshLink>

/// Find a smooth, shortest 3D walkable path from `start` to `goal`, writing waypoints into `out` (reusing its memory).
/// Supports off-mesh links (jumps, ladders, drops) between separated regions. Returns `true` if a path was found.
fn NavMesh.find_to(m: NavMesh, mut out: Vec<V3>, start: V3, goal: V3) -> bool

/// Find a smooth, shortest 3D walkable path from `start` to `goal` over the navmesh.
/// Returns an empty list if no path exists.
fn NavMesh.find(m: NavMesh, start: V3, goal: V3) -> Vec<V3>

/// Walk the navmesh in XZ from `from` toward `to`. Returns `.None` if the straight path stays on walkable triangles,
/// or `.Some(hit_point)` at the first navmesh boundary edge crossed.
fn NavMesh.ray(m: NavMesh, from: V3, to: V3) -> Option<V3>

/// Temporarily block walkable triangles within horizontal `radius` of `center` (e.g. placed barricades, closed doors, craters).
/// Returns an obstacle handle for `remove_obstacle`.
fn NavMesh.add_obstacle(mut m: NavMesh, center: V3, radius: f32) -> u32

/// Temporarily block walkable triangles overlapping an axis-aligned 3D `Box3` (doors, walls, buildings).
/// Returns an obstacle handle for `remove_obstacle`.
fn NavMesh.add_box_obstacle(mut m: NavMesh, box: Box3) -> u32

/// Remove a dynamic obstacle added by `add_obstacle` or `add_box_obstacle`, restoring walkability immediately.
fn NavMesh.remove_obstacle(mut m: NavMesh, id: u32)

/// Remove all dynamic obstacles from the navmesh.
fn NavMesh.clear_obstacles(mut m: NavMesh)

/// Build a `Shape3` of all currently walkable navmesh triangles lifted by `lift` metres, for debug visualization.
fn NavMesh.debug_shape(m: NavMesh, lift: f32) -> Shape3
```

## Optional ECS, pools and transform hierarchy

```text
/// Generational handle identifying a live entity without dangling-index bugs.
struct EntityId {
    index: u32
    gen: u32
}

/// Sentinel invalid entity ID.
const NO_ENTITY: EntityId = EntityId { index: 0xFFFFFFFF, gen: 0 }

/// Registry allocating and recycling generational `EntityId`s.
struct EntityRegistry { .. }

/// Create an empty `EntityRegistry`.
fn EntityRegistry.new() -> EntityRegistry

/// Spawn a new live `EntityId`.
fn EntityRegistry.spawn(mut r: EntityRegistry) -> EntityId

/// Destroy an entity and bump its slot generation so stale handles become invalid.
fn EntityRegistry.despawn(mut r: EntityRegistry, e: EntityId) -> bool

/// Return `true` when `e` is currently alive.
fn EntityRegistry.alive(r: EntityRegistry, e: EntityId) -> bool

/// Number of currently alive entities.
fn EntityRegistry.count(r: EntityRegistry) -> u64

/// O(1) sparse-set component storage for any component type `T`.
struct ComponentStore<T> {
    /// Dense component array indexed by `ComponentStore.slot(e)`.
    data: Vec<T>
}

/// Create an empty `ComponentStore`.
fn ComponentStore.new<T>() -> ComponentStore<T>

/// Attach or overwrite component `value` on entity `e`. Ignores `NO_ENTITY`, zero generation, or stale handles older than the occupant.
fn ComponentStore.set<T>(mut s: ComponentStore<T>, e: EntityId, move value: T)

/// Return `true` if `e` holds a component in this store.
fn ComponentStore.has<T>(s: ComponentStore<T>, e: EntityId) -> bool

/// Return the dense slot index for entity `e`, or `.None` if absent.
fn ComponentStore.slot<T>(s: ComponentStore<T>, e: EntityId) -> Option<u64>

/// Remove the component for entity `e` in O(1) using swap-remove.
fn ComponentStore.remove<T>(mut s: ComponentStore<T>, e: EntityId) -> bool

/// Number of stored components.
fn ComponentStore.len<T>(s: ComponentStore<T>) -> u64

/// Return all entities currently present in this store.
fn ComponentStore.all_entities<T>(s: ComponentStore<T>) -> Vec<EntityId>

/// Query all entities that exist in both component stores `a` and `b` (iterates the smaller store).
fn query2<A, B>(a: ComponentStore<A>, b: ComponentStore<B>) -> Vec<EntityId>

/// Query all entities present in all three component stores `a`, `b`, and `c` (iterates the smallest store).
fn query3<A, B, C>(a: ComponentStore<A>, b: ComponentStore<B>, c: ComponentStore<C>) -> Vec<EntityId>

/// Generational handle to an item allocated inside an `ObjectPool`.
struct PoolHandle {
    index: u32
    gen: u32
}

/// Zero-churn generational free-list object pool for projectiles, enemies, and temporary game objects.
struct ObjectPool<T> {
    /// Backing storage indexed by `ObjectPool.slot(h)`.
    items: Vec<T>
}

/// Create an empty `ObjectPool`.
fn ObjectPool.new<T>() -> ObjectPool<T>

/// Acquire a slot initialized with `value` and return its `PoolHandle`.
fn ObjectPool.acquire<T>(mut p: ObjectPool<T>, move value: T) -> PoolHandle

/// Release a pooled handle back to the free list.
fn ObjectPool.release<T>(mut p: ObjectPool<T>, h: PoolHandle) -> bool

/// Return `true` when `h` points to an active pooled slot.
fn ObjectPool.alive<T>(p: ObjectPool<T>, h: PoolHandle) -> bool

/// Return the storage slot index for an active `PoolHandle`, or `.None` if stale or released.
fn ObjectPool.slot<T>(p: ObjectPool<T>, h: PoolHandle) -> Option<u64>

/// Replace the item stored at active handle `h`. Returns `false` if `h` is stale or released.
fn ObjectPool.set<T>(mut p: ObjectPool<T>, h: PoolHandle, move value: T) -> bool

/// Number of currently active objects in the pool.
fn ObjectPool.live_count<T>(p: ObjectPool<T>) -> u64

/// Total slot capacity currently allocated in the pool.
fn ObjectPool.capacity<T>(p: ObjectPool<T>) -> u64

/// Handle to a node in a `TransformTree`.
struct NodeId { index: u32 }

/// Sentinel parent ID for root nodes.
const NO_PARENT: NodeId = NodeId { index: 0xFFFFFFFF }

/// Optional parent-child 3D/2D transform hierarchy computing world `Place3` transforms from local transforms.
struct TransformTree { .. }

/// Create an empty `TransformTree`.
fn TransformTree.new() -> TransformTree

/// Add a node under `parent` (pass `NO_PARENT` for a root node) with initial `local` transform, recycling removed slots.
fn TransformTree.add(mut t: TransformTree, parent: NodeId, local: Place3) -> NodeId

/// Update the local transform of `node`.
fn TransformTree.set_local(mut t: TransformTree, node: NodeId, local: Place3)

/// Reparent `node` under `parent` (ignoring cycles).
fn TransformTree.set_parent(mut t: TransformTree, node: NodeId, parent: NodeId)

/// Mark `node` as removed and recycle its slot for future `add` calls.
fn TransformTree.remove(mut t: TransformTree, node: NodeId)

/// Recompute world transforms for all nodes in the hierarchy without per-frame allocations.
fn TransformTree.update_world(mut t: TransformTree)

/// Return the solved world `Place3` of `node` (call after `update_world`).
fn TransformTree.world(t: TransformTree, node: NodeId) -> Place3
```

## AI: FSM, behavior trees, perception, steering and crowds

```text
/// Finite state machine tracking active state, previous state, entry edge, and elapsed time in state.
struct Fsm {
    state: u32
    previous: u32
    time_in_state: f32
    just_entered: bool
}

/// Create an `Fsm` starting in `initial_state`.
fn Fsm.new(initial_state: u32) -> Fsm

/// Transition to `next_state` if different from the current state. Returns `true` if a transition occurred.
fn Fsm.set(mut f: Fsm, next_state: u32) -> bool

/// Advance state timer by `dt` seconds and clear `just_entered` after one frame.
fn Fsm.tick(mut f: Fsm, dt: f32)

/// Execution status returned by every behavior tree node.
enum BtStatus { Running, Success, Failure }

/// Kind of node inside a `BehaviorTree`.
enum BtKind {
    /// Succeeds when all children succeed in order.
    Sequence
    /// Succeeds as soon as any child succeeds.
    Selector
    /// Flips child `Success` <-> `Failure`.
    Invert
    /// Evaluates boolean flag `key` in the blackboard.
    CheckFlag
    /// Evaluates numeric threshold `blackboard[key] >= threshold`.
    CheckMin
    /// Requests game action `action_id` (game supplies status in `action_status`).
    Action
}

/// One node in a `BehaviorTree`.
struct BtNode {
    kind: BtKind
    key: str
    threshold: f32
    action_id: u32
    children: Vec<u32>
}

/// Shared key-value AI blackboard passed to `BehaviorTree.tick`.
struct Blackboard {
    flags: Vec<(str, bool)>
    nums: Vec<(str, f32)>
    action_results: Vec<(u32, BtStatus)>
    last_action: u32
}

/// Create an empty `Blackboard`.
fn Blackboard.new() -> Blackboard

/// Set a boolean flag on `bb`.
fn Blackboard.set_flag(mut bb: Blackboard, key: str, value: bool)

/// Read a boolean flag from `bb` (defaults to `false`).
fn Blackboard.flag(bb: Blackboard, key: str) -> bool

/// Set a float value on `bb`.
fn Blackboard.set_num(mut bb: Blackboard, key: str, value: f32)

/// Read a float value from `bb` (defaults to `0.0`).
fn Blackboard.num(bb: Blackboard, key: str) -> f32

/// Set the outcome status for action ID `action_id` (default when unset is `BtStatus.Running`).
fn Blackboard.set_action_status(mut bb: Blackboard, action_id: u32, status: BtStatus)

/// Data-driven behavior tree evaluated cleanly inside the game's `while g.next()` loop.
struct BehaviorTree {
    nodes: Vec<BtNode>
    root: u32
}

/// Create an empty `BehaviorTree`.
fn BehaviorTree.new() -> BehaviorTree

/// Add a composite node (`Sequence` or `Selector`) with `children` indices and return its node ID.
fn BehaviorTree.add_composite(mut bt: BehaviorTree, kind: BtKind, children: [u32]) -> u32

/// Add an inverter decorator wrapping `child` and return its node ID.
fn BehaviorTree.add_invert(mut bt: BehaviorTree, child: u32) -> u32

/// Add a boolean blackboard condition leaf node and return its node ID.
fn BehaviorTree.add_check_flag(mut bt: BehaviorTree, key: str) -> u32

/// Add a numeric threshold condition (`bb.num(key) >= min_val`) leaf node.
fn BehaviorTree.add_check_min(mut bt: BehaviorTree, key: str, min_val: f32) -> u32

/// Add an action leaf node with user `action_id`.
fn BehaviorTree.add_action(mut bt: BehaviorTree, action_id: u32) -> u32

/// Tick the behavior tree from `root` and return `(status, chosen_action_id)`.
fn BehaviorTree.tick(bt: BehaviorTree, mut bb: Blackboard) -> (BtStatus, u32)

/// Sensory parameters for an AI agent.
struct SenseConfig {
    /// Maximum vision distance in world units.
    sight_range: f32 = 24.0
    /// Half-angle of vision cone in radians (e.g. `0.785` = 90 deg full FOV).
    sight_half_angle: f32 = 0.7853982
    /// Maximum hearing distance for loudness `1.0`.
    hear_range: f32 = 16.0
    /// Awareness gain rate per second when target is seen.
    gain_rate: f32 = 1.5
    /// Awareness decay rate per second when target is unseen.
    decay_rate: f32 = 0.4
}

/// Perceptual state tracked per AI agent.
struct Perception {
    /// Current awareness / suspicion in `0.0..1.0`.
    awareness: f32 = 0.0
    /// True during frames where target is inside vision cone.
    sees_target: bool = false
    /// True when the agent has a remembered target location.
    has_memory: bool = false
    /// Last seen or heard target position.
    last_known: V3 = V3 {}
}

/// Test whether `target` lies inside an agent's vision cone at `eye` looking along unit `forward`.
fn can_see_cone(eye: V3, forward: V3, target: V3, cfg: SenseConfig) -> bool

/// Update `Perception` vision state with optional external line-of-sight `los_clear` result.
fn Perception.update_sight(mut p: Perception, eye: V3, forward: V3, target: V3, los_clear: bool, cfg: SenseConfig, dt: f32)

/// Deliver a sound event at `sound_pos` with `loudness` (`1.0` = normal footsteps) to an agent at `ear_pos`.
fn Perception.hear(mut p: Perception, ear_pos: V3, sound_pos: V3, loudness: f32, cfg: SenseConfig) -> bool

/// Circular obstacle used for local steering avoidance.
struct SteerObstacle {
    pos: V3
    radius: f32
}

/// Steering velocity toward `target` at `max_speed`.
fn steer_seek(pos: V3, vel: V3, target: V3, max_speed: f32) -> V3

/// Steering velocity away from `threat` at `max_speed`.
fn steer_flee(pos: V3, vel: V3, threat: V3, max_speed: f32) -> V3

/// Smooth arrival steering that slows down inside `slow_radius` of `target`.
fn steer_arrive(pos: V3, vel: V3, target: V3, max_speed: f32, slow_radius: f32) -> V3

/// Local obstacle avoidance steering force pushing around `obstacles` within `look_ahead` distance.
fn steer_avoid(pos: V3, vel: V3, agent_radius: f32, look_ahead: f32, obstacles: [SteerObstacle], strength: f32) -> V3

/// One autonomous agent managed by a `Crowd` simulator.
struct CrowdAgent {
    id: u32
    pos: V3
    vel: V3
    /// Preferred velocity from a `NavMesh` path or `Flow` field.
    preferred: V3
    radius: f32
    max_speed: f32
}

/// Reciprocal crowd avoidance solver for agents sharing paths or flow fields.
struct Crowd {
    agents: Vec<CrowdAgent>
    /// Neighbor avoidance look-ahead radius multiplier.
    neighbor_dist: f32
    /// Reciprocal avoidance weight.
    avoid_weight: f32
}

/// Create an empty `Crowd` simulator.
fn Crowd.new() -> Crowd

/// Add a `CrowdAgent` to the crowd and return its index.
fn Crowd.add(mut c: Crowd, agent: CrowdAgent) -> u64

/// Step all crowd agents by `dt` seconds using reciprocal velocity obstacle separation (spatially indexed for large crowds) and optional static `obstacles`.
fn Crowd.step(mut c: Crowd, obstacles: [SteerObstacle], dt: f32)
```

## Animation state machines, 3D events and cutscene timelines

```text
/// One timed event attached to a 3D animation clip (footsteps, hit frames, VFX cues).
struct AnimEvent3 {
    /// Clip index in `Model`.
    clip: u32
    /// Trigger timestamp in seconds within the clip.
    time: f32
    /// Event identifier string (e.g. `"footstep_left"`, `"sword_hit"`).
    name: str
}

/// Collection of `AnimEvent3` triggers polled across clip playback intervals.
struct AnimEventTrack {
    events: Vec<AnimEvent3>
}

/// Create an empty `AnimEventTrack`.
fn AnimEventTrack.new() -> AnimEventTrack

/// Register a 3D animation event on `clip` at `time` seconds.
fn AnimEventTrack.add(mut tr: AnimEventTrack, clip: u32, time: f32, name: str)

/// Return all event names triggered on `clip` as time advances from `prev_time` to `cur_time` (handling loop wrap-around over `clip_duration`, `t == 0`, and non-wrapping end-of-clip boundaries).
fn AnimEventTrack.poll(tr: AnimEventTrack, clip: u32, prev_time: f32, cur_time: f32, clip_duration: f32) -> Vec<str>

/// Condition evaluated to trigger a transition in an `AnimMachine`.
enum AnimCondKind {
    FloatGreater
    FloatLess
    BoolTrue
    BoolFalse
    OnTrigger
    OnClipEnd
}

/// One transition condition clause.
struct AnimCond {
    kind: AnimCondKind
    param: str
    value: f32
}

/// Directed transition from state `from` to `to` with cross-fade `fade` seconds.
struct AnimTransition {
    from: u32
    to: u32
    fade: f32
    conds: Vec<AnimCond>
}

/// One animation state inside a layer of an `AnimMachine`.
struct AnimState {
    id: u32
    name: str
    clip: u32
    speed: f32
    looping: bool
    duration: f32
}

/// One animation layer (e.g. base locomotion layer + upper-body combat/emote layer with bone mask).
struct AnimLayer {
    name: str
    weight: f32
    /// Bone indices affected by this layer. Empty means full skeleton.
    bone_mask: Vec<u32>
    states: Vec<AnimState>
    transitions: Vec<AnimTransition>
    current: u32
    time: f32
    prev_state: Option<u32>
    prev_time: f32
    fade_left: f32
    fade_total: f32
}

/// Create a new `AnimLayer` with `weight` (`0.0..1.0`) and optional `bone_mask` (empty = full body).
fn AnimLayer.new(name: str, weight: f32, bone_mask: [u32]) -> AnimLayer

/// Add a state to `layer` and return its state ID.
fn AnimLayer.add_state(mut l: AnimLayer, name: str, clip: u32, duration: f32, speed: f32, looping: bool) -> u32

/// Add a conditional transition between states `from` and `to` with cross-fade duration `fade`.
fn AnimLayer.add_transition(mut l: AnimLayer, from: u32, to: u32, fade: f32, conds: [AnimCond])

/// Multi-layer animation state machine with named parameters, smooth cross-fades, and 3D event polling.
struct AnimMachine {
    layers: Vec<AnimLayer>
    events: AnimEventTrack
}

/// Create an empty `AnimMachine`.
fn AnimMachine.new() -> AnimMachine

/// Add an `AnimLayer` to the machine and return its layer index.
fn AnimMachine.add_layer(mut m: AnimMachine, move layer: AnimLayer) -> u64

/// Set a float parameter used by transition conditions.
fn AnimMachine.set_float(mut m: AnimMachine, name: str, val: f32)

/// Set a boolean parameter used by transition conditions.
fn AnimMachine.set_bool(mut m: AnimMachine, name: str, val: bool)

/// Fire a one-shot trigger parameter consumed on the next `update`.
fn AnimMachine.trigger(mut m: AnimMachine, name: str)

/// Advance all animation layers by `dt`, evaluate transitions, and return any 3D animation events fired this frame.
fn AnimMachine.update(mut m: AnimMachine, dt: f32) -> Vec<str>

/// Apply all active animation layers (including masked bone subtrees) and cross-fades directly to a 3D `Model` `Stance`.
fn AnimMachine.apply(m: AnimMachine, model: Model, mut stance: Stance)

/// Camera keyframe inside a cutscene `Timeline`.
struct CameraKey {
    time: f32
    camera: Camera3
}

/// Animation cue inside a cutscene `Timeline`.
struct AnimCue {
    time: f32
    actor: str
    clip: u32
    speed: f32
}

/// Sound cue inside a cutscene `Timeline`.
struct SoundCue {
    time: f32
    sound: str
    volume: f32
}

/// Scripted event marker inside a cutscene `Timeline`.
struct ScriptCue {
    time: f32
    event: str
}

/// Frame output produced by `Timeline.step`.
struct TimelineFrame {
    camera: Option<Camera3>
    anims: Vec<AnimCue>
    sounds: Vec<SoundCue>
    events: Vec<str>
    finished: bool
}

/// Keyframed cutscene timeline coordinating cameras, character animations, audio cues, and scripted events.
struct Timeline {
    duration: f32
    time: f32
    speed: f32
    playing: bool
    cameras: Vec<CameraKey>
    anims: Vec<AnimCue>
    sounds: Vec<SoundCue>
    events: Vec<ScriptCue>
}

/// Create a `Timeline` of `duration` seconds.
fn Timeline.new(duration: f32) -> Timeline

/// Start or resume playback.
fn Timeline.play(mut tl: Timeline)

/// Pause playback.
fn Timeline.pause(mut tl: Timeline)

/// Seek playback to `seconds`.
fn Timeline.seek(mut tl: Timeline, seconds: f32)

/// Skip immediately to the end of the cutscene.
fn Timeline.skip(mut tl: Timeline)

/// Add a camera keyframe at `time` seconds.
fn Timeline.add_camera(mut tl: Timeline, time: f32, camera: Camera3)

/// Add an animation trigger for `actor` at `time` seconds.
fn Timeline.add_anim(mut tl: Timeline, time: f32, actor: str, clip: u32, speed: f32)

/// Add a sound trigger at `time` seconds.
fn Timeline.add_sound(mut tl: Timeline, time: f32, sound: str, volume: f32)

/// Add a scripted event marker at `time` seconds.
fn Timeline.add_event(mut tl: Timeline, time: f32, event: str)

/// Sample the interpolated `Camera3` at `time` seconds.
fn Timeline.sample_camera(tl: Timeline, time: f32) -> Option<Camera3>

/// Advance the cutscene timeline by `dt` seconds and return the camera pose plus all cues fired during this step.
fn Timeline.step(mut tl: Timeline, dt: f32) -> TimelineFrame
```

## Light and dark

```text
/// A lamp, a fire, or anything else that gives light. Leave out what is fine as it is.
struct Torch {
    /// Where it is, in the same units as the drawing.
    x: f32 = 0.0
    y: f32 = 0.0
    /// Its light ends this far away.
    reach: f32 = 200.0
    color: Color = Color { r: 1.0, g: 0.86, b: 0.66, a: 1.0 }
    /// How bright it is. More than 1 makes the scene brighter than its own colours.
    power: f32 = 1.0
    /// How large the flame is. A larger one throws softer shadows.
    size: f32 = 6.0
    /// The direction of a lamp that shines only to one side, clockwise in radians from the right.
    angle: f32 = 0.0
    /// How wide this light is, in radians. The usual value is all around.
    wide: f32 = 6.2831855
    /// How much it flickers, from 0 to 1. A fire has 0.3.
    flicker: f32 = 0.0
    /// Whether walls stop it.
    shadows: bool = true
}

/// A dark scene: its walls, its lamps, and the colour of the dark. Draw it over the scene with `Game.night`.
struct Night {
    /// The light that is everywhere. Black is a cave without lamps, and white is a day.
    dark: Color
    /// How far light goes into a box, so that its sides can be seen. A thin wall gets no light behind it.
    deep: f32
    /// How much of the light itself is in the air, from 0 to 1.
    haze: f32
    /// How large the picture of the light is, against the window. 0.5 is the usual value, and a small chip is quicker with 0.33.
    detail: f32
}

/// Make a dark scene. `dark` is the light that is everywhere.
fn Game.make_night(mut g: Game, dark: Color) -> Night fails

/// Light in this frame.
fn Night.add(mut n: Night, t: Torch)

/// A thin wall that stays.
fn Night.add_wall(mut n: Night, x0: f32, y0: f32, x1: f32, y1: f32)

/// A box that stays, and stops the light.
fn Night.add_box(mut n: Night, x: f32, y: f32, w: f32, h: f32)

/// Many boxes that stay, such as those of `TileMap.boxes`.
fn Night.add_boxes(mut n: Night, all: [(f32, f32, f32, f32)])

/// Take away all walls that stay.
fn Night.clear_walls(mut n: Night)

/// A thin wall for this frame only.
fn Night.wall_now(mut n: Night, x0: f32, y0: f32, x1: f32, y1: f32)

/// A box for this frame only, such as a door that opens. It turns around its middle.
fn Night.box_now(mut n: Night, x: f32, y: f32, w: f32, h: f32, angle: f32)

/// Put the dark and all lamps of this frame over what was drawn. The transform in use is the camera, so call it before `Game.pop`. Draw what
/// glows on its own, and what belongs to the screen, after it.
fn Game.night(mut g: Game, mut n: Night)

/// Give back the memory of a night.
fn Game.free_night(mut g: Game, move n: Night)
```

## Sound

```text
/// A sound in memory. It is small, so copy it freely.
struct Sound { .. }

/// An audio mixer bus. Every sound and music track belongs to a bus whose volume, mute, and low-pass filter can be controlled independently.
enum Bus { Master, Sfx, Music, Voice, Ui, Ambience }

/// How to play a sound. Leave out what is fine as it is.
struct Play {
    /// From 0 to 1, and higher if a file is too quiet.
    volume: f32 = 1.0
    /// Its speed: 2 is an octave higher, 0.5 an octave lower.
    pitch: f32 = 1.0
    /// From the left (-1) to the right (1).
    pan: f32 = 0.0
    /// Which mixer bus this sound routes through.
    bus: Bus = Bus.Sfx
    /// Low-pass muffle amount from 0 (clear) to 1 (heavily muffled, e.g. behind a wall or underwater).
    muffle: f32 = 0.0
    /// The place in the world that it comes from. `heard` fills this in, and the sound then follows the head of `listen_at` while it plays.
    place: Option<V3> = .None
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

/// Give the memory of a sound back. Any loop that plays it stops first. Do not play it after that.
fn Game.free_sound(mut g: Game, s: Sound)

/// Play a sound now.
fn Game.play(mut g: Game, s: Sound)

/// Play a sound with another loudness, speed or direction.
fn Game.play_with(mut g: Game, s: Sound, how: Play)

/// Play a sound over and over until `stop_loop`: rain, an engine or a fire. It does not count as one of the 64 sounds.
fn Game.play_loop(mut g: Game, s: Sound, how: Play) -> Loop

/// Change the loudness, the speed or the direction of a loop while it plays.
fn Game.change_loop(mut g: Game, l: Loop, how: Play)

/// Hold a loop where it is, or let it go on.
fn Game.pause_loop(mut g: Game, l: Loop, pause: bool)

/// Stop a loop.
fn Game.stop_loop(mut g: Game, l: Loop)

/// How loud sound effects on `.Sfx` are, from 0 to 1. Updates active sounds and loops immediately on the next frame.
fn Game.sound_volume(mut g: Game, volume: f32)

/// Set the volume (0 to 1) of a mixer bus and update all playing voices, loops, and music immediately.
fn Game.bus_volume(mut g: Game, bus: Bus, volume: f32)

/// Mute or unmute a mixer bus immediately.
fn Game.bus_mute(mut g: Game, bus: Bus, mute: bool)

/// Set a real-time low-pass filter cutoff frequency in Hz for a mixer bus (`0.0` disables it).
fn Game.bus_filter(mut g: Game, bus: Bus, cutoff_hz: f32)

/// Set a real-time master low-pass filter in Hz across all output audio (`0.0` disables it, e.g. `600.0` for underwater).
fn Game.audio_filter(mut g: Game, cutoff_hz: f32)

/// Enable or disable real-time room reverb across the live audio mix. Pass `.None` to turn reverb off.
fn Game.audio_reverb(mut g: Game, room: Option<Room>)

/// Enable a real-time stereo echo/delay effect on the master output (`seconds` up to 2.0, `feedback` in 0..0.92, `mix` in 0..1).
fn Game.audio_delay(mut g: Game, seconds: f32, feedback: f32, mix: f32)

/// Turn off the master echo/delay effect.
fn Game.no_audio_delay(mut g: Game)

/// Play music from a file, over and over. Other music stops.
fn Game.play_music(mut g: Game, path: str) fails

/// Read music in the background. Call it in each frame until it returns true. Then `play_music` starts this file without a long frame.
fn Game.prepare_music(mut g: Game, path: str) -> bool

/// Play music from a place in its file, one time or over and over. The music before it can get quiet slowly.
fn Game.play_music_with(mut g: Game, path: str, how: Song) fails

/// Play multiple synchronized music layers (stems) together for adaptive music (up to 8 files).
/// Stem 0 starts at volume 1.0; additional stems start at 0.0 until raised with `stem_volume` or `stem_fade`.
fn Game.play_stems(mut g: Game, paths: [str], how: Song) fails

/// Set the volume (0 to 1) of a music stem immediately (`0` is the base track, `1..` are extra stems from `play_stems`).
fn Game.stem_volume(mut g: Game, index: u32, volume: f32)

/// Smoothly fade a music stem (`1..`) to `target` volume over `seconds`.
fn Game.stem_fade(mut g: Game, index: u32, target: f32, seconds: f32)

/// Stop the music and any active music stems.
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

/// Live microphone capture stream (mono 16-bit PCM). Pair with `adpcm_encode`/`adpcm_decode` for voice chat over `Net`.
struct Mic { .. }

/// Open the system default microphone at `rate` Hz (e.g. `16000` for voice chat). Returns `.None` if no mic or permission is denied.
fn Mic.open(rate: i32) -> Option<Mic>

/// Read up to `out.len()` newly captured mono 16-bit samples without blocking. Returns the count read.
fn Mic.read(mut m: Mic, mut out: [i16]) -> u64

/// Close the microphone stream and release the recording device.
fn Mic.close(mut m: Mic)

/// Running state for IMA-ADPCM 4:1 voice compression (carry across packets or reset per packet with header).
struct AdpcmState {
    predictor: i32 = 0
    index: i32 = 0
}

/// Compress mono 16-bit PCM `samples` 4:1 using IMA-ADPCM into `out` (appends `samples.len() / 2` bytes; odd trailing sample padded with 0).
fn adpcm_encode(samples: [i16], mut state: AdpcmState, mut out: Vec<u8>)

/// Decompress IMA-ADPCM `bytes` back into mono 16-bit PCM samples (appends `bytes.len() * 2` samples to `out`).
fn adpcm_decode(bytes: [u8], mut state: AdpcmState, mut out: Vec<i16>)
```

## Sound in 3D

```text
/// The way from the ear to a place: `x` is to the right, `y` is up and `z` is to the front. The length is no more than 1.
fn Game.to_ear(g: Game, at: V3) -> V3

/// Sounds with a place reach this camera from now on. Call it in each frame. Sounds that play already turn with the camera.
fn Game.listen_at(mut g: Game, c: Camera3)

/// Like `listen_at`, also providing the camera's velocity in metres per second for Doppler pitch shift.
fn Game.listen_moving(mut g: Game, c: Camera3, vel: V3)

/// Sounds with a place come from their real direction: left and right, in front and behind, above and below. This is for headphones, and it is on at the start.
/// Turn it off for speakers, and sounds only have a left and a right side.
fn Game.headphones(mut g: Game, on: bool)

/// Scale the Doppler pitch shift effect (`1.0` is physical speed of sound at 343 m/s, `0.0` disables Doppler).
fn Game.doppler(mut g: Game, factor: f32)

/// How a sound from a place reaches the camera: how loud it is there, and from which side it comes. Nobody hears it farther away than `reach`.
fn Game.heard(g: Game, at: V3, reach: f32, how: Play) -> Play

/// Like `heard`, also applying Doppler pitch shift from the source's velocity in metres per second.
fn Game.heard_moving(g: Game, at: V3, vel: V3, reach: f32, how: Play) -> Play

/// Play a sound at a place in the world: a step, a shot, a door.
fn Game.play_at(mut g: Game, s: Sound, at: V3, reach: f32, how: Play)

/// Play a sound at a moving place in the world with Doppler pitch shift.
fn Game.play_at_moving(mut g: Game, s: Sound, at: V3, vel: V3, reach: f32, how: Play)

/// Bring a loop to a place in the world: an engine, a waterfall. Call it in each frame if the camera or the thing moves.
fn Game.place_loop(mut g: Game, l: Loop, at: V3, reach: f32, how: Play)

/// Bring a moving loop to a place in the world with Doppler pitch shift.
fn Game.place_loop_moving(mut g: Game, l: Loop, at: V3, vel: V3, reach: f32, how: Play)

/// Raycast `w` between the current 3D listener (`listen_at`) and sound source `at`.
/// Returns a `muffle` factor (`0.0` = unobstructed, `0.78` = occluded behind walls/obstacles).
fn Game.occlude_sound(g: Game, w: World3, at: V3, seek: Seek3) -> f32

/// Play a 3D sound at `at` with automatic wall occlusion muffling and volume attenuation via `World3`.
fn Game.play_at_occluded(mut g: Game, w: World3, s: Sound, at: V3, reach: f32, how: Play, seek: Seek3)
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

/// What a ray or sweep hit first: the place, and the direction away from the surface.
struct Seen { body: Body, x: f32, y: f32, nx: f32, ny: f32 }

/// One shape inside a compound body (`add_parts`).
enum Part2 {
    /// A box offset from the body's origin.
    Box { x: f32 = 0.0, y: f32 = 0.0, width: f32, height: f32, angle: f32 = 0.0, round: f32 = 0.0 }
    /// A circle offset from the body's origin.
    Circle { x: f32 = 0.0, y: f32 = 0.0, r: f32 }
    /// A capsule offset from the body's origin (`length` is distance between its two ends).
    Capsule { x: f32 = 0.0, y: f32 = 0.0, radius: f32, length: f32, angle: f32 = 0.0 }
}

/// Which bodies a query (`ray_with`, `rays`, `sweep`, `near`, `blast`) counts.
struct Seek2 {
    /// One bit for each group (0..31) that counts.
    hits: u32 = 0xFFFFFFFF
    /// One body to ignore, such as the shooter itself.
    skip: Body = Body { id: 0, at: 0xFFFFFFFF }
    /// Whether sensors count.
    sensors: bool = false
}

/// A handle to a joint from `World.link`. Use it with `unjoin`, `motor`, `bend` and `strain`.
struct Link2 { .. }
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

/// Add a capsule centered at `(x, y)` with end-to-end center distance `length` and rounded ends of `radius`.
fn World.add_capsule(mut w: World, x: f32, y: f32, radius: f32, length: f32, s: Solid) -> Body

/// Add one compound body built from several shapes (`Part2`).
fn World.add_parts(mut w: World, x: f32, y: f32, parts: [Part2], s: Solid) -> Body

/// Add a shape without dents. The points, 3 to 8, are x and y in turn, seen from the body's own point.
fn World.add_polygon(mut w: World, x: f32, y: f32, points: [f32], s: Solid) -> Body

/// Add ground: lines from point to point, x and y in turn. It never moves.
fn World.add_ground(mut w: World, points: [f32], s: Solid) -> Body

/// Whether a body is still in the world.
fn World.has(w: World, b: Body) -> bool

/// Take a body out of the world, with everything that holds it.
fn World.remove(mut w: World, b: Body)

/// Let time pass by one exact 1/60 s step, without accumulating frame remainder.
fn World.tick(mut w: World)

/// Let time pass: give it `game.dt()`. Then ask what happened with `touches` and `parted`.
fn World.step(mut w: World, dt: f32)

/// Who began to touch whom in the last `step` or `tick`.
fn World.touches(w: World) -> Vec<Touch>

/// Who stopped touching whom (or left a sensor) in the last `step` or `tick`.
fn World.parted(w: World) -> Vec<Touch>

/// All bodies currently touching `b` or overlapping sensor `b`.
fn World.touching(w: World, b: Body) -> Vec<Body>

/// Interpolation fraction in `0.0..1.0` between the previous and current physics step.
fn World.alpha(w: World) -> f32

/// Set the render interpolation fraction directly when driving physics with `World.tick` and `FixedClock`.
fn World.set_alpha(mut w: World, alpha: f32)

/// Where to draw a body, which is between two steps. Give it to `game.place`.
fn World.place(w: World, b: Body) -> Place

/// Fill `out` with the interpolated `x`, `y` and `angle` of each body in `bodies`, keeping `sx` and `sy`.
fn World.places(w: World, bodies: [Body], mut out: [Place])

/// Where the middle of a body is, from left to right.
fn World.x(w: World, b: Body) -> f32

/// Where the middle of a body is, from top to bottom.
fn World.y(w: World, b: Body) -> f32

/// How far a body is turned, in radians.
fn World.angle(w: World, b: Body) -> f32

/// Put a body somewhere else at once.
fn World.move_to(mut w: World, b: Body, x: f32, y: f32, angle: f32)

/// Move a `.Driven` body smoothly to `(x, y, angle)` in `seconds`, carrying bodies resting on it.
fn World.glide_to(mut w: World, b: Body, x: f32, y: f32, angle: f32, seconds: f32)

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

/// Hit a body at a world point `(x, y)` with velocity impulse `(ix, iy)`, so off-center hits also spin it.
fn World.kick_at(mut w: World, b: Body, x: f32, y: f32, ix: f32, iy: f32)

/// An explosion centered at `(x, y)`: every matching body inside `radius` flies outward with strength up to `power`.
fn World.blast(mut w: World, x: f32, y: f32, radius: f32, power: f32, seek: Seek2)

/// Push a body for this step: call it in every frame, as wind and rockets do. The numbers are
/// what gravity is measured in, so `0, -900` lifts what a gravity of `0, 900` pulls.
fn World.push(mut w: World, b: Body, x: f32, y: f32)

/// Change the gravity of the world.
fn World.set_gravity(mut w: World, x: f32, y: f32)

/// What a line from one point to another meets first.
fn World.ray(w: World, x0: f32, y0: f32, x1: f32, y1: f32) -> Option<Seen>

/// Filtered raycast using `Seek2` (collision groups, skipped body, sensors).
fn World.ray_with(w: World, x0: f32, y0: f32, x1: f32, y1: f32, seek: Seek2) -> Option<Seen>

/// Cast many rays at once with `Seek2`.
fn World.rays(w: World, from: [(f32, f32)], to: [(f32, f32)], seek: Seek2) -> Vec<Option<Seen>>

/// Cast a circle of `radius` from `(x0, y0)` to `(x1, y1)` and return the first hit.
fn World.sweep(w: World, x0: f32, y0: f32, x1: f32, y1: f32, radius: f32, seek: Seek2) -> Option<Seen>

/// All bodies overlapping a circle of `radius` around `(x, y)`.
fn World.near(w: World, x: f32, y: f32, radius: f32, seek: Seek2) -> Vec<Body>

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
    /// Like `Pin`, with angle limits in radians (`low < high`). Supports `motor` and `bend`.
    Hinge { x: f32, y: f32, low: f32 = 0.0, high: f32 = 0.0 }
    /// Slides along world direction `(ax, ay)` through `(x, y)` with optional limits (`low < high`). Supports `motor` and `bend`.
    Slide { x: f32, y: f32, ax: f32 = 1.0, ay: f32 = 0.0, low: f32 = 0.0, high: f32 = 0.0 }
    /// A suspended wheel at `(x, y)` sliding along `(ax, ay)` with spring `hertz` and damping `damp`. Supports `motor`.
    Wheel { x: f32, y: f32, ax: f32 = 0.0, ay: f32 = 1.0, hertz: f32 = 4.0, damp: f32 = 0.7 }
}

/// Join two bodies and return a handle (`Link2`) for `unjoin`, `motor`, `bend` and `strain`.
fn World.link(mut w: World, a: Body, b: Body, how: Joint) -> Link2

/// Join two bodies. The joint goes when one of them is removed. Use `link` if you need a handle to control or remove it.
fn World.join(mut w: World, a: Body, b: Body, how: Joint)

/// Remove a joint created with `link`.
fn World.unjoin(mut w: World, l: Link2)

/// Drive a `Pin`, `Hinge`, `Slide` or `Wheel` joint at target `speed` with max torque/force `power` (`0.0` turns the motor off).
fn World.motor(mut w: World, l: Link2, speed: f32, power: f32)

/// Current angle in radians (for `Pin`/`Hinge`) or translation (for `Slide`) of a joint.
fn World.bend(w: World, l: Link2) -> f32

/// Current constraint force magnitude pulling on a joint (useful for breakable joints).
fn World.strain(w: World, l: Link2) -> f32

/// Settings for a 2D platformer / character controller (`Mover2`).
struct Mover2Setup {
    /// Horizontal run speed in game units per second.
    speed: f32 = 280.0
    /// Ground horizontal acceleration.
    accel: f32 = 2400.0
    /// Air horizontal acceleration.
    air_accel: f32 = 1400.0
    /// Upward jump impulse speed (positive value, applied upward `-y`).
    jump_speed: f32 = 520.0
    /// Grace time after walking off a ledge during which jumping still works (seconds).
    coyote: f32 = 0.11
    /// Time before landing during which a jump press is remembered (seconds).
    jump_buffer: f32 = 0.12
    /// Multiplier applied to upward velocity when releasing jump early (`0.5` = variable jump height).
    jump_cut: f32 = 0.5
    /// Collision group of the character body (`0` to `31`).
    group: u32 = 0
    /// Collision mask for solid walls & ground.
    hits: u32 = 0xFFFFFFFF
    /// Optional collision mask for one-way platforms that can be dropped through (`0` = none).
    one_way: u32 = 0
}

/// An ergonomic 2D platformer character controller (coyote time, jump buffer, variable jump, ground/wall detection, moving platforms).
struct Mover2 {
    /// Underlying Box2D body.
    body: Body
    /// Half-width and half-height of the character collider.
    hw: f32
    hh: f32
    setup: Mover2Setup
    /// True when standing on solid ground.
    on_ground: bool
    /// `-1` when touching a left wall, `+1` when touching a right wall, `0` otherwise.
    on_wall: i32
    /// True when touching a ceiling.
    on_ceiling: bool
}

/// Create a 2D character controller (`Mover2`) at `(x, y)` with width `w` and height `h`.
fn World.add_mover(mut w: World, x: f32, y: f32, width: f32, height: f32, setup: Mover2Setup) -> Mover2

/// Step the 2D character controller: `move_x` in `-1..1`, `jump_down` while jump key/button is held, `drop_through` to drop through one-way platforms.
/// Returns `true` on the frame a jump starts.
fn Mover2.step(mut m: Mover2, mut w: World, dt: f32, move_x: f32, jump_down: bool, drop_through: bool) -> bool

/// Capture a full binary snapshot of the 2D physics world for rollback, checkpoints, and replays.
/// Call between `step` or `tick` calls.
fn World.snapshot(w: World) -> Vec<u8>

/// Restore the 2D physics world in place from a snapshot produced by `World.snapshot`.
/// Existing `Body` and `Joint` handles that existed at snapshot time stay valid.
fn World.restore(mut w: World, data: [u8]) -> bool

/// Deterministic 64-bit FNV-1a hash of all live 2D body transforms and velocities for replay divergence detection.
fn World.state_hash(w: World) -> u64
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
    /// The angle that it sees from the bottom to the top of the picture, in radians (used when `ortho == 0.0`).
    fov: f32 = 1.0
    /// Orthographic view height in world units. Leave at `0.0` for a perspective camera.
    ortho: f32 = 0.0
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
    /// How much it shines by itself: 1 needs no light. More than 1, up to 4, is a light with a halo when the scene has `effects`.
    glow: f32 = 0.0
    /// Light on its edges, to lift a figure from the background.
    rim: f32 = 0.0
    /// How much it throws the sun back, such as ice. It needs `fine`.
    gloss: f32 = 0.0
    /// Grains that sparkle in the sun, such as snow.
    glitter: f32 = 0.0
    /// How rough its surface is: 1 is chalk, 0.5 is painted wood, and 0.1 is wet or polished. Below 1, it throws back the sun, lamps and the sky.
    rough: f32 = 1.0
    /// How much of it is metal: 0 or 1, and a number between them for rust or dust.
    metal: f32 = 0.0
    /// An image with small bumps, as Blender and other programs make them: a normal map. Like the next two, it lies on the mesh as `image` does.
    bumps: Option<Image> = .None
    /// An image that says how rough (green) and how much metal (blue) each part is, times `rough` and `metal`.
    /// When `ao` is true, its red channel is ambient occlusion (glTF ORM packing).
    surface: Option<Image> = .None
    /// Use the red channel of `surface` as ambient occlusion (darkening ambient shade in crevices).
    ao: bool = false
    /// An image of what shines by itself: windows at night, lava.
    shine: Option<Image> = .None
    /// A thing with the cover `Clear` or `Add` fades when it is so near in front of another one: smoke has no hard edge at the ground then.
    /// b2d then draws the scene into a picture of its own first, as with `g.effects`.
    soft: f32 = 0.0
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

/// These boxes are solid, such as houses and hills: b2d does not draw what is completely behind them. Call it after `begin_3d` and before the first mesh.
/// Use some large boxes that lie inside of what you draw. The boxes themselves are not in the picture.
fn Game.blockers(mut g: Game, boxes: [Box3])

/// Draw a mesh at a place, as it looks since `make_mesh`.
fn Game.mesh(mut g: Game, m: Mesh, p: Place3)

/// Draw a mesh at a place with another look.
fn Game.mesh_as(mut g: Game, m: Mesh, p: Place3, look: Look)

/// Show the scene. After it, you draw in 2D again.
fn Game.end_3d(mut g: Game)
```

## 3D: lamps

```text
/// A lamp in the scene. Leave out what is fine as it is.
struct Lamp {
    at: V3
    color: Color = Color { r: 1.0, g: 0.8, b: 0.5, a: 1.0 }
    /// Its light ends this far away.
    reach: f32 = 10.0
    /// Where it shines. Without it, the lamp shines to all sides.
    way: Option<V3> = .None
    /// The angle from the middle of its light to the edge, in radians. Only for a lamp with a `way`.
    wide: f32 = 0.5
    /// It throws shadows. A lamp with a `way` needs one more view of the scene for that, and one without it needs six.
    shadow: bool = false
}

/// Add a lamp to this scene. There can be 128 of them. Call it before the first mesh.
/// Up to four simple lamps cost almost nothing. With more of them, or with a `way` or a `shadow`, b2d works out the light for each pixel.
fn Game.lamp(mut g: Game, l: Lamp)
```

## 3D: effects

```text
/// Effects for the picture of a scene. Leave out what is fine as it is.
/// The scene then has light that is brighter than white, so the sun on metal and a lamp with `glow: 3.0` stay bright.
struct Effects {
    /// The halo around what is brighter than white. 0 is none.
    halo: f32 = 0.35
    /// Dark corners: a soft shadow where two things meet. 0 is none, and 1 is strong.
    corners: f32 = 0.6
    /// How far such a shadow goes, in the world.
    corners_reach: f32 = 0.8
    /// Smooth the edges of things. The `samples` of the window do not work for a scene with effects.
    smooth: bool = true
    /// The tone: how bright, how much contrast, and how much colour. 1 changes nothing.
    bright: f32 = 1.0
    contrast: f32 = 1.0
    vivid: f32 = 1.0
    /// How dark the picture gets at its edges.
    frame: f32 = 0.0
    /// The size of the picture of the scene: 0.5 is half as wide and half as high as the window, and b2d makes it larger at the end. Menus and
    /// texts stay sharp. It is the quickest help for a slow graphics chip.
    size: f32 = 1.0
    /// Make small things clearer, from 0 to 1. It helps a scene with a small `size`.
    sharp: f32 = 0.0
    /// Screen-space reflections intensity for glossy 3D materials (`0.0` = off, `0.6` = reflective).
    ssr: f32 = 0.0
    /// Volumetric light shafts and atmospheric fog scattering strength (`0.0` = off).
    volumetric: f32 = 0.0
    /// Density of volumetric scattering (`0.0` to `2.0`).
    volumetric_density: f32 = 0.5
    /// Temporal anti-aliasing with neighborhood variance clamping (`true` enables history accumulation).
    taa: bool = false
    /// VR foveated peripheral shading falloff (`0.0` = off, up to `1.0` = aggressive peripheral reduction).
    foveation: f32 = 0.0
}

/// Use effects for this scene. Call it between `begin_3d` and `end_3d`.
/// b2d draws the scene into a picture of its own first. That costs memory, and time on a small graphics chip.
fn Game.effects(mut g: Game, e: Effects)
```

## 3D: water

```text
/// A lake, a river or a sea. Leave out what is fine as it is.
struct Water {
    /// The middle of its surface, and how large it is.
    at: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
    wide: f32 = 400.0
    long: f32 = 400.0
    /// The colour of what lies just below the surface, and of deep water.
    color: Color = Color { r: 0.55, g: 0.85, b: 0.85, a: 1.0 }
    deep: Color = Color { r: 0.02, g: 0.16, b: 0.24, a: 1.0 }
    /// How far you see into it.
    clear: f32 = 5.0
    /// How high its waves are: 0 is a mirror, and 1 is a storm. Then how long they are, and how quickly they move.
    waves: f32 = 0.25
    length: f32 = 6.0
    speed: f32 = 1.0
    /// How wide the foam is where the water meets something.
    foam: f32 = 0.35
}

/// Draw water. It shows the things of this scene that are below it, and reflects those above it. b2d then draws the scene into a picture of its own first.
fn Game.water(mut g: Game, w: Water)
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

/// Incrementally rebuild only the terrain pieces overlapping circle `(x, z, radius)` after editing `Heights` (e.g. craters or sculpting).
fn Ground.update_area(mut gr: Ground, mut g: Game, h: Heights, x: f32, z: f32, radius: f32)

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

## 3D: particles

```text
/// What particles in 3D are like. Leave out what is fine as it is. All sizes are in units of the world.
struct Spray3 {
    /// New particles in a second.
    rate: f32 = 50.0
    /// How long each lives, in seconds: a random time between the two.
    life: f32 = 1.0
    life_most: f32 = 1.5
    /// Where they go, how far to all sides of that, in radians, and how quickly. A `spread` of 3.2 is all directions.
    way: V3 = V3 { x: 0.0, y: 1.0, z: 0.0 }
    spread: f32 = 0.4
    speed: f32 = 1.0
    speed_most: f32 = 2.0
    /// New ones start in a box of this size around the place.
    room: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
    /// What pulls them, and how quickly the air slows them down. For things that fall, use `y: -9.8`. Smoke goes up.
    pull: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
    drag: f32 = 0.0
    /// The size at the start, in the middle of the life and at the end. A particle is up to `differ` larger or smaller than that.
    size: f32 = 0.2
    size_middle: f32 = 0.3
    size_end: f32 = 0.4
    differ: f32 = 0.3
    /// How quickly they turn, to both sides, in radians for a second.
    spin: f32 = 1.0
    color: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 1.0 }
    color_end: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 0.0 }
    /// They fall on ground at this height, and jump back with this part of their speed.
    floor: Option<f32> = .None
    bounce: f32 = 0.3
    /// The most particles at one time.
    most: u64 = 10000
}

/// A source of particles in the world. Change `at`, `speed` and `spray` at any time.
struct Particles3 {
    spray: Spray3
    at: V3
    /// How the source itself moves. New particles get this speed too.
    speed: V3
}

/// Make a source of particles at a place.
fn Particles3.new(s: Spray3, at: V3) -> Particles3

/// How many there are now.
fn Particles3.count(p: Particles3) -> u64

/// Add this many at once: an explosion.
fn Particles3.burst(mut p: Particles3, n: u64)

/// Let time pass: give it `g.dt()`.
fn Particles3.update(mut p: Particles3, dt: f32)

/// Draw particles as pictures that look at the camera. `look` says what each one looks like: smoke is `Clear`, and fire is `Add`.
/// Without an image, they are soft dots.
fn Game.particles_3d(mut g: Game, p: Particles3, look: Look)
```

## 3D: files

```text
/// Another colour for a material of a file, such as the jacket of one rider.
struct Dye {
    /// The name of the material, as Blender shows it.
    name: str
    color: Color
}

/// How to read a model file. Leave out what is fine as it is.
struct Reading {
    /// For all of the model. Its colour goes over the colours of the file. Images, holes, glow and both sides come from the file. With `fine`, bumps, metal and how rough it is do too.
    look: Look = Look {}
    /// Other colours for materials.
    dyes: Vec<Dye> = []
    /// Keep the parts of a file without clips, so that `Stance.turn` can move them, such as the wheels of a car. Without this, they become one part.
    parts: bool = false
    /// Read a file with bones or clips as one still thing at rest. It is then as quick as a stone, and `copies_of` works.
    still: bool = false
    /// The name of a scene in the file. Without it, b2d takes the one that the file starts with.
    scene: str = ""
}

/// Read all triangles of a model file as one shape, at rest. A game can add it to another shape, or let a ray hit it.
fn load_shape(path: str) -> Shape3 fails
```

## 3D: the order of triangles

```text
/// Join corners that are the same, drop triangles without a size, and put the triangles in the order that the graphics card likes.
/// Call it one time for a large shape that stays, before `make_mesh`. Models from files are tidy already.
fn Shape3.tidy(mut s: Shape3)

/// How many corners the graphics card works out for each triangle, when it keeps the last ones. 3 is the worst, and 0.5 the best.
fn Shape3.work(s: Shape3) -> f32
```

## 3D: models and figures

```text
/// A light imported from a glTF file (`KHR_lights_punctual`), in the model's local space.
struct ModelLight {
    name: str
    /// `0` = directional (sun), `1` = point lamp, `2` = spot lamp.
    kind: u32
    at: V3
    /// Direction the light shines (unit vector).
    way: V3
    color: Color
    /// Intensity from the file.
    power: f32
    /// Reach in metres.
    reach: f32
    /// Outer cone angle in radians for spot lights.
    wide: f32
}

/// Convert an imported glTF point or spot light into a `Lamp`, transformed by the model's placement `p`.
fn ModelLight.as_lamp(l: ModelLight, p: Place3) -> Lamp

/// Convert an imported glTF directional light into a `Sun`, transformed by the model's placement `p`.
fn ModelLight.as_sun(l: ModelLight, p: Place3) -> Sun

/// A camera imported from a glTF file, in the model's local space.
struct ModelCamera {
    name: str
    at: V3
    /// Look direction (unit vector).
    way: V3
    /// Up direction (unit vector).
    up: V3
    /// Vertical field of view in radians (for perspective cameras).
    fov: f32
    /// Orthographic view height in world units (`0.0` for perspective).
    ortho: f32
    near: f32
    far: f32
}

/// Convert an imported glTF camera into a `Camera3`, transformed by the model's placement `p`.
fn ModelCamera.as_camera(c: ModelCamera, p: Place3) -> Camera3

/// A model on the graphics card. `g.model` draws it at rest, and `g.figure` draws it in a stance.
struct Model { .. }

/// A movement of a model, such as a walk. It is small, so copy it freely.
struct Clip {
    /// How long it is, in seconds.
    length: f32
}

/// How a figure stands in one moment. Make it once for each figure with `stance`, and change it in each frame.
struct Stance { .. }

/// Load a `.glb` or `.gltf` file, for example from Blender. `look` is for all of it: its colour goes over the colours of the file.
/// Images, holes, glow and both sides come from the file. With `fine`, bumps, metal and how rough it is do too.
fn Game.load_model(mut g: Game, path: str, look: Look) -> Model fails

/// The same as `load_model`, with other colours for materials: `[b2d.Dye { name: "jacket", color: b2d.hex(0x2060E0) }]`.
fn Game.load_dyed(mut g: Game, path: str, look: Look, dyes: [Dye]) -> Model fails

/// Load a model file in the way that `Reading` tells: with parts that you can turn, as one still thing, or another scene of the file.
fn Game.read_model(mut g: Game, path: str, how: Reading) -> Model fails

/// Make a model from the bytes of a `.glb` file. The name is for the message when the file is broken.
fn Game.make_model(mut g: Game, name: str, move bytes: Vec<u8>, look: Look) -> Model fails

/// Give the memory of a model back, also that of its images. Do it between two scenes. Copies of the model draw nothing after that.
fn Game.free_model(mut g: Game, move m: Model)

/// The box around a model at rest, in the units of the file. With it, a game can bring files of any size to the size that it needs.
fn Model.bounds(m: Model) -> Box3

/// How many triangles a model has.
fn Model.triangles(m: Model) -> u32

/// Embedded lights (`KHR_lights_punctual`) imported from the glTF file.
fn Model.lights(m: Model) -> Vec<ModelLight>

/// Embedded cameras imported from the glTF file.
fn Model.cameras(m: Model) -> Vec<ModelCamera>

/// The clip with this name, as Blender shows it.
fn Model.clip(m: Model, name: str) -> Option<Clip>

/// The names of all clips.
fn Model.clips(m: Model) -> Vec<str>

/// The number of the bone or the part with this name.
fn Model.bone(m: Model, name: str) -> Option<u32>

/// The names of all bones and parts. Their places in the list are their numbers.
fn Model.bones(m: Model) -> Vec<str>

/// How many bones and parts the model has.
fn Model.bone_count(m: Model) -> u32

/// The parent bone index of `bone`, or `0xFFFFFFFF` if it is a root.
fn Model.bone_parent(m: Model, bone: u32) -> u32

/// The name of `bone`, or `""` if out of range.
fn Model.bone_name(m: Model, bone: u32) -> str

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

/// Take the clips of another model with the same skeleton, such as a file that has only clips. Bones find each other by their names.
/// The result is how many clips came.
fn Model.learn(mut m: Model, other: Model) -> u32

/// The names of all shape keys.
fn Model.shapes(m: Model) -> Vec<str>

/// The number of the shape key with this name.
fn Model.shape(m: Model, name: str) -> Option<u32>

/// How far a shape key goes: 0 is not at all, and 1 is all of it. Parts with a key of the same name, such as the teeth, go with it.
fn Stance.shape(mut s: Stance, m: Model, shape: u32, k: f32)

/// Bring the shape keys of a stance to the graphics card. Call it after `play` and `shape`, and before `figure`. Without this call, a face stays as it is in the file.
/// The processor works out each corner of the parts with keys, so do it for figures that are near.
fn Game.bring_shapes(mut g: Game, m: Model, mut s: Stance)

/// Give back what `bring_shapes` made for a stance.
fn Game.free_shapes(mut g: Game, mut s: Stance)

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

/// World-in-model orientation of `bone` (combining its local turn with all parent bones).
fn Stance.bone_turn(s: Stance, m: Model, bone: u32) -> Turn

/// Look-at / aim IK: smoothly rotate `bone` so its local `forward` direction points at `target` in model space (`weight` in `0..1`).
fn Stance.aim_bone(mut s: Stance, m: Model, bone: u32, target: V3, forward: V3, weight: f32)

/// Extract root-motion translation and rotation delta for `bone` in `clip` between `from_time` and `to_time` (handles looping clips).
fn Model.root_delta(m: Model, c: Clip, bone: u32, from_time: f32, to_time: f32) -> (V3, Turn)

/// 2D locomotion blend space: smoothly blend multiple `(clip, sample_x, sample_y)` poses around `(x, y)` using inverse-distance weights.
fn Stance.blend_2d(mut s: Stance, m: Model, samples: [(Clip, f32, f32)], x: f32, y: f32, time: f32, weight: f32)

/// Bring the end of a leg or an arm to a point in the space of the model, such as a hand to a board. `bone` is the foot or the hand.
/// The two bones above it turn for that, and the knee or the elbow goes to the side of `knee`.
fn Stance.reach(mut s: Stance, m: Model, bone: u32, to: V3, knee: V3)

/// Where something goes that a figure at `p` holds with a bone, such as a board at a foot. When the model is at rest, the thing looks in the same direction as the model.
fn Stance.hold(s: Stance, m: Model, bone: u32, p: Place3) -> Place3

/// Where something goes that lies in a bone and turns as the bone does, such as a weapon in a hand or a hat on a head.
/// Its middle comes to the bone, and its x, y and z go along those of the bone.
fn Stance.grip(s: Stance, m: Model, bone: u32, p: Place3) -> Place3

/// Draw a model as it is in the file.
fn Game.model(mut g: Game, m: Model, p: Place3)

/// Draw a model in a stance.
fn Game.figure(mut g: Game, m: Model, s: Stance, p: Place3)

/// Get many copies of a model ready that do not move, such as houses or trees. A part with a skeleton is not one of them: read such a file with `still`.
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
    /// Shadows with less detail go on to this distance from the camera: b2d makes one or two larger maps for them. 0 is only the part above.
    far: f32 = 0.0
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
/// A 6-face cubemap texture for a 3D skybox and PBR environment reflections. It is small, so copy it freely.
struct Skybox { .. }

/// Make a cubemap skybox from 6 square RGBA images in order: +X (right), -X (left), +Y (top), -Y (bottom), +Z (front), -Z (back).
fn Game.make_skybox(mut g: Game, faces: [Pixels; 6]) -> Skybox

/// Load a cubemap skybox from 6 image files (+X, -X, +Y, -Y, +Z, -Z).
fn Game.load_skybox(mut g: Game, paths: [str; 6]) -> Skybox fails

/// Convert a 360-degree equirectangular panorama image into a cubemap skybox of face resolution `size`.
fn Game.make_equirect_skybox(mut g: Game, p: Pixels, size: u32) -> Skybox

/// Load a 360-degree equirectangular panorama image file into a cubemap skybox of face resolution `size`.
fn Game.load_equirect_skybox(mut g: Game, path: str, size: u32) -> Skybox fails

/// Give the graphics memory of a skybox back.
fn Game.free_skybox(mut g: Game, box: Skybox)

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
    /// Optional cubemap skybox for the sky background and PBR environment reflections.
    box: Option<Skybox> = .None
    /// Brightness multiplier for `box` (sky background and IBL reflections).
    strength: f32 = 1.0
}

/// Draw a sky. It is behind everything in the scene, and it costs only the pixels that nothing else covers.
fn Game.sky(mut g: Game, s: Sky)

/// A 3D projected decal (bullet hole, scorch mark, puddle, road paint) projected along its local Y axis onto any geometry inside its oriented box.
struct Decal3 {
    /// Center of the decal projection box in world space.
    at: V3
    /// Orientation of the decal box. The decal projects along local Y (`turn.apply(UP)`).
    turn: Turn = Turn {}
    /// Full width (X), projection depth (Y), and length (Z) of the decal box in world units.
    size: V3 = V3 { x: 1.0, y: 1.0, z: 1.0 }
    /// The image to project onto surfaces inside the box.
    image: Image
    /// Tint colour and alpha of the decal.
    color: Color = Color { r: 1.0, g: 1.0, b: 1.0, a: 1.0 }
    /// Soft fade fraction near the top and bottom of the projection box (0.01 to 0.5).
    fade: f32 = 0.2
}

/// Draw a 3D projected box decal over scene geometry. Uses the scene depth buffer automatically.
fn Game.decal(mut g: Game, d: Decal3)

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

/// Give the memory of a 3D shader and its compiled programs back. Do not draw meshes that use it after that.
fn Game.free_shader_3d(mut g: Game, s: Shader3)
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

/// Give the graphics memory of a trail back.
fn Game.free_trail(mut g: Game, move t: Trail)

/// Draw a trail.
fn Game.trail(mut g: Game, mut t: Trail)
```

## 3D: physics

```text
/// A body in a world with 3D physics. It is small, so copy it freely. After `remove` it is nothing, and no longer moves.
struct Body3 { .. }

/// What a body in 3D is made of. Leave out what is fine as it is.
struct Solid3 {
    motion: Motion = Motion.Free
    turn: Turn = Turn { x: 0.0, y: 0.0, z: 0.0, w: 1.0 }
    /// How heavy it is for its size, in kilograms for each cubic metre. Wood has 500, water 1000, iron 7800.
    density: f32 = 500.0
    /// Its mass in kilograms, when the size must not decide it. 0 takes the density.
    mass: f32 = 0.0
    /// How well it holds on to others: ice has 0.03, wood 0.6, rubber 1.
    friction: f32 = 0.6
    /// How much it bounces: 0 is not at all, 1 is for ever.
    bounce: f32 = 0.0
    /// How quickly something round stops rolling, 0 to 1.
    roll: f32 = 0.02
    /// How quickly it loses speed, and how quickly it stops turning.
    drag: f32 = 0.0
    spin_drag: f32 = 0.05
    /// How much gravity it feels.
    gravity: f32 = 1.0
    /// It never turns.
    upright: bool = false
    /// It does not stop others, but you hear who touches it: coins, doors and fields that hurt.
    sensor: bool = false
    /// It is quick, and must not pass through other bodies that move. Nothing passes through ground and walls, also without this.
    bullet: bool = false
    /// Its group, 0 to 31, and a bit for each group that it hits. Two bodies hit each other when both want to.
    group: u32 = 0
    hits: u32 = 0xFFFFFFFF
    /// Its surface moves with this speed and takes along what lies on it, as a belt does.
    belt: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
}

/// A simple form. The middle of it is the place of the body.
enum Form3 {
    /// A box with a width, a height and a depth.
    Box { size: V3 }
    Ball { r: f32 }
    /// A stick with round ends that stands. The height is all of it, with the ends.
    Capsule { r: f32, height: f32 }
    /// A round thing that stands, with a radius below and above. With 0 above it is a cone. It has 16 sides.
    Cylinder { bottom: f32, top: f32, height: f32 }
}

/// One part of a body that has many: a form, and where it is in the body.
struct Part3 {
    form: Form3
    at: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
    turn: Turn = Turn { x: 0.0, y: 0.0, z: 0.0, w: 1.0 }
}

/// Two bodies that began to touch.
struct Touch3 {
    a: Body3
    b: Body3
    /// Where, and the direction from `a` to `b`.
    at: V3
    normal: V3
    /// How quickly they came together, in metres a second.
    speed: f32
}

/// What a ray or a form on its way meets first.
struct Seen3 {
    body: Body3
    /// Which triangle it is, on ground and meshes.
    part: u32
    /// The place, and the direction away from the surface.
    at: V3
    normal: V3
    /// How far it is from the start. A form has gone this far when it stops.
    far: f32
}

/// Whether a line of `rays` meets nothing.
fn Seen3.none(s: Seen3) -> bool

/// A line from a point to a point, for `rays`.
struct Line3 { from: V3, to: V3 }

/// Who counts for a ray, a sweep or a look around. Leave out what is fine as it is.
struct Seek3 {
    /// A bit for each group that counts.
    hits: u32 = 0xFFFFFFFF
    /// This one does not count: whoever shoots does not hit themselves.
    skip: Body3 = Body3 { at: 0xFFFFFFFF, serial: 0 }
    /// Whether sensors count.
    sensors: bool = false
}

linear struct World3 { .. }

/// No body at all, for a place in your game that has none yet.
const NOBODY3: Body3 = Body3 { at: 0xFFFFFFFF, serial: 0 }

/// Make a world with this gravity. On the earth it is `b2d.v3(0.0, -9.81, 0.0)`; many games feel better with more.
fn World3.open(gravity: V3) -> World3

/// The same for worlds with much in them: several cores work on it. The result is the same with each number of cores.
fn World3.open_wide(gravity: V3, cores: i32) -> World3

/// Give the world and its bodies back.
fn World3.close(move w: World3)

/// Change the gravity of the world. It does not wake bodies that sleep.
fn World3.set_gravity(mut w: World3, gravity: V3)

/// Add a body with a form, and with its middle at a point.
fn World3.add(mut w: World3, at: V3, form: Form3, s: Solid3) -> Body3

/// Add a box. `size` is its width, height and depth.
fn World3.add_box(mut w: World3, at: V3, size: V3, s: Solid3) -> Body3

/// Add a ball.
fn World3.add_ball(mut w: World3, at: V3, r: f32, s: Solid3) -> Body3

/// Add a stick with round ends that stands. The height is all of it.
fn World3.add_capsule(mut w: World3, at: V3, r: f32, height: f32, s: Solid3) -> Body3

/// Add a round thing that stands, such as a barrel.
fn World3.add_cylinder(mut w: World3, at: V3, r: f32, height: f32, s: Solid3) -> Body3

/// Add one body from many parts. Its place is the point (0, 0, 0) of the parts.
fn World3.add_parts(mut w: World3, at: V3, parts: [Part3], s: Solid3) -> Body3

/// Add a form without dents around these points: a skin that is pulled tight. It keeps 48 corners at most.
/// Points that lie on one line or in one plane give no body: `has` says no.
fn World3.add_hull(mut w: World3, at: V3, points: [V3], s: Solid3) -> Body3

/// Add the triangles of a shape, as they are, at a place: buildings, rocks and rooms. Only their front holds things.
/// The body stays where it is, or it is `.Driven`. It cannot be `.Free`: take `add_hull` or `add_parts` for that.
fn World3.add_mesh(mut w: World3, p: Place3, shape: Shape3, s: Solid3) -> Body3

/// Add ground. It holds things exactly where `make_ground` shows it, with its holes.
fn World3.add_ground(mut w: World3, h: Heights, s: Solid3) -> Body3

/// The ground has new heights: `n` by `m` points from the point (i, j). What lies there falls, or goes up with it.
fn World3.change_ground(mut w: World3, ground: Body3, h: Heights, i: i32, j: i32, n: i32, m: i32)

/// The points of a shape, for `add_hull`.
fn Shape3.corners(s: Shape3) -> Vec<V3>

/// Add a world of blocks: cubes with sides of `size` metres that a player can dig and build. It is empty at first.
/// The block (0, 0, 0) has its lowest corner at `at`. It keeps the blocks in pieces of 16 by 16 by 16.
fn World3.add_blocks(mut w: World3, at: V3, size: f32, s: Solid3) -> Body3

/// Set one block or take it away. What stood on it falls. It says whether something changed.
fn World3.set_block(mut w: World3, blocks: Body3, x: i32, y: i32, z: i32, on: bool) -> bool

/// Whether there is a block.
fn World3.has_block(w: World3, blocks: Body3, x: i32, y: i32, z: i32) -> bool

/// Set a whole piece at once. The piece (px, py, pz) begins at the block (px * 16, py * 16, pz * 16). `cells` has 4096 bytes: the block
/// (x, y, z) of the piece is number `(y * 16 + z) * 16 + x`, and everything but 0 is a block.
fn World3.set_piece(mut w: World3, blocks: Body3, px: i32, py: i32, pz: i32, cells: [u8]) -> bool

/// In which cell of the blocks a point lies.
fn World3.cell(w: World3, blocks: Body3, point: V3) -> (i32, i32, i32)

/// The block that a ray met: the one to dig away.
fn World3.block_of(w: World3, s: Seen3) -> (i32, i32, i32)

/// The free cell in front of the block that a ray met: the one to build in.
fn World3.block_before(w: World3, s: Seen3) -> (i32, i32, i32)

/// Whether a body is still in the world.
fn World3.has(w: World3, b: Body3) -> bool

/// Take a body out of the world, with everything that holds it.
fn World3.remove(mut w: World3, b: Body3)

/// Let time pass: give it `game.dt()`. The world goes on in steps of 1/60 second. Then ask what happened with `touches`.
fn World3.step(mut w: World3, dt: f32)

/// Go on by exactly one step of 1/60 second, for a server, a replay or a test. `place` then gives the place after this step.
fn World3.tick(mut w: World3)

/// Who began to touch whom in the last `step`. You can change the world in a loop over it.
fn World3.touches(w: World3) -> Vec<Touch3>

/// Who no longer touches whom since the last `step`: two bodies in turn. A body that you remove is not here.
fn World3.parted(w: World3) -> Vec<Body3>

/// All bodies that a body touches now. For a sensor they are all that are in it.
fn World3.touching(w: World3, b: Body3) -> Vec<Body3>

/// Interpolation fraction in `0.0..1.0` between the previous and current 3D physics step.
fn World3.alpha(w: World3) -> f32

/// Set the render interpolation fraction directly when driving 3D physics with `World3.tick` and `FixedClock`.
fn World3.set_alpha(mut w: World3, alpha: f32)

/// Where to draw a body, which is between two steps. Give it to `g.mesh`.
fn World3.place(w: World3, b: Body3) -> Place3

/// The places of many bodies at once: `to[i]` gets the place of `bodies[i]`, and keeps its size, its stretch and its colour.
/// A body that is gone leaves its place as it was. Then draw all of them with `g.meshes`.
fn World3.places(w: World3, bodies: [Body3], mut to: [Place3])

/// Where a body is, between two steps. For a walker it is the point between the feet.
fn World3.at(w: World3, b: Body3) -> V3

/// How a body is turned.
fn World3.turn(w: World3, b: Body3) -> Turn

/// Put a body somewhere else at once.
fn World3.move_to(mut w: World3, b: Body3, at: V3, turn: Turn)

/// Send a `.Driven` body to a place, where it arrives after so many seconds. It takes along what stands on it: lifts and doors.
fn World3.glide_to(mut w: World3, b: Body3, at: V3, turn: Turn, seconds: f32)

/// The speed of a body in metres a second.
fn World3.speed(w: World3, b: Body3) -> V3

/// Set the speed of a body.
fn World3.set_speed(mut w: World3, b: Body3, v: V3)

/// How a body turns: around this direction, and its length is how quickly, in radians a second.
fn World3.spin(w: World3, b: Body3) -> V3

/// Set how a body turns.
fn World3.set_spin(mut w: World3, b: Body3, spin: V3)

/// Hit a body: its speed changes at once by this much. Heavy and light bodies change the same.
fn World3.kick(mut w: World3, b: Body3, v: V3)

/// The same at a point of the body, so that it also turns: what a bullet does.
fn World3.kick_at(mut w: World3, b: Body3, point: V3, v: V3)

/// Push a body for the next step: call it before each step, as wind and rockets do. It is measured as gravity is,
/// so `0, 9.81, 0` lifts what a gravity of `0, -9.81, 0` pulls.
fn World3.push(mut w: World3, b: Body3, a: V3)

/// Twist a body for the next step, around this direction.
fn World3.twist(mut w: World3, b: Body3, torque: V3)

/// The mass of a body in kilograms. Ground has none.
fn World3.mass(w: World3, b: Body3) -> f32

/// Whether a body lies still and costs no time. It wakes when something touches it.
fn World3.sleeps(w: World3, b: Body3) -> bool

/// Wake a body.
fn World3.wake(mut w: World3, b: Body3)

/// How many bodies are awake.
fn World3.awake(w: World3) -> u32

/// Give a body another group, and other groups that it hits.
fn World3.set_group(mut w: World3, b: Body3, group: u32, hits: u32)

/// What a line from one point to another meets first.
fn World3.ray(w: World3, from: V3, to: V3, s: Seek3) -> Option<Seen3>

/// Many rays at once, on all cores of the world: `to[i]` is what `lines[i]` meets first. `none` says that it meets nothing.
fn World3.rays(w: World3, lines: [Line3], s: Seek3, mut to: [Seen3])

/// What a form meets first on its way from one point to another. A camera and a grenade are balls, and somebody who walks is a capsule.
fn World3.sweep(w: World3, form: Form3, from: V3, to: V3, s: Seek3) -> Option<Seen3>

/// All bodies that touch a ball.
fn World3.near(w: World3, at: V3, r: f32, s: Seek3) -> Vec<Body3>

/// All bodies that touch a form at a place. A cylinder counts as the box around it here.
fn World3.inside(w: World3, at: V3, form: Form3, s: Seek3) -> Vec<Body3>

/// The body at a point.
fn World3.find(w: World3, at: V3) -> Option<Body3>

/// An explosion: everything in a ball flies away from its middle. `speed` is what something of 50 kilograms gets in the middle;
/// heavy things get less. Walls do not stop it: ask with `near` and `ray` when they must.
fn World3.blast(mut w: World3, at: V3, r: f32, speed: f32, s: Seek3)

/// How two bodies hold on to each other. Points and directions are those of the world at the moment of `join`.
enum Hold3 {
    /// They become one.
    Weld { at: V3 }
    /// They turn around a point: a shoulder. `axis` is the way of the arm. It leaves this way by up to `cone` radians, and turns
    /// around itself by up to `twist` radians. Negative numbers have no limit. `stiff` is how hard it is to move, in newton metres.
    Ball { at: V3, axis: V3, cone: f32, twist: f32, stiff: f32 }
    /// They turn around a line, from `low` to `high` radians: a door or a knee. With `low` = `high` there is no limit.
    Hinge { at: V3, axis: V3, low: f32, high: f32, stiff: f32 }
    /// They slide along a line, from `low` to `high` metres.
    Slide { at: V3, axis: V3, low: f32, high: f32, stiff: f32 }
    /// Their middles never get further apart than now.
    Rope
    /// Their middles keep the distance of now.
    Rod
    /// The same, but it gives: swings in a second.
    Spring { hertz: f32 }
}

/// A joint between two bodies. It is small, so copy it freely.
struct Link3 { .. }

/// No joint at all, for a place in your game that has none yet.
const NO_LINK3: Link3 = Link3 { id: 0 }

/// Join two bodies. The joint goes when one of them is removed. Joined bodies pass through each other,
/// but not on ropes, rods and springs.
fn World3.join(mut w: World3, a: Body3, b: Body3, how: Hold3) -> Link3

/// Whether a joint is still there.
fn World3.joined(w: World3, l: Link3) -> bool

/// Break a joint.
fn World3.unjoin(mut w: World3, l: Link3)

/// Give a hinge or a slide a motor: how quickly it goes, in radians or metres a second, and how strong it is, in newton metres
/// or newton. With the speed 0 it is a brake, and with the strength 0 there is no motor.
fn World3.motor(mut w: World3, l: Link3, speed: f32, strength: f32)

/// How far a hinge is turned, in radians, or how far a slide is out, in metres.
fn World3.bend(w: World3, l: Link3) -> f32

/// How hard a joint is pulled now, in newton. Break it with `unjoin` when that is too much.
fn World3.strain(w: World3, l: Link3) -> f32

/// Capture a binary snapshot of all 3D physics body transforms, velocities, and sleep states.
fn World3.snapshot(w: World3) -> Vec<u8>

/// Restore 3D physics body transforms and velocities from a snapshot produced by `World3.snapshot`.
fn World3.restore(mut w: World3, data: [u8]) -> bool

/// Deterministic 64-bit FNV-1a hash of all live 3D body transforms and velocities for replay verification.
fn World3.state_hash(w: World3) -> u64
```

## 3D: walkers

```text
/// Somebody who walks. Leave out what is fine as it is: this is a grown person.
struct Walker {
    radius: f32 = 0.35
    height: f32 = 1.8
    /// The highest step that it takes without a jump.
    step: f32 = 0.45
    /// The steepest slope on which it stands, in radians. On a steeper one it slides down.
    slope: f32 = 0.87
    /// In kilograms. It decides who moves when the walker and a body meet.
    mass: f32 = 80.0
    /// How quickly it gets the speed that it wants on the ground, and in the air, in metres a second for each second.
    grip: f32 = 60.0
    air: f32 = 12.0
    /// How hard it pushes things out of its way, in newton.
    strength: f32 = 600.0
    /// How much gravity it feels.
    gravity: f32 = 1.0
    /// Its group, 0 to 31, and a bit for each group that stops it.
    group: u32 = 0
    hits: u32 = 0xFFFFFFFF
}

/// All that a walker needs to go on from a moment, for a game that goes back in time: see `walker_state`.
struct WalkerState { .. }

/// Add a walker with its feet at a point. It is a body, so `place`, `speed`, `kick`, `move_to`, `remove` and rays work with it.
/// Its place is the point between its feet.
fn World3.add_walker(mut w: World3, at: V3, how: Walker) -> Body3

/// The speed that a walker wants, until you give another one. On the ground, y does not count.
fn World3.walk(mut w: World3, b: Body3, speed: V3)

/// Jump so high, in metres. It works on the ground, and up to 0.1 second after its end. It says whether the walker jumps.
fn World3.jump(mut w: World3, b: Body3, height: f32) -> bool

/// Whether a walker stands on something.
fn World3.stands(w: World3, b: Body3) -> bool

/// What a walker stands on: the body, the point and the direction away from the ground.
fn World3.floor(w: World3, b: Body3) -> Option<Seen3>

/// Let a walker fly or swim: then it feels no gravity, and the speed of `walk` goes up and down too. `grip` is how quickly it gets it.
fn World3.fly(mut w: World3, b: Body3, on: bool)

/// Turn a walker. It has no effect on where it goes. A floor that turns takes it along.
fn World3.face(mut w: World3, b: Body3, turn: Turn)

/// Give a walker another height, such as when it ducks. When there is no room above it, it stays as it is, and the answer is no.
fn World3.resize(mut w: World3, b: Body3, height: f32) -> bool

/// Where a walker is and how it moves, to go back to this moment later. A game over a network does it for its own player.
fn World3.walker_state(w: World3, b: Body3) -> Option<WalkerState>

/// Bring a walker back to a moment.
fn World3.set_walker_state(mut w: World3, b: Body3, s: WalkerState)

/// One step of 1/60 second for this walker alone, while the rest of the world stands still.
fn World3.tick_walker(mut w: World3, b: Body3)
```

## 3D: cars

```text
/// A wheel of a car. The front of a car is where z goes. Leave out what is fine as it is.
struct Wheel3 {
    /// Where the middle of the wheel is when its spring is in all the way, seen from the body.
    at: V3
    radius: f32 = 0.35
    /// How far the spring lets the wheel go down from there.
    travel: f32 = 0.3
    /// How stiff the spring is, in swings a second, and how quickly it comes to rest: 1 does not swing at all.
    hertz: f32 = 2.0
    damping: f32 = 0.6
    /// How well the tyre holds on to the ground, and how much of that it has to the side. With little of it the car drifts.
    grip: f32 = 1.4
    side: f32 = 1.0
    /// How far it steers to the side, in radians. A negative number steers the other way, for wheels at the back.
    steer: f32 = 0.0
    /// How hard the motor drives this wheel, in metres a second for each second of the whole car, and the speed where it ends.
    motor: f32 = 0.0
    fast: f32 = 40.0
    /// How hard the brake and the hand brake stop this wheel, measured as the motor is.
    brake: f32 = 3.0
    hand: f32 = 0.0
}

/// What the driver does. Leave out what is not pressed.
struct Drive {
    /// 1 is all the gas, and -1 goes back.
    gas: f32 = 0.0
    /// 1 steers to the left, and -1 to the right.
    steer: f32 = 0.0
    /// 0 to 1.
    brake: f32 = 0.0
    hand: f32 = 0.0
}

/// Put a wheel on a `.Free` body, which becomes a car. It can have 16. The answer is the number of the wheel, or -1.
fn World3.add_wheel(mut w: World3, car: Body3, wheel: Wheel3) -> i32

/// What the driver of a car does, until you give something else.
fn World3.drive(mut w: World3, car: Body3, d: Drive)

/// Where to draw a wheel, with its spring, its steering and its rolling. The axle of the wheel goes along x.
fn World3.wheel(w: World3, car: Body3, wheel: i32) -> Place3

/// What a wheel stands on, or nothing when it is in the air.
fn World3.wheel_floor(w: World3, car: Body3, wheel: i32) -> Option<Body3>

/// How quickly a car goes ahead, in metres a second. It is negative when it goes back.
fn World3.pace(w: World3, car: Body3) -> f32
```

## 3D: ragdolls

```text
/// Settings for creating a `Ragdoll` from a skeletal `Model`.
struct RagdollSetup {
    /// Capsule radius around each bone segment (in metres).
    radius: f32 = 0.08
    /// Cone swing limit at each joint in radians.
    cone: f32 = 0.95
    /// Twist limit at each joint in radians.
    twist: f32 = 0.5
    /// Joint damping/stiffness in newton metres.
    stiff: f32 = 0.4
    /// Friction of ragdoll limbs against the ground.
    friction: f32 = 0.65
    /// Physics collision group (`0` to `31`).
    group: u32 = 0
    /// Which collision groups ragdoll limbs collide with.
    hits: u32 = 0xFFFFFFFF
}

/// A live physics ragdoll built from a `Model`'s skeleton inside a `World3`.
struct Ragdoll { .. }

/// Spawn a physics ragdoll matching `m`'s current `stance` at world `place`.
fn Ragdoll.from_model(mut w: World3, m: Model, s: Stance, place: Place3, setup: RagdollSetup) -> Ragdoll

/// Apply an impulse `v` (m/s) to all limbs of the ragdoll (e.g. knockback from a shot or blast).
fn Ragdoll.kick(r: Ragdoll, mut w: World3, v: V3)

/// Current world position of the ragdoll's root limb (use as the `Place3.at` when drawing the figure).
fn Ragdoll.root_at(r: Ragdoll, w: World3) -> V3

/// Blend live physics poses from `w` into `s` (`weight` in `0.0..1.0`: `1.0` = full ragdoll, `0.3` = hit reaction).
fn Ragdoll.apply(r: Ragdoll, w: World3, m: Model, place: Place3, mut s: Stance, weight: f32)

/// Remove all ragdoll rigid bodies (and their joints) from `w`.
fn Ragdoll.free(mut r: Ragdoll, mut w: World3)
```

## 3D: lightmaps, probes, LOD, Draco, streaming and terrain

```text
/// Baked 2D UV lightmap holding linear HDR RGB radiance per texel.
struct Lightmap {
    w: u32
    h: u32
    rgb: Vec<f32>
}

/// Create a blank `Lightmap` of size `w` by `h`.
fn Lightmap.new(w: u32, h: u32) -> Lightmap

/// Bake direct sunlight, point lamps, grid-accelerated shadows, hemisphere sky GI, and multi-bounce diffuse radiosity onto `s` vertex colors and rasterize into UV `Lightmap`.
fn bake_lightmap(mut s: Shape3, w: u32, h: u32, sun: Sun, lamps: [Lamp], bounces: u32) -> Lightmap

/// Convert a `Lightmap` into an RGBA8 GPU `Image`.
fn Lightmap.to_image(lm: Lightmap, mut g: Game) -> Image

/// 3D irradiance probe volume for baked global illumination on dynamic objects.
struct LightProbeGrid {
    bounds: Box3
    nx: u32
    ny: u32
    nz: u32
    probes: Vec<Color>
}

/// Create a 3D `LightProbeGrid` over `bounds` with resolution `(nx, ny, nz)` baked from `sun` and `lamps`.
fn LightProbeGrid.bake(bounds: Box3, nx: u32, ny: u32, nz: u32, sun: Sun, lamps: [Lamp]) -> LightProbeGrid

/// Trilinearly sample baked irradiance from `grid` at world position `pos`.
fn LightProbeGrid.sample(grid: LightProbeGrid, pos: V3) -> Color

/// A localized cubemap reflection probe with influence volume and priority.
struct ReflectionProbe {
    at: V3
    bounds: Box3
    priority: i32
    strength: f32
    box: Skybox
}

/// Collection of 3D reflection probes that selects the best probe for any camera or object position.
struct ProbeVolume {
    probes: Vec<ReflectionProbe>
}

/// Create an empty `ProbeVolume`.
fn ProbeVolume.new() -> ProbeVolume

/// Add a `ReflectionProbe` to the volume.
fn ProbeVolume.add(mut pv: ProbeVolume, probe: ReflectionProbe)

/// Select the highest-priority reflection probe whose influence box contains `pos`, or the nearest probe if outside all boxes.
fn ProbeVolume.select(pv: ProbeVolume, pos: V3) -> Option<ReflectionProbe>

/// Generate a procedural 6-face reflection probe cubemap from sky, horizon, and ground colours.
fn Game.bake_reflection_probe(mut g: Game, at: V3, bounds: Box3, size: u32, top: Color, horizon: Color, ground: Color) -> ReflectionProbe

/// Simplify a `Shape3` to approximately `target_ratio` (`0.05..1.0`) of its vertices using spatial vertex clustering.
fn Shape3.simplify(s: Shape3, target_ratio: f32) -> Shape3

/// Multi-level LOD mesh chain built automatically from one base `Shape3`.
struct LodChain {
    meshes: Vec<Mesh>
    /// Switch distance in world units for each LOD level (`distances[0] == 0.0`).
    distances: Vec<f32>
}

/// Build an automatic LOD chain from `base` using ratios `[1.0, 0.5, 0.25]` at `switch_distances`.
fn Game.make_lod_chain(mut g: Game, base: Shape3, look: Look, ratios: [f32], switch_distances: [f32]) -> LodChain

/// Select the appropriate LOD `Mesh` for camera-to-object distance `dist`.
fn LodChain.pick(c: LodChain, dist: f32) -> Option<Mesh>

/// Draw the distance-selected LOD mesh of `chain` at `place`.
fn Game.mesh_lod(mut g: Game, chain: LodChain, place: Place3)

/// Free all GPU meshes in a `LodChain`.
fn Game.free_lod_chain(mut g: Game, move chain: LodChain)

/// Decoded mesh geometry extracted from a Draco bitstream (`"DRACO"` header).
struct DracoMesh {
    positions: Vec<V3>
    normals: Vec<V3>
    uvs: Vec<(f32, f32)>
    indices: Vec<u32>
}

/// Encode a `Shape3` into a compact Draco-compatible sequential mesh bitstream (`"DRACO"` magic, version 2.2) with delta-encoded indices and quantized attributes.
fn encode_draco_mesh(s: Shape3, quant_bits: u8) -> Vec<u8>

/// Decode a Draco mesh bitstream (`"DRACO"` header) into positions, normals, UVs, and triangle indices.
fn decode_draco_mesh(bytes: [u8]) -> Option<DracoMesh>

/// Convert a decoded `DracoMesh` into a b2d `Shape3`.
fn DracoMesh.to_shape(dm: DracoMesh) -> Shape3

/// Integer 3D grid coordinate identifying one streamable world region.
struct RegionCoord {
    x: i32
    y: i32
    z: i32
}

/// Delta returned by `WorldStreamer.update` listing regions to load (nearest first) and unload.
struct StreamDiff {
    to_load: Vec<RegionCoord>
    to_unload: Vec<RegionCoord>
}

/// Grid-based 3D world region streamer with O(1) steady-state check and load/unload hysteresis around the player.
struct WorldStreamer {
    cell_size: f32
    load_radius: i32
    unload_radius: i32
    vertical: bool
    loaded: Vec<RegionCoord>
}

/// Create a `WorldStreamer` with `cell_size` world units per region, `load_radius`, and `unload_radius`.
fn WorldStreamer.new(cell_size: f32, load_radius: i32, unload_radius: i32, vertical: bool) -> WorldStreamer

/// Convert world position `p` into its containing `RegionCoord`.
fn WorldStreamer.coord_of(ws: WorldStreamer, p: V3) -> RegionCoord

/// Update active regions for `player_pos`, returning newly needed regions (nearest first) and regions to unload.
fn WorldStreamer.update(mut ws: WorldStreamer, player_pos: V3) -> StreamDiff

/// 64-bit floating origin manager that keeps 32-bit local render/physics coordinates near zero in large worlds.
struct FloatingOrigin {
    /// Accumulated double-precision world origin offset.
    ox: f64
    oy: f64
    oz: f64
    /// Distance threshold from local `(0, 0, 0)` that triggers an origin recenter.
    threshold: f32
    /// Number of origin shifts performed so far.
    shifts: u64
}

/// Create a `FloatingOrigin` that recenters whenever the player moves further than `threshold` units from origin.
fn FloatingOrigin.new(threshold: f32) -> FloatingOrigin

/// Check `local_player` distance from origin. When exceeding `threshold`, updates the 64-bit origin and returns the shift vector to add to all local scene/physics positions.
fn FloatingOrigin.check_shift(mut fo: FloatingOrigin, local_player: V3) -> Option<V3>

/// Convert local 32-bit coordinate `p` to 64-bit global world coordinates `(wx, wy, wz)`.
fn FloatingOrigin.to_world(fo: FloatingOrigin, p: V3) -> (f64, f64, f64)

/// Convert 64-bit global world coordinates `(wx, wy, wz)` to local 32-bit render coordinates.
fn FloatingOrigin.to_local(fo: FloatingOrigin, wx: f64, wy: f64, wz: f64) -> V3

/// Rules governing procedural vegetation scatter over `Heights` terrain.
struct FoliageRule {
    /// Minimum spacing between instances in world units.
    spacing: f32 = 3.0
    /// Minimum and maximum allowed terrain elevation.
    min_height: f32 = -1000.0
    max_height: f32 = 1000.0
    /// Maximum surface slope (`1.0 - normal.y`, so `0.0` = flat, `0.3` = ~45 deg).
    max_slope: f32 = 0.25
    /// Minimum and maximum uniform instance scale.
    min_scale: f32 = 0.8
    max_scale: f32 = 1.3
    /// Placement probability in `0.0..1.0`.
    density: f32 = 0.65
    /// Align instance up vector partially to terrain normal (`0.0` = upright, `1.0` = surface normal).
    align_normal: f32 = 0.2
}

/// Managed collection of vegetation/foliage placements ready for `Game.make_copies` or `Game.meshes`.
struct FoliageLayer {
    places: Vec<Place3>
}

/// Create an empty `FoliageLayer`.
fn FoliageLayer.new() -> FoliageLayer

/// Scatter vegetation instances across `heights` according to `rule` and RNG `seed`.
fn FoliageLayer.scatter(heights: Heights, rule: FoliageRule, seed: u64) -> FoliageLayer

/// Erase all foliage instances inside a circle centered at `(cx, cz)` with `radius` (e.g. clearing a road or campsite).
fn FoliageLayer.erase_circle(mut fl: FoliageLayer, cx: f32, cz: f32, radius: f32) -> u64

/// Voxelized axis-aligned box part generated from visual `Shape3` geometry.
struct ColliderBox {
    center: V3
    half: V3
}

/// Generate a simplified triangle collision mesh from visual `Shape3` geometry.
fn Shape3.to_collision_mesh(s: Shape3, target_ratio: f32) -> Shape3

/// Generate a bounding set of convex-friendly box colliders approximating visual `Shape3` geometry on a `res x res x res` grid.
fn Shape3.to_collision_boxes(s: Shape3, res: u32) -> Vec<ColliderBox>

/// Add a static collision mesh automatically simplified from visual `Shape3` geometry into `World3`.
fn World3.add_auto_collider(mut w: World3, visual: Shape3, place: Place3, simplify_ratio: f32, how: Solid3) -> Body3

/// 4-layer RGBA terrain splatmap for interactive texture painting and smooth biome blending.
struct TerrainSplat {
    w: u32
    h: u32
    /// Normalized 4-layer weights per texel (`w * h * 4` floats summing to `1.0`).
    weights: Vec<f32>
}

/// Create a `TerrainSplat` of resolution `w` by `h` initialized to 100% layer 0.
fn TerrainSplat.new(w: u32, h: u32) -> TerrainSplat

/// Paint terrain `layer` (`0..3`) with a soft circular brush at normalized `(u, v)` in `0..1`, `radius` in UV units, and `strength` in `0..1`.
fn TerrainSplat.paint(mut sp: TerrainSplat, u: f32, v: f32, layer: u32, radius: f32, strength: f32)

/// Automatically assign terrain layer weights from elevation and slope (0=sand/low, 1=grass/flat, 2=rock/steep, 3=snow/high).
fn TerrainSplat.auto_paint(mut sp: TerrainSplat, h: Heights, sand_below: f32, snow_above: f32, rock_slope: f32)

/// Blend 4 repeating layer textures using this splatmap into a baked RGBA8 terrain albedo `Pixels`.
fn TerrainSplat.bake_albedo(sp: TerrainSplat, layers: [Pixels; 4], tile_repeat: u32) -> Pixels

/// Apply splatmap layer tint colours directly onto a `Heights` vertex colour grid.
fn TerrainSplat.apply_to_heights(sp: TerrainSplat, mut h: Heights, colors: [Color; 4])
```

## Headsets

```text
/// The room of the player in the world. Leave out what is fine as it is.
struct VrRoom {
    /// The point on the ground where the player stands at the start.
    at: V3 = V3 { x: 0.0, y: 0.0, z: 0.0 }
    /// Where the player looks at the start, in radians: 0 is against z, and more turns to the left.
    yaw: f32 = 0.0
    /// How many units of the world a metre of the player is. With 10, the player is a giant, and the world looks like a toy.
    size: f32 = 1.0
}

/// A hand of the player in the world.
struct VrHand {
    /// For a thing that the hand holds and points, such as a torch. Its front, where z goes, is where the hand points.
    place: Place3
    /// For a thing in the closed hand, such as a sword. Its front goes from the little finger to the thumb.
    grip: Place3
    /// Where the hand points: a laser, a shot, a place to jump to.
    aim: Ray
    /// How far the finger pulls the trigger, and how much the hand is closed: 0 to 1.
    trigger: f32
    squeeze: f32
    /// The stick: x goes right, and y goes up, each from -1 to 1. At rest it is 0.
    stick: (f32, f32)
    /// How the hand moves, in units of the world in a second, and how it turns, in radians in a second. For things that the player throws.
    speed: V3
    spin: V3
    /// The headset sees the hand itself, without a controller.
    bare: bool
}

/// The buttons of a controller. `A` is the lower one, which has the name X on the left side, and `B` is the upper one, with the name Y.
enum VrButton { Trigger, Squeeze, A, B, Stick, Menu }

/// Where the panel is: everything that the game draws in 2D, such as menus and points.
enum VrAt {
    /// In front of the player. When the player turns away or walks off, it comes after them.
    Follow
    /// In front of where the player started. It stays there, as a screen in a room does.
    Front
    /// Above a hand, such as the time on a wrist.
    Hand { side: Side }
    /// At a place in the world. Its front, where z goes, is the side that people read.
    World { place: Place3 }
    /// Nowhere.
    Off
}

/// The panel for 2D in a headset. Leave out what is fine as it is.
struct VrPanel {
    at: VrAt = .Follow
    /// How far away it is, in metres. Only for `Follow` and `Front`.
    far: f32 = 2.0
    /// How wide it is, in metres. In the world, it is in units of the world.
    wide: f32 = 2.3
}

/// Whether a headset shows the game now. Without one, a game with `vr` in its `Setup` runs in the window as usual.
fn Game.vr(g: Game) -> bool

/// Look for a headset and show the game there. It takes a few frames until `vr` is true. Returns false when this computer has no software for headsets.
/// A game with `vr: true` in its `Setup` does not need this, except after `stop_vr`.
fn Game.start_vr(mut g: Game) -> bool

/// Show the game in the window again, from the next frame on. On a device where the headset is the only screen, this does nothing.
fn Game.stop_vr(mut g: Game)

/// The name of the headset, for reports of problems. Without one, it is empty.
fn Game.vr_name(g: Game) -> str

/// Put the player into the world, with the feet on the ground. Call it again to move the player: in each frame for a walk or a lift.
/// Without a room, the player sits where the camera of `begin_3d` is, and turns with it.
fn Game.vr_room(mut g: Game, r: VrRoom)

/// Let the player sit at the camera again.
fn Game.no_vr_room(mut g: Game)

/// The size of the free floor around the player in metres, from left to right and from front to back. `.None` when the headset does not know it.
fn Game.vr_area(g: Game) -> Option<(f32, f32)>

/// Where the player is now becomes the middle of the room, and where they look becomes its front.
fn Game.vr_recenter(mut g: Game)

/// Turn the player on the spot, in radians: more than 0 goes to the left. It needs a `vr_room`. Large steps, such as 0.5, make fewer people sick than a slow turn.
fn Game.vr_turn(mut g: Game, angle: f32)

/// Bring the feet of the player to this point, such as where `aim` meets the ground. They look where they looked before. It needs a `vr_room`.
fn Game.vr_stand(mut g: Game, at: V3)

/// The point on the ground below the head of the player.
fn Game.vr_feet(g: Game) -> V3

/// The head of the player in the world. Its front, where z goes, is where the player looks.
fn Game.vr_head(g: Game) -> Place3

/// A hand of the player, or `.None` while the headset does not see it.
fn Game.vr_hand(g: Game, side: Side) -> Option<VrHand>

/// Whether a button of a controller is down now.
fn Game.vr_down(g: Game, side: Side, b: VrButton) -> bool

/// Whether a button of a controller went down since the last frame.
fn Game.vr_pressed(g: Game, side: Side, b: VrButton) -> bool

/// Whether a button of a controller went up since the last frame.
fn Game.vr_released(g: Game, side: Side, b: VrButton) -> bool

/// Shake a controller for a time in seconds. `strength` goes from 0 to 1.
fn Game.vr_rumble(mut g: Game, side: Side, strength: f32, seconds: f32)

/// Say where the panel for 2D is, and how large. It counts until the next call.
fn Game.vr_panel(mut g: Game, p: VrPanel)

/// The joints of a hand in the world: the palm, the wrist, 4 of the thumb, and 5 of each finger from the root to the tip, with the little finger last.
/// So 5, 10, 15, 20 and 25 are the tips. For a controller, b2d works them out from its trigger and its grip.
fn Game.vr_fingers(g: Game, side: Side) -> Option<[V3; 26]>

/// Draw both hands of the player in this scene, with their fingers. For a game that has no hands of its own.
fn Game.vr_hands(mut g: Game, look: Look)
```

## Headsets: foveation, passthrough, anchors, grab and locomotion

```text
/// Fixed or gaze-centered foveated rendering level for VR headsets.
enum FoveationLevel { Off, Low, Medium, High }

/// Mixed-reality camera passthrough compositing mode.
enum PassthroughMode { Off, AlphaBlend, Additive }

/// Configure VR foveated rendering strength. Pass `g.vr_effects(Effects {})` to apply foveation automatically.
fn Game.vr_set_foveation(mut g: Game, level: FoveationLevel)

/// Current VR foveation factor in `0.0..1.0`.
fn Game.vr_foveation(g: Game) -> f32

/// Configure mixed-reality camera passthrough mode on compatible headsets.
/// Sets transparent clear colour when passthrough is active so real-room video shows behind 3D objects.
fn Game.vr_set_passthrough(mut g: Game, mode: PassthroughMode)

/// Current mixed-reality passthrough mode.
fn Game.vr_passthrough(g: Game) -> PassthroughMode

/// Automatic dynamic render resolution scaler that adjusts `Effects.size` to hold target frame rate.
struct DynamicRes {
    /// Target refresh rate in Hz (e.g. `72.0` or `90.0` for Quest, `60.0` for desktop).
    target_hz: f32
    /// Minimum allowed resolution scale (`0.5`..`1.0`).
    min_scale: f32
    /// Maximum allowed resolution scale (typically `1.0`).
    max_scale: f32
    /// Target fraction of frame budget before scaling down (`0.85`).
    headroom: f32
    /// Current render scale to assign to `Effects.size`.
    scale: f32
}

/// Create a `DynamicRes` controller targeting `target_hz` frames per second.
fn DynamicRes.new(target_hz: f32, min_scale: f32, max_scale: f32) -> DynamicRes

/// Update dynamic resolution from the measured frame `work_ms` and frame delta `dt`, returning the new render scale.
fn DynamicRes.update(mut d: DynamicRes, work_ms: f32, dt: f32) -> f32

/// Return an `Effects` struct with dynamic resolution scale and current VR foveation applied.
fn Game.vr_effects(g: Game, base: Effects, dyn_res: DynamicRes) -> Effects

/// Persistent world-space spatial anchor stored relative to the player's room.
struct SpatialAnchor {
    id: u64
    name: str
    pose: Place3
    locked: bool
}

/// Registry for creating, locating, saving, and restoring VR `SpatialAnchor`s across sessions.
struct AnchorStore {
    next_id: u64
    anchors: Vec<SpatialAnchor>
}

/// Create an empty `AnchorStore`.
fn AnchorStore.new() -> AnchorStore

/// Create a new spatial anchor at `pose` and return its anchor ID.
fn AnchorStore.create(mut st: AnchorStore, name: str, pose: Place3) -> u64

/// Look up an anchor by `id`.
fn AnchorStore.get(st: AnchorStore, id: u64) -> Option<Place3>

/// Remove an anchor by `id`. Returns `true` if found.
fn AnchorStore.remove(mut st: AnchorStore, id: u64) -> bool

/// Serialize all spatial anchors into a `SaveData` document for cross-session persistence.
fn AnchorStore.to_save(st: AnchorStore) -> SaveData

/// Restore an `AnchorStore` from a `SaveData` document created by `AnchorStore.to_save`.
fn AnchorStore.from_save(d: SaveData) -> AnchorStore

/// Eye tracking gaze ray in world coordinates (with head-aim fallback when hardware eye tracking is absent).
struct EyeGaze {
    /// True when a valid gaze ray is available.
    valid: bool
    /// True when sourced from dedicated eye-tracking sensors rather than head-direction fallback.
    hardware: bool
    /// Gaze origin and unit direction in world space.
    ray: Ray
    /// Confidence in `0.0..1.0`.
    confidence: f32
}

/// Read the player's current eye gaze ray in world space (falls back cleanly to headset forward gaze when no eye tracker is present).
fn Game.vr_eye_gaze(g: Game) -> EyeGaze

/// One grabbable 3D object registered with `VrGrabber`.
struct VrGrabbable {
    /// User object identifier.
    id: u32
    /// Associated 3D physics body (`NOBODY3` for non-physics props).
    body: Body3
    /// Current world pose of the object.
    place: Place3
    /// Maximum grab reach radius around the object center in metres.
    radius: f32
    /// Velocity multiplier applied when throwing.
    throw_boost: f32
    /// Whether this object is currently held (`0` = free, `1` = left hand, `2` = right hand).
    held_by: u32
}

/// Event emitted when a VR hand grabs, releases, or triggers an object.
enum VrInteractEvent {
    Grabbed { id: u32, side: Side }
    Released { id: u32, side: Side }
    Activated { id: u32, side: Side }
}

/// Reusable two-handed VR grab, throw, and trigger-interact controller.
struct VrGrabber {
    items: Vec<VrGrabbable>
    /// Grip squeeze threshold (`0.0..1.0`) to grab an object.
    grab_threshold: f32
}

/// Create an empty `VrGrabber`.
fn VrGrabber.new() -> VrGrabber

/// Register a grabbable 3D object or physics body.
fn VrGrabber.add(mut gr: VrGrabber, id: u32, body: Body3, place: Place3, radius: f32)

/// Update grab, hold, throw, and trigger-activate interactions for both VR hands against `World3`.
fn VrGrabber.update(mut gr: VrGrabber, mut g: Game, mut w: World3) -> Vec<VrInteractEvent>

/// Parabolic teleportation arc sampled from a VR hand aim ray.
struct TeleportArc {
    points: Vec<V3>
    landing: Option<V3>
}

/// Comfort movement and teleportation helper for VR rooms (arc teleport, snap turn, smooth move, and motion vignette).
struct VrLocomotion {
    /// Snap turn increment in radians (default 30 degrees = `0.5236`).
    snap_angle: f32
    /// Stick threshold to trigger a snap turn.
    snap_deadzone: f32
    /// Launch speed of the parabolic teleport arc in m/s.
    arc_speed: f32
    /// Smooth locomotion speed in m/s when `smooth_move` is enabled.
    move_speed: f32
    /// Enable smooth locomotion on the left thumbstick alongside teleportation.
    smooth_move: bool
    /// Current comfort vignette darkness (`0.0..1.0`) driven by movement/turning.
    vignette: f32
    /// Target landing spot while aiming a teleport arc.
    aiming: bool
}

/// Create a `VrLocomotion` helper with comfortable 30-degree snap turns and arc teleportation.
fn VrLocomotion.new() -> VrLocomotion

/// Sample a parabolic teleport arc from `aim` ray until hitting `floor_y` (or optional `heights` terrain).
fn VrLocomotion.trace_arc(loc: VrLocomotion, aim: Ray, floor_y: f32, steps: u32) -> TeleportArc

/// Update snap turning, smooth movement, arc teleportation, and comfort vignette from VR controller sticks.
/// Returns `.Some(target)` on the frame the player completes a teleport.
fn VrLocomotion.update(mut loc: VrLocomotion, mut g: Game, floor_y: f32, dt: f32) -> Option<V3>

/// Draw a peripheral comfort vignette in 2D to reduce VR motion sickness during movement.
fn VrLocomotion.draw_comfort_vignette(loc: VrLocomotion, mut g: Game)
```

## Ropes and cloth

```text
/// A Verlet-simulated rope / chain / cable in 2D or 3D.
struct Rope {
    /// Velocity damping per step (`0.985` default).
    damping: f32
}

/// Make a rope of `nodes` points stretched straight from `from` to `to`. The first point starts pinned.
fn Rope.new(from: V3, to: V3, nodes: u64) -> Rope

/// Pin node `i` to a fixed position `at`.
fn Rope.pin(mut r: Rope, i: u64, at: V3)

/// Release a pinned node so it moves freely.
fn Rope.unpin(mut r: Rope, i: u64)

/// All current node positions.
fn Rope.points(r: Rope) -> [V3]

/// Advance the rope by `dt` seconds with `gravity`, `wind`, optional floor height `floor_y`, and constraint `iters` (e.g. `6`).
fn Rope.step(mut r: Rope, dt: f32, gravity: V3, wind: V3, floor_y: Option<f32>, iters: u32)

/// Draw the rope in 2D using `(x, y)` coordinates with the current `Game.color` and `Game.line_width`.
fn Rope.draw_2d(r: Rope, mut g: Game)

/// Build a 3D tubular `Shape3` of radius `radius` along the rope (for `make_mesh` / `change_mesh`).
fn Rope.shape_3d(r: Rope, radius: f32, sides: u32, color: Color) -> Shape3

/// A Verlet-simulated cloth grid (capes, flags, banners, curtains) with structural + shear constraints and sphere collisions.
struct Cloth {
    /// Velocity damping per step (`0.985` default).
    damping: f32
}

/// Make a cloth grid of `cols` by `rows` vertices starting at `origin`, spanning vectors `right` and `down`.
/// The top row (`row == 0`) starts pinned.
fn Cloth.new(origin: V3, right: V3, down: V3, cols: u64, rows: u64) -> Cloth

/// Pin cloth vertex `(col, row)` to position `at`.
fn Cloth.pin(mut c: Cloth, col: u64, row: u64, at: V3)

/// Release cloth vertex `(col, row)` so it moves freely.
fn Cloth.unpin(mut c: Cloth, col: u64, row: u64)

/// Push cloth vertices outside a collision sphere (e.g. a character's torso or head).
fn Cloth.collide_sphere(mut c: Cloth, center: V3, radius: f32)

/// Advance the cloth by `dt` seconds with `gravity`, `wind`, optional `floor_y`, and solver `iters` (e.g. `4`).
fn Cloth.step(mut c: Cloth, dt: f32, gravity: V3, wind: V3, floor_y: Option<f32>, iters: u32)

/// Build a smooth-normal 3D `Shape3` of the cloth (use with `Look { both_sides: true }` and `make_mesh` / `change_mesh`).
fn Cloth.shape(c: Cloth, color: Color) -> Shape3
```

## Debug visualizers and profiler

```text
/// Draw all 2D physics colliders in the world as crisp wireframe outlines (dynamic = green, static = blue, kinematic = cyan, sensor = yellow).
fn World.debug_draw(w: World, mut g: Game)

/// Build a 3D wireframe `Shape3` of all non-terrain/non-block rigid body collider AABBs in `w`.
/// Draw it inside `begin_3d`/`end_3d` with a cached mesh or call `World3.debug_draw` directly.
fn World3.debug_shape(w: World3, line_width: f32) -> Shape3

/// Draw wireframe bounding boxes for all 3D physics bodies inside `begin_3d`/`end_3d` (for debugging only).
fn World3.debug_draw(w: World3, mut g: Game)

/// Draw a translucent overlay of all walkable `NavMesh` triangles inside `begin_3d`/`end_3d` (for debugging).
fn NavMesh.debug_draw(m: NavMesh, mut g: Game, lift: f32)

/// Frame-time percentiles over the rolling profiler window, in milliseconds.
struct FramePercentiles {
    avg_ms: f32
    p50_ms: f32
    p95_ms: f32
    p99_ms: f32
    max_ms: f32
    samples: u64
}

/// CPU timing record for one named engine or game system.
struct SystemTiming {
    name: str
    last_ms: f32
    avg_ms: f32
    max_ms: f32
    calls: u64
}

/// GPU timing record for one named render pass.
struct PassTiming {
    name: str
    slot: u32
    ms: f32
}

/// Process memory and engine resource allocation counters.
struct MemoryStats {
    /// OS resident memory in bytes.
    rss_bytes: u64
    /// OS C heap live bytes where available.
    heap_bytes: u64
    /// OS heap allocation block count where available.
    os_allocs: u64
    /// Estimated live GPU and audio resource bytes tracked by b2d.
    resource_bytes: u64
    /// Number of currently live user resources.
    resource_count: u64
    /// Cumulative user resource allocations since game start.
    total_allocs: u64
    /// Cumulative user resource frees since game start.
    total_frees: u64
}

/// Return current OS memory use and engine resource allocation counts in O(1) without cloning resource tags.
fn Game.memory_stats(g: Game) -> MemoryStats

/// Rolling 120-frame performance profiler HUD with percentiles, per-system CPU timings, GPU pass timings, and memory use.
struct Profiler { .. }

/// Create a new frame-time `Profiler` HUD. Call `prof.record(g)` or `prof.draw(mut g, x, y)` in your loop.
fn Profiler.new() -> Profiler

/// Record the last frame's statistics without drawing the HUD. Safe to call alongside `draw` in the same frame.
fn Profiler.record(mut p: Profiler, g: Game)

/// Record a synthetic frame sample in milliseconds (useful for headless analysis and tests).
fn Profiler.push_sample(mut p: Profiler, work_ms: f32, took_ms: f32)

/// Compute average, p50, p95, p99, and maximum frame work times across recorded samples (zero heap allocations).
fn Profiler.percentiles(p: Profiler) -> FramePercentiles

/// Start timing a named CPU system (e.g. `"physics"`, `"ai"`, `"audio"`). Pair with `Profiler.end_cpu`.
fn Profiler.begin_cpu(mut p: Profiler, name: str)

/// Stop timing a named CPU system and update its moving average and peak milliseconds.
fn Profiler.end_cpu(mut p: Profiler, name: str)

/// Return recorded CPU timings for all profiled systems.
fn Profiler.cpu_systems(p: Profiler) -> Vec<SystemTiming>

/// Start timing a named GPU render pass (up to 16 distinct passes). Pair with `Profiler.end_gpu_pass`.
fn Profiler.begin_gpu_pass(mut p: Profiler, name: str)

/// Stop timing a named GPU render pass.
fn Profiler.end_gpu_pass(mut p: Profiler, name: str)

/// Return measured GPU times in milliseconds for all registered render passes.
fn Profiler.gpu_passes(p: Profiler) -> Vec<PassTiming>

/// Record the last frame's stats and draw a compact performance overlay at screen coordinates `(x, y)`.
fn Profiler.draw(mut p: Profiler, mut g: Game, x: f32, y: f32)
```

## Developer tools

```text
/// Pause and single-frame stepping controller for debugging game loops.
struct FrameStepper {
    /// True when simulation is paused.
    paused: bool = false
    /// Fixed delta time used when stepping one frame while paused.
    step_dt: f32 = 0.016666668
    /// Time scale multiplier when running normally.
    scale: f32 = 1.0
    /// Number of queued single-frame steps while paused.
    pending_steps: u32 = 0
    /// Total stepped or simulated frames counted by this controller.
    frame: u64 = 0
}

/// Create a running `FrameStepper` with a 1/60 s single-step delta.
fn FrameStepper.new() -> FrameStepper

/// Pause the game simulation.
fn FrameStepper.pause(mut s: FrameStepper)

/// Resume normal simulation.
fn FrameStepper.resume(mut s: FrameStepper)

/// Toggle pause state.
fn FrameStepper.toggle_pause(mut s: FrameStepper)

/// Advance the paused simulation by exactly one frame.
fn FrameStepper.step_once(mut s: FrameStepper)

/// Advance the paused simulation by `n` frames.
fn FrameStepper.step_many(mut s: FrameStepper, n: u32)

/// Handle keyboard shortcuts for pause and single-frame stepping.
fn FrameStepper.handle_keys(mut s: FrameStepper, g: Game, pause_key: Key, step_key: Key)

/// Compute the simulation delta time for this frame. Returns `0.0` when paused without a pending step.
fn FrameStepper.dt(mut s: FrameStepper, raw_dt: f32) -> f32

/// Return `true` when the game should execute simulation logic this frame.
fn FrameStepper.should_step(s: FrameStepper) -> bool

/// Kind and current value of a live editable variable.
enum LiveValue {
    Float { value: f32, lo: f32, hi: f32 }
    Int { value: i64, lo: i64, hi: i64 }
    Bool { value: bool }
    Text { value: str }
}

/// One entry in a `LiveVars` table.
struct LiveVar {
    name: str
    val: LiveValue
}

/// Live variable registry editable from code, the debug console, or the runtime inspector UI.
struct LiveVars {
    vars: Vec<LiveVar>
}

/// Create an empty `LiveVars` table.
fn LiveVars.new() -> LiveVars

/// Register a bounded float variable if not already present and return its current value.
fn LiveVars.float(mut v: LiveVars, name: str, default_val: f32, lo: f32, hi: f32) -> f32

/// Register a bounded integer variable if not already present and return its current value.
fn LiveVars.int(mut v: LiveVars, name: str, default_val: i64, lo: i64, hi: i64) -> i64

/// Register a boolean variable if not already present and return its current value.
fn LiveVars.bool(mut v: LiveVars, name: str, default_val: bool) -> bool

/// Register a string variable if not already present and return its current value.
fn LiveVars.text(mut v: LiveVars, name: str, default_val: str) -> str

/// Read a float variable, or `fallback` if missing.
fn LiveVars.get_float(v: LiveVars, name: str, fallback: f32) -> f32

/// Read an integer variable, or `fallback` if missing.
fn LiveVars.get_int(v: LiveVars, name: str, fallback: i64) -> i64

/// Read a boolean variable, or `fallback` if missing.
fn LiveVars.get_bool(v: LiveVars, name: str, fallback: bool) -> bool

/// Read a text variable, or `fallback` if missing.
fn LiveVars.get_text(v: LiveVars, name: str, fallback: str) -> str

/// Set a registered variable from a parsed string value. Returns `true` on success.
fn LiveVars.set_str(mut v: LiveVars, name: str, raw: str) -> bool

/// Format the current value of variable `name`, or `.None` if absent.
fn LiveVars.format(v: LiveVars, name: str) -> Option<str>

/// One colored output line in `DebugConsole`.
struct ConsoleLine {
    text: str
    color: Color
}

/// Interactive developer debug console with built-in commands, live variable access, and custom command forwarding.
struct DebugConsole {
    open: bool
    input: str
    lines: Vec<ConsoleLine>
    history: Vec<str>
    custom_queue: Vec<str>
    max_lines: u64
}

/// Create a closed `DebugConsole`.
fn DebugConsole.new() -> DebugConsole

/// Append a log line with `color`.
fn DebugConsole.print(mut c: DebugConsole, text: str, color: Color)

/// Append a neutral info line.
fn DebugConsole.log(mut c: DebugConsole, text: str)

/// Append a yellow warning line.
fn DebugConsole.warn(mut c: DebugConsole, text: str)

/// Append a red error line.
fn DebugConsole.error(mut c: DebugConsole, text: str)

/// Clear all console output lines.
fn DebugConsole.clear(mut c: DebugConsole)

/// Take and clear all unrecognized commands so game code can execute custom commands.
fn DebugConsole.take_custom(mut c: DebugConsole) -> Vec<str>

/// Execute a command line against built-in tools (`help`, `vars`, `get`, `set`, `pause`, `resume`, `step`, `stats`, `resources`, `mem`, `clear`).
fn DebugConsole.exec(mut c: DebugConsole, line: str, mut vars: LiveVars, mut stepper: FrameStepper, g: Game)

/// Draw the interactive debug console overlay when `c.open` is true.
fn DebugConsole.draw(mut c: DebugConsole, mut g: Game, mut vars: LiveVars, mut stepper: FrameStepper)

/// One watched key-value entry in the runtime inspector.
struct InspectRow {
    group: str
    key: str
    value: str
}

/// Runtime inspector overlay displaying game state, live variables, resource counts, profiler summary, and frame controls.
struct Inspector {
    open: bool
    /// Active tab: `0` = State, `1` = Vars, `2` = Resources, `3` = Profiler.
    tab: u32
    rows: Vec<InspectRow>
}

/// Create a closed `Inspector`.
fn Inspector.new() -> Inspector

/// Toggle inspector visibility with `key` (for example `Key.F3`).
fn Inspector.handle_toggle(mut ins: Inspector, g: Game, key: Key)

/// Clear per-frame watched state entries at the start of each frame.
fn Inspector.clear(mut ins: Inspector)

/// Push a watched state key-value row under `group` for display in the State tab.
fn Inspector.watch(mut ins: Inspector, group: str, key: str, value: str)

/// Draw the runtime inspector panel when `ins.open` is true.
fn Inspector.draw(mut ins: Inspector, mut g: Game, mut vars: LiveVars, mut stepper: FrameStepper, prof: Profiler)
```

## Input replay

```text
/// One fixed-tick snapshot of player input (32 button bits + two 2D analog sticks / axes).
struct ReplayInput {
    /// Bitmask of pressed actions/buttons (up to 32 boolean inputs).
    bits: u32 = 0
    /// Primary 2D stick / movement axis (`-1..1`, quantized to 16-bit signed on save).
    ax: f32 = 0.0
    ay: f32 = 0.0
    /// Secondary 2D stick / aim axis (`-1..1`, quantized to 16-bit signed on save).
    rx: f32 = 0.0
    ry: f32 = 0.0
}

/// Stored full simulation checkpoint inside a `Replay` for seeking and rollback.
struct ReplayCheckpoint {
    /// Simulation tick index where this checkpoint was captured.
    tick: u64
    /// Deterministic state hash at `tick`.
    state_hash: u64
    /// Serialized physics and game state snapshot bytes.
    data: Vec<u8>
}

/// Recorded expected simulation state hash at a specific tick.
struct TickHash {
    tick: u64
    state_hash: u64
}

/// Divergence mismatch returned by `Replay.verify_tick`.
struct Divergence {
    tick: u64
    expected_hash: u64
    actual_hash: u64
}

/// Deterministic input replay stream storing RNG seed, tick rate, game version, quantized per-frame inputs,
/// optional simulation checkpoints, and tick state hashes for divergence detection.
struct Replay {
    /// Deterministic RNG seed (pass to `Random.new(replay.seed)`).
    seed: u64
    /// Simulation ticks per second (e.g. `60`).
    rate: u32
    /// User-defined game/rules version tag so incompatible replays are rejected cleanly.
    version: u32
}

/// Start a new empty replay with RNG `seed`, tick `rate` (Hz), and `version`.
fn Replay.new(seed: u64, rate: u32, version: u32) -> Replay

/// Store a complete game-state checkpoint at `tick` with its `state_hash`.
fn Replay.add_checkpoint(mut r: Replay, tick: u64, state_hash: u64, data: [u8])

/// Record the expected simulation `state_hash` at `tick` for replay divergence detection (kept sorted by tick).
fn Replay.add_state_hash(mut r: Replay, tick: u64, state_hash: u64)

/// Number of stored simulation checkpoints.
fn Replay.checkpoint_count(r: Replay) -> u64

/// Number of recorded tick state hashes.
fn Replay.hash_count(r: Replay) -> u64

/// Return the latest checkpoint at or before `tick`, or `.None` if no checkpoint precedes `tick`.
fn Replay.checkpoint_before(r: Replay, tick: u64) -> Option<ReplayCheckpoint>

/// Seek the playback cursor to `frame` (typically right after restoring a checkpoint at `frame`).
fn Replay.seek(mut r: Replay, frame: u64)

/// Compare `actual_hash` against the recorded state hash at `tick` in O(log N).
/// Returns `.Some(Divergence)` if the simulation diverged, or `.None` when matching or unchecked.
fn Replay.verify_tick(r: Replay, tick: u64, actual_hash: u64) -> Option<Divergence>

/// Append one tick of player input.
fn Replay.record(mut r: Replay, input: ReplayInput)

/// Number of recorded ticks.
fn Replay.len(r: Replay) -> u64

/// Read the recorded input at `frame`, or `.None` if out of range.
fn Replay.at(r: Replay, frame: u64) -> Option<ReplayInput>

/// Reset playback cursor back to frame 0.
fn Replay.rewind(mut r: Replay)

/// Advance playback by one frame and return its input, or `.None` at end of replay.
fn Replay.next(mut r: Replay) -> Option<ReplayInput>

/// Deterministic 64-bit FNV-1a checksum covering seed, rate, version, recorded frames, and v2 checkpoints/hashes.
fn Replay.checksum(r: Replay) -> u64

/// Serialize the replay to compact RLE-compressed bytes (`"B2DRPL01"`, or `"B2DRPL02"` when checkpoints or state hashes exist).
fn Replay.save_bytes(r: Replay) -> Vec<u8>

/// Deserialize and checksum-verify a replay saved by `Replay.save_bytes`. Returns `.None` if corrupt or truncated.
fn Replay.load_bytes(bytes: [u8]) -> Option<Replay>
```

## HTTP client

```text
/// Completed HTTP response returned by `HttpReq.poll`.
struct HttpRes {
    /// HTTP status code (e.g. `200`, `404`), or `0` on connection/DNS/TLS error.
    status: i32
    /// Raw response body bytes.
    body: Vec<u8>
    /// Error message when `status == 0`, otherwise `""`.
    error: str
}

/// True when the response succeeded (`200..299`).
fn HttpRes.ok(r: HttpRes) -> bool

/// Decode the response body as UTF-8 text.
fn HttpRes.text(r: HttpRes) -> str

/// Handle to an in-flight non-blocking HTTP/HTTPS request. Poll once per frame with `poll()`.
struct HttpReq { .. }

/// Start a non-blocking HTTP/HTTPS `GET` request.
fn http_get(url: str) -> HttpReq

/// Start a non-blocking HTTP/HTTPS `POST` request with `body` and `content_type` (e.g. `"application/json"`).
fn http_post(url: str, body: [u8], content_type: str) -> HttpReq

/// Start a non-blocking HTTP/HTTPS request with custom `method`, `headers`, and `body`.
fn http_request(method: str, url: str, headers: [(str, str)], body: [u8]) -> HttpReq

/// True when the request has finished (or been consumed/cancelled).
fn HttpReq.done(r: HttpReq) -> bool

/// Non-blocking poll: returns `.Some(HttpRes)` once the request completes (consuming the handle), or `.None` while still in flight.
fn HttpReq.poll(mut r: HttpReq) -> Option<HttpRes>

/// Cancel an in-flight request and release its resources without waiting for completion.
fn HttpReq.cancel(mut r: HttpReq)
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
    /// Encrypt and authenticate every packet with X25519 key exchange and ChaCha20-Poly1305 AEAD.
    encrypt: bool = true
    /// Optional UDP rendezvous / hole-punching / relay server for internet play (e.g. `"relay.example.com:28709"`).
    relay: str = ""
    /// Optional STUN server for discovering your public internet address (e.g. `"stun.l.google.com:19302"`).
    stun: str = ""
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

/// An open public room reported by `Lan.relay` via `Net.query_rooms` / `Net.public_rooms`.
struct PublicRoom {
    /// 6-character room code (pass to `Net.join_room`).
    code: str
    /// Display name set by the host.
    name: str
    /// Current players in the room.
    players: u32
    /// Maximum players allowed in the room.
    max_players: u32
}

/// Go to the network. It fails only if the system does not let this program use it, or if `B2D_NET=none` says that there is no network.
fn Net.open(move set: Lan) -> Net fails

/// Leave the network. The others know it at once.
fn Net.close(move n: Net)

/// Start a game that others can find and join. You are player 0.
fn Net.host(mut n: Net, move party: Party)

/// Host a game and register a 6-character room code on `Lan.relay` for internet play (NAT hole-punching + encrypted relay fallback).
/// Returns the room code (e.g. `"K7M2QP"`), or `""` if no `Lan.relay` server is configured.
fn Net.host_room(mut n: Net, move party: Party) -> str

/// Host a public internet room visible to other players calling `query_rooms()` / `public_rooms()` on the same `Lan.relay`.
fn Net.host_public_room(mut n: Net, move party: Party, name: str) -> str

/// Ask `Lan.relay` for the list of open public rooms for this `Lan.game`. Read results from `public_rooms()`.
fn Net.query_rooms(mut n: Net)

/// The latest list of public internet rooms received from `Lan.relay` after `query_rooms()`.
fn Net.public_rooms(n: Net) -> Vec<PublicRoom>

/// The 6-character room code for the current internet room, or `""` if none.
fn Net.room_code(n: Net) -> str

/// Join a remote game by its 6-character room code via `Lan.relay`.
/// Attempts direct UDP NAT hole-punching first, and automatically falls back to end-to-end encrypted relay forwarding if blocked by symmetric NAT.
fn Net.join_room(mut n: Net, code: str) -> bool

/// Your observed external internet address (`ip:port`) from `Lan.stun` or `Lan.relay`, or `""` if unknown.
fn Net.public_address(n: Net) -> str

/// Whether the connection to player `who` is encrypted with X25519 + ChaCha20-Poly1305 AEAD.
fn Net.is_encrypted(n: Net, who: u32) -> bool

/// Whether packets to player `who` are currently forwarded through `Lan.relay` instead of direct P2P.
fn Net.is_relayed(n: Net, who: u32) -> bool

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

/// Ask the game at an address to let you in: IPv4 (`192.168.1.20:28700`), IPv6 (`[::1]:28700`), or DNS hostname (`play.example.com:28700`).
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

## Multiplayer simulation and replication

```text
/// One local input frame stored in a `Predictor` history buffer.
struct PredInput {
    tick: u64
    input: ReplayInput
}

/// Kinematic state snapshot used for client prediction and reconciliation.
struct PredState {
    pos: V3 = V3 {}
    vel: V3 = V3 {}
    yaw: f32 = 0.0
    flags: u32 = 0
}

/// Result of comparing local prediction against authoritative server state.
struct ReconcilePlan {
    /// True when the local prediction diverged beyond `threshold` and the game must re-simulate `replay`.
    needs_replay: bool
    /// Authoritative server state to reset to before replaying.
    authoritative: PredState
    /// Position error distance in world units before correction.
    error: f32
    /// Unacknowledged local inputs after `server_tick` to re-apply in order.
    replay: Vec<PredInput>
}

/// Client-side prediction buffer for immediate local movement and server reconciliation.
struct Predictor { .. }

/// Create a `Predictor` retaining up to `max_history` ticks of unacknowledged inputs.
fn Predictor.new(max_history: u64) -> Predictor

/// Record the input applied and resulting predicted state for `tick`.
fn Predictor.push(mut p: Predictor, tick: u64, input: ReplayInput, state: PredState)

/// Return the number of unacknowledged predicted ticks buffered.
fn Predictor.pending(p: Predictor) -> u64

/// Compare authoritative `server_state` at `server_tick` against local history.
/// Discards acknowledged ticks `<= server_tick` and returns a `ReconcilePlan` with inputs to replay if error exceeds `threshold`.
fn Predictor.reconcile(mut p: Predictor, server_tick: u64, server_state: PredState, threshold: f32) -> ReconcilePlan

/// Plan returned by `Rollback.poll` when a late input invalidates prior predicted ticks.
struct RollbackPlan {
    /// Tick of the snapshot to restore.
    restore_tick: u64
    /// Serialized simulation snapshot bytes captured at `restore_tick`.
    restore_state: Vec<u8>
    /// First tick to re-simulate (`restore_tick + 1`).
    resim_from: u64
    /// Last tick to re-simulate (the current simulation tick).
    resim_to: u64
}

/// Rollback coordinator storing per-tick simulation snapshots and per-player confirmed or predicted inputs.
struct Rollback { .. }

/// Create a `Rollback` coordinator for `players` participants with a snapshot window of `max_window` ticks.
fn Rollback.new(players: u32, max_window: u64) -> Rollback

/// Save a simulation snapshot at `tick` before advancing to `tick + 1`.
fn Rollback.save_state(mut rb: Rollback, tick: u64, hash: u64, data: [u8])

/// Record confirmed local input for `player` at `tick`.
fn Rollback.set_local_input(mut rb: Rollback, tick: u64, player: u32, input: ReplayInput)

/// Record an arriving remote input for `player` at `tick`.
/// Flags a rollback if `tick <= current_tick` and the input differs from what was predicted.
fn Rollback.receive_remote_input(mut rb: Rollback, tick: u64, player: u32, input: ReplayInput)

/// Read the input for `player` at `tick`, predicting from the most recent earlier input if not yet received.
fn Rollback.input_for(rb: Rollback, tick: u64, player: u32) -> ReplayInput

/// Check if a late input requires rolling back and re-simulating. Clears the pending rollback flag when returned.
fn Rollback.poll(mut rb: Rollback) -> Option<RollbackPlan>

/// Replicated property value on a networked entity.
enum RepValue {
    Int { v: i32 }
    Float { v: f32 }
    Bool { v: bool }
    Vec3 { v: V3 }
}

/// Networked entity managed by `Replicator`.
struct RepEntity {
    id: u32
    kind: u16
    owner: u32
    pos: V3
    always_relevant: bool
    props: Vec<RepValue>
}

/// Event emitted on a client when `Replicator.apply_delta` processes a server delta packet.
enum RepEvent {
    Spawned { id: u32, kind: u16 }
    Updated { id: u32, mask: u32 }
    Despawned { id: u32 }
}

/// Entity and property replicator supporting delta compression and spatial interest management.
struct Replicator {
    entities: Vec<RepEntity>
}

/// Create an empty `Replicator`.
fn Replicator.new() -> Replicator

/// Register or update a replicated entity with `id`, `kind`, `owner`, `pos`, and `always_relevant`.
fn Replicator.upsert(mut r: Replicator, id: u32, kind: u16, owner: u32, pos: V3, always_relevant: bool)

/// Remove a replicated entity by `id`.
fn Replicator.despawn(mut r: Replicator, id: u32) -> bool

/// Set property slot `slot` (up to 32 properties per entity) on entity `id`.
fn Replicator.set_prop(mut r: Replicator, id: u32, slot: u32, val: RepValue)

/// Read property slot `slot` on entity `id`, or `.None` if absent.
fn Replicator.get_prop(r: Replicator, id: u32, slot: u32) -> Option<RepValue>

/// Configure interest management for `peer`: only entities within `radius` of `pos` (or `always_relevant`) are sent, capped at `max_entities`.
fn Replicator.set_viewer(mut r: Replicator, peer: u32, pos: V3, radius: f32, max_entities: u32)

/// Remove interest tracking state when `peer` disconnects.
fn Replicator.remove_viewer(mut r: Replicator, peer: u32)

/// Acknowledge receipt of delta sequence `seq` from `peer` so unchanged properties are omitted from future packets.
fn Replicator.ack_peer(mut r: Replicator, peer: u32, seq: u32)

/// Build a delta-compressed replication packet for `peer` at sequence `seq`, filtered by interest management.
fn Replicator.build_delta(mut r: Replicator, peer: u32, seq: u32) -> Vec<u8>

/// Apply a delta replication packet received from the server and return the sequence number plus applied events.
fn Replicator.apply_delta(mut r: Replicator, bytes: [u8]) -> (u32, Vec<RepEvent>)

/// 128-bit session token issued to a player for reconnecting after a temporary disconnect.
struct SessionToken {
    hi: u64
    lo: u64
}

/// Restored player session returned by `SessionVault.resume`.
struct ResumedSession {
    player_id: u32
    entity_id: u32
    peer_id: u32
    state: Vec<u8>
}

/// Holds player sessions across temporary disconnects so players keep their identity and world state on reconnect.
struct SessionVault {
    grace_seconds: f64
}

/// Create a `SessionVault` holding disconnected players for `grace_seconds` (e.g. `60.0`).
fn SessionVault.new(seed: u64, grace_seconds: f64) -> SessionVault

/// Issue a new `SessionToken` bound to `player_id`, `entity_id`, and active `peer_id`.
fn SessionVault.issue(mut v: SessionVault, player_id: u32, entity_id: u32, peer_id: u32) -> SessionToken

/// Save opaque gameplay state bytes (inventory, score, loadouts) alongside a player session.
fn SessionVault.set_state(mut v: SessionVault, player_id: u32, state: [u8])

/// Mark a player as temporarily disconnected at timestamp `now` seconds instead of removing them immediately.
fn SessionVault.mark_disconnected(mut v: SessionVault, player_id: u32, now: f64) -> bool

/// Resume a player session using `token` on `new_peer_id` if still within the grace window at `now`.
fn SessionVault.resume(mut v: SessionVault, token: SessionToken, new_peer_id: u32, now: f64) -> Option<ResumedSession>

/// Expire disconnected sessions whose grace window elapsed by `now` and return their `player_id` list.
fn SessionVault.expire(mut v: SessionVault, now: f64) -> Vec<u32>

/// Runtime telemetry tracker for headless dedicated servers (`tools/server.py`).
struct ServerMonitor {
    tick_rate: u32
    ticks: u64
    overruns: u64
    peers: u32
    bytes_in: u64
    bytes_out: u64
    avg_tick_ms: f32
    max_tick_ms: f32
}

/// Create a `ServerMonitor` targeting `tick_rate` Hz.
fn ServerMonitor.new(tick_rate: u32) -> ServerMonitor

/// Record one dedicated server simulation tick with its duration in milliseconds, peer count, and traffic counters.
fn ServerMonitor.record_tick(mut m: ServerMonitor, tick_ms: f32, peers: u32, rx_bytes: u64, tx_bytes: u64)

/// Format server telemetry as a JSON status string suitable for health checks and log scrapes.
fn ServerMonitor.status_json(m: ServerMonitor) -> str
```

## Voice chat

```text
/// One compressed voice packet carrying IMA-ADPCM audio for a speaker on a channel.
struct VoicePacket {
    /// Logical voice channel ID (e.g. team channel, global channel, proximity channel).
    channel: u16
    /// Unique speaker / player ID.
    speaker: u32
    /// Monotonically increasing sequence number per speaker.
    seq: u32
    /// Sample rate in Hz (typically `16000`).
    rate: u16
    /// ADPCM decoder state at start of this packet so single lost packets never corrupt later packets.
    predictor: i16
    index: u8
    /// Compressed IMA-ADPCM payload bytes (2 samples per byte).
    data: Vec<u8>
}

/// Encode a `VoicePacket` into compact wire bytes ready to send with `Net.quick` or `Net.quick_all`.
fn VoicePacket.encode(p: VoicePacket) -> Vec<u8>

/// Decode wire bytes into a `VoicePacket`, or `.None` if malformed.
fn VoicePacket.decode(bytes: [u8]) -> Option<VoicePacket>

/// Per-speaker reorder and jitter buffer with packet-loss concealment.
struct JitterBuffer {
    speaker: u32
    /// Number of queued packets to buffer before starting playback.
    target_delay: u32
    /// Maximum packets held in the reorder queue.
    max_packets: u32
    /// Number of packets received out of order or late.
    late_drops: u64
    /// Number of missing frames concealed.
    concealed: u64
}

/// Create a `JitterBuffer` for `speaker` with initial delay `target_delay` packets (e.g. `2` or `3`).
fn JitterBuffer.new(speaker: u32, target_delay: u32) -> JitterBuffer

/// Push an arriving `VoicePacket` into the jitter buffer, keeping packets ordered by modular sequence number.
fn JitterBuffer.push(mut jb: JitterBuffer, move pkt: VoicePacket)

/// Number of buffered packets currently awaiting playback.
fn JitterBuffer.queued(jb: JitterBuffer) -> u64

/// Pop and decode the next PCM voice frame (mono 16-bit samples), or `.None` while priming or idle.
/// Conceals single lost packets by decaying the last sample smoothly to zero, and snaps forward across large silence/rejoin gaps.
fn JitterBuffer.pop_pcm(mut jb: JitterBuffer, frame_samples: u64) -> Option<Vec<i16>>

/// Complete voice chat manager: microphone capture with VAD/push-to-talk, ADPCM packetization,
/// multi-channel routing, per-speaker jitter buffers, and 2D or 3D positional playback.
struct VoiceChat {
    /// Local player ID stamped on outgoing packets.
    local_id: u32
    /// Active transmit channel.
    channel: u16
    /// Voice capture sample rate in Hz (default `16000`).
    rate: i32
    /// Samples per transmitted voice packet (default `320` = 20 ms at 16 kHz).
    frame_samples: u64
    /// Voice activity detection RMS threshold (`0.0` disables VAD).
    vad_threshold: f32
    /// When true, outgoing microphone capture is muted.
    muted: bool
    /// When true, all incoming remote voice playback is silenced.
    deafened: bool
}

/// Create a `VoiceChat` manager for `local_id` on `channel` at `rate` Hz (typically `16000`).
fn VoiceChat.new(local_id: u32, channel: u16, rate: i32) -> VoiceChat

/// Open the default microphone for voice capture. Returns `true` if opened.
fn VoiceChat.start_mic(mut vc: VoiceChat) -> bool

/// Close the microphone stream.
fn VoiceChat.stop_mic(mut vc: VoiceChat)

/// Compute normalized RMS loudness in `0.0..1.0` for a PCM frame.
fn pcm_rms(samples: [i16]) -> f32

/// Read newly captured microphone audio and return encoded `VoicePacket`s ready for transmission.
/// Set `talk_active` to `true` for push-to-talk or open-mic with VAD gating.
fn VoiceChat.capture(mut vc: VoiceChat, talk_active: bool) -> Vec<VoicePacket>

/// Feed external PCM samples directly into the encoder (useful for testing or custom capture sources).
fn VoiceChat.encode_pcm(mut vc: VoiceChat, samples: [i16]) -> Vec<VoicePacket>

/// Set 3D world position and hearing distance `reach` for a remote speaker to enable positional proximity voice.
fn VoiceChat.set_speaker_position(mut vc: VoiceChat, speaker: u32, pos: V3, reach: f32)

/// Switch a remote speaker back to non-spatial channel playback.
fn VoiceChat.clear_speaker_position(mut vc: VoiceChat, speaker: u32)

/// Mute or unmute one remote speaker, and adjust their playback gain.
fn VoiceChat.set_speaker_gain(mut vc: VoiceChat, speaker: u32, gain: f32, muted: bool)

/// Receive an encoded remote voice packet into that speaker's jitter buffer.
fn VoiceChat.receive(mut vc: VoiceChat, move pkt: VoicePacket)

/// Decode and stream buffered voice frames from all remote speakers through persistent `Game` audio streams (non-spatial or 3D positional).
/// Returns the number of voice frames played this tick.
fn VoiceChat.play(mut vc: VoiceChat, mut g: Game) -> u32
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

## Background jobs

```text
/// Status of a background job.
enum JobState { Pending, Running, Done, Cancelled, Failed }

/// Built-in parallel compute kernels executed by `JobPool.compute`.
enum ComputeKind {
    /// Linearly scale and offset values: `out[i] = in[i] * p0 + p1`.
    ScaleBias
    /// Smooth a 2D float grid of width `p0` with blend factor `p1`.
    GridSmooth
    /// Run one cellular automata pass on a 2D grid of width `p0` with wall threshold `p1`.
    CellularStep
}

/// Identifier for a submitted background job.
struct JobId { .. }

/// Background worker thread pool for parallel file reads, image prep, world generation, and numeric compute.
linear struct JobPool { .. }

/// Start a worker pool with `threads` background workers. Pass `0` to pick a count from the CPU.
fn JobPool.open(threads: u32) -> JobPool

/// Stop all worker threads and release pool memory.
fn JobPool.close(move p: JobPool)

/// Return the number of worker threads in the pool.
fn JobPool.workers(p: JobPool) -> u32

/// Return the number of queued and running jobs.
fn JobPool.pending(p: JobPool) -> u32

/// Queue a background file read for `path`.
fn JobPool.read_file(p: JobPool, path: str) -> JobId

/// Queue background alpha premultiplication for RGBA8 pixel data.
fn JobPool.premultiply_rgba(p: JobPool, rgba: [u8]) -> JobId

/// Queue parallel fBm heightmap generation of size `w` by `h`.
fn JobPool.generate_heightmap(p: JobPool, w: u32, h: u32, seed: u64, scale: f32, octaves: u32) -> JobId

/// Queue a parallel numeric kernel over `data` on a background worker thread.
fn JobPool.compute(p: JobPool, kind: ComputeKind, data: [f32], p0: f32, p1: f32) -> JobId

/// Request cancellation of a queued or running job. Returns `true` if the job was found and cancelled.
fn JobPool.cancel(p: JobPool, job: JobId) -> bool

/// Poll the state of `job`.
fn JobPool.state(p: JobPool, job: JobId) -> JobState

/// Return completion progress for `job` in the range `0.0` to `1.0`.
fn JobPool.progress(p: JobPool, job: JobId) -> f32

/// Take output bytes from a completed job. Returns `.None` while still pending or if failed (reclaiming failed/cancelled records).
fn JobPool.take_bytes(p: JobPool, job: JobId) -> Option<Vec<u8>>

/// Take `f32` output values from a completed heightmap or compute job.
fn JobPool.take_floats(p: JobPool, job: JobId) -> Option<Vec<f32>>

/// Cooperative chunked job entry for budgeted main-thread work.
struct StepTask {
    /// Unique identifier for this task.
    id: u64
    /// Priority value. Higher values run first.
    priority: i32
    /// Total work units in this task.
    total: u64
    /// Completed work units so far.
    done: u64
    /// User-defined task tag.
    tag: str
    /// True when the task has been cancelled.
    cancelled: bool
}

/// Return completion fraction for a `StepTask` in `0.0..1.0`.
fn StepTask.fraction(t: StepTask) -> f32

/// Priority queue for cooperative frame-budgeted tasks such as chunked world generation or expensive logic.
struct StepQueue { .. }

/// Create an empty `StepQueue`.
fn StepQueue.new() -> StepQueue

/// Enqueue a chunked task with `total` work steps and `priority`. Returns its task ID.
fn StepQueue.push(mut q: StepQueue, tag: str, total: u64, priority: i32) -> u64

/// Cancel a queued task by ID. Returns `true` if found.
fn StepQueue.cancel(mut q: StepQueue, id: u64) -> bool

/// Return the highest-priority active task index, or `.None` if empty.
fn StepQueue.next_index(q: StepQueue) -> Option<u64>

/// Advance the active task at `index` by `units` steps and return true when that task finishes.
fn StepQueue.advance(mut q: StepQueue, index: u64, units: u64) -> bool

/// Remove completed and cancelled tasks and return the count of remaining active tasks.
fn StepQueue.sweep(mut q: StepQueue) -> u64

/// Overall completion fraction across all non-cancelled tasks in `q`.
fn StepQueue.progress(q: StepQueue) -> f32
```

## Resource lifetime

```text
/// Category of an engine resource tracked by `Game`.
enum ResourceKind {
    Texture
    Canvas
    Mesh
    Sound
    Font
    Shader2D
    Shader3D
    Skybox
    Layer
}

/// One live resource record returned by `Game.resource_report` or `Game.check_leaks`.
struct ResourceEntry {
    /// Resource category.
    kind: ResourceKind
    /// Internal handle identifier.
    id: u64
    /// Estimated memory usage in bytes.
    bytes: u64
    /// Optional label or asset path assigned via `Game.tag_resource` or `AssetStore`.
    tag: str
}

/// Summary of currently allocated engine resources and any leaked handles.
struct ResourceReport {
    textures: u64
    canvases: u64
    meshes: u64
    sounds: u64
    fonts: u64
    shaders_2d: u64
    shaders_3d: u64
    skyboxes: u64
    layers: u64
    total_count: u64
    total_bytes: u64
    /// All live user-owned resource entries.
    leaks: Vec<ResourceEntry>
}

/// Return `true` when one or more tracked user resources remain allocated.
fn ResourceReport.has_leaks(r: ResourceReport) -> bool

/// Format a human-readable summary of live resource counts and memory usage.
fn ResourceReport.summary(r: ResourceReport) -> str

/// Return a report of all currently live user-owned GPU and audio resources.
fn Game.resource_report(g: Game) -> ResourceReport

/// Check for leaked user resources. Equivalent to `resource_report` for leak assertions at shutdown or level unload.
fn Game.check_leaks(g: Game) -> ResourceReport

/// Attach a diagnostic label such as an asset path or level name to a live resource.
fn Game.tag_resource(mut g: Game, kind: ResourceKind, id: u64, tag: str)
```

## Asset management

```text
/// Kind of managed asset stored in an `AssetStore`.
enum AssetKind {
    Image
    Model
    Map
    Sound
    Shader2D
    Data
}

/// Lightweight handle to a cached `Model` inside an `AssetStore`.
struct ModelHandle { .. }

/// Lightweight handle to a cached `TileMap` inside an `AssetStore`.
struct MapHandle { .. }

/// Memory limits in bytes for an `AssetStore`. Leave a field at `0` for no limit.
struct AssetBudget {
    total: u64 = 0
    images: u64 = 0
    models: u64 = 0
    maps: u64 = 0
    sounds: u64 = 0
    data: u64 = 0
}

/// Memory usage and budget status reported by `AssetStore.budget_report`.
struct BudgetReport {
    total_used: u64
    total_budget: u64
    images_used: u64
    models_used: u64
    maps_used: u64
    sounds_used: u64
    data_used: u64
    exceeded: bool
    warnings: Vec<str>
}

/// Progress snapshot of the asynchronous preload queue.
struct LoadProgress {
    total: u64
    completed: u64
    failed: u64
    cancelled: u64
    bytes_loaded: u64
    fraction: f32
    current: str
    done: bool
}

/// Record of an asset reloaded by `AssetStore.poll_hot_reload`.
struct ReloadEvent {
    path: str
    kind: AssetKind
    trigger: str
}

/// Central asset store providing shared caching, dependency tracking, ref-counted level groups, budgets, async preload, and hot reload.
linear struct AssetStore { .. }

/// Create a new `AssetStore` with a background worker pool.
fn AssetStore.open(threads: u32) -> AssetStore

/// Release all cached assets, stop background workers, and free store resources.
fn AssetStore.close(move s: AssetStore, mut g: Game)

/// Set memory budgets in bytes for total usage and per-asset categories.
fn AssetStore.set_budget(mut s: AssetStore, budget: AssetBudget)

/// Return total tracked bytes currently held by live cached assets.
fn AssetStore.memory_used(s: AssetStore) -> u64

/// Return `true` when any configured memory budget is exceeded.
fn AssetStore.over_budget(s: AssetStore) -> bool

/// Compute detailed per-category memory usage and budget violation warnings.
fn AssetStore.budget_report(s: AssetStore) -> BudgetReport

/// Extract external file dependencies referenced by a `.gltf` model or Tiled `.tmx`/`.tmj` map.
fn discover_dependencies(kind: AssetKind, path: str, bytes: [u8]) -> Vec<str>

/// Return all tracked file dependencies of the asset at `path`.
fn AssetStore.dependencies(s: AssetStore, path: str) -> Vec<str>

/// Return the number of active groups holding a reference to `path`.
fn AssetStore.ref_count(s: AssetStore, path: str) -> u32

/// Return all cached asset paths referenced by `group`.
fn AssetStore.group_assets(s: AssetStore, group: str) -> Vec<str>

/// Release all assets owned by `group`. Shared assets referenced by another group stay alive until their last group releases them.
fn AssetStore.release_group(mut s: AssetStore, mut g: Game, group: str) -> u64

/// Load or reuse a cached image assigned to `group`.
fn AssetStore.load_image(mut s: AssetStore, mut g: Game, group: str, path: str) -> Image fails

/// Load or reuse a cached sound assigned to `group`.
fn AssetStore.load_sound(mut s: AssetStore, mut g: Game, group: str, path: str) -> Sound fails

/// Load or reuse a cached 2D shader from a GLSL file assigned to `group`.
fn AssetStore.load_shader(mut s: AssetStore, mut g: Game, group: str, path: str) -> Shader fails

/// Load or reuse a cached 3D model assigned to `group` and return its `ModelHandle`.
fn AssetStore.load_model(mut s: AssetStore, mut g: Game, group: str, path: str, look: Look) -> ModelHandle fails

/// Load or reuse a cached Tiled map assigned to `group` and return its `MapHandle`.
fn AssetStore.load_map(mut s: AssetStore, mut g: Game, group: str, path: str) -> MapHandle fails

/// Load or reuse raw game data bytes assigned to `group`.
fn AssetStore.load_data(mut s: AssetStore, group: str, path: str) -> Vec<u8> fails

/// Look up a previously loaded image by `path`.
fn AssetStore.image(s: AssetStore, path: str) -> Option<Image>

/// Look up a previously loaded sound by `path`.
fn AssetStore.sound(s: AssetStore, path: str) -> Option<Sound>

/// Look up a previously loaded 2D shader by `path`.
fn AssetStore.shader(s: AssetStore, path: str) -> Option<Shader>

/// Look up a previously loaded model handle by `path`.
fn AssetStore.model_handle(s: AssetStore, path: str) -> Option<ModelHandle>

/// Look up a previously loaded map handle by `path`.
fn AssetStore.map_handle(s: AssetStore, path: str) -> Option<MapHandle>

/// Look up previously loaded game data bytes by `path`.
fn AssetStore.data(s: AssetStore, path: str) -> Option<Vec<u8>>

/// Draw a cached model by handle at `place`.
fn AssetStore.draw_model(s: AssetStore, mut g: Game, h: ModelHandle, place: Place3)

/// Draw a cached Tiled map by handle.
fn AssetStore.draw_map(mut s: AssetStore, mut g: Game, h: MapHandle)

/// Enqueue an image for asynchronous background loading into `group`. Returns a cancellation token.
fn AssetStore.queue_image(mut s: AssetStore, group: str, path: str) -> u64

/// Enqueue a 3D model and its dependencies for asynchronous loading into `group`.
fn AssetStore.queue_model(mut s: AssetStore, group: str, path: str, look: Look) -> u64

/// Enqueue a Tiled map and its dependencies for asynchronous loading into `group`.
fn AssetStore.queue_map(mut s: AssetStore, group: str, path: str) -> u64

/// Enqueue a sound file for asynchronous loading into `group`.
fn AssetStore.queue_sound(mut s: AssetStore, group: str, path: str) -> u64

/// Enqueue a 2D GLSL shader file for asynchronous loading into `group`.
fn AssetStore.queue_shader(mut s: AssetStore, group: str, path: str) -> u64

/// Enqueue a raw game data file for asynchronous loading into `group`.
fn AssetStore.queue_data(mut s: AssetStore, group: str, path: str) -> u64

/// Cancel one queued asynchronous load by `token`. Returns `true` if the load was pending.
fn AssetStore.cancel(mut s: AssetStore, token: u64) -> bool

/// Cancel all queued asynchronous loads belonging to `group`. Returns the number cancelled.
fn AssetStore.cancel_group(mut s: AssetStore, group: str) -> u64

/// Advance asynchronous preloading for up to `budget_ms` milliseconds this frame and return current progress.
fn AssetStore.update(mut s: AssetStore, mut g: Game, budget_ms: f32) -> LoadProgress

/// Clear completed and cancelled entries from the preload queue.
fn AssetStore.clear_finished_queue(mut s: AssetStore)

/// Return current preload queue progress without doing GPU work.
fn AssetStore.progress(s: AssetStore) -> LoadProgress

/// Check file modification timestamps for all cached assets and dependencies, reloading any that changed on disk.
fn AssetStore.poll_hot_reload(mut s: AssetStore, mut g: Game) -> Vec<ReloadEvent>
```

## Game states, fixed timestep and timers

```text
/// Visual style for transitions between game states or levels.
enum TransitionKind {
    Fade
    WipeLeft
    WipeRight
    Iris
}

/// Active transition progress between states or levels.
struct ScreenTransition {
    kind: TransitionKind
    color: Color
    duration: f32
    elapsed: f32
    active: bool
    swapped: bool
}

/// Create an inactive screen transition.
fn ScreenTransition.none() -> ScreenTransition

/// Start a screen transition of `duration` seconds using `kind` and `color`.
fn ScreenTransition.start(kind: TransitionKind, duration: f32, color: Color) -> ScreenTransition

/// Advance the transition by `dt` seconds. Returns `true` on the single frame that crosses the midpoint to swap levels or states.
fn ScreenTransition.update(mut t: ScreenTransition, dt: f32) -> bool

/// Return the cover intensity in `0.0..1.0`. Peaks at `1.0` at the midpoint.
fn ScreenTransition.cover(t: ScreenTransition) -> f32

/// Draw the screen transition overlay covering the full game viewport.
fn ScreenTransition.draw(t: ScreenTransition, mut g: Game)

/// One entry in a `StateStack`.
struct StateEntry {
    /// Numeric state identifier chosen by the game.
    id: u32
    /// Human-readable label such as `"menu"`, `"play"`, or `"pause"`.
    name: str
    /// When true, states beneath this entry continue to draw.
    overlay: bool
    /// When true, states beneath this entry do not update.
    pauses_below: bool
}

/// Optional state stack for menus, gameplay, pause overlays, and timed transitions.
struct StateStack { .. }

/// Create an empty `StateStack`.
fn StateStack.new() -> StateStack

/// Push a state onto the top of the stack.
fn StateStack.push(mut s: StateStack, id: u32, name: str, overlay: bool, pauses_below: bool)

/// Remove and return the top state ID, or `.None` if the stack is empty.
fn StateStack.pop(mut s: StateStack) -> Option<u32>

/// Replace the top state with a new state, or push it if the stack is empty.
fn StateStack.replace(mut s: StateStack, id: u32, name: str)

/// Clear all states from the stack.
fn StateStack.clear(mut s: StateStack)

/// Return the number of states currently on the stack.
fn StateStack.depth(s: StateStack) -> u64

/// Return the top state ID, or `.None` if empty.
fn StateStack.top(s: StateStack) -> Option<u32>

/// Return the top state name, or `""` if empty.
fn StateStack.top_name(s: StateStack) -> str

/// Return `true` when `id` is currently anywhere on the stack.
fn StateStack.has(s: StateStack, id: u32) -> bool

/// Return `true` if the state with `id` should update this frame, respecting `pauses_below`.
fn StateStack.should_update(s: StateStack, id: u32) -> bool

/// Return `true` if the state with `id` should draw this frame, respecting `overlay`.
fn StateStack.should_draw(s: StateStack, id: u32) -> bool

/// Start a timed transition that replaces the top state at the midpoint.
fn StateStack.transition_replace(mut s: StateStack, id: u32, name: str, kind: TransitionKind, duration: f32, color: Color)

/// Start a timed transition that pushes a state at the midpoint.
fn StateStack.transition_push(mut s: StateStack, id: u32, name: str, overlay: bool, pauses_below: bool, kind: TransitionKind, duration: f32, color: Color)

/// Start a timed transition that pops the top state at the midpoint.
fn StateStack.transition_pop(mut s: StateStack, kind: TransitionKind, duration: f32, color: Color)

/// Return `true` while a state transition is running.
fn StateStack.in_transition(s: StateStack) -> bool

/// Advance any active transition by `dt`. Returns `true` on the frame where the state switch occurs.
fn StateStack.update(mut s: StateStack, dt: f32) -> bool

/// Draw the active state transition overlay.
fn StateStack.draw_transition(s: StateStack, mut g: Game)

/// Common fixed-timestep clock for deterministic game logic, physics (`World.tick`, `World3.tick`), input, and replays.
struct FixedClock {
    /// Fixed tick rate in Hz (default `60`).
    hz: u32
    /// Maximum simulation steps per frame to avoid spiral of death (default `6`).
    max_steps: u32
}

/// Create a `FixedClock` running at `hz` ticks per second.
fn FixedClock.new(hz: u32) -> FixedClock

/// Accumulate `dt` seconds and return how many fixed simulation ticks to run this frame.
fn FixedClock.step(mut c: FixedClock, dt: f32) -> u32

/// Exact fixed timestep duration in seconds (`1.0 / hz`).
fn FixedClock.dt(c: FixedClock) -> f32

/// Interpolation fraction in `0.0..1.0` between the previous and current simulation tick.
fn FixedClock.alpha(c: FixedClock) -> f32

/// Total fixed simulation ticks executed so far.
fn FixedClock.tick(c: FixedClock) -> u64

/// Interpolate a scalar between `prev` and `cur` using the current interpolation fraction.
fn FixedClock.lerp(c: FixedClock, prev: f32, cur: f32) -> f32

/// Interpolate a 3D vector between `prev` and `cur` using the current interpolation fraction.
fn FixedClock.lerp_v3(c: FixedClock, prev: V3, cur: V3) -> V3

/// Change the fixed tick rate in Hz and update the internal step duration.
fn FixedClock.set_hz(mut c: FixedClock, hz: u32)

/// Reset accumulator, blend, and tick counter.
fn FixedClock.reset(mut c: FixedClock)

/// Independent clock with its own time scale and pause flag. Use separate clocks for gameplay and menus.
struct Clock {
    /// Multiplier applied to incoming frame delta time (`0.5` = half speed, `2.0` = double speed).
    scale: f32 = 1.0
    /// When true, `advance` returns `0.0` and `time` does not move.
    paused: bool = false
    /// Upper clamp for incoming frame delta before scaling.
    max_dt: f32 = 0.1
    /// Total elapsed seconds on this clock.
    time: f64 = 0.0
    /// Scaled delta time from the most recent `advance` call.
    dt: f32 = 0.0
}

/// Create a running `Clock` at time scale `1.0`.
fn Clock.new() -> Clock

/// Advance this clock from raw frame delta `raw_dt` and return the scaled delta time.
fn Clock.advance(mut c: Clock, raw_dt: f32) -> f32

/// Pause or resume this clock.
fn Clock.set_paused(mut c: Clock, paused: bool)

/// Change the time scale multiplier for this clock.
fn Clock.set_scale(mut c: Clock, scale: f32)

/// One-shot delay or repeating interval timer.
struct Timer {
    duration: f32
    elapsed: f32
    repeat: bool
    paused: bool
    finished: bool
}

/// Create a one-shot timer that fires after `seconds`.
fn Timer.after(seconds: f32) -> Timer

/// Create a repeating interval timer that fires every `seconds`.
fn Timer.every(seconds: f32) -> Timer

/// Advance the timer by `dt` seconds and return how many times it fired during this step.
fn Timer.tick(mut t: Timer, dt: f32) -> u32

/// Remaining seconds until the next trigger.
fn Timer.remaining(t: Timer) -> f32

/// Normalized progress in `0.0..1.0`.
fn Timer.fraction(t: Timer) -> f32

/// Return `true` when a one-shot timer has completed.
fn Timer.done(t: Timer) -> bool

/// Restart the timer from zero.
fn Timer.reset(mut t: Timer)

/// Action cooldown timer that gates abilities, attacks, or spawns.
struct Cooldown {
    duration: f32
    left: f32
}

/// Create a ready cooldown of `seconds`.
fn Cooldown.new(seconds: f32) -> Cooldown

/// Return `true` when the cooldown is ready to trigger.
fn Cooldown.ready(c: Cooldown) -> bool

/// Trigger the cooldown if ready. Returns `true` when triggered and `false` while cooling down.
fn Cooldown.trigger(mut c: Cooldown) -> bool

/// Advance the cooldown by `dt` seconds.
fn Cooldown.tick(mut c: Cooldown, dt: f32)

/// Remaining cooldown seconds.
fn Cooldown.remaining(c: Cooldown) -> f32

/// Normalized ready progress in `0.0..1.0` (`1.0` means ready).
fn Cooldown.fraction(c: Cooldown) -> f32

/// Immediately make the cooldown ready.
fn Cooldown.reset(mut c: Cooldown)

/// Collection of named one-shot and repeating timers updated together each frame.
struct TimerBank { .. }

/// Create an empty `TimerBank`.
fn TimerBank.new() -> TimerBank

/// Schedule a named one-shot timer that fires after `seconds`.
fn TimerBank.after(mut b: TimerBank, name: str, seconds: f32)

/// Schedule a named repeating timer that fires every `seconds`.
fn TimerBank.every(mut b: TimerBank, name: str, seconds: f32)

/// Cancel a named timer. Returns `true` if removed.
fn TimerBank.cancel(mut b: TimerBank, name: str) -> bool

/// Advance all timers by `dt` and return the names of timers that fired this frame.
fn TimerBank.update(mut b: TimerBank, dt: f32) -> Vec<str>
```

## Cameras and split-screen

```text
/// Trauma-based camera shake generator for 2D and 3D cameras.
struct CameraShake {
    /// Current trauma intensity in `0.0..1.0`.
    trauma: f32 = 0.0
    /// Trauma decay rate per second.
    decay: f32 = 1.8
    /// Maximum positional offset in world units.
    max_offset: f32 = 14.0
    /// Maximum roll angle in radians.
    max_angle: f32 = 0.04
    /// Oscillation frequency in Hz.
    freq: f32 = 28.0
}

/// Create a `CameraShake` with default decay and amplitude.
fn CameraShake.new(max_offset: f32, max_angle: f32) -> CameraShake

/// Add shake trauma in `0.0..1.0`.
fn CameraShake.add(mut s: CameraShake, amount: f32)

/// Trigger a shake with `strength` (`0.0..1.0`) and approximate `duration` in seconds.
fn CameraShake.kick(mut s: CameraShake, strength: f32, duration: f32)

/// Advance shake oscillation and decay by `dt` seconds.
fn CameraShake.update(mut s: CameraShake, dt: f32)

/// Current 2D shake offset `(dx, dy, angle)` derived from squared trauma.
fn CameraShake.offset_2d(s: CameraShake) -> (f32, f32, f32)

/// Apply this shake to a 3D `Camera3` and return the shaken camera.
fn CameraShake.apply_3d(s: CameraShake, cam: Camera3) -> Camera3

/// Axis-aligned 2D rectangle used for camera boundaries and split-screen viewports.
struct Rect2 {
    x: f32 = 0.0
    y: f32 = 0.0
    w: f32 = 0.0
    h: f32 = 0.0
}

/// 2D camera controller with target follow, dead zone, look-ahead, world boundaries, zoom, and shake.
struct Camera2D {
    /// Camera center X in world coordinates.
    x: f32 = 0.0
    /// Camera center Y in world coordinates.
    y: f32 = 0.0
    /// Zoom factor (`1.0` = default, `2.0` = 2x closer).
    zoom: f32 = 1.0
    /// Rotation angle in radians.
    angle: f32 = 0.0
    /// Exponential follow stiffness (higher = tighter, `0.0` = instant).
    smooth: f32 = 8.0
    /// Centered dead zone width in world units where target motion does not pan the camera.
    dead_w: f32 = 0.0
    /// Centered dead zone height in world units.
    dead_h: f32 = 0.0
    /// Look-ahead factor multiplied by target velocity.
    look_ahead: f32 = 0.0
    /// Maximum look-ahead distance in world units.
    max_look: f32 = 160.0
    /// Optional world boundaries that clamp the visible camera rectangle.
    has_bounds: bool = false
    bounds: Rect2 = Rect2 {}
    /// Built-in trauma-based camera shake.
    shake: CameraShake = CameraShake {}
}

/// Create a `Camera2D` centered at `(x, y)`.
fn Camera2D.at(x: f32, y: f32) -> Camera2D

/// Set world boundaries that constrain the camera view rectangle.
fn Camera2D.set_bounds(mut c: Camera2D, x: f32, y: f32, w: f32, h: f32)

/// Remove camera world boundaries.
fn Camera2D.clear_bounds(mut c: Camera2D)

/// Configure the centered dead zone size in world units.
fn Camera2D.set_dead_zone(mut c: Camera2D, w: f32, h: f32)

/// Add shake trauma to this camera.
fn Camera2D.add_shake(mut c: Camera2D, trauma: f32)

/// Follow target `(tx, ty)` with velocity `(vx, vy)` inside a viewport of size `(view_w, view_h)`.
fn Camera2D.follow(mut c: Camera2D, tx: f32, ty: f32, vx: f32, vy: f32, view_w: f32, view_h: f32, dt: f32)

/// Clamp camera center to `bounds` using the current zoom and viewport dimensions.
fn Camera2D.clamp_to_bounds(mut c: Camera2D, view_w: f32, view_h: f32)

/// Apply this 2D camera (including active shake) to `Game` for a viewport of `(view_w, view_h)`.
fn Camera2D.apply_in(c: Camera2D, mut g: Game, view_w: f32, view_h: f32)

/// Apply this 2D camera to the full `Game` window. Call between `g.push()` and `g.pop()`.
fn Camera2D.apply(c: Camera2D, mut g: Game)

/// Convert a viewport-local point `(px, py)` into world coordinates for this camera.
fn Camera2D.screen_to_world(c: Camera2D, px: f32, py: f32, view_w: f32, view_h: f32) -> (f32, f32)

/// Convert a world coordinate `(wx, wy)` into viewport-local screen coordinates.
fn Camera2D.world_to_screen(c: Camera2D, wx: f32, wy: f32, view_w: f32, view_h: f32) -> (f32, f32)

/// Smooth ease-in-out transition between two 2D cameras.
struct CameraBlend2D {
    from: Camera2D
    to: Camera2D
    duration: f32
    elapsed: f32
}

/// Start a smooth 2D camera transition from `from` to `to` over `duration` seconds.
fn CameraBlend2D.start(from: Camera2D, to: Camera2D, duration: f32) -> CameraBlend2D

/// Advance the transition by `dt` seconds and return the blended `Camera2D`.
fn CameraBlend2D.step(mut b: CameraBlend2D, dt: f32) -> Camera2D

/// Return `true` when the 2D camera blend has reached `to`.
fn CameraBlend2D.done(b: CameraBlend2D) -> bool

/// Smooth ease-in-out transition between two 3D cameras.
struct CameraBlend3D {
    from: Camera3
    to: Camera3
    duration: f32
    elapsed: f32
}

/// Start a smooth 3D camera transition from `from` to `to` over `duration` seconds.
fn CameraBlend3D.start(from: Camera3, to: Camera3, duration: f32) -> CameraBlend3D

/// Advance the 3D transition by `dt` seconds and return the blended `Camera3`.
fn CameraBlend3D.step(mut b: CameraBlend3D, dt: f32) -> Camera3

/// Return `true` when the 3D camera blend has reached `to`.
fn CameraBlend3D.done(b: CameraBlend3D) -> bool

/// Preset layouts for local multiplayer split-screen views.
enum SplitLayout {
    /// Two views stacked top and bottom.
    Horizontal2
    /// Two views side by side left and right.
    Vertical2
    /// Three views: one wide top view and two bottom views.
    ThreeTopWide
    /// Four equal views in a 2x2 grid.
    Quad4
}

/// One player viewport region inside a split-screen layout.
struct SplitView {
    /// Zero-based player index.
    index: u32
    /// Top-left X in game coordinates.
    x: f32
    /// Top-left Y in game coordinates.
    y: f32
    /// Viewport width in game coordinates.
    w: f32
    /// Viewport height in game coordinates.
    h: f32
}

/// Compute split-screen viewports for `layout` inside a screen of size `(width, height)` with divider `gap`.
fn split_screen(layout: SplitLayout, width: f32, height: f32, gap: f32) -> Vec<SplitView>

/// Clip and translate 2D drawing into this split-screen viewport. Pair with `SplitView.end`.
fn SplitView.begin(v: SplitView, mut g: Game)

/// End 2D drawing for this split-screen viewport and restore the clip and transform.
fn SplitView.end(v: SplitView, mut g: Game)

/// Return `true` when screen coordinate `(sx, sy)` falls inside this split viewport.
fn SplitView.contains(v: SplitView, sx: f32, sy: f32) -> bool

/// Map window input coordinate `(sx, sy)` into viewport-local coordinates `(lx, ly)`.
fn SplitView.local_point(v: SplitView, sx: f32, sy: f32) -> (f32, f32)

/// Map window input coordinate `(sx, sy)` directly into world coordinates for `cam` inside this viewport.
fn SplitView.world_point(v: SplitView, cam: Camera2D, sx: f32, sy: f32) -> (f32, f32)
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
/// Return the stable save folder identifier. Uses `Setup.id` when set, else `Setup.title`.
fn Game.save_id(g: Game) -> str

/// Keep text in a file, in the player's save folder for this game. If the computer stops
/// halfway, the old file is still there.
fn Game.save(mut g: Game, name: str, text: str) fails

/// The text that `save` kept, or `.None` if there is no such file.
fn Game.load(g: Game, name: str) -> Option<str> fails

/// Keep raw bytes in a file, in the player's save folder for this game. If the computer stops
/// halfway, the old file is still there.
fn Game.save_bytes(mut g: Game, name: str, data: [u8]) fails

/// The bytes that `save_bytes` kept, or `.None` if there is no such file.
/// Falls back to the `Setup.title` folder when `Setup.id` is set and the file does not exist there yet.
fn Game.load_bytes(g: Game, name: str) -> Option<Vec<u8>> fails

/// Remove a saved file from the player's save folder. Returns `true` if a file was removed.
fn Game.delete_save(mut g: Game, name: str) -> bool fails

/// The names of all saved files in the player's save folder.
fn Game.list_saves(g: Game) -> Vec<str> fails

/// Copy saved files from a previous title or game identifier into the current save folder.
/// Skips files that already exist in the current folder. Returns the number of copied files.
fn Game.migrate_saves(mut g: Game, from_id: str) -> u64 fails

/// Last-modified Unix timestamp (seconds) of a file on disk, or `0` if unavailable.
/// Compare across frames to hot-reload shaders, levels, or JSON data during development.
fn file_mtime(path: str) -> u64

/// Value stored under a key inside a `SaveData` document.
enum SaveValue {
    Bool { value: bool }
    Int { value: i64 }
    Float { value: f64 }
    Text { value: str }
    Bytes { value: Vec<u8> }
    Ints { value: Vec<i64> }
    Floats { value: Vec<f64> }
}

/// Declarative migration step applied by `SaveData.migrate_to` when upgrading older save versions.
enum MigrationStep {
    Rename { from_version: u32, old_key: str, new_key: str }
    Remove { from_version: u32, key: str }
    DefaultInt { from_version: u32, key: str, value: i64 }
    DefaultFloat { from_version: u32, key: str, value: f64 }
    DefaultBool { from_version: u32, key: str, value: bool }
    DefaultText { from_version: u32, key: str, value: str }
}

/// Structured, versioned, checksum-protected save document.
struct SaveData {
    /// Save format schema version.
    version: u32
}

/// Create an empty `SaveData` document with format `version`.
fn SaveData.new(version: u32) -> SaveData

/// Set a boolean field in `d`.
fn SaveData.set_bool(mut d: SaveData, key: str, value: bool)

/// Set a 64-bit integer field in `d`.
fn SaveData.set_int(mut d: SaveData, key: str, value: i64)

/// Set a 64-bit float field in `d`.
fn SaveData.set_float(mut d: SaveData, key: str, value: f64)

/// Set a string field in `d`.
fn SaveData.set_text(mut d: SaveData, key: str, value: str)

/// Set a raw byte array field in `d`.
fn SaveData.set_bytes(mut d: SaveData, key: str, value: [u8])

/// Set an integer list field in `d`.
fn SaveData.set_ints(mut d: SaveData, key: str, value: [i64])

/// Set a float list field in `d`.
fn SaveData.set_floats(mut d: SaveData, key: str, value: [f64])

/// Return `true` when `key` exists in `d`.
fn SaveData.has(d: SaveData, key: str) -> bool

/// Remove `key` from `d`. Returns `true` if the key existed.
fn SaveData.remove(mut d: SaveData, key: str) -> bool

/// Return all field keys stored in `d`.
fn SaveData.keys(d: SaveData) -> Vec<str>

/// Read a boolean field, or `.None` if absent or another type.
fn SaveData.get_bool(d: SaveData, key: str) -> Option<bool>

/// Read a 64-bit integer field, or `.None` if absent or another type.
fn SaveData.get_int(d: SaveData, key: str) -> Option<i64>

/// Read a 64-bit float field, or `.None` if absent or another type.
fn SaveData.get_float(d: SaveData, key: str) -> Option<f64>

/// Read a string field, or `.None` if absent or another type.
fn SaveData.get_text(d: SaveData, key: str) -> Option<str>

/// Read a byte array field, or `.None` if absent or another type.
fn SaveData.get_bytes(d: SaveData, key: str) -> Option<Vec<u8>>

/// Read an integer list field, or `.None` if absent or another type.
fn SaveData.get_ints(d: SaveData, key: str) -> Option<Vec<i64>>

/// Read a float list field, or `.None` if absent or another type.
fn SaveData.get_floats(d: SaveData, key: str) -> Option<Vec<f64>>

/// Apply ordered migration steps to upgrade `d` from its current version to `target_version`.
/// Steps whose `from_version >= d.version` and `from_version < target_version` run in version order.
fn SaveData.migrate_to(mut d: SaveData, target_version: u32, steps: [MigrationStep])

/// Encode `SaveData` into a compact checksummed binary payload (`"B2DSAV01"`).
fn SaveData.encode(d: SaveData) -> Vec<u8>

/// Decode and integrity-check a binary `SaveData` payload. Returns `.None` if corrupt or truncated.
fn SaveData.decode(bytes: [u8]) -> Option<SaveData>

/// Save a structured `SaveData` file atomically, preserving the previous valid file as `"${name}.bak"`.
fn Game.save_structured(mut g: Game, name: str, data: SaveData) fails

/// Load a structured `SaveData` file, automatically recovering from `"${name}.bak"` if the primary file is missing or corrupt.
fn Game.load_structured(g: Game, name: str) -> Option<SaveData> fails

/// Save a rolling checkpoint under `slot`, keeping up to `max_keep` recent checkpoints. Returns the checkpoint index.
fn Game.save_checkpoint(mut g: Game, slot: str, data: SaveData, max_keep: u32) -> u32 fails

/// Load the newest intact checkpoint for `slot`, falling back to older checkpoints if the newest is corrupt.
fn Game.load_checkpoint(g: Game, slot: str) -> Option<SaveData> fails
```

## Android optional services

```text
/// Kind of in-app purchase product.
enum ProductKind { Consumable, NonConsumable, Subscription }

/// Store product definition returned by `AndroidBilling`.
struct StoreProduct {
    sku: str
    title: str
    price_text: str
    kind: ProductKind
}

/// Purchase outcome for an in-app billing transaction.
enum PurchaseState { Pending, Purchased, Cancelled, Failed, Restored }

/// Verified purchase receipt entry.
struct PurchaseReceipt {
    sku: str
    order_id: str
    token: str
    state: PurchaseState
}

/// Optional Android in-app billing service manager (opt-in via `tools/android.py --billing`).
struct AndroidBilling {
    enabled: bool
    sandbox: bool
    catalog: Vec<StoreProduct>
    receipts: Vec<PurchaseReceipt>
}

/// Create an `AndroidBilling` manager. On desktop or when `sandbox` is true, purchases simulate cleanly for testing.
fn AndroidBilling.new(enabled: bool, sandbox: bool) -> AndroidBilling

/// Register a store product SKU in the local catalog.
fn AndroidBilling.register_product(mut b: AndroidBilling, sku: str, title: str, price_text: str, kind: ProductKind)

/// Start a purchase for `sku` and return the resulting `PurchaseReceipt`.
/// Production Play Billing (`sandbox == false`) fails until a native Play Billing bridge confirms the purchase.
fn AndroidBilling.purchase(mut b: AndroidBilling, sku: str) -> PurchaseReceipt

/// Return `true` if the player owns a purchased or restored receipt for `sku`.
fn AndroidBilling.owns(b: AndroidBilling, sku: str) -> bool

/// Format of an optional Android ad placement.
enum AdKind { Banner, Interstitial, Rewarded }

/// Lifecycle state of an ad placement.
enum AdState { Idle, Loading, Ready, Showing, Rewarded, Closed, Failed }

/// Optional Android ad placement controller (opt-in via `tools/android.py --ads`).
struct AndroidAds {
    enabled: bool
    unit_id: str
    kind: AdKind
    state: AdState
    rewards_earned: u32
}

/// Create an `AndroidAds` placement for `kind` and `unit_id`.
fn AndroidAds.new(enabled: bool, kind: AdKind, unit_id: str) -> AndroidAds

/// Request loading an ad into this placement.
fn AndroidAds.load(mut a: AndroidAds) -> bool

/// Display a loaded ad. Returns `true` when shown; rewarded ads increment `rewards_earned`.
fn AndroidAds.show(mut a: AndroidAds) -> bool

/// Incoming or scheduled Android push / local notification message.
struct PushMessage {
    id: u32
    title: str
    body: str
    payload: str
    delay_seconds: u32
}

/// Optional Android messaging and local notification service (opt-in via `tools/android.py --notifications`).
struct AndroidMessages {
    enabled: bool
    device_token: str
    inbox: Vec<PushMessage>
    scheduled: Vec<PushMessage>
    next_id: u32
}

/// Create an `AndroidMessages` client.
fn AndroidMessages.new(enabled: bool) -> AndroidMessages

/// Schedule a local notification after `delay_seconds` and return its message ID (`0` if disabled).
fn AndroidMessages.schedule_local(mut m: AndroidMessages, title: str, body: str, payload: str, delay_seconds: u32) -> u32

/// Push an incoming cloud message into the inbox queue.
fn AndroidMessages.deliver(mut m: AndroidMessages, title: str, body: str, payload: str)

/// Take and clear all unread incoming messages from the inbox.
fn AndroidMessages.poll_inbox(mut m: AndroidMessages) -> Vec<PushMessage>
```

## Files and errors

```text
/// What b2d uses of the system. `main` provides it one time; a function that calls b2d needs it.
bundle Host = { Gl, Sdl, Shim, Box, Rock, Wire }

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
    /// The map cannot be used, and why.
    BadMap { path: str, why: str }
    /// The shader has a mistake: the message of the graphics driver.
    BadShader { why: str }
}

/// Read a whole file of the game. b2d looks inside the program if it was packed, then in the folder
/// where the player is, then in the folder of the program.
fn read_file(path: str) -> Vec<u8> fails

/// Write a whole file.
fn write_file(path: str, data: [u8]) fails
```
