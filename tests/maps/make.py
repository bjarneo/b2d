#!/usr/bin/env python3
"""Write one small map in all the ways that the editor Tiled can write it. make.py FOLDER"""
import base64, gzip, json, os, shutil, struct, subprocess, sys, zlib
out = sys.argv[1]
os.makedirs(out, exist_ok=True)
T, W, H = 16, 40, 30
MIRROR, FLIP, TURN = 1 << 31, 1 << 30, 1 << 29


def png(name, w, h, at):
    raw = b''.join(b'\0' + b''.join(bytes(at(x, y)) for x in range(w)) for y in range(h))
    part = lambda kind, d: struct.pack('>I', len(d)) + kind + d + struct.pack('>I', zlib.crc32(kind + d))
    open(f'{out}/{name}', 'wb').write(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + part(b'IDAT', zlib.compress(raw)) + part(b'IEND', b''))


# 8 by 2 tiles, with a border of 1 pixel and 2 pixels between them. The space is red: no picture may show it.
def tile(n, x, y):
    if n == 0: return (92, 158, 84, 255) if (x * 7 + y * 5) % 11 else (120, 184, 98, 255)
    if n == 1: return (124, 92, 66, 255) if (x * 3 + y * 7) % 13 else (98, 70, 52, 255)
    if n == 2:  # A letter that has no two sides alike.
        ink = x in (4, 5) and 2 <= y <= 13 or y in (2, 3) and 4 <= x <= 12 or y in (7, 8) and 4 <= x <= 9
        return (250, 240, 200, 255) if ink else (60, 72, 104, 255)
    if n in (3, 4, 5): return (52, 120, 190, 255) if (x + y * 2 + n * 5) % 16 > 3 else (150, 208, 240, 255)
    if n == 6: return (170, 172, 180, 255) if x + y >= 15 else (0, 0, 0, 0)  # A slope.
    if n == 7: return (230, 190, 80, 255) if (x - 8) ** 2 + (y - 8) ** 2 < 36 else (0, 0, 0, 0)
    return (200, 80 + n * 8, 160, 255)


def sheet(x, y):
    c, r = (x - 1) // 18, (y - 1) // 18
    if x < 1 or y < 1 or (x - 1) % 18 > 15 or (y - 1) % 18 > 15 or c > 7 or r > 1: return (255, 0, 0, 255)
    return tile(r * 8 + c, (x - 1) % 18, (y - 1) % 18)


