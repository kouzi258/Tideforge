"""One seat-local, read-only alternative to a Helm ground bypass waypoint."""

from math import dist, sqrt

from evasion import body_radius, cell, route_open
from operations import can_damage, direction
from strongpoint import MOBILE, WORKS, fixed_arc


def choose(bot, s, u, key, goal, original, blocks):
    """Return one short move, or None to leave the original command alone.

    The caller owns order arbitration and supplies evasion.structures(s, bot.ops).
    No path history, fog memory, orders or observation fields are modified.
    """
    land = bot.offsite.get("land", {})
    forts = land.get("forts", {})
    if u["kind"] not in MOBILE or key not in forts or original is None or goal is None:
        return None
    ops, p = bot.ops, u["at"]
    spec = ops.stats[u["kind"]]
    anchor = forts[key][1]
    if dist(p, anchor) < .1:
        return None
    margin = body_radius(u, spec) + .8
    zones = []
    for kind, center, _ in forts.values():
        if kind not in WORKS:
            continue
        radius = fixed_arc(ops.enemies, kind) + margin + (.7 if kind == "House" else 0.)
        zones.append((center, radius, dist(p, center)))
    if not zones or forts[key][0] not in WORKS:
        return None

    # Only consider a side objective after clearing the arcs. Check the route
    # to weapon range, since a defended building itself may be inside an arc.
    clear = all(d >= r for _, r, d in zones)
    prize = None
    if clear:
        reach = max(0., (u.get("range") or spec["weapon"]["range"])-.5)
        best = 28.
        for v in s["enemy"]:
            if not v.get("in_vision") or v["kind"] not in ("Hauler", "Refinery", "Plant"):
                continue
            q = v["at"]
            d = dist(p, q)
            if not reach+1.5 < d <= 24 or not can_damage(spec, v, ops.enemies):
                continue
            detour = max(0., dist(q, goal)-dist(p, goal))
            rank = d + (5 if v["kind"] == "Plant" else 0) + .5*detour
            if rank >= best or detour > max(4., .3*d):
                continue
            dx, dz = direction(q, p)
            at = [q[0]+reach*dx, q[1]+reach*dz]
            if (ops.accessible(u, at) and all(bot.segment_gap(p, at, a) >= r for a, r, _ in zones)
                    and route_open(ops, spec, p, at, blocks)):
                prize, best = at, rank

    rx, rz = direction(anchor, p)
    # Prefer the actual side taken by Helm, including a fallback at a wall.
    cross = rx*(original[1]-p[1])-rz*(original[0]-p[0])
    if abs(cross) < .1:
        cross = rx*(goal[1]-p[1])-rz*(goal[0]-p[0])
    side = 1 if cross >= 0 else -1
    tx, tz = -side*rz, side*rx
    previous = getattr(bot, "last_positions", {}).get(u["id"])
    facing = None
    if u.get("moving"):
        if previous and dist(previous, p) > .01:
            facing = direction(previous, p)
        elif u.get("dest") and dist(p, u["dest"]) > .1:
            facing = direction(p, u["dest"])

    def score(q):
        length = dist(p, q)
        if length < .1:
            return None
        dx, dz = direction(p, q)
        exposure = 0.
        for center, radius, d in zones:
            if d >= radius:
                if d < radius+length and bot.segment_gap(p, q, center) < radius:
                    return None
            else:
                # An outward projection keeps distance monotonic. Account for
                # the length under fire, including unfinished escape next turn.
                radial = (p[0]-center[0])*dx + (p[1]-center[1])*dz
                if radial < 0:
                    return None
                exit_at = sqrt(radial*radial + radius*radius - d*d)-radial
                exposure += min(length, exit_at) + 1.5*max(0., radius-dist(q, center))
        # Compare progress over equal horizons even if Helm's waypoint is far.
        step = min(length, 6.)
        end = (p[0]+step*dx, p[1]+step*dz)
        advance = dist(p, goal)-dist(end, goal)
        if prize is not None:
            advance = .35*advance + dist(p, prize)-dist(end, prize)
        flank = step*(tx*dx+tz*dz)
        turn = (1.-dx*facing[0]-dz*facing[1]) if facing else 0.
        return (advance + .4*abs(flank) + .15*flank - 2.4*exposure
                - (.25 if spec["infantry"] else 1.4)*turn)

    baseline = score(original)
    if baseline is None or not route_open(ops, spec, p, original, blocks):
        baseline = float("-inf")
    rays = [direction(p, goal), (rx, rz)]
    if prize is not None:
        rays.insert(0, direction(p, prize))
    for outward, lateral in ((.8, .6), (.38, .925), (0., 1.), (-.33, .944)):
        for sign in (1, -1):
            rays.append((outward*rx+sign*lateral*tx, outward*rz+sign*lateral*tz))
    choices, seen = [], set()
    for length in (6., 3.5):
        for dx, dz in rays:
            q = cell(ops.bounds((p[0]+length*dx, p[1]+length*dz)))
            if q in seen or dist(q, original) < 2 or dist(p, q) < 2:
                continue
            seen.add(q)
            value = score(q)
            if value is not None and value > baseline+.35:
                choices.append((value, q))
    # Defer cell and diagonal-shoulder checks until a candidate can win.
    for _, q in sorted(choices, key=lambda item: -item[0]):
        if ops.accessible(u, q) and route_open(ops, spec, p, q, blocks):
            return list(q)
    return None
