"""Original game sounds, made from maths. Usage: python sounds.py <output folder>"""
import os
import sys
import wave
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
