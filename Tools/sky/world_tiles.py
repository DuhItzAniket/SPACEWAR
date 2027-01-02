"""Makes the three repeating pictures for the worlds that are not like the home planet. Own work, no outside data.

    python world_tiles.py [folder] [crater] [ice] [swirl]     default C:/SpaceWarArt/tex and all three, about two minutes

Needs what planet_tiles.py needs, and torch for the swirl (a graphics card helps, but is not needed).

planet_crater.png  ground hit by rocks of every size for a few billion years (moons and dry worlds).
                   red, green = slope east and south (-1.25..1.25), blue = height, alpha = bright young rays and dark old dust
planet_ice.png     a shell of ice that cracked, slipped and froze again. Same channels, alpha = clear blue ice in the cracks
planet_swirl.png   real two-dimensional turbulence, for the clouds of giant planets. red, green = two dyes stirred into it,
                   blue = broad swells of the cloud deck, alpha = eddies
All repeat without a seam. kestrel_planet.py imports them, Planet.hlsl and its parts read them.
"""
import sys

import numba as nb
import numpy as np
from scipy.ndimage import gaussian_filter

from planet_tiles import SIZE, cells, moved, near, noise, save

GRID = np.stack(np.mgrid[:SIZE, :SIZE][::-1]).astype('f4') / SIZE


def spread(v, low=.3, high=99.7):
    a, b = np.percentile(v, [low, high])
    return (v - a) / (b - a)


def slopes(z):
    """z in widths of the picture. Returns the two slope layers as they are stored."""
    east, south = (np.roll(z, -1, 1) - np.roll(z, 1, 1)) * SIZE / 2, (np.roll(z, -1, 0) - np.roll(z, 1, 0)) * SIZE / 2
    print('height', np.percentile(z, 99.9) - np.percentile(z, .1), 'slope', np.percentile(np.hypot(east, south), [50, 95, 99.9]).round(3), flush=True)
    return [east / 2.5 + .5, south / 2.5 + .5]


# --- craters ----------------------------------------------------------------------------------------------------------

@nb.njit(cache=True)
def around(t, many, salt):
    """Uneven bumps along a circle, -1 to 1: no two of the same width or height."""
    x = (t / 6.283185 + 1.) % 1. * many; i = int(x); f = x - i; f = f * f * (3 - 2 * f)
    p, q = np.sin((i % many + 1) * 127.1 + salt * 311.7) * 43758.5453, np.sin(((i + 1) % many + 1) * 127.1 + salt * 311.7) * 43758.5453
    return ((p - np.floor(p)) * (1 - f) + (q - np.floor(q)) * f) * 2 - 1


@nb.njit(cache=True)
def strike(z, tone, x0, y0, a, fresh, big, wob, rays):
    """One crater of radius a (in cells). fresh: 1 new, 0 worn down. big: has a flat floor and a central peak."""
    n = z.shape[0]; reach = a * 2.6; r = int(reach) + 1
    base = 0.; count = 0.
    for k in range(16):                                    # the height of the ground it falls on
        t = k * .3927; base += z[int(np.floor(y0 + 1.1 * a * np.sin(t))) % n, int(np.floor(x0 + 1.1 * a * np.cos(t))) % n]; count += 1.
    base /= count
    deep, rim = a * (.40 - .22 * big) * (.22 + .78 * fresh), a * (.085 - .03 * big) * (.12 + .88 * fresh)
    for j in range(-r, r + 1):
        for i in range(-r, r + 1):
            d = np.hypot(i, j) / a
            if d > 2.6:
                continue
            t = np.arctan2(j, i)
            d *= 1 + wob[0] * np.cos(2 * t + wob[1]) + wob[2] * np.cos(3 * t + wob[3]) + wob[4] * np.cos(5 * t + wob[5]) + .6 * wob[2] * np.cos(9 * t + wob[1])
            v, u = (int(y0) + j) % n, (int(x0) + i) % n
            if d < 1:
                flat = .62 * big * (.6 + .4 * fresh)
                s = max(d - flat, 0.) / (1 - flat); s = s * s * (1.25 - .25 * s * s)
                h = -deep + (deep + rim) * s + big * deep * .42 * np.exp(-(d / .14) ** 2) * fresh
                if big > 0:                                # the walls came down in steps
                    h += big * fresh * deep * .06 * np.sin(d * 30 + 2 * np.cos(4 * t + wob[3])) * max(0., min((d - .6) * 6, (1 - d) * 8, 1.))
                q = min(max((d - .55) / .45, 0.), 1.)      # what was there shows through at the rim of a worn one
                old = .25 * (1 - fresh) * (1 - q) + (1 - .75 * fresh) * q * q
                z[v, u] = base * (1 - old) + z[v, u] * old + h
            else:
                f = (1 / d ** 3 - .057) / .943
                bend = t + .10 * np.sin(d * 2.3 + wob[3]) + .05 * np.sin(d * 5.1 + wob[1])   # thrown out in streaks that wander
                streak = .50 * around(bend, 11, wob[1]) + .34 * around(bend, 27, wob[3]) + .26 * around(bend + .03 * d, 61, wob[5])
                grain = 1 + .55 * fresh * streak * min((d - 1) * 3.5, 1.)
                keep = 1 - .75 * f * fresh                 # thrown out ground buries what was there
                z[v, u] = (z[v, u] - base) * keep + base + rim * f * grain
            if fresh > .7:
                tone[v, u] += (fresh - .7) * 1.6 * (np.exp(-max(d - .9, 0.) * 1.6) - .074) * (1 if d < 1 else grain)
    if rays > 0:                                           # a few young ones have long bright rays
        r = int(a * 9)
        for j in range(-r, r + 1):
            for i in range(-r, r + 1):
                d = np.hypot(i, j) / a
                if 1 < d < 9:
                    t = np.arctan2(j, i); s = 0.
                    for k in range(5):
                        s += max(np.cos(t * (3 + 2 * k) + wob[k] * 40 + .25 * np.sin(d * 1.3 + k)), 0.) ** (4 + 7 * k)
                    tone[(int(y0) + j) % n, (int(x0) + i) % n] += rays * (s * .34 + .55 * np.exp(-(d - 1) * 1.1)) * (1 - d / 9) ** 1.5


