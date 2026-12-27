"""Makes rider.glb: a snowboarder with a skeleton and clips. Run it in Blender from a folder of its own:

    blender -b -P rider.py -- rider.glb

The figure looks at the camera and stands across its board, with its left foot in front. So the board points to its left side.
"""
import math, sys
import bpy
from mathutils import Matrix, Quaternion, Vector as V

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps = 30

# The parts of the body: where they start and end, and what holds them. z is up, and the front is -y.
BONES = [
    ("root", None, (0, 0, 0), (0, 0, 0.12)),
    ("board", "root", (0, 0, 0.03), (0.3, 0, 0.03)),
    ("hips", "root", (0, 0, 0.90), (0, 0, 1.03)),
    ("spine", "hips", (0, 0, 1.03), (0, -0.005, 1.22)),
    ("chest", "spine", (0, -0.005, 1.22), (0, 0, 1.45)),
    ("neck", "chest", (0, 0, 1.45), (0, -0.01, 1.54)),
    ("head", "neck", (0, -0.01, 1.54), (0, -0.01, 1.80)),
]
for side, s in (("L", 1), ("R", -1)):
    BONES += [
        (f"arm.{side}", "chest", (0.19 * s, 0, 1.40), (0.37 * s, 0.035, 1.18)),
        (f"elbow.{side}", f"arm.{side}", (0.37 * s, 0.035, 1.18), (0.51 * s, -0.03, 0.97)),
        (f"hand.{side}", f"elbow.{side}", (0.51 * s, -0.03, 0.97), (0.57 * s, -0.06, 0.86)),
        (f"leg.{side}", "hips", (0.10 * s, 0, 0.88), (0.21 * s, -0.07, 0.51)),
        (f"knee.{side}", f"leg.{side}", (0.21 * s, -0.07, 0.51), (0.27 * s, 0.02, 0.15)),
        (f"foot.{side}", f"knee.{side}", (0.27 * s, 0.02, 0.15), (0.29 * s, -0.14, 0.07)),
        # What the feet and the hands follow. These are not in the file.
        (f"~foot.{side}", "board", (0.27 * s, 0.02, 0.15), (0.29 * s, -0.14, 0.07)),
        (f"~hand.{side}", "root", (0.51 * s, -0.03, 0.97), (0.57 * s, -0.06, 0.86)),
    ]
data = bpy.data.armatures.new("rider")
rig = bpy.data.objects.new("rider", data)
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode="EDIT")
for name, up, a, b in BONES:
    e = data.edit_bones.new(name)
    e.head, e.tail = a, b
    if up:
        e.parent = data.edit_bones[up]
    e.use_deform = name[0] != "~"
bpy.ops.object.mode_set(mode="POSE")
for side in "LR":
    for low, end in (("knee", "foot"), ("elbow", "hand")):
        c = rig.pose.bones[f"{low}.{side}"].constraints.new("IK")
        c.target, c.subtarget, c.chain_count = rig, f"~{end}.{side}", 2
        c = rig.pose.bones[f"{end}.{side}"].constraints.new("COPY_ROTATION")
        c.target, c.subtarget = rig, f"~{end}.{side}"

# The body: rings of corners along a way. Each ring says which bones pull at it.
COLORS = {
    "jacket": (0.86, 0.10, 0.045), "stripe": (0.95, 0.90, 0.80), "pants": (0.035, 0.06, 0.16), "glove": (0.02, 0.022, 0.035), "boot": (0.05, 0.045, 0.06), "sole": (0.6, 0.6, 0.62),
    "skin": (0.80, 0.45, 0.30), "scarf": (0.02, 0.42, 0.45), "helmet": (0.93, 0.93, 0.90), "band": (0.02, 0.42, 0.45), "frame": (0.02, 0.022, 0.035), "glass": (1.0, 0.42, 0.03),
    "board": (0.95, 0.55, 0.03), "base": (0.02, 0.42, 0.45), "edge": (0.55, 0.58, 0.62), "mark": (0.02, 0.022, 0.035), "pack": (0.10, 0.20, 0.25),
}
names = list(COLORS)
points, faces, looks, pulls = [], [], [], []


