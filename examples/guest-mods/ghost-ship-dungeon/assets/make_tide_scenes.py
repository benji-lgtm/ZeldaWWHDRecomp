#!/usr/bin/env python3
"""Rewrites the manifest's pump and capstan talks so the water moves on screen instead of the stage reloading.

For each talk that changes a water flag, the water of the talk's own room that the change shows or hides gets a
short cutscene: a stand-in copy of it (`<water id>-anim`, a mod actor a demo can move; the real water is a static
world object, which a demo cannot) rises or sinks while the camera looks at it, with the sound of pouring water and
the puzzle chime. Flags that hide water are set before the scene, flags that show water after it, so the real water
and its stand-in never show at once. Waters in other rooms change when Link next enters them (`when` is checked
when a room is populated). Run from the package folder: python3 assets/make_tide_scenes.py
"""
import json, math, pathlib

HERE = pathlib.Path(__file__).resolve().parent.parent
LOW = {2: -1450, 3: -1300, 5: -1450, 6: -1800, 7: -1950}   # under each room's floor/pit bottom: the hidden level
CEIL = {2: 600, 3: -400, 4: -300, 5: 0, 6: -900, 7: -1000}   # each room's ceiling: the eye stays under its joists
POUR, CHIME = 0x691A, 0x0806
# lift: from mid-hold, under the gallery ceiling, down onto Link at the capstan as the hold fills around him
CAMS = {'lift-capstan': ({'x': 200, 'y': -650, 'z': -1600}, {'x': -680, 'y': -1150, 'z': -2530})}


def visible(when, flags):
    return all(flags.get(when[k], False) == (k == 'flag') for k in ('flag', 'not_flag') if k in when)


def main():
    p = HERE / 'manifest.json'
    m = json.loads(p.read_text())
    m['actors'] = [a for a in m['actors'] if not a['id'].endswith('-anim')]
    m['scenes'] = [s for s in m['scenes'] if not s['id'].startswith(('tide-', 'pump-'))]
    waters = [a for a in m['actors'] if a.get('behaviour') == 'static' and a.get('model') in ('water', 'hold_water') and 'when' in a]
    proxies = {}
    for w in waters:
        if w['room'] not in LOW:
            continue
        x = {k: w[k] for k in ('kind', 'model', 'stage', 'room') if k in w}
        x.update(id=w['id'] + '-anim', position=dict(w['position'], y=LOW[w['room']]),
                 collision={'radius': 1, 'height': 1, 'mode': 'solid'})
        if 'scale' in w:
            x['scale'] = w['scale']
        proxies[w['id']] = x
        m['actors'].insert(m['actors'].index(w) + 1, x)
    n = 0
    made = {}
    for a in m['actors']:
        for i, t in enumerate(a.get('talks', [])):
            then = t.get('then', [])
            if not any(x['action'] == 'stage' for x in then):
                continue
            new = {x['id']: x['value'] for x in then if x['action'] == 'flag'}
            old = {k: not v for k, v in new.items()}
            moves = []  # (water, rising)
            for w in waters:
                if w['room'] != a['room'] or w['id'] not in proxies or not any(f in new for f in w['when'].values()):
                    continue
                before, after = visible(w['when'], old), visible(w['when'], new)
                if before != after:
                    moves.append((w, after))
            hide = [x for x in then if x['action'] == 'flag' and not any(r and new_shows(w, x) for w, r in moves)]
            show = [x for x in then if x['action'] == 'flag' and x not in hide]
            key = (a['room'], tuple(sorted((w['id'], r) for w, r in moves)))
            if key in made:  # capstans that move the same water the same way share one scene (a package has at most 16)
                t['then'] = hide + [{'action': 'scene', 'id': made[key]}] + [x for x in then if x['action'] not in ('flag', 'stage')]
                n += 1
                continue
            sid = 'tide-%s-%d' % (a['id'], i)
            made[key] = sid
            ax, ay, az = (a['position'][k] for k in 'xyz')
            if moves:
                cx = sum(w['position']['x'] for w, _ in moves) / len(moves)
                cz = sum(w['position']['z'] for w, _ in moves) / len(moves)
                cy = max(w['position']['y'] for w, _ in moves)
            else:
                cx, cy, cz = ax, ay + 100, az
            dx, dz = ax - cx, az - cz
            d = math.hypot(dx, dz) or 1
            eye = {'x': round(ax + dx / d * 250), 'y': min(max(ay, cy) + 450, CEIL[a['room']] - 60), 'z': round(az + dz / d * 250)}  # above the risen water too
            if a['id'] in CAMS:  # hand-placed where the rule puts the eye in a wall or above the ceiling
                eye, tgt = CAMS[a['id']]
                cx, cy, cz = tgt['x'], tgt['y'] + 100, tgt['z']
            cam = {'eye': {'keys': [{'frame': 0, 'value': eye}]}, 'target': {'keys': [{'frame': 0, 'value': {'x': round(cx), 'y': cy - 100, 'z': round(cz)}}]}}

            def track(w, y0, y1, frames):
                pos = w['position']
                return {'id': w['id'], 'character': proxies[w['id']]['id'], 'position': {'curve': 'smooth', 'keys': [
                    {'frame': 0, 'value': dict(pos, y=y0)}, {'frame': frames, 'value': dict(pos, y=y1)}]}}
            at = {'x': round(cx), 'y': cy, 'z': round(cz)}
            steps = [{'type': 'demo', 'frames': 160, 'camera': cam,
                      'actors': [track(w, *((LOW[w['room']], w['position']['y']) if r else (w['position']['y'], LOW[w['room']])), 130) for w, r in moves],
                      'sounds': [{'frame': f, 'id': POUR, 'position': at} for f in (0, 35, 70, 105)] + [{'frame': 135, 'id': CHIME, 'position': at}]}]
            if not moves:
                del steps[0]['actors']
            if any(r for _, r in moves):  # the risen stand-ins go back under the floor as the real water appears
                steps.append({'type': 'demo', 'frames': 2, 'camera': cam,
                              'actors': [track(w, LOW[w['room']], LOW[w['room']], 1) for w, r in moves if r]})
            steps.append({'type': 'end', 'then': show} if show else {'type': 'end'})
            m['scenes'].append({'id': sid, 'steps': steps})
            t['then'] = hide + [{'action': 'scene', 'id': sid}] + [x for x in then if x['action'] not in ('flag', 'stage')]
            n += 1
            print(sid, 'moves', [(w['id'], 'up' if r else 'down') for w, r in moves], 'before', [x['id'] for x in hide], 'after', [x['id'] for x in show])
    p.write_text(json.dumps(m, indent=2, ensure_ascii=False) + '\n')
    print(n, 'talks')


def new_shows(w, flag_action):
    return flag_action['id'] in w['when'].values()


main()
