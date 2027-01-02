"""Plays the live game by script, checks what a player would notice and takes pictures.

Run inside the game: -game -ExecCmds="py <this file>". SPACEWAR_TEST = flight, fight or walk.
Results go to SPACEWAR_TEST_OUT (default C:/SpaceWarArt/test).
"""
import os
import time
import unreal as u

OUT = os.environ.get('SPACEWAR_TEST_OUT', 'C:/SpaceWarArt/test').replace('\\', '/')
WHICH = os.environ.get('SPACEWAR_TEST', 'flight')
os.makedirs(OUT, exist_ok=True)
log = open(f'{OUT}/{WHICH}.txt', 'w')
S = {'t0': None, 'i': 0, 'frames': [], 'data': {}}
V = u.Vector


def say(*a):
    log.write(' '.join(str(x) for x in a) + '\n')
    log.flush()


def world():
    for w in u.ObjectIterator(u.World):
        try:
            if u.GameplayStatics.get_player_controller(w, 0):
                return w
        except Exception:
            pass
    return None


def ship(w):
    found = u.GameplayStatics.get_all_actors_of_class(w, u.SwShipPawn)
    return found[0] if found else None


def cmd(c):
    return lambda w, s: u.SystemLibrary.execute_console_command(w, c)


def shot(name):
    return cmd(f'HighResShot 1920x1080 filename="{OUT}/{WHICH}_{name}.png"')


def order(thrust=(0, 0, 0), turn=(0, 0, 0), fire=False, brake=False, boost=False, aim=False):
    return lambda w, s: s.set_scripted_command(V(*thrust), V(*turn), fire, brake, boost, aim)


def note(label):
    return lambda w, s: say(label, s.describe_state())


def view(v):
    return lambda w, s: s.set_view(v)


def mark(w, s):
    S['data']['a'] = (s.get_site_position_metres(), s.site_to_world(V(-9000, 0, 600)))


def check_scale(w, s):
    p0, w0 = S['data']['a']
    p1, w1 = s.get_site_position_metres(), s.site_to_world(V(-9000, 0, 600))
    moved = (p1 - p0).length()
    seen = (w1 - w0).length() / 100.0
    say(f'SCALE ship moved {moved:.1f} m in the simulation; a fixed point moved {seen:.1f} m on screen')


def walk(x, y, seconds):
    def go(w, s):
        c = s.get_crew()
        if c:
            c.scripted_walk_to(V(x * 100, -y * 100, 0), seconds)   # model axes are mirrored in Y
    return go


def where(label):
    def f(w, s):
        c = s.get_crew()
        if c:
            p = c.get_actor_location()
            say('AT', label, f'x {p.x/100:.1f} y {-p.y/100:.1f} floor {p.z/100-.9:.2f}')
        else:
            say('AT', label, 'no crew')
    return f


def face(x, y, z):
    """Turn the ship toward a fixed sky direction over the next moments."""
    def f(w, s):
        S['data']['face'] = V(x, y, z)
    return f


def paused(w, s):
    say('PAUSED', u.GameplayStatics.is_game_paused(w))


PLANS = {
    # Real key presses come from outside (see the press list printed here); this only watches.
    'keys': [(1, note('ready')), (6.5, note('after W 3 s')), (9.5, note('after mouse')), (11, note('after V')), (12.5, note('after F')), (15, where('after walking')), (17, paused), (17.2, shot('pause')), (19.5, paused), (20, cmd('quit'))],
    'look': [(12, shot('1_start')), (13, order(turn=(-.35, -1, 0))), (14.6, order()), (17, shot('2_planet')), (17.5, order(thrust=(1, 0, 0), turn=(-.1, -.5, 0))), (19, shot('3_planet_thrust')),
             (19.5, view(u.SwView.COCKPIT)), (21.5, shot('4_planet_cockpit')), (22, cmd('quit'))],
    'flight': [
        (1, note('start')), (7, shot('1_start')), (8, mark), (8.05, order(thrust=(1, 0, 0))), (11, shot('2_thrust')), (12, order(thrust=(1, 0, 0), boost=True)), (14, shot('3_boost')),
        (15, check_scale), (15.1, note('after burn')), (15.2, order(turn=(.15, 1, 0))), (16.6, shot('4_turn')), (17.2, order()), (18, view(u.SwView.COCKPIT)), (20, shot('5_cockpit')),
        (20.5, order(thrust=(1, 0, 0), turn=(0, -.5, .5))), (22, shot('6_cockpit_turn')), (23, order(brake=True)), (29, note('braked')), (29.5, view(u.SwView.CHASE)), (31, shot('7_rocks')), (32, cmd('quit'))],
    'fight': [
        (38, order()), (43, note('raider due')), (45, order(aim=True)), (49, shot('1_hunt')), (53, shot('2_fight')), (54, view(u.SwView.COCKPIT)), (57, shot('3_cockpit')), (58, view(u.SwView.CHASE)),
        (61, shot('4_fight')), (64, note('mid')), (67, shot('5_fight')), (72, note('late')), (80, note('end')), (81, cmd('quit'))],
    'walk': [
        (4, lambda w, s: s.leave_helm()), (5, where('helm')), (6.5, shot('1_flightdeck')), (7, walk(13.4, 0, 3.0)), (9.5, where('stairs')), (10, walk(8.0, 0, 3)), (12.2, shot('2_nav')), (13, walk(4, 2.6, 3)),
        (15, shot('3_commons')), (16, where('commons')), (16.1, walk(.6, 4.1, 2.5)), (18.5, walk(-6, 4.1, 3)), (21, where('port passage')), (21.2, shot('4_passage')), (22, walk(-14.5, 4.1, 4)), (25.5, where('drive gallery')),
        (25.6, shot('5_gallery')), (26, walk(-17.3, 2.75, 1.4)), (27.4, walk(-20.3, 1.6, 1.4)), (28.8, walk(-20.5, -1.2, 1.3)), (30.1, where('gallery aft')), (30.2, walk(-24.4, -1.2, 1.8)), (32, walk(-25.2, .2, 1.0)), (33, walk(-29, .2, .5)), (34, where('engine room')), (34.5, shot('6_engine')), (36, note('still coasting')), (37, cmd('quit'))],
}
PLAN = PLANS[WHICH]


def tick(dt):
    w = world()
    s = ship(w) if w else None
    if not s or s.is_arriving():
        return
    if S['t0'] is None:
        S['t0'] = time.time()
        for c in ('r.VSync 0', 't.MaxFPS 0', 'DisableAllScreenMessages', 'r.ScreenPercentage ' + os.environ.get('SPACEWAR_TEST_RES', '100')):
            u.SystemLibrary.execute_console_command(w, c)
    t = time.time() - S['t0']
    S['frames'].append(dt)
    while S['i'] < len(PLAN) and t >= PLAN[S['i']][0]:
        step = PLAN[S['i']][1]
        S['i'] += 1
        if S['i'] == len(PLAN):
            f = sorted(S['frames'][200:]) or [0]
            say(f'FRAMES {len(f)} median {1000*f[len(f)//2]:.1f} ms, slowest 1% {1000*f[int(len(f)*.99)]:.1f} ms')
        try:
            step(w, s)
        except Exception as e:
            say('ERROR', repr(e))


u.register_slate_post_tick_callback(tick)