png('tiles.png', 1 + 8 * 18, 1 + 2 * 18, sheet)
png('hills.png', 64, 48, lambda x, y: (70, 84, 120, 255) if y > 24 + ((x * 5) % 64) // 8 else (0, 0, 0, 0))

ground = [[0] * W for _ in range(H)]
for y in range(H):
    for x in range(W):
        if y >= 22 + (x > 28) * 3: ground[y][x] = 1 if y == 22 + (x > 28) * 3 else 2
        if 10 <= x < 16 and 22 <= y < 25: ground[y][x] = 4
        if x in (0, W - 1): ground[y][x] = 2
ground[21][20] = 7
ground[21][24] = 7 | MIRROR
turned = [[0] * W for _ in range(H)]
for i in range(8):
    turned[4][4 + i * 2] = 3 | (MIRROR if i & 1 else 0) | (FLIP if i & 2 else 0) | (TURN if i & 4 else 0)
flat = lambda g: [t for row in g for t in row]
FACTS = [('gravity', 'float', '9.5'), ('night', 'bool', 'true'), ('sky', 'color', '#ff102040'), ('note', 'string', 'two\nlines & "more"')]


def bytes_of(cells): return struct.pack(f'<{len(cells)}I', *cells)


def packed(cells, how):
    b = bytes_of(cells)
    if how == 'zlib': b = zlib.compress(b)
    if how == 'gzip': b = gzip.compress(b)
    if how == 'zstd': b = subprocess.run(['zstd', '-q', '-c'], input=b, capture_output=True, check=True).stdout
    return base64.b64encode(b).decode()


def esc(s): return s.replace('&', '&amp;').replace('"', '&quot;').replace('\n', '&#10;')


def facts_xml(all): return '<properties>' + ''.join(f'<property name="{n}" type="{t}" value="{esc(v)}"/>' for n, t, v in all) + '</properties>'


TILES_XML = '''<tile id="3"><animation><frame tileid="3" duration="200"/><frame tileid="4" duration="200"/><frame tileid="5" duration="200"/></animation></tile>
 <tile id="1" type="earth"><properties><property name="solid" type="bool" value="true"/></properties></tile>
 <tile id="0"><objectgroup draworder="index"><object id="1" x="0" y="0" width="16" height="16"/></objectgroup></tile>
 <tile id="6" class="slope"><objectgroup><object id="1" x="0" y="16"><polygon points="0,0 16,0 16,-16"/></object></objectgroup></tile>'''
HEAD = f'name="small" tilewidth="{T}" tileheight="{T}" tilecount="16" columns="8" spacing="2" margin="1"'
IMAGE = '<image source="tiles.png" width="145" height="37"/>'
open(f'{out}/tiles.tsx', 'w').write(f'<?xml version="1.0" encoding="UTF-8"?>\n<tileset version="1.10" {HEAD}>\n {IMAGE}\n {TILES_XML}\n</tileset>\n')
OBJECTS_XML = '''<object id="1" name="start" type="hero" x="48" y="320"><point/></object>
  <object id="2" name="coin" gid="8" x="200" y="300" width="32" height="32" rotation="0"/>
  <object id="3" name="leaning" gid="3" x="300" y="300" width="16" height="16" rotation="45"/>
  <object id="4" name="door" class="door" x="400" y="352" width="24" height="32"><properties><property name="to" value="cave"/><property name="cost" type="int" value="12"/><property name="lock" type="class" propertytype="Lock"><properties><property name="open" type="bool" value="false"/></properties></property></properties></object>
  <object id="5" name="way" x="100" y="100"><polyline points="0,0 50,10 100,-20.5"/></object>
  <object id="6" name="pond" x="10" y="20" width="30" height="40"><ellipse/></object>
  <object id="7" name="sign" x="10" y="20" width="80" height="20"><text wrap="1">Hello &lt;you&gt;</text></object>'''


def tmx(name, how, chunks=False, inside=False):
    def data(g):
        if how == 'tags': return '<data>' + ''.join(f'<tile gid="{t}"/>' if t else '<tile/>' for t in flat(g)) + '</data>'
        attrs = 'encoding="csv"' if how == 'csv' else 'encoding="base64"' + (f' compression="{how}"' if how != 'base64' else '')
        text = lambda cells: '\n' + (',\n'.join(','.join(map(str, cells[i:i + 16])) for i in range(0, len(cells), 16)) if how == 'csv' else '   ' + packed(cells, how)) + '\n'
        if not chunks: return f'<data {attrs}>{text(flat(g))}</data>'
        parts = ''
        for cy in range(-1, 2):
            for cx in range(-1, 3):
                cells = [g[cy * 16 + y][cx * 16 + x] if 0 <= cy * 16 + y < H and 0 <= cx * 16 + x < W else 0 for y in range(16) for x in range(16)]
                if any(cells): parts += f'<chunk x="{cx * 16}" y="{cy * 16}" width="16" height="16">{text(cells)}</chunk>'
        return f'<data {attrs}>{parts}</data>'
    tiles = f'<tileset firstgid="1" {HEAD}>{IMAGE}{TILES_XML}</tileset>' if inside else '<tileset firstgid="1" source="tiles.tsx"/>'
    open(f'{out}/{name}', 'w').write(f'''<?xml version="1.0" encoding="UTF-8"?>
<map version="1.10" tiledversion="1.11.0" orientation="orthogonal" renderorder="right-down" width="{W}" height="{H}" tilewidth="{T}" tileheight="{T}" infinite="{int(chunks)}" backgroundcolor="#8fb4d8" nextlayerid="9" nextobjectid="9">
 {facts_xml(FACTS)}
 {tiles}
 <imagelayer id="1" name="hills" offsetx="0" offsety="250" parallaxx="0.5" repeatx="1"><image source="hills.png" width="64" height="48"/></imagelayer>
 <layer id="2" name="ground" width="{W}" height="{H}">
  {data(ground)}
 </layer>
 <group id="3" name="top" offsetx="8" offsety="16" opacity="0.5" tintcolor="#ffc0c0"><layer id="4" name="turned" width="{W}" height="{H}" opacity="0.8">{data(turned)}</layer></group>
 <objectgroup id="5" name="things">
  {OBJECTS_XML}
 </objectgroup>
 <layer id="6" name="hidden" width="{W}" height="{H}" visible="0">{data(ground)}</layer>
</map>
''')


def tmj(name, how, chunks=False, inside=False):
    facts = lambda all: [{'name': n, 'type': t, 'value': {'float': float, 'bool': lambda v: v == 'true'}.get(t, str)(v)} for n, t, v in all]
    code = lambda cells: cells if how == 'csv' else packed(cells, how)

    def layer(i, n, g, **more):
        l = dict(id=i, name=n, type='tilelayer', width=W, height=H, x=0, y=0, opacity=1, visible=True, **({} if how == 'csv' else {'encoding': 'base64', 'compression': '' if how == 'base64' else how}))
        l.update(more)
        if not chunks: l['data'] = code(flat(g)); return l
        l['chunks'] = []
        for cy in range(-1, 2):
            for cx in range(-1, 3):
                cells = [g[cy * 16 + y][cx * 16 + x] if 0 <= cy * 16 + y < H and 0 <= cx * 16 + x < W else 0 for y in range(16) for x in range(16)]
                if any(cells): l['chunks'].append(dict(x=cx * 16, y=cy * 16, width=16, height=16, data=code(cells)))
        return l
    box = lambda **more: dict(dict(id=1, name='', type='', rotation=0, visible=True, x=0, y=0, width=0, height=0), **more)
    tiles = dict(name='small', type='tileset', tilewidth=T, tileheight=T, tilecount=16, columns=8, spacing=2, margin=1, image='tiles.png', imagewidth=145, imageheight=37, tiles=[
        dict(id=3, animation=[dict(tileid=3, duration=200), dict(tileid=4, duration=200), dict(tileid=5, duration=200)]),
        dict(id=1, type='earth', properties=[dict(name='solid', type='bool', value=True)]),
        dict(id=0, objectgroup=dict(type='objectgroup', objects=[box(width=16, height=16)])),
        dict(id=6, type='slope', objectgroup=dict(type='objectgroup', objects=[box(y=16, polygon=[dict(x=0, y=0), dict(x=16, y=0), dict(x=16, y=-16)])]))])
    json.dump(tiles, open(f'{out}/tiles.tsj', 'w'))
    objects = [box(id=1, name='start', type='hero', x=48, y=320, point=True), box(id=2, name='coin', gid=8, x=200, y=300, width=32, height=32), box(id=3, name='leaning', gid=3, x=300, y=300, width=16, height=16, rotation=45),
               box(id=4, name='door', type='door', x=400, y=352, width=24, height=32, properties=[dict(name='to', type='string', value='cave'), dict(name='cost', type='int', value=12), dict(name='lock', type='class', propertytype='Lock', value=dict(open=False))]),
               box(id=5, name='way', x=100, y=100, polyline=[dict(x=0, y=0), dict(x=50, y=10), dict(x=100, y=-20.5)]), box(id=6, name='pond', x=10, y=20, width=30, height=40, ellipse=True), box(id=7, name='sign', x=10, y=20, width=80, height=20, text=dict(text='Hello <you>', wrap=True))]
    json.dump(dict(type='map', version='1.10', orientation='orthogonal', renderorder='right-down', width=W, height=H, tilewidth=T, tileheight=T, infinite=chunks, backgroundcolor='#8fb4d8', properties=facts(FACTS), tilesets=[dict(tiles, firstgid=1) if inside else dict(firstgid=1, source='tiles.tsj')], layers=[
        dict(id=1, name='hills', type='imagelayer', image='hills.png', offsetx=0, offsety=250, parallaxx=0.5, repeatx=True, opacity=1, visible=True), layer(2, 'ground', ground),
        dict(id=3, name='top', type='group', offsetx=8, offsety=16, opacity=0.5, visible=True, tintcolor='#ffc0c0', layers=[layer(4, 'turned', turned, opacity=0.8)]),
        dict(id=5, name='things', type='objectgroup', visible=True, opacity=1, objects=objects), layer(6, 'hidden', ground, visible=False)]), open(f'{out}/{name}', 'w'))


ways = ['csv', 'base64', 'zlib', 'gzip'] + (['zstd'] if shutil.which('zstd') else [])
for how in ways:
    tmx(f'{how}.tmx', how)
    tmj(f'{how}.tmj', how)
tmx('tags.tmx', 'tags', inside=True)
tmx('endless.tmx', 'csv', chunks=True)
tmx('endless2.tmx', 'zlib', chunks=True, inside=True)
tmj('endless.tmj', 'csv', chunks=True, inside=True)
tmj('endless2.tmj', 'gzip', chunks=True)
# Broken ones. Each must give an error, and must not stop the program.
good = open(f'{out}/zlib.tmx').read()
bad = {'half': good[:len(good) // 2], 'nothing': '', 'number': '12', 'far': '<map width="9" height="9" tilewidth="16" tileheight="16" infinite="1"><layer><data encoding="csv"><chunk x="-900000" y="0" width="16" height="16">1</chunk><chunk x="900000" y="900000" width="16" height="16">1</chunk></data></layer></map>',
       'large': '<map width="4000000000" height="4000000000" tilewidth="16" tileheight="16"/>', 'zero': '<map width="4" height="4" tilewidth="0" tileheight="16"/>', 'hex': good.replace('orthogonal', 'hexagonal'), 'text': good.replace('compression="zlib">\n   e', 'compression="zlib">\n   *'),
       'wrong': good.replace('compression="zlib"', 'compression="gzip"'), 'lost': good.replace('tiles.tsx', 'none.tsx'), 'first': good.replace('firstgid="1"', 'firstgid="0"')}
for n, s in bad.items(): open(f'{out}/bad-{n}.tmx', 'w').write(s)
# Strange ones that still are maps.
open(f'{out}/odd-empty.tmx', 'w').write('<map width="0" height="0" tilewidth="16" tileheight="16"/>')
open(f'{out}/odd-short.tmx', 'w').write(good.split('<layer')[0] + '<layer name="ground"><data encoding="csv">1,2,99,4294967295,99999999999999</data></layer><layer name="none"/><objectgroup><object gid="77" x="1e30"/><object><polygon points="1,2 x 3"/></object></objectgroup></map>')
print(' '.join(f'{h}.tmx {h}.tmj' for h in ways) + ' tags.tmx endless.tmx endless2.tmx endless.tmj endless2.tmj')
