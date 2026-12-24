"""Tell what is in a recording: loudness, and the strength of 440 and 880 Hz, for each side."""
import math, struct, sys
d = open(sys.argv[1], 'rb').read(); d = d[:len(d) // 4 * 4]
a = struct.unpack('<%dh' % (len(d) // 2), d); R = 44100; N = 4410
def part(s, hz):
    w = 2 * math.pi * hz / R
    return 2 * math.hypot(sum(v * math.cos(w * i) for i, v in enumerate(s)), sum(v * math.sin(w * i) for i, v in enumerate(s))) / len(s) / 32768
for t in range(0, len(a) // 2 // N, 2):
    o = []
    for c in (0, 1):
        s = a[t * N * 2 + c:(t + 1) * N * 2 + c:2]
        o.append('loud %.3f  440 Hz %.3f  880 Hz %.3f' % (max(map(abs, s)) / 32768, part(s, 440), part(s, 880)))
    print('%.1f s | left %s | right %s' % (t / 10, *o))
