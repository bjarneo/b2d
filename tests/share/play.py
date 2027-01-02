#!/usr/bin/env python3
"""Show a game without a window of its own, as `docs/tools.md` says: play.py PROGRAM. It looks at the pictures and plays with all keys.
A computer without a graphics card cannot do it. Then the game must say so and end, and the test says it too."""
import array, mmap, os, re, select, shutil, socket, struct, subprocess, sys, tempfile, time
from urllib.parse import unquote

program = os.path.abspath(sys.argv[1])
# The size in pixels has room at the end of a row, and the scale of the desktop is not 1.
WIDE, HIGH, SCALE = 330, 250, 2


class Game:
    def __init__(self, through=(), room=0, said=None, **more):
        """`through` is a program that starts the game, `room` is the place for messages that nobody read, and `said` is a file for its log."""
        self.socket, theirs = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
        if room: theirs.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, room)
        heard, self.words = os.pipe()
        env = dict(os.environ, B2D_SHARE=str(theirs.fileno()), B2D_SIZE=f'{WIDE}x{HIGH}', B2D_SCALE=str(SCALE), B2D_LIVE=f'/dev/fd/{heard}', B2D_THINGS='1', **more)
        # No driver has a name here. The game must find the way without a window itself.
        env.pop('SDL_VIDEO_DRIVER', None)
        self.program = subprocess.Popen([*through, program], env=env, pass_fds=(theirs.fileno(), heard), stderr=said)
        theirs.close(); os.close(heard)
        self.lines, self.sizes, self.buffers, self.rumbles, self.shown = 0, 0, None, [], None

    def hear(self, wait=5):
        assert select.select([self.socket], [], [], wait)[0], 'the game says nothing'
        data, extra, *_ = self.socket.recvmsg(1 << 18, 256)
        files = array.array('i')
        for _, _, body in extra: files.frombytes(body[:len(body) // 4 * 4])
        return data.decode(), list(files)

    def next(self):
        """The next picture: its buffer, and all its words by their names."""
        if self.shown: self.socket.send(b'free ' + self.shown.encode()); self.socket.send(b'next'); self.shown = None
        while True:
            text, files = self.hear()
            if text.startswith('BUFFERS'):
                self.sizes += 1
                number, wide, high, stride, offset, form = re.fullmatch(r'BUFFERS (\d+) (\d+)x(\d+) stride=(\d+) offset=(\d+) format=(\d+)', text).groups()
                assert int(form) == struct.unpack('<I', b'AR24')[0] and len(files) == 3
                if self.buffers:
                    for f in self.buffers['files']: os.close(f)
                self.buffers = dict(number=number, wide=int(wide), high=int(high), stride=int(stride), offset=int(offset), files=files)
            elif text.startswith('PICTURE'):
                _, name, *words = text.split(' ')
                number, at = name.split(':')
                assert number == self.buffers['number']
                self.shown, self.at, self.all = name, int(at), words
                self.things = {unquote(w[1:].rsplit('=', 1)[0]): w.rsplit('=', 1)[1] for w in words if w.startswith('X')}
                self.says = dict(w.split('=') for w in words if not w.startswith('X'))
                return self
            elif text.startswith('RUMBLE'): self.rumbles.append(text)
            else: raise SystemExit(text)

    def say(self, words):
        """Say something, and give the first picture after it."""
        os.write(self.words, words.encode() + b'\n'); self.lines += 1
        while int(self.next().says['heard']) < self.lines: pass
        return self

    def colour(self, x, y):
        b = self.buffers
        with mmap.mmap(b['files'][self.at], b['offset'] + b['stride'] * b['high'], prot=mmap.PROT_READ) as m:
            i = b['offset'] + y * b['stride'] + x * 4
            return '%02X%02X%02X %d' % (m[i + 2], m[i + 1], m[i], m[i + 3])

    def thing(self, start):
        return next((name[len(start) + 1:] for name in self.things if name.startswith(start + ' ')), None)

    def down(self): return next(name for name in self.things if name.split(' ')[0] == 'down').split(' ')[1:]


def same(a, b): assert a == b, f'{a} is not {b}'


def cannot(why, **how):
    """The game says why it does not work, and it ends."""
    g = Game(**how)
    text = g.hear(20)[0]
    assert text.startswith('NO ') and why in text, text
    same(g.program.wait(20), 3)


# A number that is no socket, and a file that is none: the game ends and does not play where nobody sees it.
for way in ('77', '1', 'x'):
    same(subprocess.run([program], env=dict(os.environ, B2D_SHARE=way), stderr=subprocess.DEVNULL, timeout=20).returncode, 3)

# A computer without a graphics card, and a driver that draws without it.
if shutil.which('bwrap'): cannot('/dev/dri', through=('bwrap', '--bind', '/', '/', '--dev', '/dev', '--proc', '/proc'))
else: print('without bwrap, nobody tests a computer without a graphics card')
if os.path.exists('/dev/dri'): cannot('no graphics card does', LIBGL_ALWAYS_SOFTWARE='1')

g = Game()
text, files = g.hear()
if text.startswith('NO ') or not text:
    assert g.program.wait(20) != 0
    print('this computer cannot share pictures:', text[3:] or 'the game did not start')
    if os.path.exists('/dev/dri/renderD128') and os.access('/dev/dri/renderD128', os.R_OK | os.W_OK): print('but it has a graphics card', file=sys.stderr)
    sys.exit(0)
for f in files: os.close(f)
g.program.kill(); g.program.wait()

g = Game()
for _ in range(3): g.next()
same([g.buffers['wide'], g.buffers['high']], [WIDE, HIGH])
same(g.thing('view'), '165.0 125.0')
same(g.things['Green'], '290,0,40,20')
same(g.things['Size'], '1:0.5:2')
same([g.colour(5, 5), g.colour(WIDE - 5, 5), g.colour(5, HIGH - 5), g.colour(WIDE - 5, HIGH - 5), g.colour(WIDE // 2, HIGH // 2)], ['FF0000 255', '00FF00 255', '0000FF 255', '808080 255', '000000 255'])

# Each key by its name in `b2d.Key`, down and up again.
keys = re.findall(r'\("(\w+)", \.\1\)', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'src/share.blood')).read())
same(len(keys), 80)
for key in keys:
    # These four do something in this game.
    if key in ('F9', 'F10', 'F11', 'F12'): continue
    same(g.say('+' + key).down(), [key])
    same(g.say('-' + key).down(), [])
same(g.say('+Return +Up').down(), ['Enter', 'Up'])
same(g.say('-Return -Up').down(), [])
# The mouse: its place in the units of the desktop, its buttons and both ways of its wheel.
same(g.say('@80,60 +click +second').down(), ['left', 'right'])
same(g.thing('mouse'), '80.0 60.0 80.0 60.0 0.0 0.0')
same(g.say('-click -second +middle +back +forward wheel:2,-1').down(), ['middle', 'back', 'forward'])
same(g.thing('mouse'), '80.0 60.0 0.0 0.0 2.0 -1.0')
same(g.say('by@3,-4 by@1,1 -middle -back -forward').thing('mouse'), '80.0 60.0 4.0 -3.0 0.0 0.0')
# Four gamepads.
same([g.thing(f'pad {i}') for i in range(4)], [None] * 4)
same(g.say('+pad:A stick2:1,0 look:0,-1 trigger4:0.5,1 pad3:Start').thing('pad 0'), 'A 0.0 0.0 0.0 -1.0 0.0 0.0')
same([g.thing(f'pad {i}') for i in range(1, 4)], ['1.0 0.0 0.0 0.0 0.0 0.0', '0.0 0.0 0.0 0.0 0.5 1.0', 'Start 0.0 0.0 0.0 0.0 0.0 0.0'])
g.say('pad2:B').next()
same(g.rumbles, ['RUMBLE 2 0.500 0.500 250'])
# All of it goes up at once, and what comes after the word stays.
g.say('+W +click')
same(g.say('release +W +S').down(), ['S', 'W'])
same([g.thing(f'pad {i}') for i in (0, 1, 3)], ['0.0 0.0 0.0 0.0 0.0 0.0'] * 3)
# The player goes to another window and comes back. The game knows it, and nothing stays down.
same(g.thing('player'), 'here')
same([g.say('away').thing('player'), g.down(), g.say('').thing('player')], ['away', [], 'away'])
same([g.say('front').thing('player'), g.down()], ['here', []])
same([g.say('+W').down(), g.say('-W +click away front +S').down(), g.thing('player')], [['W'], ['S'], 'here'])
g.say('release')
# The second gamepad goes away. Its place is the last one.
places = sorted(name for name in g.things if name.startswith('pad '))
same(len(places), 4)
g.say('-pad2:')
same(len([name for name in g.things if name.startswith('pad ')]), 3)
# Text arrives only while the game asks for it, as in a window.
same(g.say('text:no').thing('typed'), None)
same(g.say('F9').next().next().next().says.get('types'), '1')
long = "It's 100% æøå " * 9
same(g.say('text:' + ''.join(c if c.isalnum() else ''.join('%%%02X' % b for b in c.encode()) for c in long)).thing('typed'), long)
# What the mouse pointer looks like.
same([g.says.get('mouse'), g.says.get('cursor')], [None, None])
g.say('F11').next(); g.next()
same([g.says.get('mouse'), g.says.get('cursor')], ['hidden', '1'])
g.say('F10').next(); g.next()
same(g.says.get('mouse'), 'caught')
# Another size while the game runs.
g.say('size:500x300:1.25')
same([g.buffers['wide'], g.buffers['high'], g.thing('view')], [500, 300, '400.0 240.0'])
same([g.colour(5, 5), g.colour(495, 5), g.colour(5, 295)], ['FF0000 255', '00FF00 255', '0000FF 255'])
same(g.say('size:0x9 size:40000x2 size:x').thing('view'), '400.0 240.0')
# Nobody reads the messages, so the new size does not work. The game still draws in the last size, and it tries the new one again. The
# first size is the one that needs care, because the window that nobody sees has its surface.
for size, (wide, high) in ((None, (WIDE, HIGH)), ('size:500x300:1.25', (500, 300))):
    with tempfile.TemporaryFile() as said:
        f = Game(room=4608, said=said)
        for _ in range(3): f.next()
        if size: f.say(size)
        sizes = f.sizes
        # Each gamepad shakes in each frame, until the socket is full.
        for _ in range(12):
            os.write(f.words, b' '.join(b'+pad%d:B -pad%d:B' % (p, p) for p in range(1, 5)) + b'\n')
            f.lines += 1
            time.sleep(0.06)
        os.write(f.words, b'size:640x360:1 +Space\n')
        f.lines += 1
        time.sleep(0.4)
        while int(f.next().says['heard']) < f.lines: pass
        said.seek(0)
        assert b'no pictures of 640x360 yet: nobody takes the pictures' in said.read()
        # This picture is from before the next try, or from after it on a slow computer.
        if f.sizes == sizes: same([f.buffers['wide'], f.buffers['high'], f.colour(wide // 2, high // 2)], [wide, high, 'FFFF00 255'])
        until = time.monotonic() + 9
        while f.sizes == sizes and time.monotonic() < until: f.next()
        same([f.sizes, f.buffers['wide'], f.buffers['high'], f.thing('view')], [sizes + 1, 640, 360, '640.0 360.0'])
        same([f.colour(320, 180), f.colour(635, 5)], ['FFFF00 255', '00FF00 255'])
        same(f.say('-Space').colour(320, 180), '000000 255')
        f.program.kill(); f.program.wait()
# Numbers and the hold.
same(g.say('tune:Size=1.5').things['Size'], '1.5:0.5:2')
now = lambda: float(g.thing('time'))
g.say('hold'); was = now()
for _ in range(20): g.next()
assert now() - was < 1, 'time goes on in a hold'
was = now(); g.say('go')
# The clock is the real one, and the game goes on when nobody takes its pictures.
start, was = time.monotonic(), now()
time.sleep(0.5)
# The first ones waited for this program.
for _ in range(5): g.next()
took, went = (time.monotonic() - start) * 1000, now() - was
assert abs(took - went) < 120, f'{went} ms of the game are {took} ms'
chance = g.thing('chance')
# The game ends by itself, and when the other program goes away.
os.write(g.words, b'F12\n')
same(g.program.wait(10), 0)
h = Game(); h.next()
assert h.thing('chance') != chance, 'chance is the same in each game'
h.socket.close()
same(h.program.wait(10), 0)
print('a shared game works')
