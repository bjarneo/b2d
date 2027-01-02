# Models from files

b2d reads `.glb` and `.gltf` files. Blender and most other 3D programs write them, and most free models come in this format. Prefer `.glb`: it is one file with everything in it.

```blood
let rider = g.load_model("rider.glb", b2d.Look { rim: 0.5 })?
let stance = rider.stance()
let (.Some(ride), .Some(jump), .Some(head)) = (rider.clip("ride"), rider.clip("air"), rider.bone("head")) else { return }

while g.next() {
    let time = g.time().to_f32()
    stance.play(rider, ride, time, 1.0)
    stance.play(rider, jump, time, 0.5)
    stance.turn(rider, head, b2d.Turn.angles(0.4, 0.0, 0.0))
    g.begin_3d(b2d.Camera3 {})
    g.figure(rider, stance, b2d.Place3 {})
    g.end_3d()
}
```

- A `Model` is what the file has. A `Stance` is how one figure stands now, so ten figures need one model and ten stances.
- `g.model` draws a model at rest. `g.figure` draws it in a stance.
- `g.copies_of` makes many copies of a model that do not move, such as trees. `g.far_model` shows a simpler model when it is far away.
- `m.bounds()` is the box around a model at rest, and `m.triangles()` is the number of its triangles.
- `m.clips()`, `m.bones()` and `m.shapes()` are the names in the file. Print them when a name does not work.
- `g.free_model` gives the memory of a model back.

The front of a model is +z, and up is +y. One unit is one metre. Blender turns its own directions when it exports.

## Move a figure

- `play` goes to a clip. The last number says how far, so two calls blend two clips.
- `play_on` plays a clip on one bone and all that hangs on it. The arms can wave while the legs walk.
- `turn` moves a bone by hand, on top of the clip. `reach` brings a hand or a foot to a point.
- `learn` takes the clips of another file with the same bones. Then one file with clips is enough for all figures.

```blood
let hero = g.load_model("hero.glb", b2d.Look {})?
let clips = g.load_model("clips.glb", b2d.Look {})?
let n = hero.learn(clips)
g.free_model(move clips)
```

## Real surfaces

```blood
let helmet = g.load_model("helmet.glb", b2d.Look { fine: true })?
g.begin_3d(b2d.Camera3 {})
// Metal shows the sky.
g.sky(b2d.Sky {})
g.model(helmet, b2d.Place3 {})
g.end_3d()
```

Without `fine`, a model has its colours, its image and its light. That is the quickest, and it is enough for blocky and painted worlds. With `fine`, b2d also reads the images for bumps, metal and roughness. They need more memory, and more work for each pixel.

## Put things into a hand

`grip` tells where a thing goes that lies in a bone, such as a sword in a hand or a hat on a head. The thing turns with the bone. `hold` is for a thing that stands beside a bone and looks to the front when the figure is at rest, such as a board at a foot.

```blood
let guard = g.load_model("guard.glb", b2d.Look {})?
let lamp = g.load_model("lamp.glb", b2d.Look {})?
let stance = guard.stance()
let at = b2d.Place3 { at: b2d.v3(0.0, 0.0, -3.0) }
if guard.bone("hand-right") is .Some(hand) {
    g.begin_3d(b2d.Camera3 {})
    g.figure(guard, stance, at)
    g.model(lamp, stance.grip(guard, hand, at))
    g.end_3d()
}
```

## Faces

A face moves with shape keys. A clip can move them, and the game can too. Call `bring_shapes` before `figure`.

```blood
let singer = g.load_model("singer.glb", b2d.Look {})?
let stance = singer.stance()
if singer.shape("smile") is .Some(smile) { stance.shape(singer, smile, 0.8) }
g.bring_shapes(singer, mut stance)
g.begin_3d(b2d.Camera3 {})
g.figure(singer, stance, b2d.Place3 {})
g.end_3d()
```