def ring_tube(rings, parts=10, close=(True, True), front=V((0, -1, 0))):
    """rings: (middle, half width, half depth, bones, material). The width goes across, and the depth to the front."""
    first = len(points)
    n = len(rings)
    for i, (c, w, d, bones, _) in enumerate(rings):
        c = V(c)
        way = (V(rings[min(i + 1, n - 1)][0]) - V(rings[max(i - 1, 0)][0])).normalized()
        y = (front - way * front.dot(way)).normalized()
        x = way.cross(y)
        for k in range(parts):
            a = k / parts * math.tau
            points.append(c + x * (math.sin(a) * w) + y * (math.cos(a) * d))
            pulls.append(bones)
    for i in range(n - 1):
        for k in range(parts):
            a, b = first + i * parts + k, first + i * parts + (k + 1) % parts
            faces.append((a, b, b + parts, a + parts))
            looks.append(rings[i][4])
    for end, on in enumerate(close):
        if not on:
            continue
        at = first + (n - 1) * parts * end
        middle = sum((points[at + k] for k in range(parts)), V()) / parts
        points.append(middle)
        pulls.append(rings[-end][3])
        for k in range(parts):
            a, b = at + k, at + (k + 1) % parts
            faces.append((b, a, len(points) - 1) if end == 0 else (a, b, len(points) - 1))
            looks.append(rings[-end][4] if end == 0 else rings[n - 2][4])


def ball(c, size, bones, look, parts=12, rows=8, top=0.0, bottom=1.0, turn=None):
    """A ball, or the part of it from `top` to `bottom`."""
    first = len(points)
    c = V(c)
    turn = turn or Quaternion()
    for r in range(rows + 1):
        a = (top + (bottom - top) * r / rows) * math.pi
        for k in range(parts):
            b = k / parts * math.tau
            points.append(c + turn @ V((math.sin(a) * math.sin(b) * size[0], -math.sin(a) * math.cos(b) * size[1], math.cos(a) * size[2])))
            pulls.append(bones)
    for r in range(rows):
        for k in range(parts):
            a, b = first + r * parts + k, first + r * parts + (k + 1) % parts
            faces.append((a, a + parts, b + parts, b))
            looks.append(look)


def mix(a, b, k):
    return {a: 1 - k, b: k}


