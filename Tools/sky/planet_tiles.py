"""Makes the two repeating pictures the full-size planet is drawn with when you are close. Own work, no outside data.

    python planet_tiles.py [folder]        default C:/SpaceWarArt/tex, about four minutes, needs numpy, scipy, numba and Pillow

planet_land.png   real erosion worked out on a grid: rain runs downhill, rivers cut, slopes slide. 240 km across.
                  red, green = slope east and south (-1.25..1.25), blue = height (0..3600 m), alpha = how much water runs there
planet_puff.png   red = heaped cloud, green = sheets of cloud, blue = streaks, alpha = dunes. All are heights 0..1.
Both repeat without a seam. kestrel_planet.py imports them, Planet.hlsl reads them.
"""
import sys

import numba as nb
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree

SIZE, KM = 2048, 240.
STEP_X, STEP_Y = np.array([1, 1, 0, -1, -1, -1, 0, 1]), np.array([0, 1, 1, 1, 0, -1, -1, -1])
FAR = np.array([1, 2 ** .5] * 4)


def noise(n, fall, low, high, seed):
    """Repeating noise of low..high waves across the picture, each weaker than the last. Mean 0, deviation 1.
    The widest 128 waves are the same at every size, so a landscape keeps its shape while it is refined."""
    r, k = np.random.default_rng(seed), np.fft.fftfreq(n) * n
    kx, ky = np.meshgrid(k, k)
    waves, i = np.zeros((n, n), complex), np.arange(-64, 64)
    waves[np.ix_(i % n, i % n)] = r.normal(size=(128, 128)) + 1j * r.normal(size=(128, 128))
    if high > 64:
        outer = (abs(kx) >= 64) | (abs(ky) >= 64)
        waves[outer] = (r.normal(size=(n, n)) + 1j * r.normal(size=(n, n)))[outer]
    q = np.hypot(kx, ky)
    z = np.fft.ifft2(waves * np.where((q >= low) & (q <= high), 1 / np.maximum(q, 1) ** fall, 0)).real
    return (z - z.mean()) / z.std()


def moved(z, dx, dy, order=3):
    n = z.shape[0]
    y, x = np.mgrid[:n, :n].astype('f4')
    return map_coordinates(z, [y + dy, x + dx], order=order, mode='grid-wrap')


# --- land -------------------------------------------------------------------------------------------------------------

@nb.njit(cache=True)
def route(z, sea, luck, to, dist, order, count):
    """Finds the way the water takes from every cell, and lists the cells from the river mouths upwards."""
    n = z.shape[0]
    for y in range(n):
        for x in range(n):
            i = y * n + x; to[i] = i; dist[i] = 1; best = 0.
            if sea[y, x]:
                continue
            for k in range(8):
                v, u = (y + STEP_Y[k]) % n, (x + STEP_X[k]) % n
                s = (z[y, x] - z[v, u]) / FAR[k] * (1 + 1.2 * luck[y, x, k])   # luck keeps rivers off the grid's directions
                if s > best:
                    best = s; to[i] = v * n + u; dist[i] = FAR[k]
    count[:] = 0
    for i in range(n * n):
        if to[i] != i:
            count[to[i] + 1] += 1
    for i in range(n * n):
        count[i + 1] += count[i]
    above, fill = np.empty(n * n, np.int32), count[:-1].copy()
    for i in range(n * n):
        if to[i] != i:
            above[fill[to[i]]] = i; fill[to[i]] += 1
    p = 0
    for i in range(n * n):
        if to[i] == i:
            order[p] = i; p += 1
    q = 0
    while q < p:
        i = order[q]; q += 1
        for j in range(count[i], count[i + 1]):
            order[p] = above[j]; p += 1


@nb.njit(cache=True)
def age(z, lift, to, dist, order, soft, years, cell, steepest, rain):
    """The land rises, rivers cut into it the faster the more water they carry, and slopes that are too steep slide down."""
    rain[:] = cell * cell
    for q in range(z.size - 1, -1, -1):
        i = order[q]
        if to[i] != i:
            rain[to[i]] += rain[i]
    for i in order:
        r = to[i]
        if r != i:
            d = dist[i] * cell; f = soft[i] * years * rain[i] ** .45 / d
            z[i] = min((z[i] + lift[i] * years + f * z[r]) / (1 + f), z[r] + steepest[i] * d)


