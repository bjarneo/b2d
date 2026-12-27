#!/usr/bin/env python3
"""Compile every piece of Blood code in the documentation, and check the links."""
import glob, os, re, shutil, subprocess, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(root)
box = 'tests/.docs'
shutil.rmtree(box, ignore_errors=True)
START = '''    let ship = g.make_image(16, 16, Vec.filled<u8>(1024, 255))
    let sheet = g.make_image(64, 64, Vec.filled<u8>(16384, 255))
    let jump = g.make_sound(44100, 1, Vec.filled<i16>(100, 0))
    let drops = g.make_sound(44100, 1, Vec.filled<i16>(100, 0))
    let x: f32 = 0.0
    let y: f32 = 0.0
    let (player_x, player_y) = (0.0f32, 0.0f32)
    let score: u32 = 0
    let name: str = ""
    let colors: Vec<b2d.Color> = [b2d.hex(0xFF0000)]
'''
WORLD = '''    let w = b2d.World.open(0.0, 900.0)
    defer w.close()
    let hero = w.add_box(0.0, 0.0, 10.0, 10.0, b2d.Solid {})
    let a = w.add_box(0.0, 0.0, 10.0, 10.0, b2d.Solid {})
    let b = w.add_box(50.0, 0.0, 10.0, 10.0, b2d.Solid {})
'''
# A page about 3D has no picture and no player, so it needs less.
SPACE = '''    let x: f32 = 0.0
    let y: f32 = 0.0
    let camera = b2d.Camera3 {}
    let hand = b2d.v3(0.0, 1.0, 0.0)
    let bricks = g.make_image(16, 16, Vec.filled<u8>(1024, 255))
    let brick_bumps = g.make_image(16, 16, Vec.filled<u8>(1024, 128))
'''
SOLID = '''    let w = b2d.World3.open(b2d.v3(0.0, -9.81, 0.0))
    defer w.close()
    let a = w.add_box(b2d.v3(0.0, 0.0, 0.0), b2d.v3(1.0, 1.0, 1.0), b2d.Solid3 {})
    let b = w.add_box(b2d.v3(2.0, 0.0, 0.0), b2d.v3(1.0, 1.0, 1.0), b2d.Solid3 {})
    let hero = w.add_walker(b2d.v3(5.0, 0.0, 0.0), b2d.Walker {})
'''
NET = '''    let ship = g.make_image(16, 16, Vec.filled<u8>(1024, 255))
    let n = b2d.Net.open(b2d.Lan { game: "docs" })?
    defer n.close()
    let m = b2d.Message.new()
    let who: u32 = 1
'''
bad, parts, whole = 0, [], []
files = ['README.md', 'examples/README.md', 'skills/b2d/SKILL.md', *sorted(glob.glob('docs/*.md'))]
for f in files:
    text = open(f).read()
    for link in re.findall(r'(?:\]\(|(?:href|src|srcset)=")([^)#"]+)', text):
        if not link.startswith('http') and not os.path.exists(os.path.join(os.path.dirname(f), link)):
            print(f'{f}: no such file: {link}'); bad = 1
    for code in re.findall(r'^ *```blood\n(.*?)^ *```', text, re.M | re.S):
        if code.startswith('namespace'): whole.append((f, code))
        elif code.startswith('fn '): parts.append((f, code, True))
        else: parts.append((f, code, False))


def build(name, code):
    os.makedirs(f'{box}/{name}/src')
    open(f'{box}/{name}/package.blood', 'w').write(f'Package {{\n    name: "{name}"\n    src: "src"\n    entry: "{name}.main"\n    caps: []\n    deps: [Dep {{ name: "b2d", allow_ffi: true, caps: [] }}]\n}}\n')
    open(f'{box}/{name}/src/main.blood', 'w').write(code)


code = 'namespace doc_parts\n\n'
calls = ''
for i, (f, c, is_fn) in enumerate(parts):
    if is_fn: code += f'// {f}\n{c}\n'; continue
    space = f == 'docs/3d.md'
    first = SPACE if space else START + (SOLID if 'physics-3d' in f and 'World3.open(' not in c else WORLD if f == 'docs/physics.md' and 'World.open(' not in c else '')
    used = 'x, y, camera.eye, hand, bricks, brick_bumps' if space else 'ship, sheet, jump, drops, x, y, player_x, player_y, score, name.len(), colors.len()'
    space, net = f == 'docs/3d.md', f == 'docs/multiplayer.md'
    first = SPACE if space else NET if net else START + (WORLD if 'physics' in f and 'World.open(' not in c else '')
    used = 'x, y' if space else 'ship, who, m.len()' if net else 'ship, sheet, jump, drops, x, y, player_x, player_y, score, name.len(), colors.len()'
    space = f in ('docs/3d.md', 'docs/models.md')
    first = SPACE if space else START + (WORLD if 'physics' in f and 'World.open(' not in c else '')
    used = 'x, y' if space else 'ship, sheet, jump, drops, x, y, player_x, player_y, score, name.len(), colors.len()'
    code += f'// {f}\nfn part_{i}(mut g: b2d.Game) needs {{ b2d.Host }} fails {{ b2d.Error }} {{\n{first}{c}    let _ = ({used})\n}}\n\n'
    calls += f'        part_{i}(mut g)?\n'
code += f'pub fn main() fails {{ b2d.Error }} {{\n    provide {{ b2d.Host }} {{\n        let g = b2d.open(b2d.Setup {{}})?\n        defer g.close()\n{calls}    }}\n}}\n'
names = ['doc_parts']
build('doc_parts', code)
for i, (f, c) in enumerate(whole):
    n = f'doc_{i}'
    build(n, re.sub(r'^namespace \w+', f'namespace {n}', c))
    names.append(n)
keep = open('workspace.blood').read()
lock = open('package.lock').read()
try:
    open('workspace.blood', 'w').write(keep.replace('"tests/*"', '"tests/*", "tests/.docs/*"'))
    subprocess.run(['blood', 'pkg', 'lock'], capture_output=True)
    for n in names:
        r = subprocess.run(['blood', 'build', f'{n}.main', '--dev', '-o', f'{box}/{n}.out'], capture_output=True, text=True)
        if r.returncode: print(n, (r.stdout + r.stderr)[:1500]); bad = 1
finally:
    open('workspace.blood', 'w').write(keep)
    open('package.lock', 'w').write(lock)
    if not bad or '--clean' in sys.argv: shutil.rmtree(box, ignore_errors=True)
print(f'{len(parts)} parts and {len(whole)} games' + (': something is wrong' if bad else ' compile, and all links work'))
sys.exit(bad)
