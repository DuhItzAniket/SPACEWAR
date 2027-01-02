"""Original game sounds, made from maths. Usage: python sounds.py <output folder>"""
import os
import sys
import wave
import zlib
import numpy as np

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
SR = 44100
rng = np.random.default_rng(7)


def t(seconds):
    return np.arange(int(SR * seconds)) / SR


def shaped_noise(seconds, curve):
    """Noise with a chosen spectrum. It repeats perfectly, so loops have no click."""
    n = int(SR * seconds)
    f = np.fft.rfftfreq(n, 1 / SR)
    spec = curve(np.maximum(f, 1)) * np.exp(1j * rng.uniform(0, 2 * np.pi, f.size))
    x = np.fft.irfft(spec, n)
    return x / np.abs(x).max()


def band(lo, hi, slope=2.0):
    return lambda f: 1 / (1 + (lo / f) ** (2 * slope)) / (1 + (f / hi) ** (2 * slope)) / np.sqrt(f)


def loop_tone(seconds, hz, phase=0.0):
    return np.sin(2 * np.pi * round(hz * seconds) / seconds * t(seconds) + phase)   # whole cycles only


def sweep(seconds, a, b, power=1.0):
    k = (t(seconds) / seconds) ** power
    return np.sin(2 * np.pi * np.cumsum(a * (b / a) ** k) / SR)


def decay(seconds, tau, attack=.002):
    x = t(seconds)
    return np.minimum(x / attack, 1) * np.exp(-x / tau) * np.minimum((seconds - x) / .01, 1)


