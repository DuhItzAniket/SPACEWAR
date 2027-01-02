"""Plays the live game by script, checks what a player would notice and takes pictures.

Run inside the game: -game -ExecCmds="py <this file>". SPACEWAR_TEST = one of the PLANS below.
Results go to SPACEWAR_TEST_OUT (default C:/SpaceWarArt/test).
"""
import os
import time
import unreal as u

OUT = os.environ.get('SPACEWAR_TEST_OUT', 'C:/SpaceWarArt/test').replace('\\', '/')
WHICH = os.environ.get('SPACEWAR_TEST', 'flight')
os.makedirs(OUT, exist_ok=True)
log = open(f'{OUT}/{WHICH}.txt', 'w')
S = {'t0': None, 'i': 0, 'frames': [], 'data': {}, 'pad': {}}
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


def key(name):
    k = u.Key()
    k.import_text(name)
    return k


def pad(name, amount=1.0):
    """Hold a gamepad button or stick from now on; 0 lets go."""
    def f(w, s):
        if name.endswith(('X', 'Y', 'Axis')):
            S['pad'][name] = amount          # sent again every frame, also when back at rest
        else:
            s.press_pad(key('Gamepad_' + name), amount)
    return f


def tap(name, at, hold=.2):
    return [(at, pad(name)), (at + hold, pad(name, 0))]


def remember(label):
    """Keep the ship's attitude and where its middle and nose are on screen."""
    def f(w, s):
        mid, nose = s.ship_point_on_screen(V(0, 0, 0)), s.ship_point_on_screen(V(4900, 0, 0))
        pitch = float(s.describe_state().split('pitch=')[1].split()[0])
        S['data'][label] = (pitch, mid, nose)
        say('SEEN', label, f'pitch {pitch:.1f}, middle {mid.x:.3f} {mid.y:.3f}, nose {nose.x:.3f} {nose.y:.3f}')
    return f


def eyes(label):
    def f(w, s):
        S['data'][label] = r = s.get_crew().get_control_rotation()
        say('EYES', label, f'yaw {r.yaw:.1f} pitch {r.pitch:.1f}')
    return f


def expect(label, test):
    def f(w, s):
        try:
            ok = bool(test(S['data'], s))
        except Exception as e:
            ok = repr(e)
        say('CHECK', label, 'PASS' if ok is True else f'FAIL {ok}')
    return f


def state(s, name):
    return (' ' + s.describe_state()).split(' ' + name + '=')[1].split()[0]


def place(where, toward, velocity=(0, 0, 0)):
    return lambda w, s: s.place_ship_for_test(V(*where), V(*toward), V(*velocity))


def hurt(hull, enemy=False):
    return lambda w, s: s.hurt_for_test(hull, enemy)


def stage(ahead, missile=False):
    return lambda w, s: s.stage_for_test(ahead, missile)


def rock(where, radius):
    return lambda w, s: s.stage_rock_for_test(V(*where), radius)


def select(i):
    return lambda w, s: s.select_weapon(i)


def cruise(on):
    return lambda w, s: s.set_cruise(on)


def face_star(i):
    return lambda w, s: s.face_star_for_test(i)


def jump(on):
    return lambda w, s: s.set_jump(on)


def painting(w, s):
    say('PAINTING', s.is_painting_world(), 'passage', s.is_in_passage(), 'system', s.neighbour_seed(0))


PLANET = (8.45393e6, -6.81011e6, -4.22696e6)
RADIUS = 6.0e6


def above(km, side=(-.72, .58, .36), nose=None):
    """A place over the planet, and a point to look at: the centre, or along the horizon."""
    n = V(*side)
    n.normalize()
    return V(*PLANET) + n * (RADIUS + km * 1000.0), n


def over(km, side, look, velocity=0.0):
    """look: down, horizon or half."""
    def f(w, s):
        _, n = above(km, side(s) if callable(side) else side)
        at = s.planet_centre_metres() + n * (s.planet_radius_metres() + km * 1000.0)
        east = V(0, 0, 1).cross(n)
        east.normalize()
        way = {'down': n * -1.0, 'horizon': east, 'half': east - n * .45}[look]
        s.place_ship_for_test(at, at + way * 1000.0, east * velocity)
    return f


