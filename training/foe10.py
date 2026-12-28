"""Independent sparring partners. One seat's observation and public geometry only.

Use {"module":"foe10","params":{"style":"battery","flank":1}} in lab.py.
Running this file directly also provides a short, deterministic smoke panel.
"""
from math import dist

if __name__ in ('__main__', '__mp_main__'):
    # Spawned workers need the same SDK/bots search paths as the runner.
    import sys
    from pathlib import Path
    _arena = Path(__file__).resolve().parents[1] / 'arena'
    sys.path[:0] = [str(_arena / 'sdk'), str(_arena / 'bots')]

from Phoenix import Bot as Phoenix, gap, heading, hp, nearest
from operations import can_damage, direction

STYLES = ('ambush', 'rotate', 'battery', 'blackout')
BUSY = {'board', 'garrison', 'rush', 'crush', 'salvo', 'ground', 'dive', 'build_fort'}
TOWERS = {'Turret', 'Bastion', 'Citadel'}


class Bot(Phoenix):
    def __init__(self, style='ambush', flank=1, delay=0, screen=2, **options):
        if style not in STYLES or flank not in (-1, 1) or not 0 <= delay <= 60 or screen not in (1, 2, 3):
            raise ValueError('invalid foe10 tactic')
        prefs = dict(tower=2, patience=0, works=0, guard=4, march=35, sentries=1)
        if style == 'ambush':
            prefs.update(march=59, cover_seconds=50)
        elif style == 'battery':
            prefs.update(quarters=0, march=44)
        super().__init__(**(prefs | options))
        self.style, self.wing_side, self.delay, self.screen = style, flank, delay, screen
        self.reason = []
        self.last_note = {}
        self.probed = {}
        self.next_leg = None
        self.retreat_until = 0

    def signal(self, key, *values):
        if self.now - self.last_note.get(key, -1000) >= 8 and len(self.reason) < 128:
            self.last_note[key] = self.now
            self.reason.append([self.now, key, *values])

    def act(self, state):
        orders = super().act(state)
        for q in orders:
            if q.get('units'):
                q['units'] = list(dict.fromkeys(q['units']))
        return orders

    def economy(self):
        super().economy()
        if (self.style != 'battery' or self.down or self.crisis or not self.income or
                self.now < self.delay or self.now >= 235 or self.count['Academy'] or
                self.pending['Academy'] or not self.count['Barracks'] or self.packing or
                self.cash < self.ops.stats['Academy']['cost'] + 1150 or self.spare_power < 10):
            return
        for b in self.bases:
            if b.get('emp') or b['queue'] or any(q.get('actor') == b['id'] for q in self.orders):
                continue
            if self.buy(b, 'Academy', 1150):
                self.signal('study', b['id'])
                break

    def buy(self, u, kind, keep=0):
        if (self.style == 'battery' and kind in ('Rocket', 'Rifle') and self.income
                and not self.crisis and self.count['Rocket'] >= 2 and self.s['technology'] >= 2
                and self.count['Mortar'] + self.pending['Mortar'] < self.screen
                and super().buy(u, 'Mortar', keep)):
            return True
        return super().buy(u, kind, keep)

    def protocols(self):
        # Use an observed flank instead of dropping onto a defended gun line.
        begin = len(self.orders)
        super().protocols()
        for i in range(begin, len(self.orders)):
            q = self.orders[i]
            if q.get('cmd') != 'support' or q.get('protocol') != 'drop':
                continue
            zones = [(p, self.ops.enemies[k]['weapon']['range'] + 4)
                     for k, p, t, _ in self.ops.sites.values() if k in TOWERS and self.now - t < 75]
            zones += [(v['at'], 18 if v['kind'] == 'House' else 10) for v in self.s['enemy']
                      if v['kind'] in ('House', 'MCV', 'Tank', 'Hauler', 'Siege')]
            safe = lambda p: self.ops.on_land(p) and all(dist(p, a) > r for a, r in zones)
            if safe(q['at']):
                return
            choices = [v for v in self.s['enemy'] if v.get('in_vision') and not v.get('sea')
                       and v['kind'] in ('Plant', 'Factory', 'Barracks', 'Airfield', 'Engineer')
                       and safe(v['at'])]
            if choices:
                q['at'] = nearest(choices, q['at'])['at']
                self.signal('drop-flank', q['at'])
            else:
                self.orders.pop(i)
                self.signal('hold-drop')
            return

    def ambush(self, team):
        posts = [u for u in self.live if (u['kind'] in TOWERS and self.wealth['online']
                 or u['kind'] == 'House' and u.get('passengers')) and not u.get('emp')]
        pairs = [(gap(p, e), p, e) for p in posts for e in self.s['enemy']
                 if self.military(e) and not e.get('sea') and gap(p, e) < 34]
        if not pairs:
            return
        _, post, enemy = min(pairs, key=lambda z: z[0])
        point = post['at']
        dx, dz = direction(point, enemy['at'])
        scout = nearest((u for u in team if u['kind'] == 'Scout'), point)
        if scout and gap(scout, post) < 46 and gap(scout, enemy) < 17:
            self.move(scout, heading(point, enemy['at'], -5), 'move')
            self.used.add(scout['id'])
            self.signal('draw-back', scout['id'], post['id'])
        guard = [u for u in team if u['kind'] in ('Rocket', 'Tank', 'Mortar', 'Flak', 'Skyguard')
                 and gap(u, post) < 32 and can_damage(self.ops.stats[u['kind']], enemy, self.ops.enemies)]
        for j, u in enumerate(sorted(guard, key=lambda u: gap(u, post))[:self.screen]):
            wing = (6 + j) * self.wing_side * (-1 if j == 1 else 1)
            point2 = self.ops.bounds([point[0] + 3*dx - wing*dz, point[1] + 3*dz + wing*dx])
            if gap(u, enemy) < u.get('range', 0) + 1.5:
                self.attack(u, enemy)
            elif self.ops.accessible(u, point2):
                if dist(u['at'], point2) > 2:
                    self.move(u, point2, 'move')
                elif u.get('order') != 'hold':
                    self.orders.append(dict(cmd='hold', units=[u['id']]))
            else:
                continue
            self.used.add(u['id'])
            self.signal('flank-guard', u['id'], post['id'])

    def battery(self, team):
        # A single early rocket holds a road. Spare seats are saved for longer
        # ranged weapons when available. Never address an unseen house by id.
        land = self.ops.island(self.s['home'])
        places = [t for t in self.ops.book['towns'] if self.ops.island(t) == land
                  and dist(t, self.enemy) > .65 * dist(t, self.s['home'])]
        if not places or not land or self.down:
            return
        def score(t):
            near = min((dist(t, a['at']) for a in self.ops.book['facilities']
                        if not a['sea'] and a['service'] == 'supply'), default=40)
            return min(near, 38) + .19*dist(t, self.s['home']) + .11*self.wing_side*t[1]
        position = min(places, key=score)
        if any(e['kind'] == 'House' and dist(e['at'], position) < 1.5 for e in self.s['enemy']):
            return
        h = next((v for v in self.live + self.s['neutral'] if v['kind'] == 'House'
                  and v.get('ready') and not v.get('fort') and dist(v['at'], position) < 1.5), None)
        if h and (h.get('free_seats', 0) < 1 or hp(h) < .35):
            return
        if not h and (self.now > self.delay + 55 or any(dist(v['at'], position) < 6 for v in self.live)):
            return
        roster = {u['id']: u['kind'] for u in self.own}
        present = [roster.get(i) for i in h.get('passengers', ())] if h else []
        incoming = [u for u in self.live if u.get('order') == 'garrison'
                    and h and u.get('target') == h['id']]
        if incoming or len(present) >= self.screen + 1:
            return
        candidates = [u for u in team if self.ops.accessible(u, position)
                      and (u['kind'] in ('Mortar','Marksman')
                           or u['kind'] == 'Skyguard' and self.sky and 'Skyguard' not in present
                           or u['kind'] == 'Rocket' and not present)]
        u = min(candidates, key=lambda z: dist(z['at'], position) - 70*(z['kind'] == 'Mortar'), default=None)
        if not u or (self.crisis and dist(u['at'], position) > 24):
            return
        if h:
            self.grouped['garrison', h['id']].append(u['id'])
            self.signal('window', u['kind'], h['id'])
        else:
            self.move(u, position, 'move')
            self.signal('approach', u['id'])
        self.used.add(u['id'])

    def rotate(self, team):
        # Probe a mine. If covered, leave under fire and visit another legal
        # pad. A scout is useful even if no harvester has been revealed.
        scout = nearest((u for u in team if u['kind'] == 'Scout' and hp(u) > .28), self.enemy)
        if not scout or self.crisis:
            return
        p = scout['at']
        near = [v for v in self.s['enemy'] if gap(scout, v) < 14]
        soft = nearest((v for v in near if v['kind'] in ('Engineer', 'Hauler') and gap(scout, v) < 10), p)
        hunters = [v for v in near if v['kind'] in TOWERS | {'House','Tank','Rocket','Gunship','Hero'}]
        if soft and not hunters and can_damage(self.ops.stats['Scout'], soft, self.ops.enemies):
            self.attack(scout, soft)
            self.used.add(scout['id'])
            self.signal('punish', scout['id'], soft['kind'])
            return
        if self.next_leg is not None:
            index, target, until = self.next_leg
            if hunters or dist(p, target) < 8 or self.now >= until:
                self.probed[index] = self.now
                self.next_leg = None
                if hunters:
                    self.retreat_until = self.now + 3.5
        if self.now < self.retreat_until:
            self.move(scout, heading(p, self.home, 18), 'move')
            self.used.add(scout['id'])
            return
        if self.next_leg is None:
            nodes = [m for m in self.mines if self.now - self.probed.get(m['mine'], -999) > 38
                     and dist(m['pad'], self.enemy) <= 1.1 * dist(m['pad'], self.s['home'])]
            if not nodes:
                return
            def rate(m):
                q = m['load']
                fresh = any(k == 'Refinery' and self.now-t < 65 and dist(v,m['pad']) < 4
                            for k, v, t, _ in self.ops.sites.values())
                return .5*dist(p,q) + dist(self.enemy,q) + .25*q[1]*self.wing_side - 65*fresh
            goal = min(nodes, key=rate)
            self.next_leg = (goal['mine'], goal['load'], self.now + 36)
            self.signal('rotate', scout['id'], goal['mine'])
        self.move(scout, self.next_leg[1], 'move')
        self.used.add(scout['id'])

    def danger_score(self, u, enemy):
        score = super().danger_score(u, enemy)
        if self.style != 'blackout' or score < -90 or enemy['kind'] != 'Plant':
            return score
        if any(k in TOWERS | {'Sam', 'Airfield'} and self.now-t < 70 for k, p, t, sea in self.ops.sites.values()):
            self.signal('power-opportunity', enemy['id'])
            return score + 26
        return score

    def combat(self):
        if self.delay <= self.now < 420:
            team = [u for u in self.army if u['id'] not in self.used and u.get('order') not in BUSY
                    and not u.get('rooted') and not u.get('emp')]
            if self.style == 'ambush':
                self.ambush(team)
            elif self.style == 'battery':
                self.battery(team)
            else:
                self.rotate(team)
        # Preserve outstanding orders and leave ordinary logistics, tactics
        # and all unassigned units to the archived controller.
        army = self.army
        self.army = [u for u in army if u['id'] not in self.used]
        try:
            super().combat()
        finally:
            self.army = army