def save(name, x, peak):
    x = np.tanh(x / np.abs(x).max() * 1.3)
    x = x / np.abs(x).max() * peak
    with wave.open(f'{OUT}/{name}.wav', 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((x * 32767).astype('<i2').tobytes())
    print(f'{name:14s} {len(x)/SR:5.2f} s  peak {np.abs(x).max():.2f}  rms {np.sqrt((x**2).mean()):.3f}')


s = 6.0
beat = 1 + .10 * loop_tone(s, .5) + .05 * loop_tone(s, 3.1)
save('S_Engine', (shaped_noise(s, band(28, 150)) * 1.3 + .35 * loop_tone(s, 41) + .25 * loop_tone(s, 61.5, 1) + .12 * loop_tone(s, 123) + .10 * shaped_noise(s, band(500, 1800))) * beat, .80)
save('S_Room', shaped_noise(s, band(90, 420)) + .30 * loop_tone(s, 55) + .12 * loop_tone(s, 110, 2) + .05 * shaped_noise(s, band(1500, 5000)), .45)
for k in range(3):
    d = .34
    save(f'S_Blaster_{k+1}', sweep(d, 1250 + 90 * k, 105, .55) * decay(d, .075) + .7 * sweep(d, 210, 48, .5) * decay(d, .11) + .45 * shaped_noise(d, band(900, 6000)) * decay(d, .022), .80)
d = .42
save('S_RaiderShot', np.sign(sweep(d, 420, 62, .6)) * .5 * decay(d, .10) + sweep(d, 160, 40) * decay(d, .15) + .3 * shaped_noise(d, band(300, 2500)) * decay(d, .05), .70)
d = .9
metal = sum(a * np.sin(2 * np.pi * f * t(d)) * np.exp(-t(d) / u) for f, a, u in ((183, .5, .22), (311, .34, .17), (497, .22, .12), (868, .12, .07)))
save('S_HullHit', sweep(d, 120, 34, .4) * decay(d, .16) * 1.5 + metal * .6 + shaped_noise(d, band(80, 1400)) * decay(d, .06), .92)
d = .55
save('S_ShieldHit', shaped_noise(d, band(700, 3200)) * decay(d, .12) * .7 + sweep(d, 900, 320) * decay(d, .14) * .45 + sweep(d, 140, 60) * decay(d, .12), .66)
d = 3.6
body = shaped_noise(d, band(25, 210)) * (decay(d, .75) + .35 * np.exp(-((t(d) - .32) / .10) ** 2) + .25 * np.exp(-((t(d) - .68) / .14) ** 2))
save('S_Explosion', body * 2.4 + sweep(d, 95, 22, .3) * decay(d, .45) * 1.5 + shaped_noise(d, band(400, 4200)) * decay(d, .13) * .7, .95)
d = 1.3
save('S_Boost', shaped_noise(d, band(60, 900)) * np.minimum(t(d) / .18, 1) * np.exp(-np.maximum(t(d) - .2, 0) / .38) + .5 * sweep(d, 46, 110, .6) * decay(d, .5, .1), .70)
d = .5
chirp = np.concatenate([np.sin(2 * np.pi * 740 * t(.09)) * np.hanning(len(t(.09))), np.zeros(int(.05 * SR)), np.sin(2 * np.pi * 740 * t(.09)) * np.hanning(len(t(.09)))])
save('S_Warning', np.pad(chirp, (0, int(d * SR) - len(chirp))) + 1e-9, .38)
for k in range(4):
    d = .22
    save(f'S_Step_{k+1}', sweep(d, 150 + 14 * k, 60) * decay(d, .035) + .55 * shaped_noise(d, band(180, 1500 + 200 * k)) * decay(d, .025), .42)


# ---- Weapons, cruise drive, crashes and damage ----
# Everything above must keep producing the very same files, so each sound below has its own random
# numbers, seeded from its name. One can be changed without touching any other.
# Space is silent: these are what the crew hears through the frame, so lows and steel, little air.

def begin(name):
    global rng
    rng = np.random.default_rng(zlib.crc32(name.encode()))


def finish(name, x, peak, loop=False, drive=1.0, start=.001, stop=.03):
    """Removes rumble too low to hear (it only wastes level), presses the loud parts, fades both ends."""
    n = len(x)
    pad = 0 if loop else SR // 2          # a loop wraps round, a single sound must not
    f = np.fft.rfftfreq(n + pad, 1 / SR)
    x = np.fft.irfft(np.fft.rfft(x, n + pad) / (1 + (20 / np.maximum(f, .01)) ** 6), n + pad)[:n]
    x = np.tanh(x / np.abs(x).max() * drive)
    if not loop:
        x = x * edge(n, start, stop)
    save(name, x, peak)


def edge(n, start, stop):
    x = np.arange(n) / SR
    rise = np.clip(x / start, 0, 1)
    fall = np.clip(x[::-1] / stop, 0, 1)
    return np.sin(rise * np.pi / 2) ** 2 * np.sin(fall * np.pi / 2) ** 2


def drift(seconds, hz):
    """Slow random movement between -1 and 1, without a seam."""
    x = shaped_noise(seconds, lambda f: 1.0 / (1 + (f / hz) ** 6))
    x = x - x.mean()
    return x / np.abs(x).max()


def hump(seconds, at, rise, fall):
    """Swells up to one moment and dies away after it."""
    x = t(seconds) - at
    return np.where(x < 0, np.exp(-(x / rise) ** 2), np.exp(-np.maximum(x, 0) / fall))


def gliding_noise(seconds, centre, octaves=.8):
    """Noise whose pitch follows a curve: a blend of fixed bands, so it stays smooth."""
    total = np.zeros(int(SR * seconds))
    for c in 40 * 2 ** np.arange(0, 8.5, .5):
        weight = np.exp(-(np.log2(c / centre) / octaves) ** 2)
        total += weight * shaped_noise(seconds, band(c / 1.3, c * 1.3, 3))
    return total / np.abs(total).max()


def glide(hz, harmonics):
    """A tone with overtones along a pitch curve. harmonics is a list of (multiple, level)."""
    turn = 2 * np.pi * np.cumsum(np.broadcast_to(hz, hz.shape)) / SR
    return sum(a * np.sin(m * turn) for m, a in harmonics)


def ring(seconds, modes):
    """Struck steel: uneven partials, each dying at its own speed. (hertz, level, seconds)"""
    x = t(seconds)
    return sum(a * np.sin(2 * np.pi * f * x) * np.exp(-x / u) for f, a, u in modes)


def steel(seconds, lo, hi, count, tau):
    """The ring of one random piece of hull. Higher partials are weaker and shorter."""
    f = np.sort(lo * (hi / lo) ** rng.uniform(0, 1, count))
    return ring(seconds, [(h, (lo / h) ** .45 * rng.uniform(.4, 1), tau * (lo / h) ** .45 * rng.uniform(.6, 1.3)) for h in f])


def through(x, body, loop=False):
    """Plays x through a body (its response to one tap)."""
    n = len(x) if loop else len(x) + len(body)
    y = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(body, n), n)[:len(x)]
    return y / np.abs(y).max()


