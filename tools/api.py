#!/usr/bin/env python3
"""Write docs/api.md from the comments in src/*.blood."""
import os, re
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAGES = [('game', 'Game and window'), ('paint', 'Drawing'), ('gfx2d', '2D textures, atlases, skeletons, normal lights and particles'), ('batch', 'Drawing: many things and layers'), ('text', 'Text'), ('locale', 'Localization, RTL, shaping, IME and accessibility'), ('target', 'Canvases, clipping and shaders'),
         ('input', 'Input'), ('touch', 'Touch screens'), ('action', 'Own keys'), ('widgets', 'Menus'), ('menu', 'Menus: look and place'),
         ('sprite', 'Animation and movement'), ('map', 'Maps of tiles'), ('path', 'Find ways'), ('navmesh', '3D: navigation meshes'), ('ecs', 'Optional ECS, pools and transform hierarchy'), ('ai', 'AI: FSM, behavior trees, perception, steering and crowds'), ('anim_graph', 'Animation state machines, 3D events and cutscene timelines'), ('night', 'Light and dark'),
         ('sound', 'Sound'), ('ear', 'Sound in 3D'), ('physics', 'Physics'), ('particles', 'Particles'),
         ('space', '3D: points, turns and places'), ('scene', '3D: scenes, light and meshes'), ('light', '3D: lamps'), ('effects', '3D: effects'), ('water', '3D: water'),
         ('shape3', '3D: shapes'), ('coat', '3D: textures'), ('ground', '3D: ground'), ('many', '3D: many things'), ('grains', '3D: particles'),
         ('draft', '3D: files'), ('tidy', '3D: the order of triangles'), ('model', '3D: models and figures'),
         ('shadow', '3D: shadows'), ('weather', '3D: sky, snow and shaders'), ('trail', '3D: trails'), ('solid3', '3D: physics'), ('walker', '3D: walkers'), ('car', '3D: cars'),
         ('ragdoll', '3D: ragdolls'), ('world3d', '3D: lightmaps, probes, LOD, Draco, streaming and terrain'), ('vr', 'Headsets'), ('vr_extra', 'Headsets: foveation, passthrough, anchors, grab and locomotion'), ('soft', 'Ropes and cloth'), ('debug', 'Debug visualizers and profiler'), ('devtools', 'Developer tools'), ('replay', 'Input replay'), ('http', 'HTTP client'),
         ('net', 'Network play'), ('netplay', 'Multiplayer simulation and replication'), ('voice', 'Voice chat'), ('message', 'Messages'), ('glide', 'Smooth movement of others'),
         ('jobs', 'Background jobs'), ('resources', 'Resource lifetime'), ('assets', 'Asset management'),
         ('state', 'Game states, fixed timestep and timers'), ('camera', 'Cameras and split-screen'),
         ('random', 'Random numbers'), ('save', 'Saved files'), ('android_services', 'Android optional services'), ('host', 'Files and errors')]
HIDDEN = re.compile(r'Raw[A-Z]|struct (Moved|Drawn|Event|Record|Pull|Skin|Put3|Walls|View3|Command|Beam3|Eye3|Grain3|Rules3|Stand3|Pose3)\b|extern service')
out = ['# Function reference', '', 'Every public name in b2d. `tools/api.py` writes this page from the source.', '',
       'A function that starts with `Game.` is called on the game: `Game.circle` is `g.circle(x, y, r)`.',
       'You do not write `mut` before `g`. Put `?` after a call that `fails`.', '']


def signature(l):
    """The part of a function that its caller needs."""
    head = re.split(r' needs \{| fails \{| \{', l)[0]
    return head[4:] + (' fails' if ' fails {' in l else '')


for name, title in PAGES:
    lines = open(f'{root}/src/{name}.blood').read().split('\n')
    out += [f'## {title}', '', '```text']
    doc, i = [], 0
    while i < len(lines):
        l = re.sub(r'^@inline ', '', lines[i])
        if l.startswith('///'):
            doc.append(l)
        elif l.startswith('pub ') and not HIDDEN.search(l):
            body = [signature(l)] if l.startswith('pub fn') else [re.sub(r'\{.*\bpriv\b.*\}', '{ .. }', l[4:])]
            if not l.startswith('pub fn') and l.rstrip().endswith('{'):
                notes = []
                while lines[i] != '}':
                    i += 1
                    if '///' in lines[i]: notes.append(lines[i]); continue
                    if ' priv ' not in ' ' + lines[i]: body += notes + [lines[i]]
                    notes = []
                if len(body) == 2: body = [body[0] + ' .. }']
            if (doc or len(body) > 1) and out[-1] not in ('```text', ''): out.append('')
            out += doc + body
            if len(body) > 1: out.append('')
            doc = []
        elif not l.startswith('@'):
            doc = []
        i += 1
    while out[-1] == '': out.pop()
    out += ['```', '']
open(f'{root}/docs/api.md', 'w').write('\n'.join(out).rstrip() + '\n')