# The jacket: from the hem, which is wide, to the collar.
ring_tube([
    ((0, 0, 0.80), 0.205, 0.165, {"hips": 1}, "jacket"), ((0, 0, 0.84), 0.215, 0.17, {"hips": 1}, "jacket"), ((0, 0, 0.98), 0.185, 0.145, {"hips": 1}, "jacket"),
    ((0, 0, 1.06), 0.175, 0.135, mix("hips", "spine", 0.6), "stripe"), ((0, 0, 1.12), 0.18, 0.138, {"spine": 1}, "jacket"), ((0, 0, 1.22), 0.195, 0.145, mix("spine", "chest", 0.5), "jacket"),
    ((0, 0, 1.33), 0.205, 0.145, {"chest": 1}, "jacket"), ((0, 0, 1.42), 0.185, 0.125, {"chest": 1}, "jacket"), ((0, 0, 1.475), 0.12, 0.105, {"chest": 1}, "jacket"), ((0, 0, 1.50), 0.09, 0.09, {"chest": 1}, "jacket"),
], parts=14)
# A hood that lies on the back, a scarf and a small bag.
ball((0, 0.10, 1.47), (0.135, 0.085, 0.075), {"chest": 1}, "jacket", 10, 6)
ball((0, -0.005, 1.515), (0.098, 0.098, 0.05), {"neck": 0.6, "chest": 0.4}, "scarf", 12, 6)
ring_tube([((0, 0.165, 1.02), 0.11, 0.05, {"spine": 1}, "pack"), ((0, 0.175, 1.06), 0.13, 0.07, {"spine": 1}, "pack"), ((0, 0.18, 1.24), 0.13, 0.075, {"chest": 1}, "pack"), ((0, 0.165, 1.36), 0.10, 0.05, {"chest": 1}, "pack")], parts=8)
# The head: a face, a helmet with a band, and goggles.
ball((0, -0.01, 1.655), (0.092, 0.105, 0.125), {"head": 1}, "skin", 12, 8)
ball((0, 0.005, 1.68), (0.122, 0.138, 0.142), {"head": 1}, "helmet", 14, 6, 0.0, 0.52)
ball((0, 0.005, 1.68), (0.124, 0.140, 0.143), {"head": 1}, "band", 14, 1, 0.40, 0.47)
ball((0, 0.03, 1.655), (0.118, 0.110, 0.115), {"head": 1}, "helmet", 14, 5, 0.42, 0.80, Quaternion((1, 0, 0), math.radians(24)))
ring_tube([((-0.098, -0.075, 1.665), 0.045, 0.02, {"head": 1}, "frame"), ((-0.055, -0.118, 1.665), 0.05, 0.022, {"head": 1}, "glass"), ((0, -0.132, 1.665), 0.046, 0.024, {"head": 1}, "glass"), ((0.055, -0.118, 1.665), 0.05, 0.022, {"head": 1}, "frame"), ((0.098, -0.075, 1.665), 0.045, 0.02, {"head": 1}, "frame")], parts=8)
for side, s in (("L", 1), ("R", -1)):
    arm, elbow, hand, leg, knee, foot = (f"{n}.{side}" for n in ("arm", "elbow", "hand", "leg", "knee", "foot"))
    ring_tube([
        ((0.13 * s, 0, 1.415), 0.07, 0.075, {"chest": 1}, "jacket"), ((0.19 * s, 0.003, 1.385), 0.082, 0.082, mix("chest", arm, 0.6), "jacket"), ((0.25 * s, 0.012, 1.325), 0.075, 0.076, {arm: 1}, "stripe"), ((0.28 * s, 0.017, 1.29), 0.072, 0.073, {arm: 1}, "jacket"),
        ((0.34 * s, 0.03, 1.215), 0.068, 0.07, mix(arm, elbow, 0.3), "jacket"), ((0.385 * s, 0.03, 1.155), 0.066, 0.068, mix(arm, elbow, 0.75), "jacket"), ((0.45 * s, 0.0, 1.06), 0.062, 0.062, {elbow: 1}, "jacket"), ((0.495 * s, -0.022, 0.99), 0.06, 0.06, {elbow: 1}, "jacket"), ((0.505 * s, -0.027, 0.975), 0.05, 0.05, {elbow: 1}, "jacket"),
    ], parts=9)
    ring_tube([((0.485 * s, -0.018, 1.005), 0.05, 0.05, {elbow: 1}, "glove"), ((0.515 * s, -0.033, 0.955), 0.05, 0.046, {hand: 1}, "glove"), ((0.545 * s, -0.048, 0.905), 0.056, 0.036, {hand: 1}, "glove"), ((0.572 * s, -0.06, 0.86), 0.044, 0.028, {hand: 1}, "glove"), ((0.58 * s, -0.065, 0.842), 0.02, 0.014, {hand: 1}, "glove")], parts=8)
    ball((0.52 * s, -0.085, 0.915), (0.022, 0.04, 0.026), {hand: 1}, "glove", 6, 4)
    ring_tube([
        ((0.085 * s, 0, 0.93), 0.10, 0.12, {"hips": 1}, "pants"), ((0.105 * s, -0.005, 0.85), 0.108, 0.125, mix("hips", leg, 0.6), "pants"), ((0.145 * s, -0.03, 0.72), 0.10, 0.108, {leg: 1}, "pants"), ((0.19 * s, -0.058, 0.57), 0.09, 0.096, mix(leg, knee, 0.3), "pants"),
        ((0.217 * s, -0.063, 0.47), 0.088, 0.094, mix(leg, knee, 0.75), "pants"), ((0.24 * s, -0.03, 0.33), 0.088, 0.09, {knee: 1}, "pants"), ((0.262 * s, 0.01, 0.20), 0.094, 0.096, {knee: 1}, "pants"), ((0.264 * s, 0.015, 0.175), 0.07, 0.075, {knee: 1}, "pants"),
    ], parts=10)
    # Boots, and what holds them on the board.
    ring_tube([((0.263 * s, 0.03, 0.24), 0.062, 0.07, {knee: 1}, "boot"), ((0.268 * s, 0.03, 0.15), 0.064, 0.082, {foot: 1}, "boot"), ((0.27 * s, 0.005, 0.10), 0.066, 0.12, {foot: 1}, "boot"), ((0.273 * s, -0.012, 0.062), 0.068, 0.145, {foot: 1}, "sole"), ((0.273 * s, -0.012, 0.045), 0.066, 0.143, {foot: 1}, "sole")], parts=12)
    ring_tube([((0.273 * s, -0.095, 0.045), 0.078, 0.022, {"board": 1}, "mark"), ((0.273 * s, -0.080, 0.105), 0.076, 0.022, {"board": 1}, "mark"), ((0.273 * s, -0.070, 0.118), 0.05, 0.018, {"board": 1}, "mark")], parts=8)
    ring_tube([((0.268 * s, 0.115, 0.045), 0.08, 0.018, {"board": 1}, "mark"), ((0.268 * s, 0.122, 0.21), 0.062, 0.016, {"board": 1}, "mark"), ((0.268 * s, 0.12, 0.27), 0.04, 0.014, {"board": 1}, "mark")], parts=8)