def frame(x, wet=.5, tau=.28, lo=70, hi=1400, loop=False):
    """Adds the hull around the listener: a dull, dense tail."""
    d = len(x) / SR if loop else tau * 5
    body = shaped_noise(d, band(lo, hi)) * np.exp(-t(d) / tau)
    return x / np.abs(x).max() + wet * through(x, body, loop)


def stick_slip(seconds, rate, rough=.35):
    """Metal under strain moves in tiny jumps. Returns the jumps; play them through steel."""
    turn = np.cumsum(rate * np.exp(rough * drift(seconds, 14))) / SR
    jumps = np.diff(np.floor(turn), prepend=0) > 0
    return jumps * rng.uniform(.35, 1, len(turn))


def rattle(seconds, times, lo, hi, tau, level):
    """Loose things landing: one small piece of steel per moment."""
    total = np.zeros(int(SR * seconds))
    for at, a in zip(times, level):
        knock = steel(tau * 5, lo * rng.uniform(.8, 1.3), hi, 7, tau)
        put(total, at, knock * a * edge(len(knock), .0008, tau))
    return total


def put(total, at, piece, level=1.0):
    i = int(at * SR)
    k = min(len(piece), len(total) - i)
    if k > 0:
        total[i:i + k] += level * piece[:k]


def blast(seconds, tau, low=34, top=900):
    """A charge going off against the frame: a hard front, a push and a rolling body."""
    return (1.3 * sweep(seconds, 150, low, .35) * decay(seconds, tau * 1.5, .0015)
            + 1.1 * shaped_noise(seconds, band(45, 260)) * decay(seconds, tau * 1.8, .003)
            + 1.2 * shaped_noise(seconds, band(160, top)) * decay(seconds, tau, .001)
            + 1.1 * shaped_noise(seconds, band(900, 5000)) * decay(seconds, tau * .16, .0006))


# Laser: a tight mains-like hum. The pairs of partials sit a third of a hertz apart, which is the slow beating.
begin('S_Beam')
s = 3.0
hum = sum(a * (loop_tone(s, 118 * m) + .8 * loop_tone(s, 118 * m + 1 / 3 * (1 + m % 3), m)) for m, a in ((1, 1), (2, .75), (3, .5), (4, .22), (5, .26), (7, .13), (9, .07)))
sizzle = shaped_noise(s, band(3200, 8500)) * np.abs(loop_tone(s, 59)) ** 3 * (.7 + .3 * drift(s, 9))
finish('S_Beam', hum / np.abs(hum).max() + .20 * sizzle + .16 * shaped_noise(s, band(300, 1100)) * (1 + .5 * drift(s, 20)) + .25 * loop_tone(s, 59), .62, loop=True)

begin('S_BeamHot')
d = .8
x = .55 * ring(d, ((172, 1, .05), (405, .6, .03), (930, .3, .016)))
for at in (.03, .17):
    put(x, at, glide(np.full(int(SR * .1), 466.0), ((1, 1), (2, .25), (3, .22), (5, .06))) * np.hanning(int(SR * .1)) ** .6, .6)
hiss = gliding_noise(d, 900 + 3600 * np.exp(-t(d) / .22)) * np.clip((t(d) - .14) / .05, 0, 1) * np.exp(-np.maximum(t(d) - .2, 0) / .19)
finish('S_BeamHot', x + .9 * hiss + .35 * shaped_noise(d, band(70, 300)) * hump(d, .2, .04, .15), .62, stop=.08)

