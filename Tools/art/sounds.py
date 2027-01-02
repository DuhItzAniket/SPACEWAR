"""Original game sounds, made from maths. No recordings.

Usage: python sounds.py <output folder> [name ...]      for example: python sounds.py C:/SpaceWarArt/sounds S_Blaster

Space is silent: everything here is what the crew hears through a heavy ship, so lows, steel and air
in rooms, with little above 2 kHz in anything that repeats. Each sound is a function below, with its
own random numbers seeded from its name, so one can be changed without touching any other.

Every sound states how loud it must be in the game (LUFS, both speakers) at the volume the game
plays it with. The file is scaled to fit, so the volumes in the code stay easy round numbers.
table.json, written next to the files, tells the importer and the sound board all of this.
"""
import json
import os
import sys
import wave
import zlib
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from scipy.ndimage import maximum_filter1d, uniform_filter1d
from scipy.signal import butter, lfilter, sosfilt

SR = 48000          # the rate Unreal mixes at, so nothing is resampled when the pitch is 1
PEAK = .95
BOOK = {}           # every sound by name
rng = np.random.default_rng(7)


def sound(name, volume, loud, group, text, loop=False, copies=0):
    """Registers a sound. copies makes S_Name_1, S_Name_2 and so on."""
    def keep(make):
        names = [f'{name}_{i + 1}' for i in range(copies)] if copies else [name]
        for i, full in enumerate(names):
            BOOK[full] = dict(make=make, copy=i, copies=copies, volume=volume, loud=loud, group=group, text=text, loop=loop, family=name)
        return make
    return keep


# ---- Building blocks. Sounds are arrays of 2 channels; curves over time are plain arrays. ----

def t(seconds):
    return np.arange(int(round(SR * seconds))) / SR


def both(x):
    return x if x.ndim == 2 else np.stack([x, x])


def peak1(x):
    return x / (np.abs(x).max() + 1e-12)


def rms1(x):
    return x / (np.sqrt((x ** 2).mean()) + 1e-12)


def band(lo, hi, slope=2.0):
    """A band with soft sides and equal weight per octave inside."""
    return lambda f: 1 / (1 + (lo / f) ** (2 * slope)) / (1 + (f / hi) ** (2 * slope)) / np.sqrt(f)


def noise(seconds, curve, channels=2):
    """Noise with a chosen spectrum and loudness 1. It repeats perfectly, so loops have no click."""
    n = len(t(seconds))
    f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 1)
    spec = curve(f) * np.exp(1j * rng.uniform(0, 2 * np.pi, (channels, f.size)))
    spec[:, 0] = 0
    x = rms1(np.fft.irfft(spec, n))
    return x if channels > 1 else x[0]


def drift(seconds, hz):
    """Slow random movement between -1 and 1, without a seam."""
    n = len(t(seconds))
    f = np.fft.rfftfreq(n, 1 / SR)
    k = np.nonzero((f > 0) & (f < hz * 3))[0]
    k = k if len(k) else np.array([1])
    spec = np.zeros(f.size, complex)
    spec[k] = np.exp(1j * rng.uniform(0, 2 * np.pi, len(k))) / (1 + (f[k] / hz) ** 4) * rng.uniform(.6, 1, len(k))
    return peak1(np.fft.irfft(spec, n))


def pad(seconds, notes, width=.8, partials=5, tilt=1.3):
    """Very many detuned voices on each note at once: a bowed, breathing chord that loops perfectly.
    notes is a list of (hertz, level)."""
    n = len(t(seconds))
    f = np.fft.rfftfreq(n, 1 / SR)
    spec = np.zeros((2, f.size), complex)
    for hz, level in notes:
        for m in range(1, partials + 1):
            wide = width * m ** .6
            k = np.nonzero(np.abs(f - m * hz) < 4 * wide)[0]
            shape = np.exp(-.5 * ((f[k] - m * hz) / wide) ** 2) / np.sqrt(wide) * level * m ** -tilt
            spec[:, k] += shape * np.exp(1j * rng.uniform(0, 2 * np.pi, (2, len(k))))
    return rms1(np.fft.irfft(spec, n))


def voice(seconds, hz, harmonics=((1, 1),), wander=0.0, detune=0.0, loop=True):
    """A tone with overtones. hz may be a curve. wander is a slow random pitch movement in hertz."""
    x = t(seconds)
    out = []
    for side in (-1, 1):
        h = np.broadcast_to(np.asarray(hz, float), x.shape) + side * detune
        if loop and np.ndim(hz) == 0:
            h = np.full(x.shape, round(h[0] * seconds) / seconds)      # whole cycles only
        if wander:
            w = drift(seconds, .4)
            h = h + wander * (w - w.mean())
        turn = 2 * np.pi * np.cumsum(h) / SR
        out.append(sum(a * np.sin(m * turn + rng.uniform(0, 6.28) * (m > 1)) for m, a in harmonics))
    return np.stack(out)


def sweep(seconds, a, b, power=1.0):
    k = (t(seconds) / seconds) ** power
    return np.sin(2 * np.pi * np.cumsum(a * (b / a) ** k) / SR)


def decay(seconds, tau, attack=.002):
    x = t(seconds)
    return np.minimum(x / attack, 1) * np.exp(-x / tau)


def hump(seconds, at, rise, fall):
    """Swells up to one moment and dies away after it."""
    x = t(seconds) - at
    return np.where(x < 0, np.exp(-(x / rise) ** 2), np.exp(-np.maximum(x, 0) / fall))


def edge(n, start, stop):
    x = np.arange(n) / SR
    return np.sin(np.clip(x / (start or 1e-9), 0, 1) * np.pi / 2) ** 2 * np.sin(np.clip(x[::-1] / stop, 0, 1) * np.pi / 2) ** 2