def smoke():
    import os, argparse, hashlib
    if os.getenv('TF_QUIET') != '1':
        raise SystemExit('Run through training/quiet8.py')
    import lab
    p = argparse.ArgumentParser()
    p.add_argument('--workers', type=int, choices=range(1, 9), default=2)
    p.add_argument('--seconds', type=int, default=165)
    p.add_argument('--ticks', type=int, choices=(2, 5, 10), default=5)
    args = p.parse_args()
    key = hashlib.sha256()
    for src in (Path(__file__), Path(lab.EXE), lab.HERE / 'lab.py',
                *(_arena / 'bots' / name for name in ('Phoenix.py', 'Breaker.py', 'operations.py'))):
        key.update(src.read_bytes())
    root = lab.HERE / 'runs' / 'foe10-smoke' / f'{key.hexdigest()[:16]}-{args.seconds}-{args.ticks}'
    print(root, flush=True)
    jobs = []
    for i, style in enumerate(STYLES):
        for j in range(2):
            f = ('seawall', 'gale')[j]
            money = (4000, 14900)[(i+j)%2]
            rival = dict(module='foe10', params=dict(style=style, flank=2*j-1))
            jobs.append(dict(root=str(root / 'films'), tag=f'{style}-{j}', side=j,
                map=('bay','strait')[(j+i//2)%2], f=f, ef=lab.opposite(f), cash=money,
                bot=rival, label=style, rival='Phoenix', other='Phoenix', limit=args.seconds,
                ticks=args.ticks, record=True, archive=True, metrics=True))
    for v in lab.series(jobs, args.workers, False):
        print(v['job']['tag'],v['result'],v['checksum'],v['bad'],v['rival_bad'],
              sorted({a[1] for a in v['maneuvers']}), flush=True)

if __name__ == '__main__':
    smoke()