# Rail gun. The charge stops at its loudest: the shot takes over from there.
begin('S_RailCharge')
d = 1.1
k = t(d) / d
pitch = 48 * 4.2 ** (k ** 1.3)
pulse = .62 + .38 * np.sin(2 * np.pi * np.cumsum(7 * 6 ** k) / SR)      # quickening throb
x = glide(pitch, ((1, 1), (2, .7), (3, .45), (4, .2), (6, .12))) * pulse + .22 * k * glide(pitch * 7.03, ((1, 1), (2.01, .3))) + .55 * k ** 2 * gliding_noise(d, 150 + 1300 * k ** 2) + .5 * k ** 3 * through(stick_slip(d, 30 + 40 * k), steel(.3, 130, 1500, 16, .06))
finish('S_RailCharge', x * (.05 + .95 * k ** 1.7), .66, start=.02, stop=.006)

begin('S_RailFire')
d = 2.0
crack = shaped_noise(d, band(350, 7000)) * decay(d, .012, .0004) * 3.4 + shaped_noise(d, band(160, 1900)) * decay(d, .06, .0006) * 1.7
push = sweep(d, 210, 27, .28) * decay(d, .24, .001) * 1.35 + shaped_noise(d, band(32, 190)) * decay(d, .32, .002) * .9
rail = ring(d, ((97, .4, .75), (163, .45, .68), (241, .45, .64), (389, .42, .58), (613, .36, .50), (947, .26, .40), (1420, .15, .28), (2130, .07, .15)))
x = crack + push + .75 * rail * (1 + .12 * np.sin(2 * np.pi * 7.3 * t(d)))
put(x, .21, ring(.5, ((118, 1, .09), (276, .6, .06), (640, .3, .03))) + .5 * shaped_noise(.5, band(150, 1600)) * decay(.5, .025), .45)   # the barrel slides home
finish('S_RailFire', frame(x, .55, .36), .95, drive=1.9, start=.0005, stop=.25)

begin('S_RailHit')
d = .9
x = sweep(d, 105, 31, .4) * decay(d, .17, .006) * 1.4 + shaped_noise(d, band(38, 260)) * decay(d, .15, .007) + .3 * ring(d, ((142, 1, .2), (263, .6, .14), (437, .3, .09))) + .22 * shaped_noise(d, band(250, 1100)) * decay(d, .05, .004)
finish('S_RailHit', frame(x, .45, .2, 50, 600), .78, start=.004, stop=.15)

# Missiles
begin('S_MissileLaunch')
d = 1.4
x = ring(d, ((128, 1, .06), (297, .8, .045), (655, .45, .025), (1310, .2, .012))) + .5 * shaped_noise(d, band(300, 3500)) * decay(d, .012, .0005)
put(x, .07, ring(.3, ((105, 1, .05), (232, .7, .035), (810, .3, .015))), .7)
go = np.clip((t(d) - .13) / .07, 0, 1) ** 1.5 * np.exp(-np.maximum(t(d) - .24, 0) / .30)
x = x + 1.5 * gliding_noise(d, 190 + 1150 * hump(d, .30, .09, .24)) * go + .9 * shaped_noise(d, band(38, 170)) * go + .35 * sweep(d, 62, 130, .7) * go
finish('S_MissileLaunch', frame(x, .25, .15), .80, drive=1.3, start=.0006, stop=.15)

begin('S_MissileLock')
d = .5
x = np.zeros(int(SR * d))
for at, hz, long in ((0, 523, .055), (.1, 659, .055), (.2, 784, .29)):
    n = int(SR * long)
    put(x, at, glide(np.full(n, float(hz)), ((1, 1), (2, .16), (3, .07))) * edge(n, .008, .03), 1.0 if at < .2 else .8)
finish('S_MissileLock', x, .30)

begin('S_MissileAlarm')
d = .7
x = np.zeros(int(SR * d))
for at, hz in ((0, 440), (.13, 440), (.26, 587), (.39, 587)):       # low and buzzing: it must press, not hurt
    n = int(SR * .105)
    put(x, at, glide(np.full(n, float(hz)), ((.5, .55), (1, 1), (2, .4), (3, .33), (4, .12), (5, .1))) * edge(n, .005, .02))
finish('S_MissileAlarm', frame(x, .18, .05, 200, 1800), .50, drive=1.4, stop=.05)