def sunlit(cosine):
    """A side of the world where the sun stands this high."""
    def f(s):
        sun = s.toward_sun()
        flat = V(0, 0, 1).cross(sun)
        flat.normalize()
        return tuple((sun * cosine + flat * (1 - cosine * cosine) ** .5).to_tuple())
    return f


def go_to(seed):
    return lambda w, s: s.go_to_system_for_test(seed)


def from_site(w, s):
    """Back at the start place, looking at the world."""
    c = s.planet_centre_metres()
    s.place_ship_for_test(V(-9000, 0, 600), c, V(0, 0, 0))


def worlds(seeds, seconds=12):
    """Visits systems in turn: from the site, from a third of a radius up, then low over the ground."""
    plan, t = [], 1
    side, slant = sunlit(.75), sunlit(.3)
    for name, seed, low in seeds:
        plan += [(t, go_to(seed)), (t + .5, from_site), (t + 3.5, painting), (t + 3.6, shot(name + '_1_site')),
                 (t + 4, lambda w, s: over(s.planet_radius_metres() * .00035, side, 'half')(w, s)), (t + 5.5, shot(name + '_2_high')),
                 (t + 6, over(low * 2.2, slant, 'horizon')), (t + 7.5, shot(name + '_3_low')),
                 (t + 8, over(low, side, 'half')), (t + 9.5, shot(name + '_4_lower')), (t + 10, note(name))]
        t += seconds
    return plan + [(t, cmd('quit'))]


