"""Builds one web page where every game sound can be played as loud as in the game, and judged.

Usage: python sound_board.py <sounds folder> <page.html>     after sounds.py has filled the folder.
Needs ffmpeg for small files; without it the page holds plain wav at half the sample rate.
Also holds the three simulated mixes: the same volumes, timing and pitch the game code uses.
"""
import base64
import json
import os
import shutil
import subprocess
import sys
import tempfile
import wave
from concurrent.futures import ThreadPoolExecutor

import numpy as np

SR = 48000


def load(folder, name):
    with wave.open(f'{folder}/{name}.wav') as w:
        assert w.getframerate() == SR and w.getsampwidth() == 2 and w.getnchannels() == 2, name
        return np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, 2).T / 32768


def store(path, x, every=1):
    with wave.open(path, 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR // every)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').T[::every].tobytes())


# ---- The game's mixer, in miniature ----

class Mix:
    def __init__(self, folder, seconds, seed=5):
        self.folder, self.n = folder, int(seconds * SR)
        self.sum = np.zeros((2, self.n))
        self.rng = np.random.default_rng(seed)
        self.last = {}
        self.parts = {}                                  # each sound on its own, for the masking check

    def t(self):
        return np.arange(self.n) / SR

    def add(self, name, x, at=0):
        i = int(at * SR)
        k = min(x.shape[1], self.n - i)
        if k > 0:
            self.sum[:, i:i + k] += x[:, :k]
            self.parts.setdefault(name, np.zeros((2, self.n), np.float32))[:, i:i + k] += x[:, :k]

    def play(self, name, at, volume, vary=True, pitch=1.0, copies=0):
        """One shot. The code varies the pitch a little each time and never repeats the same copy."""
        family = name
        if copies:
            pick = 1 + int(self.rng.integers(copies))
            if pick == self.last.get(name):
                pick = pick % copies + 1
            self.last[name] = pick
            name = f'{name}_{pick}'
        x = load(self.folder, name)
        pitch *= self.rng.uniform(.93, 1.06) if vary else 1
        where = np.arange(0, x.shape[1] - 1, pitch)
        self.add(family, np.stack([np.interp(where, np.arange(x.shape[1]), c) for c in x]) * volume, at)

    def loop(self, name, volume, pitch=1.0):
        """volume and pitch may be curves. The game fades a loop in over .06 s and out over .15 s."""
        v = np.broadcast_to(np.asarray(volume, float), (self.n,))
        v = np.convolve(np.pad(v, 2400, mode='edge'), np.hanning(4801) / np.hanning(4801).sum(), 'valid')
        x = load(self.folder, name)
        where = np.cumsum(np.broadcast_to(np.asarray(pitch, float), (self.n,))) % x.shape[1]
        x = np.concatenate([x, x[:, :1]], 1)
        self.add(name, np.stack([np.interp(where, np.arange(x.shape[1]), c) for c in x]) * v)


def between(x, a, b, rise=.3, fall=.3):
    return np.clip((x - a) / rise, 0, 1) * np.clip((b - x) / fall, 0, 1)


def engine(m, thrust, where=1.0):
    m.loop('S_Engine', (.16 + .75 * thrust) * where, .72 + .55 * thrust)


def fight(folder):
    """Seen from outside: turbo, cannon, a raider's salvo, a missile, and the railgun that ends it."""
    m = Mix(folder, 21)
    x = m.t()
    boost = between(x, 2.5, 6.5, .05, .1)
    engine(m, .15 + .5 * between(x, .6, 2.6, .5, .5) + .85 * between(x, 2.5, 6.5, .1, .8) + .55 * between(x, 7.2, 16, .6, 1))
    m.loop('S_Turbo', .45 * boost)
    m.loop('S_Ambient_3', .35 * np.clip(x / 4, 0, 1))
    m.play('S_Boost', 2.5, .8, False)
    for k in range(17):
        m.play('S_Blaster', 3.6 + .11 * k, .42, copies=6)
    for k in range(25):
        m.play('S_Blaster', 8.0 + .11 * k, .42, copies=6)
    for start in (1.2, 7.0):                                            # its warning, then four shots
        m.play('S_Warning', start, .55, False)
        for k in range(4):
            m.play('S_RaiderShot', start + .6 + .2 * k, .22, copies=3)
    m.play('S_ShieldHit', 2.15, .8, copies=3)
    m.play('S_ShieldHit', 7.95, .8, copies=3)
    m.play('S_HullHit', 8.35, 1, copies=3)
    m.play('S_MissileLaunch', 11.0, .15)
    for k in range(4):
        m.play('S_MissileAlarm', 11.1 + .8 * k, .35, False)
    m.loop('S_Defence', .45 * between(x, 12.3, 14.0, .06, .15))
    m.play('S_MissileHit', 14.0, .30)
    m.play('S_Select', 14.5, .55, False)
    m.play('S_RailCharge', 15.0, .45, False)
    m.play('S_RailFire', 16.1, .8)
    m.play('S_RailHit', 16.4, .65)
    for k, at in enumerate((16.6, 16.85, 17.1, 17.3, 17.42)):
        m.play('S_Blast', at, .10, copies=3)
    m.play('S_Explosion', 17.5, .55)
    return m


def journey(folder):
    """From the seat: quiet, cruise, then the jump and the arrival."""
    m = Mix(folder, 40)
    x = m.t()
    on = between(x, 6.0, 15.0, .05, .05)
    there = between(x, 23.2, 33.2, .5, .6)
    engine(m, .9 * on + .25 * between(x, 1.5, 3, .5, .5) + .2 * between(x, 34, 40, 1, 1), 1 - .5 * on - .9 * there)
    m.loop('S_Room', .5 * (1 - .5 * there))
    wonder = between(x, 6, 19, 5, 4) + between(x, 23, 37, 5, 4)         # the beds change over slowly, as in the game
    m.loop('S_Ambient_2', .30 * np.clip(between(x, 0, 10, 4, 4) + between(x, 15, 27, 5, 4) + between(x, 33, 60, 5, 1), 0, 1))
    m.loop('S_Ambient_1', .35 * wonder)
    m.play('S_CruiseSpool', 3.0, .5, False)
    m.play('S_CruiseGo', 6.0, .8, False)
    m.loop('S_Cruise', .6 * on)
    m.play('S_CruiseEnd', 15.0, .7, False)
    m.play('S_StarAim', 17.2, .30, False)
    m.play('S_JumpSpool', 18.0, .70, False)
    m.play('S_JumpGo', 23.0, .90, False)
    m.loop('S_Tunnel', .70 * there)
    m.play('S_JumpArrive', 33.0, .80, False)
    return m


def breaking(folder):
    """The last seconds of our own ship: a crash, leaks, and two seconds later it parts."""
    m = Mix(folder, 14)
    x = m.t()
    alive = between(x, -1, 4.0, .1, .15)
    engine(m, .7, alive)
    m.loop('S_Vent', .18 * alive * (x > 1))
    m.play('S_HullHit', .9, 1, copies=3)
    m.play('S_Crash', 2.2, .78, copies=3)
    m.play('S_HullHit', 3.1, 1, copies=3)
    m.play('S_Breakup', 4.0, .95, False)
    at, left = 4.1, 1.9                                                 # the simulation's blasts come faster and faster
    while left > 0:
        m.play('S_Blast', at, .7, copies=3)
        gap = (.04 + .22 * left / 2) * m.rng.uniform(.92, 1.08)
        at, left = at + gap, left - gap
    m.play('S_Explosion', 6.0, .45)
    return m


MIXES = (('fight', 'A fight', 'Turbo, cannon, a raider, a missile, then the railgun.', fight),
         ('journey', 'Cruise, jump, arrival', 'From the seat: quiet, the cruise drive, the jump to another star.', journey),
         ('breaking', 'The ship breaks up', 'A crash, then the end of the Kestrel.', breaking))

# How often the game repeats a sound while it lasts: (seconds between, how many).
REPEATS = {'S_Blaster': (.11, 16), 'S_RaiderShot': (.2, 4), 'S_Step': (.5, 8), 'S_MissileAlarm': (.8, 4), 'S_Blast': (.18, 7)}


# ---- The page ----

GROUPS = ('Ship', 'Weapons', 'Enemies', 'Crashes and destruction', 'Travel', 'Ambience', 'Warnings')
WRAP = .25          # seconds of a loop repeated round its ends, so the page can loop past the encoder's padding
SHOWN = {'S_BeamHot': 'Laser overheated', 'S_RailCharge': 'Railgun charge', 'S_RailFire': 'Railgun shot', 'S_RailHit': 'Railgun hit', 'S_Beam': 'Laser',
         'S_Defence': 'Defence turrets', 'S_RaiderShot': 'Raider shot', 'S_Blast': 'Inner blast', 'S_Breakup': 'Our ship breaks up', 'S_Explosion': 'Ship destroyed',
         'S_StarAim': 'Star in reach', 'S_JumpSpool': 'Jump winding up', 'S_JumpGo': 'The jump', 'S_Tunnel': 'Inside the jump', 'S_JumpArrive': 'Arrival',
         'S_CruiseSpool': 'Cruise winding up', 'S_CruiseGo': 'Cruise takes hold', 'S_Cruise': 'Cruising', 'S_CruiseEnd': 'Cruise ends', 'S_Groan': 'Hull strain',
         'S_Air': 'Thin air', 'S_Vent': 'Air leak', 'S_Room': 'Rooms', 'S_Step': 'Footsteps', 'S_Select': 'Weapon selector', 'S_Menu': 'Menu click', 'S_Boost': 'Turbo kick',
         'S_Ambient_1': 'Music: awe', 'S_Ambient_2': 'Music: calm', 'S_Ambient_3': 'Music: danger', 'S_Warning': 'Raider about to fire', 'S_MissileAlarm': 'Missile alarm',
         'S_MissileLock': 'Missile locked', 'S_MissileLaunch': 'Missile launch', 'S_MissileHit': 'Missile hit', 'S_Refuse': 'Not possible', 'S_Blaster': 'Blaster',
         'S_ShieldHit': 'Shield hit', 'S_HullHit': 'Hull hit', 'S_Engine': 'Engine', 'S_Turbo': 'Turbo', 'S_Crash': 'Crash', 'S_Scrape': 'Scrape'}


def pack(x, work, name, loop=False):
    """One sound as text for the page."""
    if loop:
        k = int(WRAP * SR)
        x = np.concatenate([x[:, -k:], x, x[:, :k]], 1)
    coder = shutil.which('ffmpeg')
    path = f'{work}/{name}.wav'
    store(path, x, 1 if coder else 2)
    if coder:
        small = f'{work}/{name}.mp3'
        subprocess.run([coder, '-v', 'error', '-y', '-i', path, '-map_metadata', '-1', '-codec:a', 'libmp3lame', '-b:a', '160k', small], check=True)
        path = small
    with open(path, 'rb') as f:
        return ('data:audio/mpeg;base64,' if coder else 'data:audio/wav;base64,') + base64.b64encode(f.read()).decode()


def build(folder, page):
    with open(f'{folder}/table.json', encoding='utf-8') as f:
        table = json.load(f)
    families = {}
    for name, e in table.items():
        if name != e['family'] and e['family'] != name and name.startswith(e['family']):
            families.setdefault(e['family'], dict(e, files=[]))['files'].append(name)
        elif not any(n != name and o['family'] == name for n, o in table.items()):
            families[name] = dict(e, files=[name])
    cards, jobs = [], {}
    with tempfile.TemporaryDirectory() as work:
        with ThreadPoolExecutor(6) as pool:
            for family, e in families.items():
                for name in e['files']:
                    jobs[name] = pool.submit(lambda n=name, lo=e['loop']: pack(load(folder, n), work, n, lo))
                seconds = load(folder, e['files'][0]).shape[1] / SR
                every, count = REPEATS.get(family, (0, 1))
                cards.append(dict(id=family, name=SHOWN.get(family, family[2:]), text=e['text'], group=e['group'], volume=e['volume'], loop=e['loop'], seconds=round(seconds, 3), files=e['files'], every=every, count=count))
            for name, title, text, make in MIXES:
                mix = make(folder).sum
                jobs[name] = pool.submit(lambda n=name, x=mix: pack(x, work, n))
                cards.insert(0, dict(id=name, name=title, text=text, group='In the game', volume=1, loop=False, seconds=round(mix.shape[1] / SR, 1), files=[name], every=0, count=1))
        audio = {name: job.result() for name, job in jobs.items()}
    order = ('In the game',) + GROUPS
    mixes = [m[0] for m in MIXES]
    cards.sort(key=lambda c: (order.index(c['group']), mixes.index(c['id']) if c['id'] in mixes else 0))
    html = PAGE.replace('/*CARDS*/', json.dumps(cards)).replace('/*AUDIO*/', json.dumps(audio)).replace('/*WRAP*/', str(WRAP))
    with open(page, 'w', encoding='utf-8', newline='\n') as f:
        f.write(html)
    print(f'{page}: {len(cards)} cards, {len(audio)} sounds, {os.path.getsize(page) / 1e6:.1f} MB')


PAGE = r'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Space War sound board</title>
<link rel="icon" href="data:,">
<style>
:root { color-scheme: dark; --back: #0e1114; --card: #161b20; --line: #29323a; --text: #dfe5ea; --soft: #93a1ad; --gold: #d8b36a; --on: #24313b; }
* { box-sizing: border-box; }
body { margin: 0; background: var(--back); color: var(--text); font: 16px/1.5 "Segoe UI", system-ui, sans-serif; padding: 0 16px 110px; }
main, .bar > div { max-width: 1180px; margin: 0 auto; }
h1 { font-size: 24px; font-weight: 600; margin: 28px 0 6px; }
h2 { font-size: 17px; font-weight: 600; margin: 34px 0 10px; }
p { margin: 0 0 8px; color: var(--soft); max-width: 72ch; }
.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(min(100%, 350px), 1fr)); gap: 10px; }
.card { background: var(--card); border: 1px solid var(--line); border-radius: 8px; padding: 12px; display: flex; flex-direction: column; gap: 10px; }
.card.here { border-color: var(--gold); }
.top { display: flex; gap: 12px; align-items: flex-start; }
.top > div { min-width: 0; flex: 1; }
.top button:last-child:not(.play) { font-size: 14px; flex: none; }
.name { font-weight: 600; }
.text { color: var(--soft); font-size: 14px; }
button { font: inherit; color: var(--text); background: transparent; border: 1px solid var(--line); border-radius: 6px; min-height: 40px; padding: 4px 11px; cursor: pointer; }
button:hover { border-color: var(--soft); }
button:focus-visible, textarea:focus-visible { outline: 2px solid var(--gold); outline-offset: 2px; }
button[aria-pressed="true"] { background: var(--on); border-color: var(--gold); }
.play { flex: none; width: 72px; min-height: 48px; font-weight: 600; }
.play.on { background: var(--gold); border-color: var(--gold); color: #14171a; }
.row { display: flex; flex-wrap: wrap; gap: 6px; margin-top: auto; }
.row button { font-size: 14px; flex: 1 1 auto; white-space: nowrap; }
.track { height: 3px; background: var(--line); border-radius: 2px; overflow: hidden; }
.track i { display: block; height: 100%; width: 100%; background: var(--gold); transform: scaleX(0); transform-origin: left; }
textarea { width: 100%; background: var(--card); color: var(--text); border: 1px solid var(--line); border-radius: 8px; font: inherit; padding: 10px; resize: vertical; }
label { display: block; margin: 0 0 6px; }
.bar { position: fixed; left: 0; right: 0; bottom: 0; background: #12171b; border-top: 1px solid var(--line); padding: 10px 16px; }
.bar > div { display: flex; flex-wrap: wrap; gap: 8px 14px; align-items: center; }
.bar .copy { background: var(--gold); border-color: var(--gold); color: #14171a; font-weight: 600; }
#said { color: var(--soft); font-size: 14px; }
kbd { border: 1px solid var(--line); border-radius: 4px; padding: 0 5px; font: 13px Consolas, monospace; color: var(--text); }
@media (hover: none) { .keys { display: none; } }
</style>
</head>
<body>
<main>
<h1>Space War sound board</h1>
<p>Every sound plays as loud as it does in the game. Start with the three scenes and set your speakers the way you play. Then press the button that fits. Leave a sound alone if you have no opinion. When you are done, copy the summary and paste it into the chat.</p>
<p class="keys"><kbd>Left</kbd> <kbd>Right</kbd> move, <kbd>Space</kbd> play or stop, <kbd>L</kbd> loop, <kbd>1</kbd> good, <kbd>2</kbd> too loud, <kbd>3</kbd> too quiet, <kbd>4</kbd> dislike, <kbd>Esc</kbd> silence.</p>
<div id="all"></div>
<h2>Anything else</h2>
<label for="note">For example what a sound should feel like instead.</label>
<textarea id="note" rows="3"></textarea>
<div id="textbox" hidden>
<h2>Your summary</h2>
<label for="sum">If the copy did not work, mark this text and copy it yourself.</label>
<textarea id="sum" rows="6" readonly></textarea>
</div>
</main>
<div class="bar"><div>
<button class="copy" id="copy">Copy summary</button>
<button id="quiet">Stop all</button>
<button id="clear">Clear choices</button>
<span id="said" role="status"></span>
</div></div>
<script>
'use strict';
const CARDS = /*CARDS*/, AUDIO = /*AUDIO*/, WRAP = /*WRAP*/;
const CHOICES = ['Good', 'Too loud', 'Too quiet', 'Dislike'];
const KEEP = 'spacewar-sound-board';
const byId = id => document.getElementById(id);
const ready = {}, playing = {}, turn = {}, looping = {}, view = {};
let choice = {}, sound = null, here = 0;

try { const old = JSON.parse(localStorage.getItem(KEEP) || '{}'); choice = old.choice || {}; byId('note').value = old.note || ''; } catch (e) { choice = {}; }
function keep() { try { localStorage.setItem(KEEP, JSON.stringify({ choice, note: byId('note').value })); } catch (e) { /* private window: nothing is kept */ } }

function bytes(text) {
  const raw = atob(text.slice(text.indexOf(',') + 1)), out = new Uint8Array(raw.length);
  for (let i = 0; i < raw.length; i++) out[i] = raw.charCodeAt(i);
  return out.buffer;
}
function buffer(name) {
  if (!ready[name]) ready[name] = sound.decodeAudioData(bytes(AUDIO[name]));
  return ready[name];
}
function show(c) {
  const v = view[c.id], on = !!playing[c.id];
  v.play.textContent = on ? 'Stop' : 'Play';
  v.play.classList.toggle('on', on);
  if (!on) v.line.style.transform = 'scaleX(0)';
}
function stop(c) {
  const p = playing[c.id];
  if (!p) return;
  delete playing[c.id];
  p.gain.gain.setTargetAtTime(0, sound.currentTime, .03);
  p.sources.forEach(s => s.stop(sound.currentTime + .2));
  show(c);
}
function stopAll() { CARDS.forEach(stop); }
async function play(c, again) {
  if (!sound) sound = new (window.AudioContext || window.webkitAudioContext)();
  const p = { sources: [], gain: sound.createGain() };
  playing[c.id] = p;
  show(c);
  if (sound.state === 'suspended') await sound.resume();
  const list = [];
  for (let i = 0; i < c.count; i++) {
    const n = turn[c.id] = ((turn[c.id] ?? -1) + 1) % c.files.length;      // the next copy each time, as in the game
    list.push(buffer(c.files[n]));
  }
  let got;
  try { got = await Promise.all(list); } catch (e) { if (playing[c.id] === p) { delete playing[c.id]; show(c); } byId('said').textContent = c.name + ' could not be played in this browser.'; return; }
  if (playing[c.id] !== p) return;                                            // stopped while it was being unpacked
  p.gain.gain.value = c.volume;
  p.gain.connect(sound.destination);
  const start = sound.currentTime + .03;
  const round = c.loop && looping[c.id];
  got.forEach((b, i) => {
    const s = sound.createBufferSource();
    s.buffer = b;
    s.connect(p.gain);
    if (c.loop) {
      s.loop = !!round;
      s.loopStart = WRAP / 2;
      s.loopEnd = WRAP / 2 + c.seconds;                                       // exactly one turn of the loop
      s.start(start, WRAP / 2);
      if (!round) s.stop(start + c.seconds);
    } else {
      if (c.count > 1 && c.id !== 'S_MissileAlarm') s.playbackRate.value = .93 + .13 * Math.random();
      s.start(start + i * c.every);
    }
    p.sources.push(s);
  });
  p.start = start;
  p.length = c.seconds + c.every * (c.count - 1);
  p.round = !!round;
  p.sources[p.sources.length - 1].onended = () => { if (playing[c.id] === p) { delete playing[c.id]; show(c); } };
}
function toggle(c) { if (playing[c.id]) stop(c); else { stopAll(); play(c); } }
function rate(c, k) {
  if (choice[c.id] === k) delete choice[c.id]; else choice[c.id] = k;
  paint(c);
  keep();
  count();
}
function paint(c) { view[c.id].rates.forEach((b, i) => b.setAttribute('aria-pressed', String(choice[c.id] === i))); }
function count() { const n = CARDS.filter(c => choice[c.id] !== undefined).length; byId('said').textContent = n ? n + ' of ' + CARDS.length + ' judged' : ''; }
function summary() {
  const lines = ['Space War sounds:'];
  CHOICES.forEach((word, k) => {
    const names = CARDS.filter(c => choice[c.id] === k).map(c => c.name + (c.id.startsWith('S_') ? ' (' + c.id + ')' : ' (scene)'));
    if (names.length) lines.push(word + ': ' + names.join(', '));
  });
  const rest = CARDS.filter(c => choice[c.id] === undefined).length;
  if (rest) lines.push('No opinion: ' + rest + ' of ' + CARDS.length);
  const note = byId('note').value.trim();
  if (note) lines.push('Note: ' + note);
  return lines.join('\n');
}
async function copy() {
  const text = summary(), box = byId('sum');
  byId('textbox').hidden = false;
  box.value = text;
  let done = false;
  try { await navigator.clipboard.writeText(text); done = true; } catch (e) {
    try { box.focus(); box.select(); done = document.execCommand('copy'); } catch (e2) { done = false; }
  }
  byId('said').textContent = done ? 'Copied. Paste it into the chat.' : 'Copy the text above by hand.';
}
function go(i, scroll) {
  view[CARDS[here].id].box.classList.remove('here');
  here = (i + CARDS.length) % CARDS.length;
  const box = view[CARDS[here].id].box;
  box.classList.add('here');
  if (scroll) box.scrollIntoView({ block: 'center' });
}
function make(tag, kind, text) { const e = document.createElement(tag); if (kind) e.className = kind; if (text) e.textContent = text; return e; }

let grid = null, group = '';
CARDS.forEach((c, i) => {
  if (c.group !== group) {
    group = c.group;
    byId('all').append(make('h2', '', group));
    grid = make('div', 'grid');
    byId('all').append(grid);
  }
  const box = make('div', 'card'), top = make('div', 'top'), words = make('div'), row = make('div', 'row'), track = make('div', 'track'), line = make('i');
  const button = make('button', 'play', 'Play');
  button.setAttribute('aria-label', 'Play or stop ' + c.name);
  button.onclick = () => { go(i); toggle(c); };
  words.append(make('div', 'name', c.name), make('div', 'text', c.text));
  top.append(button, words);
  const rates = CHOICES.map((word, k) => { const b = make('button', '', word); b.onclick = () => { go(i); rate(c, k); }; return b; });
  row.append(...rates);
  let loop = null;
  if (c.loop) {
    looping[c.id] = true;
    loop = make('button', '', 'Loop');
    loop.setAttribute('aria-pressed', 'true');
    loop.onclick = () => { go(i); flip(c); };
    top.append(loop);
  }
  track.append(line);
  box.append(top, track, row);
  grid.append(box);
  view[c.id] = { box, play: button, rates, loop, line };
  paint(c);
});
function flip(c) {
  if (!c.loop) return;
  looping[c.id] = !looping[c.id];
  view[c.id].loop.setAttribute('aria-pressed', String(looping[c.id]));
  const p = playing[c.id];
  if (p && p.sources.length) p.sources.forEach(s => { s.loop = looping[c.id]; if (!looping[c.id]) s.stop(p.start + Math.ceil((sound.currentTime - p.start) / c.seconds) * c.seconds); });
  if (p && looping[c.id]) { stop(c); play(c); }
}
function frame() {
  for (const c of CARDS) {
    const p = playing[c.id];
    if (p && p.start) { const k = (sound.currentTime - p.start) / p.length; view[c.id].line.style.transform = 'scaleX(' + Math.max(0, Math.min(1, k > 1 && c.loop ? k % 1 : k)) + ')'; }
  }
  requestAnimationFrame(frame);
}
document.addEventListener('keydown', e => {
  if (e.target.tagName === 'TEXTAREA' || e.ctrlKey || e.metaKey || e.altKey) return;
  const c = CARDS[here], k = e.key;
  if (k === 'ArrowRight' || k === 'ArrowDown') go(here + 1, true);
  else if (k === 'ArrowLeft' || k === 'ArrowUp') go(here - 1, true);
  else if (k === ' ') toggle(c);
  else if (k === 'l' || k === 'L') flip(c);
  else if (k >= '1' && k <= '4') rate(c, Number(k) - 1);
  else if (k === 'Escape') stopAll();
  else return;
  e.preventDefault();
});
byId('copy').onclick = copy;
byId('quiet').onclick = stopAll;
byId('clear').onclick = () => { choice = {}; CARDS.forEach(paint); keep(); count(); };
byId('note').oninput = keep;
go(0);
count();
requestAnimationFrame(frame);
</script>
</body>
</html>
'''

if __name__ == '__main__':
    build(sys.argv[1], sys.argv[2])