begin('S_MissileHit')
d = 1.4
x = blast(d, .11) + .5 * steel(d, 85, 1300, 14, .3)
when = .18 + .9 * rng.uniform(0, 1, 11) ** 1.5
x = x / np.abs(x).max() + rattle(d, when, 320, 2600, .03, .16 * np.exp(-when / .6))
finish('S_MissileHit', frame(x, .5, .25), .92, drive=1.9, start=.0006, stop=.2)

# Defence gun: sixty rounds per loop from six barrels that are not quite alike, and its gearbox.
begin('S_Defence')
s = 1.2
n = int(SR * s)
barrel = rng.uniform(.75, 1, 6)
shots = np.zeros(n)
for k in range(60):
    shots[int(k * n / 60)] = barrel[k % 6] * rng.uniform(.9, 1)
knock = sweep(.12, 240, 62, .4) * decay(.12, .016, .001) + .55 * steel(.12, 170, 1900, 12, .016) + .5 * shaped_noise(.12, band(250, 2600)) * decay(.12, .005, .0005)
x = through(shots, knock, loop=True) + .10 * loop_tone(s, 325) + .05 * loop_tone(s, 975, 1) + .12 * shaped_noise(s, band(60, 300))
finish('S_Defence', frame(x, .30, .06, 70, 900, loop=True), .66, loop=True, drive=1.2)

begin('S_Select')
d = .18
x = ring(d, ((196, .9, .022), (418, .7, .016), (905, .4, .009), (1730, .15, .005))) + .5 * shaped_noise(d, band(500, 4000)) * decay(d, .004, .0005)
put(x, .055, ring(.12, ((148, 1, .024), (335, .8, .018), (760, .35, .01))) + .25 * shaped_noise(.12, band(300, 2500)) * decay(.12, .006, .0005), 1.1)
finish('S_Select', x, .46, start=.0008, stop=.03)

# Cruise drive. S_CruiseSpool ends at full strength, S_CruiseGo takes over, S_Cruise carries on.
begin('S_CruiseSpool')
d = 3.0
k = t(d) / d
pitch = 27.5 * 4 ** (k ** 1.2)
x = glide(pitch, ((1, 1), (1.503, .5), (2, .75), (3, .42), (4.01, .25), (6, .1))) * (1 + .22 * np.sin(2 * np.pi * np.cumsum(2 + 9 * k) / SR)) + .16 * k * glide(pitch * 6.02, ((1, 1), (1.007, .8))) + .9 * (.25 + k) * gliding_noise(d, 90 + 620 * k ** 1.6)
finish('S_CruiseSpool', x * (.04 + .96 * k ** 1.25), .74, start=.05, stop=.04)

begin('S_CruiseGo')
d = 1.6
swell = np.minimum(t(d) / .07, 1) ** 1.5 * np.exp(-np.maximum(t(d) - .18, 0) / .42)
x = 1.5 * sweep(d, 110, 33, .45) * swell + 1.5 * gliding_noise(d, 95 + 1000 * hump(d, .17, .08, .30)) * swell + .8 * shaped_noise(d, band(30, 130)) * swell + .25 * through(stick_slip(d, 46 - 20 * t(d) / d), steel(.5, 90, 800, 14, .14)) * hump(d, .35, .12, .35)
finish('S_CruiseGo', frame(x, .35, .35, 45, 700), .92, drive=1.7, start=.004, stop=.35)

begin('S_Cruise')
s = 6.0
calm = 1 + .12 * loop_tone(s, 1 / 3) + .07 * loop_tone(s, .5, 2)
chord = sum(a * (loop_tone(s, h) + .7 * loop_tone(s, h + 1 / 3, h) + .5 * loop_tone(s, h - 1 / 6, 2 * h)) for h, a in ((41, .8), (55, 1), (82.5, .8), (110, .6), (165, .34), (220, .2), (330, .1)))
x = chord / np.abs(chord).max() * calm + .8 * shaped_noise(s, band(45, 330)) * (1 + .25 * drift(s, 1.0)) + .16 * shaped_noise(s, band(500, 2400)) * (1 + .5 * drift(s, .8))
finish('S_Cruise', x, .68, loop=True)

