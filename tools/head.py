#!/usr/bin/env python3
"""head.py FOLDER > native/head.h: how a head changes a sound from each direction, as filters for the right ear.

FOLDER holds the diffuse-field equalized measurements of the KEMAR head by Bill Gardner and Keith Martin, MIT Media Lab 1994:
https://sound.media.mit.edu/resources/KEMAR/diffuse.tar.Z. Needs numpy.
The filters have no delay. The engine calculates the time between the ears itself, so it can mix neighbouring directions."""
import glob, os, re, sys, wave
import numpy as np
TAPS, N = 48, 512
def near(files, az): return min(files, key=lambda f: abs(f[0] - az))[1]
rows = {}
for f in glob.glob(os.path.join(sys.argv[1], '**', 'H*e*a.*'), recursive=True):
    el, az = map(int, re.match(r'H(-?\d+)e(\d+)a', os.path.basename(f)).groups())
    if f.endswith('.wav'):
        w = wave.open(f); d = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, 2)
    else: d = np.fromfile(f, '>i2').reshape(-1, 2)
    rows.setdefault(el, []).append((az, np.abs(np.fft.rfft(d / 32768.0, N, axis=0)) + 1e-5))
hz = np.fft.rfftfreq(N, 1 / 44100)
def right_ear(el, az):
    """The files have the sources on the right side. The left ear there is the right ear for a source on the left."""
    az %= 360
    return near(rows[el], az)[:, 1] if az <= 180 else near(rows[el], 360 - az)[:, 0]
def shelf(db, at): return 10 ** (db / 20 / (1 + (at / np.maximum(hz, 1)) ** 2))
mags = np.zeros((19, 36, N // 2 + 1))
for i, el in enumerate(range(-90, 91, 10)):
    for j in range(36):
        if el >= -40: m = right_ear(el, j * 10)
        else:
            # Nobody measured under the head. There all directions become one, and the body takes the high tones.
            k = (-40 - el) / 50
            low = np.exp(np.mean([np.log(right_ear(-40, a * 10)) for a in range(36)], axis=0))
            m = np.exp((1 - k) * np.log(right_ear(-40, j * 10)) + k * np.log(low))
        # Each person has other ears, so a little more of what all of them share: clear from above, dull from below and from behind.
        up = np.sin(np.radians(el)); back = max(0, -np.cos(np.radians(j * 10))) * np.cos(np.radians(el))
        m = m * shelf(3.0 * up if up > 0 else 7.0 * up, 4500) * shelf(-3.0 * back, 3500)
        # Neighbours in the frequencies become smooth, or the short filter cannot hold them.
        s = np.array([np.exp(np.mean(np.log(m[max(0, int(b / 1.09)):int(b * 1.09) + 1]))) for b in range(len(m))])
        s[0] = s[1]; mags[i, j] = s
hear = (hz > 200) & (hz < 12000)
mags /= np.sqrt(np.mean(mags[:, :, hear] ** 2))
out = np.zeros((19, 36, TAPS))
for i in range(19):
    for j in range(36):
        # A filter with these strengths and the least delay.
        c = np.fft.irfft(np.log(mags[i, j])); c[1:N // 2] *= 2; c[N // 2 + 1:] = 0
        h = np.fft.irfft(np.exp(np.fft.rfft(c)))[:TAPS]
        h[-12:] *= np.cos(np.linspace(0, np.pi / 2, 12)) ** 2; out[i, j] = h
assert np.abs(out).max() < 3.99
q = np.round(out * 8192).astype(int)
print('/* Made by tools/head.py from the KEMAR measurements of Bill Gardner and Keith Martin, MIT Media Lab 1994. See NOTICE. */')
print('/* The right ear: 19 heights from -90 to 90 degrees, 36 sides (0 is in front, 9 is on the right), %d numbers with 8192 as 1. */' % TAPS)
print('#define HEAD_TAPS %d\nstatic const short HEAD[19][36][HEAD_TAPS] = {' % TAPS)
for i in range(19): print('{' + ',\n'.join('{' + ','.join(map(str, q[i, j])) + '}' for j in range(36)) + '},')
print('};')