# The board: a long shape with round ends that bend up.
LONG, WIDE, STEPS = 0.79, 0.142, 26
top, low = [], []
for i in range(STEPS + 1):
    x = -LONG + 2 * LONG * i / STEPS
    k = abs(x) / LONG
    half = WIDE * (0.88 + 0.12 * k ** 2) if k < 0.80 else WIDE * 0.957 * math.sqrt(max(1 - ((k - 0.80) / 0.20) ** 2, 0.0)) + 0.004
    z = 0.018 + 0.105 * max((k - 0.70) / 0.30, 0) ** 2
    for q, (y, up) in enumerate(((-half, 0.0), (-half * 0.93, 0.016), (-half * 0.3, 0.018), (half * 0.3, 0.018), (half * 0.93, 0.016), (half, 0.0), (half * 0.5, -0.004), (-half * 0.5, -0.004))):
        points.append(V((x, y, z + up)))
        pulls.append({"board": 1})
first = len(points) - (STEPS + 1) * 8
for i in range(STEPS):
    for q in range(8):
        a, b = first + i * 8 + q, first + i * 8 + (q + 1) % 8
        faces.append((a, a + 8, b + 8, b))
        across = abs(i + 0.5 - STEPS / 2)
        top_look = "mark" if across > 10.5 else "stripe" if 8 < across <= 9 else "board"
        looks.append(("edge", top_look, "stripe" if across < 1.5 or 8 < across <= 9 else top_look, top_look, "edge", "base", "stripe" if int(i / 2) % 3 == 0 else "base", "base")[q])

mesh = bpy.data.meshes.new("rider")
mesh.from_pydata(points, [], faces)
for name in names:
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    shader = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Base Color"].default_value = (*COLORS[name], 1)
    m.use_backface_culling = True
    mesh.materials.append(m)
for p, look in zip(mesh.polygons, looks):
    p.material_index = names.index(look)
    p.use_smooth = True
mesh.validate()
import bmesh
b = bmesh.new()
b.from_mesh(mesh)
bmesh.ops.dissolve_degenerate(b, dist=1e-5, edges=b.edges)
b.to_mesh(mesh)
body = bpy.data.objects.new("body", mesh)
scene.collection.objects.link(body)
for name, *_ in BONES:
    if name[0] != "~":
        body.vertex_groups.new(name=name)
if len(mesh.vertices) != len(points):
    # Corners at the poles of the balls are gone: find each corner that is left by its place.
    from mathutils.kdtree import KDTree
    tree = KDTree(len(points))
    for i, p in enumerate(points):
        tree.insert(p, i)
    tree.balance()
    where = [tree.find(v.co)[1] for v in mesh.vertices]
else:
    where = range(len(points))
for i, k in enumerate(where):
    for name, w in pulls[k].items():
        body.vertex_groups[name].add([i], w, "REPLACE")
body.parent = rig
body.modifiers.new("rig", "ARMATURE").object = rig

# The clips. Each moment says where the hips, the hands and the board are against the rest, and how the body turns.
rest = {b.name: b.matrix_local.copy() for b in data.bones}


def pose(frame, hips=(0, 0, 0), lean=0, side=0, twist=0, head=(0, 0), left=(0, 0, 0), right=(0, 0, 0), board=(0, 0, 0), lift=0, tip=0):
    """Angles are in degrees, and places are in metres. `twist` turns the chest to the front of the board."""
    bones = rig.pose.bones

    def turn(name, *turns):
        q = Quaternion()
        for axis, a in turns:
            q = Quaternion(axis, math.radians(a)) @ q
        r = rest[name].to_quaternion()
        bones[name].rotation_mode = "QUATERNION"
        bones[name].rotation_quaternion = r.inverted() @ q @ r
        bones[name].keyframe_insert("rotation_quaternion", frame=frame)

    def move(name, by):
        bones[name].location = rest[name].to_quaternion().inverted() @ V(by)
        bones[name].keyframe_insert("location", frame=frame)

    X, Y, Z = V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1))
    move("hips", hips)
    turn("hips", (X, lean * 0.4), (Y, side * 0.4), (Z, twist * 0.25))
    turn("spine", (X, lean * 0.35), (Y, side * 0.3), (Z, twist * 0.35))
    turn("chest", (X, lean * 0.25), (Y, side * 0.3), (Z, twist * 0.40))
    turn("neck", (Z, head[0] * 0.3))
    turn("head", (X, head[1]), (Z, head[0] * 0.7))
    move("board", (0, 0, lift))
    turn("board", (X, board[0]), (Y, board[1]), (Z, board[2]))
    move("~hand.L", left)
    move("~hand.R", right)
    turn("~hand.L", (Y, -25 + tip))
    turn("~hand.R", (Y, 25 - tip))