@nb.njit(cache=True)
def drained(z, sea):
    """Fills hollows just enough that all water finds a way out."""
    n = z.shape[0]; w = np.where(sea, z, 1e9); busy = True
    while busy:
        busy = False
        for s in range(4):
            for a in range(n):
                y = a if s % 2 == 0 else n - 1 - a
                for b in range(n):
                    x = b if s < 2 else n - 1 - b
                    if w[y, x] > z[y, x]:
                        for k in range(8):
                            t = w[(y + STEP_Y[k]) % n, (x + STEP_X[k]) % n] + 1e-4 * FAR[k]
                            if z[y, x] >= t:
                                w[y, x] = z[y, x]; busy = True; break
                            if w[y, x] > t:
                                w[y, x] = t; busy = True
    return w


def doubled(a):
    n = a.shape[0]
    i, g = np.fft.fftfreq(n, 1 / n).astype(int), np.zeros((2 * n, 2 * n), complex)
    g[np.ix_(i % (2 * n), i % (2 * n))] = np.fft.fft2(a)
    return np.fft.ifft2(g).real * 4


def land(seed=3):
    r, z, n = np.random.default_rng(9), None, 256
    while n <= SIZE:
        cell = KM * 1000 / n
        belts = np.exp(-(noise(n, 1.6, 1, 40, seed) / .75) ** 2)                              # mountains rise along winding belts
        lift = .12 + 1.3 * belts * (.35 + .65 / (1 + np.exp(-2 * noise(n, 1.4, 1, 12, seed + 9))))
        sea = np.abs(noise(n, 1.9, 1, 50, seed + 1)) < .0192 * (256 / n) ** .3                 # great rivers that carry everything away
        soft = np.exp(.45 * noise(n, 1., 3, n / 4, seed + 2)) * 8e-6
        steepest = np.tan(np.radians(31 + 4 * noise(n, 1.2, 4, n / 4, seed + 4)))
        z = 200 + 300 * r.random((n, n)) if z is None else np.maximum(doubled(z), 1) + r.random((n, n))
        z = drained(np.where(sea, 0, z), sea)
        to, order, dist, count, rain = np.empty(n * n, np.int32), np.empty(n * n, np.int32), np.empty(n * n), np.empty(n * n + 1, np.int32), np.empty(n * n)
        steps = {256: 220, 512: 80, 1024: 45}.get(n, 25)
        for s in range(steps):
            if s % 8 == 0:
                luck = r.random((n, n, 8), dtype=np.float32)
            route(z, sea, luck, to, dist, order, count)
            flat = z.ravel()
            age(flat, lift.ravel() * 1e-3, to, dist, order, soft.ravel(), 2.5e5 if n == 256 else 1.2e5, cell, steepest.ravel(), rain)
            z = flat.reshape(n, n)
        print('land', n, 'heights', np.percentile(z, [5, 50, 95, 100]).round(), flush=True)
        n *= 2
    n //= 2
    water = np.log(rain.reshape(n, n) / rain.min())
    # Bend it all a little: that hides the grid, and gives the rivers of the plains their loops.
    calm = 1 / (1 + (gaussian_filter(z, 12, mode='wrap') / 220) ** 4)
    dx, dy = [14 * noise(n, 1.5, 3, 16, seed + 20 + i) + 1.8 * calm * noise(n, .6, 50, 150, seed + 30 + i) for i in (0, 1)]
    z, water = moved(gaussian_filter(z, .4, mode='wrap'), dx, dy), moved(gaussian_filter(water, .7, mode='wrap'), dx, dy, 1)
    c = KM * 1000 / n
    east, south = (np.roll(z, -1, 1) - np.roll(z, 1, 1)) / (2 * c), (np.roll(z, -1, 0) - np.roll(z, 1, 0)) / (2 * c)
    return [east / 2.5 + .5, south / 2.5 + .5, z / 3600, water / water.max()]


# --- clouds and dunes -------------------------------------------------------------------------------------------------

def near(m, seed, x, y, k, loose):
    """Distances to the nearest of m times m loosely placed points, in spacings, and a number 0..1 for each of them."""
    r = np.random.default_rng(seed)
    i = np.stack(np.meshgrid(np.arange(m), np.arange(m)), -1).reshape(-1, 2)
    points, own = ((i + .5 + loose * (r.random((m * m, 2)) - .5)) / m) % 1, r.random(m * m)
    d, j = cKDTree(points, boxsize=1).query(np.stack([x.ravel(), y.ravel()], 1) % 1, k=k, workers=8)
    return d.astype('f4') * m, own[j]


def heaps(m, seed, x, y, small=.35, rare=2.):
    """Round heaps of uneven size that melt into each other where they meet."""
    d, own = near(m, seed, x, y, 6, .95)
    size = small + (1 - small) * own ** rare
    h = size * np.sqrt(np.maximum(1 - (d / (.95 * size + .25)) ** 2, 0))
    v = np.log(np.exp(14 * h).sum(1) / 6 + 1e-9) / 14 + np.log(6) / 14 * np.clip(h.max(1) * 4, 0, 1)
    return np.clip(v, 0, None).reshape(SIZE, SIZE).astype('f4')


