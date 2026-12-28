"""One short move at an unbreachable position. None keeps Helm's own bypass."""
from math import dist, hypot

from evasion import along, body_radius, route_open
from operations import direction
from strongpoint import INDIRECT, MOBILE, WORKS, fixed_arc


STEP = 9.0


def choose(bot, s, u, key, goal, original, blocks):
    """Read only this seat's observation, roster, map and remembered structures."""
    forts = bot.offsite.get('land', {}).get('forts', {})
    if original is None or key not in forts or u['kind'] not in MOBILE:
        return None
    ops, p = bot.ops, u['at']
    spec = ops.stats[u['kind']]
    size = body_radius(u, spec)
    margin = size + 1.0
    kind, post, _ = forts[key]
    d = dist(p, post)
    dx, dz = direction(post, p if d > .05 else s['home'])
    tx, tz = -dz, dx
    if spec['amphibious']:
        surface = {'amphibious': False, 'class': 'vehicle' if ops.on_land(p) else 'ship'}
    zones = []

    def avoid(at, r):
        gap = dist(p, at)
        if gap < r + STEP:
            zones.append((at, r, min(gap, r)))

    # Include fogged forts even when their current occupants are unknown.
    edge = fixed_arc(ops.enemies, kind) + margin
    for k, at, _ in forts.values():
        avoid(at, fixed_arc(ops.enemies, k) + margin)
    for k, at, _, _sea in ops.sites.values():
        info = ops.enemies.get(k, {})
        if k not in WORKS and info.get('class') == 'building':
            avoid(at, .5 * hypot(info.get('width', 5), info.get('depth', 5)) + margin)
    for v in s['enemy']:
        if not v.get('in_vision', True):
            continue
        k = v['kind']
        if k in WORKS:
            base = fixed_arc(ops.enemies, k)
            r = max(base, v.get('range') or 0)
            if v['id'] == key:
                edge = max(edge, r + margin)
            if v['id'] in forts and r == base and forts[v['id']][1] == v['at']:
                continue
        else:
            w = ops.enemies.get(k, {}).get('weapon') or {}
            hit = w.get('vs', {}).get(spec['armor'])
            r = max(w.get('range') or 0, v.get('range') or 0)
            if hit is not None and not hit.get('direct', 0):
                r = 0
            if spec['infantry'] and k in ('Tank', 'MCV', 'Hauler'):
                r = max(r, 4.5)
        if r > 0:
            avoid(v['at'], r + margin)

    # Protect a working shuttle or occupied house from the exposed side.
    # A rear squad is a fallback rendezvous, never an order to that squad.
    allies, lanes = [], []
    anchor = None
    best = 23.
    rx = rz = 0.
    count = balance = 0
    mines = s.get('mines', ())
    for a in s['own']:
        if a['id'] == u['id'] or not a.get('ready') or a.get('aboard'):
            continue
        at, k = a['at'], a['kind']
        if k == 'Refinery' and a.get('worker'):
            i = a.get('mine')
            if not isinstance(i, int) or not 0 <= i < len(mines):
                continue
            load, unload = mines[i]['load'], mines[i]['unload']
            lanes.append((load, unload))
            at = [(x + y) * .5 for x, y in zip(load, unload)]
        elif k == 'House' and a.get('passengers'):
            pass
        elif k in MOBILE or k in INDIRECT or k == 'Hauler':
            gap = dist(p, at)
            if gap <= STEP + 4:
                allies.append((at, size + body_radius(a, ops.stats[k]) + .6))
            if gap <= 17 and k != 'Hauler' and not a.get('emp'):
                lateral = (at[0]-p[0])*tx + (at[1]-p[1])*tz
                balance += (lateral > 1) - (lateral < -1)
                if dist(post, at) >= d + 2 and gap >= 4:
                    rx += at[0]
                    rz += at[1]
                    count += 1
            continue
        else:
            continue
        gap = dist(p, at)
        if gap < best and dist(post, at) > edge + 2:
            best, anchor = gap, at

    def safe(target):
        q = ops.bounds(along(p, target, STEP))
        if dist(q, original) < 2.01 or not 2 <= dist(p, q) <= STEP + 1e-6:
            return None
        # A segment may only exit an enclosing arc, never penetrate deeper.
        for at, r, floor in zones:
            if dist(q, at) < r or bot.segment_gap(p, q, at) < floor - 1e-6:
                return None
        if any(dist(q, at) < clearance for at, clearance in allies):
            return None
        if any(bot.segment_gap(a, b, q) < size + 2 for a, b in lanes):
            return None
        if not route_open(ops, spec, p, q, blocks):
            return None
        if spec['amphibious'] and not route_open(ops, surface, p, q, blocks):
            return None
        return q

    def step(back, side):
        return safe([p[0] + back*dx + side*tx, p[1] + back*dz + side*tz])

    goal = goal or p
    drift = (goal[0]-p[0])*tx + (goal[1]-p[1])*tz
    side = -1 if balance > 0 or (balance == 0 and drift < 0) else 1
    if d < edge:
        # Exit directly before considering oblique escapes. Never loiter inside.
        return (step(max(2.5, edge-d+.6), 0) or step(STEP, 0)
                or step(8, 4*side) or step(8, -4*side))
    if anchor is not None:
        x, z = direction(anchor, post)
        for offset in (3*side, -3*side):
            q = safe([anchor[0] + 5*x + offset*z, anchor[1] + 5*z - offset*x])
            if q is not None:
                return q
    if count:
        q = safe([rx/count + 3*side*tx, rz/count + 3*side*tz])
        if q is not None:
            return q
    # Widen the screen into the less occupied flank, gaining depth as well.
    return step(4, 6*side) or step(6, 0)