The processor works out all corners of the parts with keys. Do it only for figures that are near. Without `bring_shapes`, a face stays as it is in the file. `free_shapes` gives the memory of a stance back.

## Read a file in another way

`read_model` takes a `Reading`:

```blood
// The wheels stay parts of their own, so that `turn` can move them.
let car = g.read_model("car.glb", b2d.Reading { parts: true })?
// One still thing, also when the file has bones.
let statue = g.read_model("hero.glb", b2d.Reading { still: true })?
// Other colours for two materials: a second team.
let green = b2d.Dye { name: "shirt", color: b2d.hex(0x40B050) }
let brown = b2d.Dye { name: "hair", color: b2d.hex(0x704020) }
let other = g.read_model("hero.glb", b2d.Reading { dyes: [green, brown] })?
```

A file can also say where things go. Put empty objects with names into a level in Blender, and read them with `parts`:

```blood
let level = g.read_model("level.glb", b2d.Reading { parts: true })?
let rest = level.stance()
for name in level.bones() {
    if !name.starts_with("chest") { continue }
    if level.bone(name) is .Some(i) {
        // Its place and its turn, for a level that stands at (0, 0, 0).
        let at = rest.grip(level, i, b2d.Place3 {})
        x += at.at.x
    }
}
```

`load_shape` reads only the triangles, without images and without the graphics card. Use it to add a model to a larger mesh, or to let a ray hit it.

## What b2d reads

- Triangles, also as strips and fans, and in small or packed numbers (`KHR_mesh_quantization`, `EXT_meshopt_compression`, and sequential `KHR_draco_mesh_compression`).
- Skeletons and clips. When more than four bones pull at a corner, b2d takes the four strongest.
- The colour, the image and the light of each material, and whether it shows both sides. Colours of corners also work.
- With `fine` in the `Look`: bumps, metal, how rough a surface is, ambient occlusion (`occlusionTexture` packed into ORM `surface` or baked from `TEXCOORD_1`), and images of light. [Real surfaces](3d.md) tells what they do.
- Images as PNG, JPEG or WebP. An image that is larger than 4096 pixels becomes smaller.
- Many copies of a mesh at one node, hidden nodes, embedded cameras (`m.cameras()`), embedded lights (`KHR_lights_punctual`, `m.lights()`), and several scenes.

What it does not read:

- Advanced Edgebreaker-only `KHR_draco_mesh_compression` profiles not using sequential encoding. Export with sequential Draco or `EXT_meshopt_compression`.

A broken file gives `Error.BadModel` with the reason. It never stops the game.

## Make it quick

b2d joins equal corners, puts the triangles into an order that the graphics card likes, and joins all parts with the same material. A file with few materials is then a few draws.

- Use one image for many things, with a small field for each colour, or colours in the corners.
- Large images take most of the time when a file loads. Images with 1024 pixels are enough for most things.
- b2d draws only the front of a closed thing, also when its material shows both sides.
- For a mesh that the game makes, call `tidy` one time before `make_mesh`:

```blood
let hill = b2d.Shape3.ball(4.0, 80)
hill.tidy()
let mesh = g.make_mesh(hill, b2d.Look {})
```

## IK, root motion & 2D blend spaces

- **2-bone IK & look-at IK:** `stance.reach(model, hand, target, pole)` solves 2-bone IK; `stance.aim_bone(model, head, target, forward, weight)` smoothly aims any bone toward a target.
- **Root motion:** `model.root_delta(clip, root_bone, prev_time, cur_time)` extracts `(V3, Turn)` displacement deltas across looping clip boundaries.
- **2D locomotion blend spaces:** `stance.blend_2d(model, [(idle, 0.0, 0.0), (walk, 0.0, 1.0), (strafe, 1.0, 0.0)], move_x, move_y, time, 1.0)` blends directional locomotion clips smoothly.
- **Skeleton introspection:** `model.bone_count()`, `model.bone_parent(bone)`, `model.bone_name(bone)`, and `stance.bone_turn(model, bone)`.