def cells(m, seed, x, y, crack):
    d, _ = near(m, seed, x, y, 2, .8)
    return 1 - np.exp(-(d[:, 1] - d[:, 0]).reshape(SIZE, SIZE) / crack)


def waves(shape, seed):
    """Noise whose spectrum is given, as complex numbers: its angle runs evenly from crest to crest."""
    k = np.fft.fftfreq(SIZE) * SIZE
    kx, ky = np.meshgrid(k, k)
    r = np.random.default_rng(seed)
    z = np.fft.ifft2((r.normal(size=(SIZE, SIZE)) + 1j * r.normal(size=(SIZE, SIZE))) * shape(kx, ky))
    return z / z.std()


def dunes(count, even, straight, lee, seed):
    """Ridges with forks and ends, gentle to windward and steep to leeward."""
    z = waves(lambda a, b: np.exp(-((np.hypot(a, b) - count) / (count * even)) ** 2 - (np.arctan2(b, np.abs(a)) / straight) ** 2) * (a > 0), seed)
    p = (np.angle(z) / (2 * np.pi)) % 1
    w = np.where(p < lee, p / lee, (1 - p) / (1 - lee))
    return w * w * (3 - 2 * w) * np.clip(np.abs(z) * 1.1, 0, 1) ** .7


def puff():
    y0, x0 = np.mgrid[:SIZE, :SIZE].astype('f4') / SIZE

    def bent(a, low, high, seed):
        return x0 + a * noise(SIZE, 1.5, low, high, seed), y0 + a * noise(SIZE, 1.5, low, high, seed + 1)

    # Heaped cloud: every size of heap sits on the one before it, and is smaller where that one is low.
    h = .55 * heaps(9, 1, *bent(.010, 3, 24, 11), .25, 1.6)
    h = h + .34 * heaps(23, 2, *bent(.0035, 10, 70, 13)) * (.35 + h * 1.3)
    h = h + .20 * heaps(58, 3, *bent(.0014, 25, 170, 15)) * (.25 + h * 1.2)
    h = h + .11 * heaps(145, 4, *bent(.0006, 60, 400, 17)) * (.2 + h * 1.1)
    h = h + .055 * heaps(360, 5, x0, y0) * (.2 + h)
    print('heaps', flush=True)
    wide = bent(.012, 3, 40, 21)
    sheet = .5 * cells(14, 6, *wide, .35) + .33 * cells(44, 7, *bent(.004, 10, 120, 23), .4) * (.5 + .5 * cells(14, 6, *wide, .3))
    sheet = sheet + .17 * cells(120, 8, *bent(.0015, 30, 300, 25), .4) + .10 * noise(SIZE, 1.2, 2, 200, 26)
    print('sheets', flush=True)
    streak = waves(lambda a, b: np.where(np.hypot(a, b) > 0, 1 / np.maximum(np.hypot(a * 5, b), 3) ** 1.35 * np.exp(-np.hypot(a, b) ** 2 / (2 * (SIZE / 6) ** 2)), 0), 31).real
    streak = moved(streak.astype('f4'), .02 * SIZE * noise(SIZE, 1.8, 1, 14, 33), .035 * SIZE * noise(SIZE, 1.8, 1, 14, 32), 1)
    sand = dunes(58, .13, .26, .74, 41)
    sand = sand * (.6 + .4 / (1 + np.exp(-1.5 * noise(SIZE, 1.3, 2, 30, 45)))) + .10 * dunes(260, .25, .5, .7, 43) * (1 - .5 * sand)
    sand = gaussian_filter(moved(sand, 22 * noise(SIZE, 1.7, 1, 9, 46), 22 * noise(SIZE, 1.7, 1, 9, 47), 1), .7, mode='wrap')
    spread = lambda v, a, b: (v - np.percentile(v, a)) / (np.percentile(v, b) - np.percentile(v, a))
    return [spread(h, .3, 99.8), spread(sheet, .3, 99.8), spread(streak, .1, 99.9), spread(sand, .3, 99.8)]


def save(path, layers):
    r = np.random.default_rng(1).random((SIZE, SIZE))   # a little grain, so the steps between 256 levels do not show
    # Never 0: Unreal paints over the colours of points whose alpha is 0 when it reads a PNG.
    Image.fromarray(np.stack([np.clip(v * 255 + r, 1, 255).astype('u1') for v in layers], -1), 'RGBA').save(path)
    print('wrote', path, flush=True)


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'C:/SpaceWarArt/tex'
    save(out + '/planet_puff.png', puff())
    save(out + '/planet_land.png', land())