def crater(seed=5):
    r, z, tone = np.random.default_rng(seed), noise(SIZE, 1.7, 2, 300, 4).astype('f8') * 2.2, np.zeros((SIZE, SIZE))
    # How many of each size: as many as the ground can hold before new ones wipe out old ones. Big ones are rarer than that.
    radius = []
    for a in 1.6 * 2 ** (np.arange(0, 7.4, .2)):
        radius += [a * 2 ** r.uniform(0, .2) for _ in range(r.poisson(.045 * (SIZE / a) ** 2 * .2 * min(1, (70 / a) ** .5)))]
    radius = np.array(radius)[r.permutation(len(radius))]
    age = np.linspace(0, 1, len(radius))
    print('craters', len(radius), flush=True)
    for a, t in zip(radius, age):
        fresh = np.clip(.12 + .8 * t ** 2 * r.random() ** .6 + .35 * (r.random() < .03), 0, 1)
        wob = np.array([.05, 0, .03, 0, .018, 0]) * r.uniform(.3, 1.5) + np.array([0, 1, 0, 1, 0, 1]) * r.uniform(0, 6.28, 6)
        strike(z, tone, r.uniform(0, SIZE), r.uniform(0, SIZE), a, fresh, float(np.clip(np.log2(a / 45), 0, 1)), wob, float(a > 4 and t > .7 and r.random() < .03) * r.uniform(.6, 1.3))
    z = gaussian_filter(z, .45, mode='wrap') / SIZE
    tone = .36 + .50 * np.tanh(tone) + .030 * noise(SIZE, .9, 3, 500, 8) + .030 * noise(SIZE, 1.5, 1, 20, 9)
    return slopes(z) + [spread(z, .05, 99.95), tone]


# --- ice --------------------------------------------------------------------------------------------------------------