PLANS = {
    # Everything goes through the real input path, as if a controller had sent it.
    # The right stick is flipped by default, because the owner's controller sends forward as minus one.
    'pad': [
        (1, note('start')), (1.1, remember('still')), (1.2, pad('RightY', -1)), (2.1, remember('climb')), (2.15, shot('1_climb')), (2.2, pad('RightY', 0)),
        (2.3, expect('stick forward raises the nose', lambda d, s: d['climb'][0] > d['still'][0] + 10)), (2.3, expect('the ship rises on screen when climbing', lambda d, s: d['climb'][1].y < d['still'][1].y - .02 and d['climb'][2].y < d['still'][2].y - .02)),
        (4.5, remember('level')), (4.6, pad('RightY', 1)), (5.5, remember('dive')), (5.55, shot('2_dive')), (5.6, pad('RightY', 0)), (5.7, expect('the ship sinks on screen when diving', lambda d, s: d['dive'][1].y > d['level'][1].y + .02 and d['dive'][0] < d['level'][0] - 10)),
        (7.5, remember('before turn')), (7.6, pad('RightX', 1)), (8.5, remember('turn')), (8.6, pad('RightX', 0)), (8.7, expect('the ship moves right when turning right', lambda d, s: d['turn'][1].x > d['before turn'][1].x + .01)),
        (10, pad('LeftTriggerAxis', 1)), (10.25, expect('turbo shakes the pad', lambda d, s: float(state(s, 'rumble').split('/')[0]) > .5)), (11.3, note('turbo')), (11.35, shot('3_turbo')), (11.5, pad('LeftTriggerAxis', 0)),
        (12.4, note('quiet')), (12.4, expect('the pad goes quiet', lambda d, s: float(state(s, 'rumble').split('/')[0]) < .15)), *tap('DPad_Right', 12.5), (12.8, expect('next weapon', lambda d, s: state(s, 'weapon') == '1')), (12.85, shot('4_weapon')),
        *tap('DPad_Left', 13.2), (13.45, expect('previous weapon', lambda d, s: state(s, 'weapon') == '0')), (13.5, pad('RightTriggerAxis', 1)), (14.2, shot('5_fire')), (14.3, expect('guns are felt', lambda d, s: float(state(s, 'rumble').split('/')[1]) > .15)), (14.4, pad('RightTriggerAxis', 0)),
        *tap('FaceButton_Bottom', 15), (15.5, expect('a short A does nothing', lambda d, s: s.get_crew() is None)), (16, pad('FaceButton_Bottom')), (16.9, pad('FaceButton_Bottom', 0)), (17, expect('holding A leaves the seat', lambda d, s: s.get_crew() is not None)),
        (18, shot('6_on_foot')), *tap('FaceButton_Bottom', 18.5), (19, expect('A sits down again', lambda d, s: s.get_crew() is None)), *tap('Special_Right', 20), (20.6, paused), (20.8, shot('7_pause')), *tap('Special_Right', 21.2), (21.8, paused), (22.5, note('end')), (23, cmd('quit'))],
    # Looking around on foot with the right stick: direction and speed.
    'eyes': [
        (1, lambda w, s: s.leave_helm()), (2, eyes('still')), (2.05, pad('RightX', 1)), (3.05, eyes('turned')), (3.1, pad('RightX', 0)), (3.3, eyes('before')), (3.35, pad('RightY', -1)), (3.75, eyes('up')), (3.8, pad('RightY', 0)),
        (4, expect('a full push turns 130 to 190 degrees a second', lambda d, s: 130 < (d['turned'].yaw - d['still'].yaw) % 360 < 190)), (4, expect('forward looks up', lambda d, s: 15 < (d['up'].pitch - d['before'].pitch + 180) % 360 - 180 < 90)), (4.5, cmd('quit'))],
    # The first launch ever: run without -unattended and with an empty user folder.
    'first': [(1, paused), (1.2, shot('controls')), *tap('DPad_Down', 1.8), *tap('DPad_Right', 2.1), *tap('FaceButton_Bottom', 2.4), (2.6, paused), *tap('FaceButton_Bottom', 3), (3.4, paused), (3.5, expect('still in the seat', lambda d, s: s.get_crew() is None)), (4, cmd('quit'))],
    'weapons': [
        (40, order()), (43, note('raider due')), (43.5, order(aim=True)), (44, select(1)), (50, shot('1_beam')), (51.5, shot('2_beam')), (53, note('beam')), (53.2, select(2)), (55.2, shot('3_rail')), (56.9, shot('4_rail')), (58, note('rail')),
        (58.2, select(3)), (59.5, shot('5_missiles')), (60.2, shot('6_missiles')), (62, note('missiles')), (63, shot('7_missiles')), (66, select(0)), (74, note('later')), (74.2, select(1)), (78, shot('8_second')), (84, shot('9_second')), (90, note('end')), (91, cmd('quit'))],
    # A raider is put close in front of the nose for each weapon in turn, so the pictures show the effects.
    'arms': [
        (1, stage(420)), (1.05, select(1)), (1.1, order(aim=True)), (2.0, shot('1_laser')), (2.5, shot('2_laser')), (3.2, shot('3_laser_hull')), (3.6, order()),
        (4, stage(420)), (4.05, select(2)), (4.1, order(aim=True)), (5.0, shot('4_charge')), (5.24, shot('5_rail')), (5.4, shot('6_rail')), (7.9, shot('7_rail')), (8.2, order()),
        (8.5, stage(900)), (8.55, select(3)), (8.6, order(aim=True)), (9.6, shot('8_launch')), (10.1, shot('9_missiles')), (10.6, shot('10_missiles')), (11.1, shot('11_missiles')), (11.5, shot('12_missiles')), (12, order()),
        (13, stage(1000)), (13.1, stage(1000, True)), (13.15, stage(950, True)), (14.1, shot('13_turrets')), (14.4, shot('14_turrets')), (14.8, shot('15_turrets')), (15.5, note('after the missiles')),
        (16, stage(260)), (16.3, hurt(20, True)), (17.3, shot('16_leaking')), (17.5, hurt(0, True)), (17.9, shot('17_breaking')), (18.64, shot('18_flash')), (18.75, shot('19_blast')), (19.1, shot('20_blast')), (19.8, shot('21_pieces')), (21.5, shot('22_pieces')), (21.6, note('end')), (22, cmd('quit'))],
    'wreck': [
        (41, order()), (44, lambda w, s: s.place_ship_for_test(V(-8600, 0, 600), V(0, 0, 0), V(0, 150, 0))), (52, order(aim=True)), (54, hurt(14, True)), (55, shot('1_damaged')), (56, hurt(0, True)), (56.35, shot('2_breaking')), (57.2, shot('3_flash')), (57.5, shot('4_flash')), (58, shot('5_cloud')), (59, shot('6_pieces')), (61, shot('7_pieces')), (61.1, note('raider gone')),
        (62, order()), (62.5, hurt(20)), (64, shot('8_own_damage')), (65, hurt(0)), (65.6, shot('9_own_breaking')), (66.6, shot('10_own_blast')), (67.15, shot('11_own_blast')), (67.5, shot('12_own_pieces')), (68.5, shot('13_own_pieces')), (70, shot('14_own_pieces')), (71, shot('15_own_pieces')), (71.2, note('own pieces')), (75, note('restarted')), (75.5, expect('flying again', lambda d, s: state(s, 'state') == 'flying')), (76, cmd('quit'))],
    # A small rock for the nose, one for the right wing, a boulder that wins, and the railgun against a rock.
    'crash': [
        (1, place((-9000, -3000, 900), (-9000, 3000, 900), (0, 60, 0))), (1.1, rock((170, 3, 1), 7)), (3.05, shot('1_nose')), (3.3, shot('2_nose')), (3.8, note('small rock')), (4.2, shot('3_nose')), (4.3, expect('the small rock is knocked away or broken, and it hurts', lambda d, s: float(state(s, 'shield')) < 60)),
        (7, place((-9000, -3000, 900), (-9000, 3000, 900), (0, 60, 0))), (7.1, rock((140, 30, 2), 11)), (9.0, shot('4_wing')), (9.3, shot('5_wing')), (9.9, note('wing')), (10, shot('6_wing')),
        (13, place((-9000, -3000, 900), (-9000, 3000, 900), (0, 70, 0))), (13.05, hurt(100)), (13.1, rock((210, 10, -6), 60)), (14.6, shot('7_boulder')), (14.9, shot('8_boulder')), (15.6, note('boulder')), (15.7, shot('9_boulder')),
        (18, place((-9000, -3000, 900), (-9000, 3000, 900), (0, 20, 0))), (18.05, rock((420, 0, 0), 15)), (18.1, select(2)), (18.15, order(fire=True)), (19.3, shot('10_rail_rock')), (19.45, shot('11_rail_rock')), (19.8, shot('12_rail_rock')), (21, note('rock shot')), (21.1, order()),
        (22, place((-9000, -3000, 900), (-9000, 3000, 900), (0, 420, 0))), (22.05, rock((700, 0, 0), 80)), (23.45, shot('13_full_speed')), (23.7, shot('14_full_speed')), (24.4, shot('15_full_speed')), (24.5, note('full speed')), (25, cmd('quit'))],
    # Turn to a star, jump, and look around where the ship arrives.
    'jump': [
        (1, note('home')), (1.5, face_star(0)), (2.5, shot('01_star')), (3, jump(True)), (5, shot('02_spool')), (7.6, shot('03_spool')), (8.3, shot('04_gone')), (9, shot('05_passage')), (11, shot('06_passage')), (13, view(u.SwView.COCKPIT)), (14.5, shot('07_inside')),
        (15.5, painting), (16, view(u.SwView.CHASE)), (18, shot('08_passage')), (20.5, painting), (22, shot('09_opening')), (23.3, shot('10_arrival')), (24, painting), (26, shot('11_there')), (27, note('there')), (27.5, over(9000, sunlit(.7), 'half')), (29, shot('12_world')), (29.1, note('world')), (29.5, over(1500, sunlit(.3), 'horizon')), (31, shot('13_low')), (32, cmd('quit'))],
    # One of every kind of world, all within two jumps of home.
    'worlds': worlds([('ocean', '887978ebc540aa69', 140), ('red', '7da8a0855c63c420', 160), ('rust', '24be629263ab333a', 110), ('ice', '76fa294791cf6870', 120),
                      ('giant', '81290856dd019cac', 900), ('moon', '4d6fc556671c002b', 40)]),
    'worlds2': worlds([('red', 'aea873c16384d78a', 110), ('rust', '7682c4cc4148eab3', 110), ('ice', '6960261e176c286c', 140), ('giant', 'c113ad901650406d', 1400),
                       ('moon', 'f90248e504ada04e', 30), ('home', '5350414345574152', 130)]),
    # Down to the ground of a moon, where there is no air to warn you.
    'moon': [
        (1, go_to('4d6fc556671c002b')), (4, over(12, sunlit(.35), 'half')), (5.5, shot('1_12km')), (6, over(4, sunlit(.35), 'horizon')), (7.5, shot('2_4km')), (8, over(1.2, sunlit(.35), 'horizon', 300)), (9.5, shot('3_1200m')),
        (10, over(6, sunlit(.35), 'down', 0)), (10.2, cruise(True)), (16, note('falling')), (16.2, shot('4_falling')), (19, shot('5_falling')), (22, shot('6_ground')), (25, shot('7_ground')), (27, note('after')), (29, shot('8_ground')), (29.5, cmd('quit'))],
    # One press of the jump button while cruising, as a pilot would do it.
    'handover': [
        (1, face_star(0)), *tap('DPad_Up', 1.5, .15), (6.5, note('cruising')), (6.5, expect('a tap starts the cruise drive', lambda d, s: state(s, 'cruise') == '2')), (7, pad('DPad_Up')), (7.9, pad('DPad_Up', 0)), (8.5, note('jumping')),
        (8.5, expect('holding it hands over to the jump', lambda d, s: state(s, 'cruise') == '0')), (11, shot('1_spool')), (13.4, expect('the ship leaves', lambda d, s: s.is_in_passage())), *tap('DPad_Up', 15, .15), (40, note('there')), (40, expect('arrived, and a press on the way was ignored', lambda d, s: not s.is_in_passage() and state(s, 'cruise') == '0')), (41, shot('2_there')), (42, cmd('quit'))],
    # Deeper and deeper into the air, and the ship in the planet's shadow.
    'burn': [
        (1, over(105, (-.72, .58, .36), 'half', 300)), (2.5, shot('1_105km')), (3, over(85, (-.72, .58, .36), 'half', 300)), (4.5, shot('2_85km')), (5, over(66, (-.72, .58, .36), 'down', 300)), (6.2, shot('3_66km')),
        (6.5, over(52, (-.72, .58, .36), 'horizon', 300)), (7.2, shot('4_52km')), (7.5, over(700, (.62, .58, .3), 'horizon')), (9, shot('5_night')), (9.5, cmd('quit'))],
    'planet': [
        (1, lambda w, s: s.place_ship_for_test(V(-9000, 0, 600), V(*PLANET), V(50, -40, -25))), (1.5, note('start')), (2.5, shot('1_from_site')), (3, cruise(True)), (7.5, note('cruise')), (8, shot('2_cruise')), (15, note('on the way')), (15.5, shot('3_on_the_way')), (21, shot('4_closer')), (25, note('closer')), (26, shot('5_close')), (30, note('near')), (30.2, shot('6_near')),
        (30.5, cruise(False)), (31, over(900, (-.72, .58, .36), 'horizon')), (32.5, shot('7_orbit_900')), (33, over(300, (-.72, .58, .36), 'horizon')), (34.5, shot('8_orbit_300')), (35, over(130, (-.72, .58, .36), 'half')), (36.5, shot('9_low_130')), (37, over(85, (-.9, .3, .1), 'horizon')), (38.5, shot('10_low_85')),
        (39, over(700, (.62, .58, .3), 'horizon')), (40.5, shot('11_night')), (41, over(400, (-.3, .95, .1), 'horizon')), (42.5, shot('12_terminator')), (43, cruise(True)), (52, note('orbiting')), (52.2, shot('13_cruise_orbit')), (53, cruise(False)), (54, view(u.SwView.COCKPIT)), (55.5, shot('14_cockpit')), (56, view(u.SwView.CHASE)),
        (56.2, over(150, (-.72, .58, .36), 'down')), (57, cruise(True)), (62, shot('15_dive')), (64, note('dive')), (66, shot('16_dive')), (67.5, shot('17_burning')), (69.2, shot('18_burning')), (69, note('lost')), (76, note('back')), (77, cmd('quit'))],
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
        for c in ('r.SetRes 1920x1080w', 'r.VSync 0', 't.MaxFPS 0', 'DisableAllScreenMessages', 'r.ScreenPercentage ' + os.environ.get('SPACEWAR_TEST_RES', '100')):
            u.SystemLibrary.execute_console_command(w, c)
    # Pictures stop the game for a moment, so plans follow the game's own clock. Pausing needs the real one.
    # That is the engine's clock that also runs in a pause, so a stutter cannot make the plan and the game disagree.
    S.setdefault('u0', u.GameplayStatics.get_unpaused_time_seconds(w))
    t = time.time() - S['t0'] if WHICH == 'keys' else u.GameplayStatics.get_unpaused_time_seconds(w) - S['u0'] if WHICH in ('pad', 'first', 'jump', 'handover', 'eyes') else float(state(s, 't'))
    S['frames'].append(dt)
    for name, amount in S['pad'].items():
        s.press_pad(key('Gamepad_' + name), amount)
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