def clip(name, moments):
    for b in rig.pose.bones:
        b.rotation_quaternion, b.location = Quaternion(), V()
    rig.animation_data_create()
    rig.animation_data.action = bpy.data.actions.new(name)
    for m in moments:
        pose(**m)
    action = rig.animation_data.action
    track = rig.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 0, action)
    rig.animation_data.action = None


ride = dict(hips=(0.0, 0.05, -0.17), lean=20, side=4, twist=32, head=(48, 6), left=(0.10, -0.10, -0.02), right=(-0.04, 0.10, 0.02))
clip("ride", [
    dict(frame=0, **ride),
    dict(frame=15, **{**ride, "hips": (0.012, 0.055, -0.195), "left": (0.11, -0.10, -0.045), "right": (-0.05, 0.11, 0.0)}),
    dict(frame=30, **{**ride, "hips": (0.0, 0.05, -0.165), "lean": 18, "left": (0.10, -0.09, 0.0), "right": (-0.04, 0.09, 0.035)}),
    dict(frame=46, **{**ride, "hips": (-0.012, 0.055, -0.20), "left": (0.09, -0.10, -0.05), "right": (-0.05, 0.10, 0.0)}),
    dict(frame=60, **ride),
])
clip("crouch", [dict(frame=f, hips=(0.0, 0.12, -0.40 - 0.01 * (f == 15)), lean=46, side=6, twist=30, head=(52, -18), left=(0.02, -0.22, -0.30), right=(0.02, 0.12, -0.22)) for f in (0, 15, 30)])
clip("toe", [dict(frame=f, hips=(0.0, -0.10, -0.24), lean=6, side=2, twist=36, head=(50, 4), left=(0.12, -0.18, 0.04), right=(-0.08, -0.04, 0.14), board=(16, 0, 0)) for f in (0, 10)])
clip("heel", [dict(frame=f, hips=(0.0, 0.20, -0.30), lean=40, side=2, twist=24, head=(50, -8), left=(0.08, -0.26, 0.02), right=(-0.04, -0.14, 0.06), board=(-17, 0, 0)) for f in (0, 10)])
air = dict(hips=(0.0, 0.10, -0.30), lean=30, side=0, twist=24, head=(46, -8), left=(0.20, -0.06, 0.28), right=(-0.20, 0.06, 0.34), board=(4, -6, 0), lift=0.05, tip=-40)
clip("air", [dict(frame=0, **air), dict(frame=15, **{**air, "left": (0.20, -0.02, 0.32), "right": (-0.21, 0.02, 0.30)}), dict(frame=30, **air)])
clip("grab", [dict(frame=f, hips=(0.0, 0.14, -0.40), lean=58, side=-8, twist=10, head=(40, -30), left=(0.18, 0.18, 0.42), right=(0.46, -0.13, -0.80), board=(8, 4, 0), lift=0.08, tip=-50) for f in (0, 15)])
clip("cheer", [dict(frame=f, hips=(0, 0.03, -0.10 - 0.05 * k), lean=4, twist=10, head=(20, -10), left=(-0.02, -0.06, 0.92 - 0.06 * k), right=(0.02, -0.06, 0.92 - 0.06 * k), tip=-150) for f, k in ((0, 0), (8, 1), (16, 0), (24, 1), (32, 0))])
for t in rig.animation_data.nla_tracks:
    t.mute = False
for b in rig.pose.bones:
    b.rotation_quaternion, b.location = Quaternion(), V()

out = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else sys.argv[-1]
bpy.ops.export_scene.gltf(
    filepath=out, export_format="GLB", export_animations=True, export_animation_mode="NLA_TRACKS", export_force_sampling=True, export_def_bones=True, export_optimize_animation_size=True,
    export_yup=True, export_apply=False, export_skins=True, export_texcoords=False, export_normals=True, export_materials="EXPORT", export_rest_position_armature=True,
)
print("corners", len(mesh.vertices), "triangles", sum(len(p.vertices) - 2 for p in mesh.polygons))