begin('S_CruiseEnd')
d = 1.5
k = t(d) / d
pitch = 105 * .2 ** (k ** .8)
x = glide(pitch, ((1, 1), (1.503, .5), (2, .8), (3, .45), (4.01, .25), (6, .12))) + .14 * glide(pitch * 6.02, ((1, 1), (1.007, .8))) + .9 * gliding_noise(d, 80 + 650 * (1 - k) ** 2)
x = x * (1 - k) ** 1.5
put(x, .03, ring(.6, ((88, 1, .12), (187, .7, .09), (420, .3, .04))) + .4 * shaped_noise(.6, band(150, 1200)) * decay(.6, .02), 1.3)   # clutch lets go
put(x, .98, ring(.4, ((120, 1, .05), (290, .6, .03))), .35)
finish('S_CruiseEnd', x, .76, start=.008, stop=.25)

# Turbo lies on top of S_Engine: torn exhaust noise and weight, few tones of its own.
begin('S_Turbo')
s = 4.0
torn = shaped_noise(s, band(120, 1100, 1.4))
torn = np.maximum(torn, 0) ** 1.5 - .6 * np.maximum(-torn, 0) ** 1.2      # steep on one side: the crackle of a big exhaust
flutter = 1 + .30 * drift(s, 12) + .10 * loop_tone(s, 5.25)
x = shaped_noise(s, band(36, 190)) * 1.2 * (1 + .25 * drift(s, 5)) + 1.3 * (torn - torn.mean()) / np.abs(torn).max() * flutter + .30 * loop_tone(s, 52) + .22 * loop_tone(s, 78.25, 1) + .12 * loop_tone(s, 156.5, 2)
finish('S_Turbo', x, .84, loop=True, drive=1.5)

# Crashes
for i in range(3):
    begin(f'S_Crash_{i+1}')
    d = 1.6
    x = blast(d, .10 + .015 * i, 25, 650) + .55 * steel(d, 62 + 9 * i, 900, 16, .42)
    x = x / np.abs(x).max()
    k = t(d)
    rate = (70 + 130 * np.exp(-k / .25) + 25 * i) * (1 + .3 * np.sin(2 * np.pi * (1.1 + .4 * i) * k + i))
    tear = through(stick_slip(d, rate, .6), steel(.35, 210 + 35 * i, 2900, 26, .05)) * hump(d, .13 + .05 * i, .06, .24) * (1 + .5 * drift(d, 11))
    when = .25 + 1.05 * rng.uniform(0, 1, 15) ** 1.4
    x = x + .62 * tear + rattle(d, when, 240, 2200, .028, .17 * rng.uniform(.4, 1, 15) * np.exp(-when / .8))
    put(x, .19 + .07 * i, blast(.7, .06, 30, 500), .28)       # the second bounce
    finish(f'S_Crash_{i+1}', frame(x, .5, .32, 55, 900), .95, drive=1.9, start=.0008, stop=.3)

begin('S_Scrape')
d = 1.2
k = t(d)
grip = .65 + .35 * drift(d, 9)
x = through(stick_slip(d, 105 + 45 * drift(d, 2.5), .7), steel(.25, 150, 2400, 26, .035)) * grip + .8 * shaped_noise(d, band(180, 1700)) * grip ** 2 + .6 * shaped_noise(d, band(40, 170)) * (1 + .4 * drift(d, 7))
finish('S_Scrape', frame(x, .35, .15, 70, 900) * np.minimum(k / .06, 1) * np.exp(-np.maximum(k - .75, 0) / .18), .74, drive=1.3, start=.01, stop=.2)

for i in range(3):
    begin(f'S_Blast_{i+1}')
    d = .9
    x = blast(d, .065 + .012 * i, 38 - 4 * i, 1300 - 250 * i) + .35 * steel(d, 105 + 18 * i, 1500, 12, .15)
    when = .12 + .5 * rng.uniform(0, 1, 7) ** 1.4
    x = x / np.abs(x).max() + rattle(d, when, 420, 3000, .018, .15 * np.exp(-when / .35))
    finish(f'S_Blast_{i+1}', frame(x, .45, .16, 110, 1600), .86, drive=1.7, start=.0006, stop=.15)