def ice(seed=11):
    r = np.random.default_rng(seed)
    x, y = GRID
    bx, by = [.026 * noise(SIZE, 2.2, 1, 9, 60 + i) + .0012 * noise(SIZE, 1.4, 12, 150, 62 + i) for i in (0, 1)]
    z, clear = .0016 * noise(SIZE, 1.9, 2, 200, 64), np.zeros((SIZE, SIZE), 'f4')
    # Floes: big plates with cracks between them, each tipped and lifted a little.
    for m, high, crack, s in ((7, .0011, .05, 71), (19, .0006, .06, 73)):
        px, py = x + bx * 1.3 + .004 * noise(SIZE, 1.2, 8, 120, s + 5), y + by * 1.3 + .004 * noise(SIZE, 1.2, 8, 120, s + 6)
        d, own = near(m, s, px, py, 2, .9)
        edge, lift = (d[:, 1] - d[:, 0]).reshape(SIZE, SIZE), own[:, 0].reshape(SIZE, SIZE)
        line = np.exp(-(edge / crack) ** 2)
        z += high * (lift - .5) * np.clip(edge / .1, 0, 1) - high * .9 * line + high * 1.0 * np.exp(-((edge - crack * 2.6) / crack) ** 2)
        clear = np.maximum(clear, line * (.3 + .7 * lift))
    print('floes', flush=True)
    # Long double ridges, one generation over the other: two banks pushed up on either side of a crack.
    ways = [(p, q) for p in range(-5, 6) for q in range(0, 6) if np.gcd(p, q) == 1 and 1 < p * p + q * q < 42]
    for i in range(46):
        p, q = ways[r.integers(len(ways))]; length = np.hypot(p, q); w = r.choice([.0009, .0014, .0022, .0045], p=[.44, .34, .18, .04]) * r.uniform(.8, 1.25)
        s = ((p * (x + bx * r.uniform(-1, 1)) + q * (y + by * r.uniform(-1, 1)) + r.random()) % 1 - .5) / length
        along = noise(SIZE // 8, 1.5, 1, 6, 200 + i).repeat(8, 0).repeat(8, 1)
        on = np.clip((along + r.uniform(-.7, .5)) * 2.5, 0, 1)
        a = np.abs(s) / w
        near_it = a < 7
        bank, trough, over = np.exp(-((a - 1.25) / .62) ** 2), np.exp(-(a / .55) ** 2), np.exp(-(a / 2.2) ** 4) * on
        rise = w * .34 * (bank - .55 * trough) * on
        z = np.where(near_it, z * (1 - .8 * over) + gaussian_filter(z, 9, mode='wrap') * .8 * over + rise, z) if w > .002 else z + rise
        clear = np.where(near_it, clear * (1 - .7 * over) + trough * on * r.uniform(.5, 1) + .25 * over * (w > .002), clear)
    print('ridges', flush=True)
    z = z + .00035 * cells(60, 79, x + bx, y + by, .5) + .00010 * noise(SIZE, .9, 100, 700, 80)
    z = gaussian_filter(z, .5, mode='wrap')
    return slopes(z) + [spread(z, .1, 99.9), np.clip(clear, 0, 1) * .9 + .05]


# --- swirl ------------------------------------------------------------------------------------------------------------

def swirl(seed=2):
    import torch
    at = torch.device('cuda' if torch.cuda.is_available() else 'cpu')
    torch.manual_seed(seed)

    def waves(n):
        k = torch.fft.fftfreq(n, 1 / n).to(at); kx, ky = torch.meshgrid(k, k, indexing='xy'); kx, ky = kx[:, :n // 2 + 1].abs() * 1., ky[:, :n // 2 + 1]
        return kx, ky, kx * kx + ky * ky

    def grown(f, n):
        m = f.shape[0]; g = torch.zeros((n, n // 2 + 1), dtype=f.dtype, device=at); h = m // 2
        g[:h, :h] = f[:h, :h]; g[-h + 1:, :h] = f[-h + 1:, :h]; return g * (n / m) ** 2

    f, real, back = None, torch.fft.irfft2, torch.fft.rfft2
    for n, steps in ((512, 2600), (1024, 1100), (SIZE, 900)):
        kx, ky, k2 = waves(n); k = k2.sqrt(); cut = ((k < n / 3) * 1.).to(at); inverse = torch.where(k2 > 0, 1 / k2.clamp(min=1), 0 * k2)
        smooth = torch.exp(-36 * (k / (n / 2.9)) ** 18) * cut
        if f is None:
            f = [back(torch.randn(n, n, device=at)) * torch.exp(-((k - 9) / 4) ** 2) * n * .6] + [0j * back(torch.randn(n, n, device=at)) for _ in range(2)]
        else:
            f = [grown(v, n) for v in f]
        band = torch.exp(-((k - 11) / 2.) ** 2)


        def change(v):
            w, a, b = v; p = w * inverse
            u, s = real(1j * ky * p, s=(n, n)), real(-1j * kx * p, s=(n, n))
            flow = lambda q: -back(u * real(1j * kx * q, s=(n, n)) + s * real(1j * ky * q, s=(n, n)))
            return [flow(w), flow(a) - back(s), flow(b) - back(u)], float((u * u + s * s).max().sqrt())
        for i in range(steps):
            d, fast = change(f); dt = min(.55 / (fast * n / 2), .02)
            half = [(v + dt / 2 * e) * smooth for v, e in zip(f, d)]; d, _ = change(half)
            f = [(v + dt * e) * smooth for v, e in zip(f, d)]
            f[0] = (f[0] + back(torch.randn(n, n, device=at)) * band * n * 0.9 * dt ** .5) * (1 - dt * (.10 + 2.5 * torch.exp(-(k / 2.5) ** 2)))
            f[1], f[2] = f[1] * (1 - dt * .30), f[2] * (1 - dt * .30)
        print('swirl', n, 'speed', round(fast, 2), 'eddies', round(float(real(f[0], s=(n, n)).std()), 1), flush=True)
    w, a, b = [real(v, s=(n, n)).cpu().numpy() for v in f]
    swell = real(f[0] * inverse, s=(n, n)).cpu().numpy()
    even = lambda v: np.tanh((v - v.mean()) / v.std() * .62) * .5 + .5
    return [even(a), even(b), even(swell), even(w)]


if __name__ == '__main__':
    what = {'crater': crater, 'ice': ice, 'swirl': swirl}
    asked = [a for a in sys.argv[1:] if a in what] or list(what)
    out = ([a for a in sys.argv[1:] if a not in what] or ['C:/SpaceWarArt/tex'])[0]
    for a in asked:
        save(f'{out}/planet_{a}.png', what[a]())
