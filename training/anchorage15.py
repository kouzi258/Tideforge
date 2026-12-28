"""Offer one land expansion as an alternative to a proposed Helm raid.

No placement queries or orders. If accepted, the caller sets plan['farm'] and
plan['expansion'] and returns 'extend'. Helm still handles travel and deployment.
"""
from heapq import heappop, heappush
from math import ceil, cos, dist, pi, sin


def _route(grid, blocked, start, end):
    """Bounded land A* over the public grid. Compress turns for exposure tests."""
    ox, oz = grid['origin']
    rows = grid['ground']
    width, height = grid['width'], grid['height']

    def free(x, z):
        return (0 <= z-oz < height and 0 <= x-ox < width
                and rows[z-oz][x-ox] == '1' and (x, z) not in blocked)

    if not free(*start) or not free(*end):
        return None
    queue = [(0., 0., start)]
    best = {start: 0.}
    prev = {}
    for _ in range(3200):
        if not queue:
            break
        _, length, here = heappop(queue)
        if length > best[here]:
            continue
        if here == end:
            turns = [here]
            last = None
            while here != start:
                a = prev[here]
                step = (a[0]-here[0], a[1]-here[1])
                if last and step != last:
                    turns.append(here)
                last, here = step, a
            turns.append(start)
            return length, turns[::-1]
        x, z = here
        for dx, dz in ((1,0), (-1,0), (0,1), (0,-1), (1,1), (-1,1), (-1,-1), (1,-1)):
            nxt = (x+dx, z+dz)
            cost = length + (2**.5 if dx and dz else 1.)
            if cost >= best.get(nxt, 1e9) or not free(*nxt):
                continue
            if dx and dz and not (free(x+dx, z) and free(x, z+dz)):
                continue
            prev[nxt], best[nxt] = here, cost
            heappush(queue, (cost + 1.12*dist(nxt, end), cost, nxt))
    return None


def _landing(bot, mine, start, blocked, arcs):
    """Keep the unloading lane clear even if Helm docks a few cells early."""
    ops, pad = bot.ops, mine['pad']
    grid, base = ops.ground, ops.stats['Base']
    ox, oz = grid['origin']
    rx, rz = ceil(base['width']/2), ceil(base['depth']/2)
    target = bot.rally_yard(mine['mine'], start)
    # The usual rally ignores occupied tiles. Try the same bank before giving up.
    choices = [(round(pad[0]+r*cos(j*pi/8)), round(pad[1]+r*sin(j*pi/8)))
               for r in (14, 19) for j in range(16)]
    choices.sort(key=lambda v: dist(v, start) + .65*dist(v, pad))
    if target:
        choices.insert(0, tuple(target))
    for x, z in choices:
        p = x, z
        if not 6 < dist(p, start) < dist(pad, start)-2:
            continue
        if not 6 <= dist(p, pad) <= min(27, base['extends_land']-5):
            continue
        if bot.segment_gap(mine['load'], pad, p) < 10 or dist(p, mine['at']) < 10:
            continue
        if any(dist(p, q) < r+6 for q, r in arcs):
            continue
        i, j = x-ox, z-oz
        if i < rx or j < rz or i+rx >= grid['width'] or j+rz >= grid['height']:
            continue
        if not all(row[i-rx:i+rx+1] == '1'*(2*rx+1) for row in grid['ground'][j-rz:j+rz+1]):
            continue
        if any((a, b) in blocked for a in range(x-rx-1, x+rx+2) for b in range(z-rz-1, z+rz+2)):
            continue
        if ops.island(p) == ops.island(start):
            return p