# The ship comes apart. The blast is at 2.0 s, when a breaking player ship splits in the simulation.
begin('S_Breakup')
d = 4.5
k = t(d)
bulk = steel(.7, 92, 950, 26, .15)
load = np.minimum(k / 1.9, 1) ** 1.6 * np.exp(-np.maximum(k - 2.0, 0) / .16)
groan = through(stick_slip(d, 34 + 22 * k.clip(0, 2) / 2 + 9 * np.sin(2 * np.pi * .9 * k), .7), bulk) * (.42 + .58 * load) * np.clip((2.3 - k) / .2, 0, 1)
late = through(stick_slip(d, 47 - 7 * k.clip(2, 4.5), .8), steel(.6, 95, 900, 22, .13)) * hump(d, 2.95, .22, .45)
x = .50 * groan * np.minimum(k / .15, 1) + .22 * late + .35 * load * shaped_noise(d, band(35, 210))
for at, level in ((.42, .28), (.86, .36), (1.18, .30), (1.47, .46), (1.71, .40), (1.86, .5)):      # frames letting go, closer and closer
    snap = shaped_noise(.6, band(260, 4200)) * decay(.6, .010, .0005) + steel(.6, rng.uniform(110, 190), 1900, 14, .10) * .8 + .8 * sweep(.6, 160, 40, .4) * decay(.6, .07, .001)
    put(x, at, snap / np.abs(snap).max(), level)
big = blast(2.5, .24, 23, 1000)
put(x, 2.0, big / np.abs(big).max(), 1.25)
small = blast(1.2, .10, 32, 800)
for at, level in ((2.37, .42), (2.71, .30), (3.18, .17)):
    put(x, at, small / np.abs(small).max(), level)
when = 2.2 + 1.9 * rng.uniform(0, 1, 38) ** 1.25
x = x + rattle(d, when, 170, 2100, .045, .17 * rng.uniform(.35, 1, 38) * np.exp(-(when - 2.2) / 1.1))
finish('S_Breakup', frame(x, .5, .42, 50, 1000), .95, drive=1.8, start=.02, stop=.6)

# Air and leaks
begin('S_Air')
s = 6.0
gust = drift(s, .9)
buffet = (1 + .42 * drift(s, 8)) * (1 + .22 * gust)
x = gliding_noise(s, 330 * 2 ** (.75 * gust), .9) * buffet + .9 * shaped_noise(s, band(30, 110)) * (1 + .6 * drift(s, 6)) + .22 * shaped_noise(s, band(900, 3200)) * (1 + .6 * gust) + .10 * shaped_noise(s, band(610, 660, 6)) * (1 + gust)
finish('S_Air', x, .74, loop=True, drive=1.2)

begin('S_Vent')
s = 3.0
spit = 1 + .22 * drift(s, 16) + .10 * loop_tone(s, 11)
x = shaped_noise(s, band(1500, 5200)) * spit + .35 * shaped_noise(s, band(2300, 2700, 5)) + .5 * shaped_noise(s, band(160, 700)) * spit
finish('S_Vent', x, .50, loop=True)

# Strain and refusal
begin('S_Groan')
s = 5.0
slow = 1 + .5 * drift(s, .8)
strain = through(shaped_noise(s, band(24, 90)) * (1 + .6 * drift(s, 5)), steel(.8, 70, 620, 24, .16), loop=True)
x = strain * slow + .35 * loop_tone(s, 33) * (1 + .4 * drift(s, 2)) + .25 * loop_tone(s, 49.4, 1) * (1 + .5 * drift(s, 1.4)) + .10 * shaped_noise(s, band(300, 1200)) * slow
finish('S_Groan', x, .72, loop=True, drive=1.3)

begin('S_Refuse')
d = .42
x = np.zeros(int(SR * d))
for at, hz in ((0, 196), (.17, 147)):                                                          # two falling, dull notes: no
    n = int(SR * .16)
    k = np.arange(n) / SR
    put(x, at, (np.sin(2 * np.pi * hz * k) + .35 * np.sin(4 * np.pi * hz * k) + .12 * np.sin(6 * np.pi * hz * k)) * np.hanning(n) ** .6)
finish('S_Refuse', x, .45)