def cut(x, kind, hz, order=2, loop=False):
    """A plain filter, 'low' or 'high'. A loop is run in from its own end, so the seam stays clean."""
    sos = butter(order, hz, kind, fs=SR, output='sos')
    lead = min(SR // 2, x.shape[-1]) if loop else 0
    y = sosfilt(sos, np.concatenate([x[..., x.shape[-1] - lead:], x], -1) if lead else x, axis=-1)
    return y[..., lead:]


def moving(x, gain, loop=False, size=2048):
    """Filters x by a picture of pitch against time. gain(f, seconds) gives the level for each."""
    x = both(x)
    n, hop = x.shape[1], size // 4
    frames = -(-(n + size) // hop) + 1
    y = np.pad(x, ((0, 0), (size, frames * hop + size - n)), mode='wrap' if loop else 'constant')
    w = np.hanning(size + 1)[:-1]
    f = np.maximum(np.fft.rfftfreq(size, 1 / SR), 1)
    at = (np.arange(frames) * hop - size / 2) / SR
    at = at % (n / SR) if loop else np.clip(at, 0, n / SR)
    g = gain(f[None, :], at[:, None])
    out = np.zeros_like(y)
    for c in range(2):
        pieces = np.stack([y[c, i * hop:i * hop + size] for i in range(frames)]) * w
        pieces = np.fft.irfft(np.fft.rfft(pieces) * g, size) * w / 1.5
        for i in range(frames):
            out[c, i * hop:i * hop + size] += pieces[i]
    return out[:, size:size + n]


def sheen(seconds, curve, lo=1300, hi=4200):
    """A thin layer of air on top. Without any, heavy sounds seem to play under a blanket."""
    return noise(seconds, band(lo, hi)) * curve


def follow(curve):
    """Lets moving() read a curve at any moment."""
    return lambda s: curve[np.minimum((s * SR).astype(int), len(curve) - 1)]


def breath(seconds, centre, octaves=.8, loop=False, size=2048):
    """Noise whose pitch follows a curve."""
    c = follow(np.broadcast_to(centre, t(seconds).shape))
    white = noise(seconds, lambda f: 1 / np.sqrt(f))
    return rms1(moving(white, lambda f, s: np.exp(-(np.log2(f / c(s)) / octaves) ** 2), loop, size))


def mouth(seconds, parts, loop=True):
    """Noise through several moving resonances, like air in a long pipe. parts: (centre curve, octaves, level)."""
    curves = [(follow(np.broadcast_to(c, t(seconds).shape)), o, a) for c, o, a in parts]
    white = noise(seconds, lambda f: 1 / np.sqrt(f))
    return rms1(moving(white, lambda f, s: sum(a * np.exp(-(np.log2(f / c(s)) / o) ** 2) for c, o, a in curves), loop, 4096))


def drive(x, amount):
    """Presses x into a soft ceiling. Adds overtones, which is also how small speakers show deep notes."""
    return np.tanh(peak1(x) * amount) / np.tanh(amount)


def put(total, at, piece, level=1.0):
    i = int(at * SR)
    piece = both(piece)
    k = min(piece.shape[1], total.shape[1] - i)
    if k > 0:
        total[:, i:i + k] += level * piece[:, :k]


def ring(seconds, modes):
    """Struck steel: uneven partials, each dying at its own speed. (hertz, level, seconds)
    Real plates are never quite even, so every partial is a close pair that beats, split between the ears."""
    x = t(seconds)
    out = np.zeros((2, len(x)))
    for f, a, u in modes:
        split = f * rng.uniform(.0008, .004)
        side = rng.uniform(.25, .75)
        one = a * np.sin(2 * np.pi * (f - split) * x) * np.exp(-x / u)
        two = a * np.sin(2 * np.pi * (f + split) * x) * np.exp(-x / (u * .8))
        out[0] += side * one + (1 - side) * two
        out[1] += (1 - side) * one + side * two
    return out * edge(len(x), 0, seconds * .25)          # a ring that is cut short would click


def steel(seconds, lo, hi, count, tau):
    """The ring of one random piece of hull. Higher partials are weaker and shorter."""
    f = np.sort(lo * (hi / lo) ** rng.uniform(0, 1, count))
    return peak1(ring(seconds, [(h, (lo / h) ** .5 * rng.uniform(.4, 1), tau * (lo / h) ** .5 * rng.uniform(.6, 1.3)) for h in f]))


def space(size, lows=1.0, highs=.35, top=2500, first=.012):
    """What a tap sounds like inside a room of the ship: a few early echoes off steel, then a dense
    tail in which the lows stay longest. size is the seconds it takes to fall silent."""
    d = size * 1.15
    x = t(d)
    tail = np.zeros((2, len(x)))
    for c in (45, 90, 180, 360, 720, 1440, 2880):
        if c < top * 1.5:
            fall = size * (lows + (highs - lows) * np.clip(np.log2(c / 90) / 5, 0, 1))
            tail += noise(d, band(c / 1.4, c * 1.4, 3)) * np.exp(-6.9 * x / fall) / (1 + (c / top) ** 2)
    tail *= np.clip(x / first, .05, 1)
    for _ in range(9):
        side = rng.uniform(.2, .8)
        k = int(rng.uniform(.15, 2.6) * first * SR)
        tail[0, k] += side * 9 * np.exp(-k / SR / first / 2)
        tail[1, k + int(rng.integers(3, 30))] += (1 - side) * 9 * np.exp(-k / SR / first / 2)
    tail = cut(tail, 'low', top, 1)
    return tail * edge(len(x), 1e-4, d * .2) / np.sqrt((tail ** 2).sum())


def through(x, body, loop=False):
    """Plays x through a body or a room (its response to one tap)."""
    x, body = both(x), both(body)
    n = x.shape[1] if loop else x.shape[1] + body.shape[1]
    if loop and body.shape[1] > n:
        body = body[:, :n]
    return np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(body, n), n)[:, :x.shape[1]]


def inside(x, room, wet, loop=False):
    """Adds the room around the listener. wet is its loudness against the sound itself."""
    x = both(x)
    y = through(x, room, loop)
    return x + y * wet * np.sqrt((x ** 2).sum() / ((y ** 2).sum() + 1e-12))


def stick_slip(seconds, rate, rough=.35):
    """Metal under strain moves in tiny jumps. Returns the jumps; play them through steel."""
    turn = np.cumsum(rate * np.exp(rough * drift(seconds, 14))) / SR
    jumps = np.diff(np.floor(turn), prepend=0) > 0
    return jumps * rng.uniform(.35, 1, len(turn))


def rattle(seconds, times, lo, hi, tau, level):
    """Loose things landing: one small piece of steel per moment, each at its own side."""
    total = np.zeros((2, len(t(seconds))))
    for at, a in zip(times, level):
        knock = steel(tau * 6, lo * rng.uniform(.8, 1.3), hi, 9, tau)
        side = rng.uniform(.25, .75)
        put(total, at, knock * np.array([[side], [1 - side]]) * 2 * a * edge(knock.shape[1], .0008, tau))
    return total


def blast(seconds, tau, low=34, top=900):
    """A charge going off against the frame: a hard front, a push and a body that darkens as it rolls."""
    x = t(seconds)
    push = drive(sweep(seconds, 150, low, .35) * decay(seconds, tau * 1.6, .0015), 2.2)
    roll = breath(seconds, low * 3 + (top - low * 3) * np.exp(-x / (tau * .9)), 1.1, size=1024) * decay(seconds, tau * 1.5, .002)
    body = noise(seconds, band(45, 260)) * decay(seconds, tau * 1.9, .003)
    front = noise(seconds, band(500, 4200)) * (decay(seconds, tau * .12, .0006) + .22 * decay(seconds, tau * .6, .004))
    return .85 * both(push) + .50 * roll + .36 * body + .42 * front


# ---- Levels and files ----

def kweight(x, loop=False):
    """The hearing curve of ITU BS.1770: lows count less, highs a little more."""
    for f0, gain, q in ((1681.974450955533, 3.999843853973347, .7071752369554196), (38.13547087602444, 0, .5003270373238773)):
        k = np.tan(np.pi * f0 / SR)
        a0 = 1 + k / q + k * k
        if gain:
            vh = 10 ** (gain / 20)
            vb = vh ** .4996667741545416
            b = [(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0]
        else:
            b = [1, -2, 1]
        a = [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
        lead = x.shape[1] if loop else 0
        x = lfilter(b, a, np.concatenate([x, x], 1) if loop else x, axis=-1)[:, lead:]
    return x


def loudness(x, loop=False):
    """LUFS: of the loudest .4 s for a single sound, over everything for a loop."""
    p = (kweight(x, loop) ** 2).sum(0)
    if not loop:
        n = int(.4 * SR)
        c = np.cumsum(np.concatenate([[0], p, np.zeros(n)]))
        p = (c[n:] - c[:-n])[:len(p)] / n
        return -.691 + 10 * np.log10(p.max() + 1e-12)
    return -.691 + 10 * np.log10(p.mean() + 1e-12)


def even(x, seconds, amount):
    """Draws the slow swells of a loop together. One loud moment would mark where it starts again."""
    slow = uniform_filter1d((kweight(x, True) ** 2).sum(0), int(seconds * SR), mode='wrap')
    return x * (slow / slow.mean()) ** (-.5 * amount)


def limit(x, ceiling, loop):
    """Turns the loudest moments down just in time instead of cutting them off."""
    way = 'wrap' if loop else 'nearest'
    k = int(.004 * SR) | 1
    top = maximum_filter1d(np.abs(x).max(0), k, mode=way)
    return x * uniform_filter1d(np.minimum(1, ceiling / np.maximum(top, 1e-9)), k, mode=way)


def finish(x, entry, start=.001, stop=.05, deep=24, press=1.0, wide=1.0):
    """Takes out rumble too low to hear, joins the deepest notes in the middle, sets the level.
    wide narrows a sound that should have a place instead of being everywhere."""
    loop = entry['loop']
    x = cut(both(x), 'high', deep, 3, loop)
    side = wide * cut((x[0] - x[1]) / 2, 'high', 110, 1, loop)     # wide lows sound weak and cancel in mono
    mid = (x[0] + x[1]) / 2
    x = drive(np.stack([mid + side, mid - side]), press)
    if loop:
        x = x - x.mean(1, keepdims=True)
    else:
        x = x * edge(x.shape[1], start, stop)
    want = entry['loud'] - 20 * np.log10(entry['volume'])
    for _ in range(6):
        x = limit(x * 10 ** ((want - loudness(x, loop)) / 20), PEAK * .97, loop)
    return x


def work(name, out):
    global rng
    entry = BOOK[name]
    seed = name
    rng = np.random.default_rng(zlib.crc32(seed.encode()))
    x, how = entry['make'](entry['copy'])
    x = finish(x, entry, **how)
    got = loudness(x, entry['loop']) + 20 * np.log10(entry['volume'])
    dither = (rng.uniform(-.5, .5, x.shape) + rng.uniform(-.5, .5, x.shape)) * (1 if entry['loop'] else edge(x.shape[1], .002, .002))
    data = np.round(np.clip(x, -PEAK, PEAK) * 32767 + dither).clip(-32768, 32767).astype('<i2')
    with wave.open(f'{out}/{name}.wav', 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(data.T.tobytes())
    return name, x.shape[1] / SR, float(np.abs(x).max()), float(got)


# ==== The ship ====

@sound('S_Engine', .91, -25, 'Ship', 'Main drive through the frame. Volume and pitch follow the throttle.', loop=True)
def engine(_):
    s = 16.0
    notes = ((41.25, 1, .0625), (61.875, .62, .125), (82.5, .50, .125), (123.75, .30, .1875), (165, .13, .25))
    drone = rms1(sum(a * drive(voice(s, hz, wander=.22, detune=d), 1.3) * (1 + .22 * drift(s, .5)) for hz, a, d in notes))      # each on its own: pressed together they buzz
    rumble = noise(s, band(27, 100)) * (1 + .22 * drift(s, 1.3))
    pipe = mouth(s, ((175 * 2 ** (.30 * drift(s, .20)), .45, 1), (360 * 2 ** (.35 * drift(s, .33)), .35, .55), (760 * 2 ** (.30 * drift(s, .27)), .30, .20))) * (1 + .16 * drift(s, 2.2))
    whirr = sum(a * noise(s, lambda f, c=c: np.exp(-((f - c) / 9) ** 2)) for c, a in ((618, 1), (927, .6), (1236, .3)))
    pump = np.zeros(len(t(s)))
    beats = 84                                               # a slow mechanical pulse, never twice alike
    for k in range(beats):
        pump[int((k + rng.uniform(-.06, .06)) / beats * len(pump)) % len(pump)] = rng.uniform(.5, 1)
    knock = rms1(through(pump, steel(.25, 88, 640, 14, .035) * edge(int(.25 * SR), .004, .1), True))
    x = .62 * drone + .62 * rumble + .60 * pipe + .045 * rms1(whirr) * (1 + .5 * drift(s, .3)) + .15 * knock + .05 * noise(s, band(1100, 3200)) * (1 + .3 * drift(s, .8))
    return inside(x, space(.5, top=1200), .35, True), dict(press=.9)


@sound('S_Room', .50, -37, 'Ship', 'Air and power in the rooms and the cockpit.', loop=True)
def room(_):
    s = 18.0
    duct = mouth(s, ((150 * 2 ** (.25 * drift(s, .15)), .7, 1), (410 * 2 ** (.20 * drift(s, .22)), .35, .42), (980 * 2 ** (.15 * drift(s, .18)), .45, .13))) * (1 + .10 * drift(s, .6))
    mains = sum(a * voice(s, hz, wander=.03, detune=.06) * (1 + .4 * drift(s, .25)) for hz, a in ((50, .7), (100, 1), (150, .35), (200, .30), (300, .10)))
    far = noise(s, band(38, 90)) * (1 + .3 * drift(s, .3))
    x = duct + .28 * rms1(mains) + .55 * far + .05 * noise(s, band(1500, 4200)) * (1 + .3 * drift(s, .2))
    return inside(x, space(.7), .5, True), {}


@sound('S_Turbo', .45, -23, 'Ship', 'Turbo: torn exhaust on top of the engine.', loop=True)
def turbo(_):
    s = 12.0
    torn = noise(s, band(95, 900, 1.4))
    torn = np.maximum(torn, 0) ** 1.6 - .6 * np.maximum(-torn, 0) ** 1.2      # steep on one side: the crackle of a big exhaust
    torn = rms1(cut(torn - torn.mean(1, keepdims=True), 'low', 1600, 2, True)) * (1 + .22 * drift(s, 11) + .15 * drift(s, 2))
    weight = noise(s, band(34, 150)) * (1 + .25 * drift(s, 5))
    throat = mouth(s, ((210 * 2 ** (.35 * drift(s, .5)), .35, 1), (540 * 2 ** (.35 * drift(s, .7)), .30, .45)))
    tones = drive(sum(a * voice(s, hz, wander=.5, detune=.17) for hz, a in ((52, 1), (78, .7), (156, .3))), 2)
    x = .75 * weight + .62 * torn + .55 * throat + .36 * rms1(tones) + .10 * noise(s, band(1300, 3600)) * (1 + .5 * drift(s, 9))
    return inside(x, space(.6, top=1500), .35, True), dict(press=1.2)


@sound('S_Boost', .80, -18, 'Ship', 'The kick when the turbo lights.')
def boost(_):
    d = 1.9
    x = t(d)
    surge = np.minimum(x / .10, 1) ** 1.5 * np.exp(-np.maximum(x - .16, 0) / .40)
    y = both(drive(sweep(d, 92, 34, .5) * decay(d, .30, .012), 2)) * .9
    y = y + .55 * breath(d, 130 + 620 * hump(d, .15, .08, .28), .9) * surge + .40 * noise(d, band(34, 130)) * surge + sheen(d, .09 * surge)
    put(y, 0, steel(.6, 74, 820, 18, .12), .35)                                 # valves slam open
    put(y, 0, noise(.05, band(250, 2200)) * decay(.05, .006, .0006), .22)
    return inside(y, space(1.1, top=1400), .5), dict(press=1.3, stop=.4)


def footstep(i):
    d = .42
    x = np.zeros((2, len(t(d))))
    tune = 2 ** rng.uniform(-.12, .12)
    for at, level in ((.0, 1), (rng.uniform(.045, .075), rng.uniform(.35, .55))):       # heel, then toe
        put(x, at, sweep(.2, 128 * tune, 66, .5) * decay(.2, .018, .0015), .55 * level)
        put(x, at, noise(.2, band(170, 1300)) * decay(.2, .012, .001), .26 * level)
        put(x, at, steel(.25, 150 * tune, 1250, 13, .030), .34 * level)                 # the deck plate answers
    put(x, .01, noise(.15, band(900, 3600)) * decay(.15, .022, .01), .035)               # the sole turns a little
    return inside(x, space(.45, top=1800), .55), dict(stop=.12, press=1.1)


sound('S_Step', .50, -33, 'Ship', 'A boot on the deck. Eight, so walking never sounds like a machine.', copies=8)(footstep)


@sound('S_Select', .55, -30, 'Ship', 'Weapon selector: a heavy latch turning over.')
def select(_):
    d = .36
    x = np.zeros((2, len(t(d))))
    put(x, 0, steel(.15, 190, 1500, 9, .014), .7)
    put(x, 0, noise(.02, band(400, 2600)) * decay(.02, .0025, .0005), .12)
    put(x, .062, drive(sweep(.2, 150, 88, .5) * decay(.2, .018, .001), 1.5), .8)
    put(x, .062, steel(.2, 128, 980, 11, .022), .8)
    return inside(x, space(.35, top=2200), .45), dict(stop=.1)


@sound('S_Menu', .40, -36, 'Ship', 'A tiny click for the menu.')
def menu(_):
    d = .06
    x = .8 * ring(d, ((310, 1, .008), (720, .5, .005), (1390, .18, .003))) + .06 * noise(d, band(600, 3000)) * decay(d, .002, .0005)
    return x, dict(stop=.02, deep=60)


@sound('S_Vent', .18, -36, 'Ship', 'Air escaping somewhere near, when the hull is badly hurt.', loop=True)
def vent(_):
    s = 10.0
    spit = 1 + .28 * drift(s, 9) + .18 * drift(s, 1.1)
    leak = mouth(s, ((820 * 2 ** (.16 * drift(s, .5)), .22, .8), (1650 * 2 ** (.14 * drift(s, .6)), .28, 1), (3000, .5, .30))) * spit
    flutter = noise(s, band(120, 520)) * np.maximum(0, .6 + .8 * drift(s, 6)) ** 2
    leak = leak.mean(0) * np.array([[1.15], [.75]])                        # it is over there, to the left
    return inside(leak + .55 * flutter, space(.8, top=2400), .55, True), dict(wide=.8)


@sound('S_Groan', .85, -22, 'Ship', 'The hull strained by the Plumb.', loop=True)
def groan(_):
    s = 14.0
    load = .6 + .4 * drift(s, .35)
    creak = np.zeros((2, len(t(s))))
    for lo, rate in ((66, 24), (104, 37)):                                       # two long beams, each at its own speed
        slip = stick_slip(s, rate * 2 ** (.5 * drift(s, .4)), .8) * np.clip(.35 + .9 * drift(s, .45), .03, None) ** 1.5
        creak += rms1(through(cut(slip, 'low', 900, 1), steel(.9, lo, 720, 24, .17), True))
    bulk = through(noise(s, band(26, 120)) * (1 + .6 * drift(s, 4)), steel(1.0, 48, 420, 22, .25), True)
    tide = drive(voice(s, 32.5, wander=.5, detune=.07) * (1 + .4 * drift(s, .5)) + .6 * voice(s, 49, wander=.5) * (1 + .5 * drift(s, .6)), 2.2)
    x = .50 * creak * load + .80 * rms1(bulk) + .45 * rms1(tide) + .10 * noise(s, band(250, 800)) * load
    return inside(even(x, 1.5, .6), space(1.8, top=1100), .6, True), dict(press=1.2)


@sound('S_Air', .60, -21, 'Ship', 'Thin air tearing at the hull.', loop=True)
def air(_):
    s = 16.0
    gust = drift(s, .45)
    buffet = (1 + .34 * drift(s, 7)) * (1 + .18 * gust)
    roar = mouth(s, ((210 * 2 ** (.55 * gust), .55, 1), (520 * 2 ** (.60 * gust + .2 * drift(s, .8)), .40, .55), (1250 * 2 ** (.40 * gust), .45, .16))) * buffet
    shake = noise(s, band(28, 105)) * (1 + .5 * drift(s, 5))
    skin = through(noise(s, band(60, 400)) * np.maximum(0, .5 + drift(s, 8)) ** 1.5, steel(.5, 90, 900, 22, .07), True)     # plates buzzing
    return inside(roar + .65 * shake + .35 * rms1(skin) + sheen(s, .10 * buffet), space(.7, top=1800), .3, True), dict(press=1.1)


# ==== Weapons ====

def cannon(i):
    """Nine a second, so it must never tire: a dull heavy knock, one bark of gas, and the frame answering."""
    d = .95
    x = t(d)
    tune = 2 ** ((i - 2.5) * .035 + rng.uniform(-.02, .02))
    thump = drive(sweep(d, 205 * tune, 50, .30) * decay(d, .070 * rng.uniform(.9, 1.1), .0012), 2.6)
    bark = breath(d, (260 + 980 * np.exp(-x / .032)) * tune, .65, size=512) * decay(d, .046, .0015)
    coil = np.sin(2 * np.pi * np.cumsum((118 + 300 * np.exp(-x / .035)) * tune) / SR + 1.6 * np.sin(2 * np.pi * np.cumsum(231 * tune * (1 + np.exp(-x / .03))) / SR)) * decay(d, .050, .002)
    y = both(.72 * thump) + .46 * bark + .30 * cut(both(coil), 'low', 1500)
    put(y, 0, noise(.06, band(600, 4200)) * (decay(.06, .0024, .0004) + .25 * decay(.06, .014, .001)), .30)
    put(y, .0, steel(.4, 150 * tune, 1900, 18, .045), .34)
    put(y, rng.uniform(.050, .062), steel(.3, 180 * tune, 900, 9, .020), .16)     # the breech closes
    return inside(y, space(.8, top=1900), .34), dict(press=1.6, start=.0006, stop=.25)


sound('S_Blaster', .42, -24.5, 'Weapons', 'Our cannon, nine shots a second.', copies=6)(cannon)


@sound('S_Beam', .34, -25, 'Weapons', 'Laser: the power it draws, not a tone.', loop=True)
def beam(_):
    s = 9.0
    hum = drive(sum(a * voice(s, 92 * m, wander=.5, detune=.11 * m) * (1 + .3 * drift(s, 1.2)) for m, a in ((.5, .55), (1, 1), (1.5, .4), (2, .55), (3, .32), (5, .10))), 1.8)
    arc = mouth(s, ((330 * 2 ** (.25 * drift(s, 1.1)), .35, 1), (880 * 2 ** (.25 * drift(s, 1.7)), .28, .42), (1900, .4, .09)))
    tear = np.abs(voice(s, 46, detune=.11)) ** 1.5                                  # the supply pulses, and the noise with it
    return inside(.60 * rms1(hum) + .75 * arc * (.35 + tear) * (1 + .22 * drift(s, 13)) + .35 * noise(s, band(36, 130)) + .07 * noise(s, band(1800, 4500)) * tear, space(.5, top=1700), .35, True), dict(press=1.1, wide=.6)


@sound('S_BeamHot', .40, -24, 'Weapons', 'The laser shuts down from heat.')
def beam_hot(_):
    d = 1.5
    x = t(d)
    y = np.zeros((2, len(x)))
    fall = 92 * 2 ** (-1.6 * np.clip(x / .6, 0, 1) ** .8)
    y += .45 * voice(d, fall, ((1, 1), (2, .6), (3, .35), (5, .1)), detune=.3, loop=False) * np.exp(-x / .22) * np.minimum(x / .01, 1)
    put(y, .02, steel(.5, 118, 1100, 15, .07), .85)
    gas = np.clip((x - .10) / .06, 0, 1) * np.exp(-np.maximum(x - .18, 0) / .30)
    y += .30 * breath(d, 420 + 1300 * np.exp(-np.maximum(x - .1, 0) / .25), .55) * gas + .22 * noise(d, band(60, 260)) * gas
    put(y, .62, steel(.3, 210, 1300, 9, .025), .16)
    return inside(y, space(.9), .45), dict(stop=.3, wide=.8)


@sound('S_RailCharge', .45, -21, 'Weapons', 'Railgun charging for 1.1 s. Stops at its loudest: the shot follows.')
def rail_charge(_):
    d = 1.1
    k = t(d) / d
    pitch = 41 * 4.0 ** (k ** 1.4)
    pulse = .62 + .38 * np.sin(2 * np.pi * np.cumsum(7 * 6 ** k) / SR)                # quickening throb
    y = drive(voice(d, pitch, ((1, 1), (2, .75), (3, .45), (4, .2), (6, .1)), detune=.35, loop=False) * pulse, 1.6) * .6
    y = y + .30 * k * breath(d, 160 + 900 * k ** 2, .5) + .05 * k ** 2 * voice(d, pitch * 7.03, detune=2, loop=False)
    y = y + .28 * k ** 2.5 * rms1(through(stick_slip(d, 28 + 44 * k), steel(.4, 96, 1000, 18, .07)))
    return y * (.05 + .95 * k ** 1.7), dict(start=.02, stop=.006, wide=.6)


@sound('S_RailFire', .80, -13, 'Weapons', 'Railgun shot. The whole ship takes the kick.')
def rail_fire(_):
    d = 3.2
    x = t(d)
    crack = noise(d, band(260, 4200)) * (decay(d, .010, .0004) + .12 * decay(d, .09, .004)) * .62 + breath(d, 220 + 1500 * np.exp(-x / .05), .9, size=512) * decay(d, .075, .0006) * .55
    push = drive(sweep(d, 185, 25, .26) * decay(d, .30, .001), 3) * 1.15
    roll = breath(d, 62 + 260 * np.exp(-x / .25), 1.0) * decay(d, .42, .004) * .42
    y = crack + push + roll
    put(y, 0, ring(2.4, ((58, .6, .7), (97, .5, .65), (163, .45, .55), (241, .38, .48), (389, .28, .40), (613, .17, .30), (947, .09, .2))), .42)
    put(y, .215, steel(.5, 82, 760, 14, .07) + .7 * both(sweep(.5, 110, 46) * decay(.5, .05)), .40)     # the barrel slides home
    put(y, .56, steel(.4, 120, 900, 10, .05), .14)
    return inside(y, space(2.6, top=1300), .5), dict(press=2.0, start=.0005, stop=.9)


@sound('S_RailHit', .80, -18, 'Weapons', 'The slug lands. A far, deep thud.')
def rail_hit(_):
    d = 1.5
    y = both(drive(sweep(d, 105, 29, .4) * decay(d, .18, .005), 2.4)) + .62 * breath(d, 120 + 480 * np.exp(-t(d) / .07), .9) * decay(d, .17, .006)
    put(y, .008, steel(1.0, 105, 900, 18, .16), .40)
    return inside(y, space(1.5, top=1000), .5), dict(press=1.5, start=.004, stop=.4)


@sound('S_MissileLaunch', .40, -20, 'Weapons', 'Clamps, ejection, motor.')
def missile_launch(_):
    d = 2.2
    x = t(d)
    y = np.zeros((2, len(x)))
    put(y, 0, steel(.4, 104, 1100, 14, .05), .75)
    put(y, 0, noise(.05, band(300, 2400)) * decay(.05, .005, .0005), .14)
    put(y, .075, drive(sweep(.5, 130, 42, .4) * decay(.5, .08, .001), 2.2), .85)
    put(y, .075, steel(.3, 150, 900, 10, .035), .45)
    go = np.clip((x - .12) / .07, 0, 1) ** 1.5 * np.exp(-np.maximum(x - .24, 0) / .42)
    y += .50 * breath(d, 150 + 620 * hump(d, .30, .10, .35), .75) * go * (1 + .25 * drift(d, 18)) + .38 * noise(d, band(36, 160)) * go + sheen(d, .11 * go)
    return inside(y, space(1.2, top=1500), .42), dict(press=1.3, start=.0006, stop=.5)


@sound('S_MissileHit', .90, -14, 'Weapons', 'A warhead against the hull.')
def missile_hit(_):
    d = 2.6
    y = blast(d, .14, 30, 950)
    put(y, 0, steel(2.0, 70, 900, 24, .30), .42)
    put(y, .085, blast(1.2, .07, 40, 700), .35)
    when = .20 + 1.3 * rng.uniform(0, 1, 16) ** 1.5
    y = y + rattle(d, when, 240, 1900, .030, .12 * rng.uniform(.4, 1, 16) * np.exp(-when / .7))
    return inside(y, space(2.0, top=1400), .5), dict(press=2.0, start=.0006, stop=.7)


@sound('S_MissileLock', .25, -26, 'Weapons', 'The seeker growls, then holds steady: locked.')
def missile_lock(_):
    d = .62
    x = t(d)
    k = np.clip(x / .22, 0, 1)
    hz = 246 + 124 * k ** 1.5
    growl = .5 + .5 * np.sin(2 * np.pi * np.cumsum(26 + 14 * k) / SR) * (1 - k ** 3)         # rough at first, smooth when it holds
    y = voice(d, hz, ((1, 1), (2, .42), (3, .26), (4, .10), (5, .05)), detune=.5, loop=False) * growl * edge(len(x), .012, .30)
    put(y, 0, steel(.1, 260, 1500, 7, .01), .25)
    put(y, .215, steel(.1, 330, 1600, 7, .012), .45)
    return inside(y, space(.35, top=2000), .35), dict(stop=.12, wide=.45)


@sound('S_Defence', .45, -25, 'Weapons', 'Our turrets, far off on the hull, firing at missiles.', loop=True)
def defence(_):
    s = 5.0
    n = len(t(s))
    shots = np.zeros((2, n))
    count, barrel = 190, rng.uniform(.7, 1, 6)
    for k in range(count):                                                            # six barrels that are not quite alike
        at = int((k + rng.normal(0, .11)) / count * n) % n
        shots[:, at] = barrel[k % 6] * rng.uniform(.75, 1) * np.array([.55, .45] if k % 2 else [.45, .55])
    shots *= 1 + .18 * drift(s, 3)
    knock = .8 * both(drive(sweep(.2, 170, 58, .4) * decay(.2, .018, .001), 2)) + .75 * steel(.2, 150, 1500, 18, .020) + .30 * noise(.2, band(300, 2400)) * decay(.2, .006, .0006)
    gears = mouth(s, ((270, .12, 1), (545, .12, .5))) * (1 + .2 * drift(s, 2))
    x = rms1(through(shots, knock, True)) + .22 * gears + .26 * noise(s, band(40, 260)) * (1 + .3 * drift(s, 6))
    return inside(x, space(.7, top=1400), .55, True), dict(press=1.3)


# ==== Enemies and warnings ====

def raider_shot(i):
    """Their gun reaches us only as a dull double beat in the plates."""
    d = .95
    x = t(d)
    tune = 2 ** ((i - 1) * .08)
    y = both(drive(sweep(d, 128 * tune, 44, .4) * decay(d, .085, .003), 2)) * .8
    snarl = breath(d, (250 + 560 * np.exp(-x / .08)) * tune, .40, size=1024) * (1 + .7 * np.sin(2 * np.pi * np.cumsum(62 - 18 * np.clip(x / .3, 0, 1)) / SR)) * decay(d, .095, .005)
    y = y + .60 * snarl
    put(y, .045 + .01 * i, steel(.5, 112 * tune, 760, 12, .07), .20)
    return inside(y, space(.9, top=1200), .55), dict(press=1.4, start=.003, stop=.3)


sound('S_RaiderShot', .22, -28.5, 'Enemies', 'A raider fires.', copies=3)(raider_shot)


def shield_hit(i):
    """The field takes the blow: a soft deep push, then a charge running away over the hull."""
    d = 1.5
    x = t(d)
    tune = 2 ** ((i - 1) * .11)
    y = both(drive(sweep(d, 115 * tune, 36, .35) * decay(d, .15, .004), 2.4)) * .75
    run = sum(a * breath(d, c * tune * 2 ** (-.9 * np.clip(x / .7, 0, 1) ** .7), .10) * decay(d, u, .006) for c, a, u in ((330, .8, .24), (512, .55, .19), (815, .34, .14), (1290, .15, .10)))
    spark = np.maximum(0, .25 + noise(d, band(25, 120), 1) * .5)
    y = y + .46 * run * (.55 + .45 * spark) + .05 * breath(d, 2600 * 2 ** (-1.2 * np.clip(x / .6, 0, 1)), .35) * decay(d, .10, .004) * spark + .24 * breath(d, 170 + 700 * np.exp(-x / .05), .8, size=512) * decay(d, .07, .002)
    return inside(y, space(1.3, top=2000), .42), dict(press=1.3, start=.002, stop=.45)


sound('S_ShieldHit', .80, -19, 'Enemies', 'A shot on our shield.', copies=3)(shield_hit)


def hull_hit(i):
    """Through the shield and into the plates."""
    d = 1.9
    x = t(d)
    tune = 2 ** ((i - 1) * .10)
    y = blast(d, .075, 33, 1000) * .9
    put(y, .001, steel(1.5, 78 * tune, 1200, 26, .22), .48)
    put(y, rng.uniform(.06, .09), steel(.8, 140 * tune, 1500, 14, .07), .22)
    when = .14 + .9 * rng.uniform(0, 1, 8) ** 1.5
    y = y + rattle(d, when, 300, 2000, .022, .11 * rng.uniform(.4, 1, 8) * np.exp(-when / .5))
    return inside(y, space(1.4, top=2000), .45), dict(press=1.9, start=.0006, stop=.5)


sound('S_HullHit', 1.0, -16, 'Enemies', 'A shot into our hull.', copies=3)(hull_hit)


def horn(seconds, hz, top, rough=0.0, beat=40):
    """A warning horn behind a panel: full, a little nasal, no whistle. Two reeds that do not quite agree."""
    parts = [(m, (1 / m + .55 * np.exp(-(np.log2(m * hz / (top * .7)) / .45) ** 2)) / (1 + (m * hz / top) ** 6)) for m in range(1, 9)]
    y = voice(seconds, hz, parts, detune=hz * .004, loop=False)
    y = y + .7 * voice(seconds, hz * 1.006, parts, loop=False)
    return peak1(y) * (1 - rough * (.5 + .5 * np.cos(2 * np.pi * beat * t(seconds))))


@sound('S_Warning', .55, -24, 'Warnings', 'A raider is about to fire: two short low calls.')
def warning(_):
    d = .75
    y = np.zeros((2, len(t(d))))
    for at, long in ((0, .10), (.155, .17)):
        put(y, at, horn(long, 311, 1500) * edge(len(t(long)), .008, long * .6))
        put(y, at, steel(.1, 240, 1400, 7, .010), .18)
    return inside(y, space(.4, top=2000), .40), dict(stop=.2, press=1.2)


@sound('S_MissileAlarm', .35, -22, 'Warnings', 'A missile is coming. Repeats every .8 s.')
def missile_alarm(_):
    d = .78
    y = np.zeros((2, len(t(d))))
    for at, hz in ((0, 370), (.125, 370), (.25, 415)):                                # low and rough: it must press, not hurt
        put(y, at, horn(.105, hz, 1700, .45, 46) * edge(len(t(.105)), .006, .035))
    return inside(y, space(.35, top=2200), .35), dict(stop=.2, press=1.5)


@sound('S_Refuse', .55, -26, 'Warnings', 'No: rack empty, drive refused.')
def refuse(_):
    d = .62
    y = np.zeros((2, len(t(d))))
    for at, hz in ((0, 139), (.17, 104)):
        put(y, at, horn(.15, hz, 620, .3, 35) * edge(len(t(.15)), .006, .07), .8)
        put(y, at, steel(.2, 150, 1000, 9, .018), .5)
    return inside(y, space(.4, top=1600), .40), dict(stop=.15, press=1.2)


# ==== Crashes and destruction ====

def crash(i):
    d = 2.6
    k = t(d)
    y = blast(d, .12 + .015 * i, 25, 700)
    put(y, 0, steel(2.2, 52 + 8 * i, 760, 26, .42), .50)
    rate = (62 + 110 * np.exp(-k / .25) + 20 * i) * (1 + .3 * np.sin(2 * np.pi * (1.1 + .4 * i) * k + i))
    tear = through(cut(stick_slip(d, rate, .7), 'low', 3000, 1), steel(.5, 150 + 28 * i, 2600, 34, .065)) * hump(d, .15 + .05 * i, .06, .30) * (1 + .5 * drift(d, 11))
    y = y + .50 * peak1(tear)
    when = .25 + 1.6 * rng.uniform(0, 1, 20) ** 1.4
    y = y + rattle(d, when, 190, 1700, .032, .15 * rng.uniform(.4, 1, 20) * np.exp(-when / .8))
    put(y, .19 + .07 * i, blast(.9, .07, 30, 500), .40)                               # the second bounce
    return inside(y, space(2.0, top=1700), .5), dict(press=2.0, start=.0008, stop=.8)


sound('S_Crash', .85, -12.5, 'Crashes and destruction', 'We strike something big. Softer for slower hits.', copies=3)(crash)


@sound('S_Scrape', .40, -21, 'Crashes and destruction', 'Sliding along rock or steel.')
def scrape(_):
    d = 1.7
    k = t(d)
    grip = .6 + .4 * drift(d, 7)
    y = .60 * rms1(through(cut(stick_slip(d, 78 + 34 * drift(d, 2.5), .8), 'low', 1800, 1), steel(.45, 105, 1500, 30, .05))) * grip
    y = y + .55 * mouth(d, ((240 * 2 ** (.4 * drift(d, 2)), .5, 1), (640 * 2 ** (.4 * drift(d, 3)), .4, .35)), False) * grip ** 2 + .45 * noise(d, band(36, 150)) * (1 + .4 * drift(d, 7))
    y = y * np.minimum(k / .07, 1) * np.exp(-np.maximum(k - .8, 0) / .25)
    return inside(y, space(1.0, top=1400), .45), dict(press=1.3, start=.01, stop=.4)


def inner_blast(i):
    d = 1.5
    y = blast(d, .075 + .012 * i, 38 - 4 * i, 950 - 180 * i)
    put(y, 0, steel(1.0, 84 + 15 * i, 1000, 18, .15), .32)
    when = .12 + .7 * rng.uniform(0, 1, 7) ** 1.4
    y = y + rattle(d, when, 300, 2000, .022, .11 * np.exp(-when / .35))
    return inside(y, space(1.3, top=1300), .5), dict(press=1.7, start=.0006, stop=.45)


sound('S_Blast', .70, -19, 'Crashes and destruction', 'One explosion inside a breaking ship.', copies=3)(inner_blast)


@sound('S_Explosion', .75, -13.5, 'Crashes and destruction', 'A ship is destroyed. Quieter with distance.')
def explosion(_):
    d = 5.0
    k = t(d)
    y = blast(d, .30, 24, 900) * 1.1
    fire = breath(d, 70 + 900 * np.exp(-k / .35), 1.1) * (decay(d, .8, .01) + .45 * hump(d, .34, .07, .22) + .35 * hump(d, .74, .10, .35)) * (1 + .3 * drift(d, 14))
    y = y + .48 * fire + .30 * noise(d, band(25, 90)) * decay(d, 1.3, .02) + .10 * noise(d, band(900, 3600)) * decay(d, .40, .01) * np.maximum(0, .5 + drift(d, 22))
    put(y, .31, blast(1.5, .10, 32, 800), .40)
    put(y, .70, blast(1.5, .13, 28, 600), .32)
    when = .5 + 2.6 * rng.uniform(0, 1, 26) ** 1.3
    y = y + rattle(d, when, 150, 1400, .04, .06 * rng.uniform(.3, 1, 26) * np.exp(-when / 1.4))
    return inside(y, space(3.6, top=1500), .55), dict(press=2.0, start=.0008, stop=1.5)


@sound('S_Breakup', .95, -12, 'Crashes and destruction', 'Our ship comes apart. Its main blast is at 2.0 s.')
def breakup(_):
    d = 6.0                                              # 2.0 s is when a breaking player ship splits in the simulation
    k = t(d)
    load = np.minimum(k / 1.9, 1) ** 1.6 * np.exp(-np.maximum(k - 2.0, 0) / .16)
    groans = through(cut(stick_slip(d, 30 + 20 * k.clip(0, 2) / 2 + 8 * np.sin(2 * np.pi * .9 * k), .8), 'low', 1200, 1), steel(1.0, 68, 720, 30, .18))
    groans = peak1(groans) * (.42 + .58 * load) * np.clip((2.3 - k) / .2, 0, 1)
    late = through(cut(stick_slip(d, 40 - 5 * k.clip(2, 5.5), .9), 'low', 900, 1), steel(.9, 72, 700, 26, .17)) * hump(d, 3.1, .30, .65)
    y = .55 * groans * np.minimum(k / .15, 1) + .24 * peak1(late) + .10 * load * noise(d, band(33, 200))
    for at, level in ((.42, .30), (.86, .38), (1.18, .32), (1.47, .46), (1.71, .42), (1.86, .50)):      # frames letting go, closer and closer
        snap = .22 * noise(.9, band(220, 2600)) * decay(.9, .012, .0005) + .8 * steel(.9, rng.uniform(85, 150), 1300, 18, .13) + .8 * both(drive(sweep(.9, 150, 36, .4) * decay(.9, .08, .001), 2))
        put(y, at, peak1(snap), level)
    put(y, 2.0, peak1(blast(3.5, .30, 22, 950)), 1.35)
    for at, level in ((2.37, .46), (2.71, .34), (3.18, .22)):
        put(y, at, peak1(blast(1.6, .11, 30, 750)), level)
    y = y + .07 * noise(d, band(800, 3400)) * hump(d, 2.03, .01, .55) * np.maximum(0, .5 + drift(d, 20))              # fire tearing past
    when = 2.2 + 2.6 * rng.uniform(0, 1, 44) ** 1.25
    y = y + rattle(d, when, 130, 1500, .05, .15 * rng.uniform(.35, 1, 44) * np.exp(-(when - 2.2) / 1.2))
    return inside(y, space(3.0, top=1600), .5), dict(press=1.9, start=.02, stop=1.5)


# ==== Travel ====

A1 = 55.0           # everything that lasts is tuned to A, so a drive, a passage and the music never clash


def clutch():
    """Something heavy engages behind the wall."""
    return .8 * both(drive(sweep(.8, 120, 46, .5) * decay(.8, .06, .001), 2)) + .7 * steel(.8, 104, 1100, 16, .07) + .2 * noise(.8, band(300, 2400)) * decay(.8, .004, .0005)


@sound('S_CruiseSpool', .50, -19, 'Travel', 'Cruise drive winding up for 3 s. Ends at full strength.')
def cruise_spool(_):
    d = 3.0
    k = t(d) / d
    pitch = A1 / 2 * 4 ** (k ** 1.2)
    y = drive(voice(d, pitch, ((1, 1), (1.5, .45), (2, .75), (3, .42), (4, .22), (6, .08)), detune=.25, loop=False) * (1 + .22 * np.sin(2 * np.pi * np.cumsum(2 + 9 * k) / SR)), 1.5)
    y = .6 * y + .42 * (.25 + k) * breath(d, 85 + 430 * k ** 1.6, .7) + .30 * k ** 1.5 * pad(d, ((110, 1), (165, .7), (220, .5), (330, .25)), 1.2)
    y = y * (.06 + .94 * k ** 1.25)
    put(y, .04, clutch(), .30)
    return inside(y, space(.8, top=1400), .25), dict(start=.05, stop=.03, wide=.65)


@sound('S_CruiseGo', .80, -15, 'Travel', 'Cruise drive takes hold.')
def cruise_go(_):
    d = 2.8
    swell = np.minimum(t(d) / .07, 1) ** 1.5 * np.exp(-np.maximum(t(d) - .18, 0) / .55)
    y = both(drive(sweep(d, 110, 30, .42) * swell, 2.2)) + .48 * breath(d, 90 + 520 * hump(d, .17, .09, .40), .8) * swell + .34 * noise(d, band(28, 120)) * swell + sheen(d, .06 * swell)
    y = y + .18 * peak1(through(cut(stick_slip(d, 40 - 14 * t(d) / d), 'low', 900, 1), steel(.8, 66, 620, 20, .18))) * hump(d, .45, .15, .55)
    return inside(y, space(2.2, top=900), .5), dict(press=1.8, start=.004, stop=1.0)


@sound('S_Cruise', .60, -25, 'Travel', 'Cruising: a deep, slow chord under the hull.', loop=True)
def cruise(_):
    s = 20.0
    chord = pad(s, ((41.25, .9), (A1, 1), (82.5, .75), (110, .6), (165, .30), (220, .14)), .35, 4, 1.5) * (1 + .18 * drift(s, .3))
    passing = mouth(s, ((140 * 2 ** (.5 * drift(s, .18)), .5, 1), (420 * 2 ** (.6 * drift(s, .25)), .35, .35), (1000 * 2 ** (.5 * drift(s, .2)), .35, .09)))
    lean = .30 * drift(s, .2)
    passing = (passing + sheen(s, .05 * (1 + .5 * drift(s, .3)))) * np.stack([1 + lean, 1 - lean]) * (1 + .18 * drift(s, .6))
    x = .80 * chord + .70 * passing + .50 * noise(s, band(30, 95)) * (1 + .25 * drift(s, .8))
    return inside(x, space(1.6, top=1400), .5, True), dict(press=.9)


@sound('S_CruiseEnd', .70, -20, 'Travel', 'Cruise drive lets go and the ship settles.')
def cruise_end(_):
    d = 2.8
    k = np.clip(t(d) / 1.6, 0, 1)
    y = drive(voice(d, 110 * .22 ** (k ** .8), ((1, 1), (1.5, .45), (2, .7), (3, .4), (4, .2)), detune=.3, loop=False), 1.5) * .6 + .42 * breath(d, 80 + 420 * (1 - k) ** 2, .7)
    y = y * (1 - k) ** 1.5
    put(y, .03, steel(1.2, 66, 780, 20, .16) + .6 * both(drive(sweep(1.2, 95, 34, .4) * decay(1.2, .13), 2)), .60)      # the clutch lets go
    put(y, .98, steel(.7, 90, 760, 12, .09), .20)
    put(y, 1.52, steel(.7, 118, 820, 10, .07), .10)
    return inside(y, space(1.8, top=1200), .5), dict(start=.006, stop=.8, wide=.75)


@sound('S_StarAim', .30, -31, 'Travel', 'The nose finds a star within reach.')
def star_aim(_):
    d = .25
    y = ring(d, ((440, 1, .045), (660, .42, .060), (1320, .07, .030))) * edge(len(t(d)), .004, .10)
    put(y, 0, steel(.05, 180, 900, 6, .008), .35)
    return inside(y, space(.25, top=2000), .4), dict(start=.002, stop=.09)


@sound('S_JumpSpool', .70, -17, 'Travel', 'Jump drive winding up for 5 s. Ends at its peak.')
def jump_spool(_):
    d = 5.0
    k = t(d) / d
    pitch = A1 / 2 * 4 ** (k ** 1.6)
    throb = .5 + .5 * np.sin(2 * np.pi * np.cumsum(1.2 * 15 ** (k ** 1.2)) / SR - np.pi / 2)        # slow blows that run together
    deep = drive(voice(d, pitch, ((1, 1), (2, .8), (3, .5), (4, .26), (5, .12)), detune=.22, loop=False) * (1 - .75 * (1 - k ** 2) * (1 - throb)), 1.9)
    wind = breath(d, 90 + 800 * k ** 2.2, .65) * (.3 + .7 * throb ** (1 - .8 * k))
    sky = pad(d, ((110, 1), (165, .8), (220, .6), (247.5, .35), (330, .35), (495, .16)), .9, 3)     # the star answering
    strain = peak1(through(cut(stick_slip(d, 22 + 46 * k ** 2, .7), 'low', 1400, 1), steel(.9, 72, 900, 28, .16)))
    shake = noise(d, band(28, 110)) * (.4 + .6 * throb)
    y = .60 * deep * (.15 + .85 * k) + .44 * wind * k ** 1.1 + .34 * sky * k ** 1.6 + .34 * strain * k ** 2.4 + .36 * shake * k ** 1.3 + sheen(d, .07 * k ** 3 * (.4 + .6 * throb))
    y = y * (.07 + .93 * k ** 1.5)
    put(y, .06, clutch(), .34)                            # the pilot must hear at once that it has begun
    put(y, .31, clutch(), .22)
    return inside(y, space(1.8, top=1500), .40), dict(start=.08, stop=.02, press=1.3, wide=.8)


@sound('S_JumpGo', .90, -12, 'Travel', 'The jump. A breath drawn in, then a dull crack .45 s later and a long fall.')
def jump_go(_):
    d, hit = 2.5, .45
    k = t(d)
    draw = np.clip(k / hit, 0, 1) ** 2.6 * (k < hit)
    y = .55 * breath(d, 90 + 900 * np.clip(k / hit, 0, 1) ** 3, .8) * draw
    back = steel(hit, 62, 820, 24, .16)[:, ::-1] * np.linspace(0, 1, len(t(hit))) ** 2                # steel heard backwards
    put(y, 0, back, .50)
    y = y + both(drive(sweep(d, 88, 21, .55) * np.exp(-k / .9) * np.minimum(k / .03, 1), 2.4)) * .50
    crack = .26 * noise(1.9, band(180, 1500)) * decay(1.9, .030, .0015) + sheen(1.9, .13 * decay(1.9, .10, .002), 1300, 3600) + 1.0 * both(drive(sweep(1.9, 130, 23, .28) * decay(1.9, .40, .002), 3)) + .45 * breath(1.9, 60 + 520 * np.exp(-t(1.9) / .10), 1.0) * decay(1.9, .30, .003)
    put(y, hit, crack, 1.1)
    put(y, hit, steel(1.9, 44, 420, 22, .55), .34)
    after = pad(d, ((A1, 1), (82.5, .8), (110, .7), (165, .5), (247.5, .3), (330, .2)), .9, 3) * np.clip((k - hit) / .25, 0, 1) * np.exp(-np.maximum(k - hit, 0) / 1.1)
    return inside(y + .24 * after, space(3.4, top=900), .6), dict(press=2.0, start=.004, stop=.7)


@sound('S_Tunnel', .70, -22, 'Travel', 'Inside the jump: wide, slow, immense.', loop=True)
def tunnel(_):
    s = 20.0
    low = pad(s, ((27.5, .5), (A1, 1), (82.5, .8), (110, .7)), .30, 4, 1.4) * (1 + .15 * drift(s, .25))
    high = pad(s, ((165, 1), (220, .7), (247.5, .7), (330, .6), (415.3, .35), (495, .3), (660, .14)), 1.1, 2, 1.6)
    swell = .55 + .45 * np.sin(2 * np.pi * 2 * t(s) / s)
    high = high * np.stack([.5 + swell, 1.5 - swell]) * (1 + .2 * drift(s, .4))                         # the chord moves slowly from side to side
    turn = .5 + .5 * np.sin(2 * np.pi * 3 * t(s) / s + np.array([[0], [2.2]]))
    walls = mouth(s, ((120 * 2 ** (.8 * drift(s, .15)), .45, 1), (350 * 2 ** (.9 * drift(s, .2)), .30, .5), (900 * 2 ** (.7 * drift(s, .2)), .30, .12)))
    flutter = 1 + .20 * drift(s, 6)
    x = .80 * low + .30 * high + .78 * walls * (.35 + turn) * flutter + .55 * noise(s, band(26, 85)) * (1 + .3 * drift(s, .9))
    x = x + sheen(s, .045 * turn * (1 + .5 * drift(s, .3)), 1400, 4500)
    return inside(x, space(4.0, top=2200), .8, True), dict(press=1.1)


@sound('S_JumpArrive', .80, -14, 'Travel', 'Out of the jump: release, a deep boom, and the hull settling.')
def jump_arrive(_):
    d = 3.0
    k = t(d)
    out = np.exp(-k / .34) * np.minimum(k / .006, 1)
    y = both(drive(sweep(d, 120, 24, .30) * decay(d, .48, .005), 2.8)) * 1.1
    y = y + .50 * breath(d, 75 + 640 * np.exp(-k / .22), .9) * out + .30 * noise(d, band(28, 110)) * decay(d, .6, .01) + sheen(d, .08 * out)
    y = y + .20 * pad(d, ((110, 1), (165, .8), (220, .6), (277.2, .4), (330, .35)), .8, 3) * hump(d, .25, .15, .8)        # the chord opens to major
    ease = through(cut(stick_slip(d, 34 - 7 * k, .9), 'low', 900, 1), steel(1.0, 64, 620, 26, .17)) * hump(d, .95, .25, .55)
    y = y + .22 * peak1(ease)
    for at, level in ((.62, .20), (1.13, .15), (1.48, .12), (2.02, .08)):
        put(y, at, steel(.6, rng.uniform(90, 170), 950, 12, .06), level)
    return inside(y, space(2.8, top=1100), .5), dict(press=1.8, start=.004, stop=.9)


# ==== Music of the place: chords that breathe, no tune ====

def bed(seconds, chords, width, partials, tilt, low, bright):
    """Chords that melt into each other round a circle, so there is no beginning. low is a steady ground note."""
    x = t(seconds)
    total = np.zeros((2, len(x)))
    for i, chord in enumerate(chords):
        away = (x / seconds * len(chords) - i + len(chords) / 2) % len(chords) - len(chords) / 2
        fade = np.cos(np.clip(away / 1.25, -1, 1) * np.pi / 2)                       # each chord overlaps the next
        if fade.max() > 0:
            voices = pad(seconds, [(hz, a) for hz, a in chord], width, partials, tilt)
            lean = .25 * drift(seconds, .06)
            total += voices * fade * np.stack([1 + lean, 1 - lean]) * (1 + .22 * drift(seconds, .10))
    ground = pad(seconds, low, .18, 3, 1.5) * (1 + .15 * drift(seconds, .08))
    dust = mouth(seconds, ((700 * 2 ** (.5 * drift(seconds, .07)), .4, 1), (1700 * 2 ** (.5 * drift(seconds, .09)), .45, .7)))
    return even(total + .42 * ground, 2.5, .7) + bright * dust * (1 + .4 * drift(seconds, .12))


def note(name):
    """Hertz of a note like A2 or C#3, tuned to A = 440."""
    steps = dict(C=-9, D=-7, E=-5, F=-4, G=-2, A=0, B=2)[name[0]] + name.count('#') - name[1:].count('b')
    return 440 * 2 ** (steps / 12 + int(name[-1]) - 4)


def chord(names, top=.35):
    """Lower notes stronger, the highest just a gleam."""
    parts = names.split()
    return [(note(p), 1 + (top - 1) * i / max(1, len(parts) - 1)) for i, p in enumerate(parts)]


@sound('S_Ambient_1', .35, -32.5, 'Ambience', 'Music bed, awe: cruising, inside the jump, above a planet.', loop=True)
def awe(_):
    x = bed(44.0, (chord('A2 E3 B3 C#4 E4'), chord('F#2 E3 A3 C#4 G#4'), chord('D2 A2 F#3 C#4 E4'), chord('E2 B2 A3 B3 F#4')), 1.0, 4, 1.55, chord('A1 E2', .5), .07)
    return inside(x, space(4.5, top=2200), 1.0, True), {}


@sound('S_Ambient_2', .30, -34, 'Ambience', 'Music bed, calm: whenever nothing else happens.', loop=True)
def calm(_):
    x = bed(48.0, (chord('D2 A2 F#3 A3 E4', .25), chord('B1 F#2 D3 A3 C#4', .25), chord('G2 D3 B3 F#4', .22), chord('A2 E3 A3 B3 E4', .22)), .6, 3, 1.9, chord('D2 A2', .5), .05)
    return inside(x, space(5.0, top=1700), 1.0, True), {}


@sound('S_Ambient_3', .35, -32, 'Ambience', 'Music bed, danger: raiders near.', loop=True)
def danger(_):
    s = 40.0
    x = bed(s, (chord('A1 E2 A2 Bb2 E3', .45), chord('G1 D2 Bb2 C#3 F3', .40), chord('A1 E2 C3 D#3 B3', .35), chord('F1 C2 A2 B2 E3', .40)), .8, 5, 1.25, chord('A1 Bb1', .35), .09)
    beat = np.zeros((2, len(t(s))))
    for k in range(34):                                                                   # a slow heart, far below
        put(beat, k * s / 34 + .08, drive(sweep(.7, 74, 42, .4) * decay(.7, .12, .02), 1.5) * edge(len(t(.7)), .01, .3), rng.uniform(.6, 1))
    return inside(x + .55 * beat * (1 + .5 * drift(s, .07)), space(4.5, top=1300), .9, True), {}


def table():
    """What the importer and the sound board need to know."""
    return {name: {k: e[k] for k in ('volume', 'loop', 'loud', 'group', 'text', 'family')} for name, e in BOOK.items()}


def main():
    out, wanted = sys.argv[1], sys.argv[2:]
    os.makedirs(out, exist_ok=True)
    names = [n for n, e in BOOK.items() if not wanted or n in wanted or e['family'] in wanted]
    names.sort(key=lambda n: not BOOK[n]['loop'])            # the long ones first, so the workers finish together
    with ProcessPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
        for name, long, top, loud in pool.map(work, names, [out] * len(names)):
            e = BOOK[name]
            note_ = '' if abs(loud - e['loud']) < .5 else f"   wanted {e['loud']}"
            print(f"{name:18s} {long:5.2f} s  peak {top:.2f}  volume {e['volume']:.2f}  {loud:6.1f} LUFS in the game{note_}", flush=True)
    with open(f'{out}/table.json', 'w', encoding='utf-8') as f:
        json.dump(table(), f, indent=1)


if __name__ == '__main__':
    main()