def offer(bot, yard, plan, original):
    """Return a JSON-safe suggestion, or None to leave the original plan alone."""
    now, s = bot.now, bot.s
    if (original not in ('gate', 'coast') or not 18 <= now <= 180 or s.get('blitz')
            or yard['kind'] != 'Base' or yard.get('sea') or not yard['ready']
            or yard.get('queue') or yard.get('emp') or yard.get('rooted')
            or yard['hp'] < .60*yard['max_hp'] or bot.route_order):
        return None
    if (bot.scare or bot.guard_alarm or bot.down or bot.crisis or bot.mine_risk > .58
            or bot.wound > 55 or bot.pending.get('Refinery')
            or bot.offsite.get('follow', {}).get('site') is not None):
        return None
    works = [a for a in bot.refs if a.get('worker') and not a.get('emp')
             and a['worker'] not in bot.fugitives]
    if not works or not bot.income:
        return None

    from botkit import data
    from evasion import cell, structures
    from strongpoint import WORKS, fixed_arc

    rules = data('constants')
    ops, start = bot.ops, yard['at']
    land = ops.island(start)
    if not land:
        return None
    own = [a for a in s['own'] if a['id'] != yard['id']]
    blocked = structures(dict(own=own, enemy=s['enemy'], neutral=s['neutral']), ops)
    forts = dict(bot.offsite.get('land', {}).get('forts', {}))
    raid = plan['raid']
    prize = False
    for uid, (k, p, t, sea) in ops.sites.items():
        if k in WORKS:
            forts[uid] = (k, p, t)
        if not sea and k in ('Base', 'Refinery', 'Factory', 'Airfield') and now-t < 38 and dist(raid, p) < 26:
            prize = True
        spec = ops.enemies.get(k, {})
        if spec.get('class') == 'building':
            x, z = cell(p)
            w, h = ceil(spec['width']/2), ceil(spec['depth']/2)
            blocked.update((i, j) for i in range(x-w, x+w+1) for j in range(z-h, z+h+1))
    for e in s['enemy']:
        if e['kind'] in WORKS:
            forts[e['id']] = (e['kind'], e['at'], now)
    arcs = [(p, fixed_arc(ops.enemies, k)) for k, p, t in forts.values()]
    raid_screen = any(bot.segment_gap(start, raid, p) < r+3 for p, r in arcs)
    mobile = []
    for k, p, t, health, wet in bot.roster_seen.values():
        if k in WORKS or now-t > 14:
            continue
        spec = ops.enemies.get(k, {})
        gun = spec.get('weapon') or {}
        vs = gun.get('vs', {})
        hit = max(vs.get(ops.stats[a]['armor'], {}).get('direct', 0)
                  for a in ('MCV', 'Base', 'Refinery'))
        if hit or k in ('Sapper', 'Engineer', 'MCV'):
            dps = hit * max(1, gun.get('guns', 1)) / max(.2, gun.get('interval', 1))
            mobile.append((p, max(5, gun.get('range', 0)), max(dps, 38 if not hit else 12)*(1-(now-t)/18)))

    # Only current workers and held supplies fund the trip. A reserved order
    # has not been paid yet. A queued build has already been paid.
    st = ops.stats
    cost = st['Refinery']['cost']
    if bot.industrial()+st['Refinery']['power'] < 0:
        cost += st['Plant']['cost']
    pledge = bot.commitment or {}
    if pledge.get('bill') not in ('Refinery', 'Plant'):
        cost += pledge.get('reserve') or 0
    rate = min(len(works), bot.income)*rules['load_value']
    supply = bot.supply*rules['station_income']
    speed = st['MCV'].get('speed_'+s['map'], st['MCV']['speed'])

    def budget(seconds):
        return (bot.cash + int(seconds//rules['mine_cycle_seconds'])*rate
                + int(seconds//rules['station_period'])*supply)

    home, away = s['home'], s['enemy_home']
    span = max(1., dist(home, away))
    line = ((away[0]-home[0])/span, (away[1]-home[1])/span)
    taken = {r.get('mine') for r in s['own'] if r['kind'] == 'Refinery'}
    posts = [a['at'] for a in bot.live if a['kind'] == 'House' and a.get('passengers')
             and not a.get('emp') and not a.get('fort')]
    guards = [a for a in bot.army if not a.get('aboard') and not a.get('emp')
              and a['kind'] in ('Tank','Rocket','Rifle','Hero','Siege','Scout','Gun','Mortar','Gunship')]
    reach = [(a['at'], rules['hauler_reach'] if a.get('anchored') else
              st.get(a['kind'], {}).get('extends_land', 0)) for a in bot.live]
    best = None
    for m in bot.mines:
        idx, pad = m['mine'], m['pad']
        if m['sea'] or idx in taken or ops.island(pad) != land or now-bot.failed_at.get(idx, -999) < 70:
            continue
        if bot.extension and bot.extension[0] != idx:
            continue
        if any(r and dist(q, pad) <= r for q, r in reach):
            continue
        progress = sum((pad[i]-home[i])*line[i] for i in (0, 1))/span
        if not .08 <= progress <= .78 or dist(start, pad) > .79*span:
            continue
        if any(dist(pad, q) < 12 for k, q, _, _ in ops.sites.values() if k != 'MCV'):
            continue
        if any(min(dist(q, pad), dist(q, m['load'])) < r+5 for q, r in arcs):
            continue
        x, z = cell(pad)
        if any((a, b) in blocked for a in range(x-3, x+4) for b in range(z-2, z+3)):
            continue
        point = _landing(bot, m, start, blocked, arcs)
        if not point:
            continue
        route = _route(ops.ground, blocked, cell(start), point)
        if not route:
            continue
        length, turns = route
        if length > 1.35*dist(start, point)+8:
            continue
        eta = length/max(speed, 1.)+7
        if budget(min(82, eta+46)) < cost:
            continue
        legs = list(zip(turns, turns[1:]))
        if any(bot.segment_gap(a, b, q) < r+3 for q, r in arcs for a, b in legs):
            continue
        danger = sum(dps for q, r, dps in mobile if min(dist(q, pad), dist(q, m['load'])) < r+8
                     or any(bot.segment_gap(a, b, q) < r+5 for a, b in legs))
        held = any(min(dist(q, pad), dist(q, point)) < 32 for q in posts)
        escort = sum(.35 if a['kind'] == 'Scout' else 1. for a in guards
                     if min(dist(a['at'], pad), dist(a['at'], point)) < 31 and ops.accessible(a, point))
        if danger >= min(93, 47+14*held+10*escort):
            continue
        # A central line is valuable even before scouts arrive. Nearby friendly
        # infrastructure can make a less central location a better investment.
        link = min(dist(point, a['at']) for a in works)
        cross = bot.segment_gap(home, away, pad)/span
        central = max(0., 1-1.8*abs(progress-.5)-cross)
        cash_at = budget(eta)
        wait = max(0., (cost-cash_at)/(rate/rules['mine_cycle_seconds']+supply/rules['station_period']))
        score = (27*central + 16*held + 4*min(escort, 4) + 10*max(0., 1-link/80)
                 - .29*eta - .23*wait - .29*danger - 12*cross)
        if best is None or score > best['score']:
            best = dict(mine=int(idx), point=list(point), score=round(score, 4),
                        eta=round(eta, 2), distance=round(length, 2), cost=cost, funds=cash_at,
                        wait=round(wait, 2), danger=round(danger, 2), escort=round(escort, 2),
                        held=held, link=round(link, 2), central=round(central, 4),
                        raid_prize=prize, raid_screen=raid_screen)
    return best
