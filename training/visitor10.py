"""Private, deterministic challenger. One new instance per seat and game."""

from math import cos, dist, sin, tau
from random import Random

from botkit import sites
from operations import can_damage, direction
from Phoenix import Response, FieldCommand, gap, heading, nearest, hp


BUSY = ("board", "unload", "garrison", "crush", "rush", "dive", "salvo", "build_fort")
HEAVY = ("Tank", "Siege", "Bombard", "Barrage", "Gun", "MCV")
HARD = ("Turret", "Bastion", "Citadel")
AA = ("Flak", "Skyguard", "Interceptor", "Sam", "Cutter")
SHIPS = ("Cutter", "Cruiser", "Frigate", "Carrier", "Sub")
AIR = ("Bomber", "Mariner", "Interceptor", "Sentinel")
PRIZES = ("Refinery", "Factory", "Airfield", "Barracks", "Lab", "Academy", "Plant")


class Bot(Response):
    def __init__(self, style=0, seed=0):
        if type(style) is not int or not 0 <= style <= 3 or type(seed) is not int or seed < 0:
            raise ValueError("visitor10 requires integer style in 0..3 and integer seed >= 0")
        rng = Random(seed*7+style)
        super().__init__(plan_ticks=9, response_mode=2, armor=1, memory=15, policy=0,
                         quarters=1, tower=1, guard=4, mobility=0)
        self.style = style
        self.seed = seed
        self.turn = rng.choice((-1, 1))
        self.delay = rng.randrange(10)
        self.width = rng.randrange(12, 24)
        self.surveyed = {}
        self.legs = {}
        self.postponed = {}
        self.pad = None
        self.planned = None
        self.dock = None
        self.visit_after = 0.
        self.grow_after = 0.
        self.wave_until = -1.
        self.aim_at = None
        self.objective_until = -1.
        self.lift_wait = -1.
        self.next_load = 0.
        self.last_sale = -30.
        self._local_risks = {}

    def act(self, s):
        orders = super().act(s)
        for q in orders:
            if "units" in q:
                q["units"] = list(dict.fromkeys(q["units"]))
        return orders

    def n(self, kind):
        return self.count[kind]+self.pending[kind]

    def arc(self, p, radius):
        for i in range(12):
            a = i*self.turn*tau/12
            yield self.ops.bounds([p[0]+radius*cos(a), p[1]+radius*sin(a)])

    def hazard(self, p, flying=False):
        # Contact ledger and stationary sites are both local to this seat.
        key = (tuple(p), flying)
        if key in self._local_risks:
            return self._local_risks[key]
        cost = 0.
        for k, q, seen, _ in self.ops.sites.values():
            if self.now-seen > 65 or k not in (("Sam",) if flying else HARD):
                continue
            if dist(p, q) < self.ops.enemies[k]["weapon"]["range"]+6:
                cost += 4
        for k, q, t in self.memory.values():
            if self.now-t > 14 or dist(p, q) > 18:
                continue
            if flying:
                cost += 2 if k in AA else 0
            elif k not in ("Engineer", "Interceptor", "Sentinel"):
                cost += 2 if k in HEAVY else 1
        self._local_risks[key] = cost
        return cost

    def read_front(self):
        super().read_front()
        self._local_risks.clear()
        self.tech = self.s["technology"]
        self.enemy_fleet = self.coast_alert or any(self.seen[k] for k in SHIPS)
        self.aa_count = sum(self.seen[k] for k in AA) + sum(
            k == "Sam" and self.now-t < 70 for k, _, t, _ in self.ops.sites.values())
        self.guns = sum(k in HARD and self.now-t < 90 for k, _, t, _ in self.ops.sites.values())
        self.hulls = sum(self.seen[k] for k in HEAVY)
        self.reserve_power = self.wealth["power"] - self.wealth["used"]
        self.surplus = self.reserve_power + sum(self.ops.stats[k]["power"]*n for k, n in self.pending.items())
        self.home_ref = nearest(self.refs, self.s["home"])
        self.rich = self.cash >= 5500 or self.income >= 3
        self.rush_guard = self.scare or (self.crisis and len(self.army) < 4)
        self.hit_line = nearest(self.refs, self.danger) if self.hold else self.home_ref
        self.moving_yard = {u["id"] for u in self.own if u["kind"] == "MCV"}
        self.legs = {i: v for i, v in self.legs.items() if v[1] > self.now-2}
        self.journey = {i: v for i, v in self.journey.items() if i in self.moving_yard or
                        any(u["id"] == i and u.get("transform") for u in self.own)}
        if not self.pending["Refinery"]:
            self.planned = None
        self.mine_hint = self.planned
        self._select_mine()

    def _select_mine(self):
        owned = {u["mine"] for u in self.own if u["kind"] == "Refinery" and "mine" in u}
        can_grow = (not self.refs or (self.income and not self.rush_guard and
                    (self.rich or self.now >= (40, 61, 87, 69)[self.style]+self.delay)))
        if (self.pending["Refinery"] or not can_grow or len(owned) >= (5, 4, 4, 3)[self.style]
                or self.refs and not self.rich and self.now < self.grow_after):
            self.pad = None
            return
        def score(m):
            p = m["pad"]
            length = dist(p, self.home)
            if not self.refs:
                return length + 11*self.hazard(p)
            sea = (-42 if self.style == 1 else 28) * bool(m["sea"])
            edge = self.turn*(p[1]-self.hub[1])*.11
            return length*.76 + sea + edge + 26*self.hazard(p) + .14*dist(p, self.enemy)
        available = [m for m in self.mines if m["mine"] not in owned and
                     self.now >= self.postponed.get(m["mine"], -1) and not any(
                         k == "Refinery" and self.now-t < 80 and dist(p, m["pad"]) < 5
                         for k, p, t, _ in self.ops.sites.values())]
        if self.pad not in available or (self.pad and self.hazard(self.pad["pad"]) >= 4):
            self.pad = min(available, key=score, default=None)

    def deploy(self):
        self.read_front()
        for u in self.live:
            if u["kind"] != "MCV" or u.get("emp") or u.get("transform"):
                continue
            uid = u["id"]
            if self.bases and self.pad and uid not in self.journey:
                self.journey[uid] = (self.pad, self.now+65)
            if uid in self.journey:
                m, until = self.journey[uid]
                target = heading(m["pad"], self.hub, 11)
                if self.now >= until or self.hazard(m["pad"]) >= 5 or hp(u) < .4:
                    self.postponed[m["mine"]] = self.now+48
                    self.pad = None
                    del self.journey[uid]
                elif dist(u["at"], target) > 5:
                    self.move(u, target, "move", 1)
                    continue
                else:
                    self.pad = m
                    del self.journey[uid]
            self.ops.deploy(self.s, u, self.orders)
        if self.journey or self.moving_yard or self.pending["Refinery"] or self.now < self.visit_after:
            return
        if not self.pad or not self.bases:
            return
        p = self.pad["pad"]
        if any(dist(b["at"], p) < 30 for b in self.bases):
            self.mine_hint = p
            return
        if self.income and (self.cash < 1750 or self.reserve_power < 18 or self.rush_guard):
            return
        eligible = [b for b in self.bases if not b.get("queue") and not b.get("emp")
                    and not b.get("transform") and hp(b) > .53]
        yard = nearest(eligible, p)
        if not yard or self.hazard(p) >= 4 or self.now < 8:
            return
        self.order(yard, "use")
        self.packing.add(yard["id"])
        self.journey[yard["id"]] = (self.pad, self.now+70)
        self.visit_after = self.now+15
        self.bases.remove(yard)

    def _next_kit(self):
        n = self.n
        if self.surplus < 0:
            return "Plant"
        if not n("Refinery"):
            return "Refinery"
        if not n("Barracks") and any(self.ops.on_land(b["at"]) for b in self.bases):
            return "Barracks"
        if not n("Plant"):
            return "Plant"
        if self.enemy_fleet and not n("Airfield"):
            return "Airfield"
        if self.mine_hint and not self.pending["Refinery"] and self.income and not self.rush_guard:
            if self.style == 0 or n("Airfield") or n("Factory") or n("Shipyard"):
                return "Refinery"
        plans = (
            ("Factory", "Academy", "Airfield", "Lab"),
            ("Shipyard", "Academy", "Factory", "Airfield", "Lab"),
            ("Airfield", "Academy", "Factory", "Lab"),
            ("Airfield", "Factory", "Academy", "Lab"),
        )
        plan = plans[self.style]
        if self.aa_count >= 3 and not n("Factory"):
            return "Factory"
        if self.enemy_fleet and not n("Academy"):
            return "Academy"
        for k in plan:
            if n(k) or self.now < self.next_build.get(k, 0):
                continue
            if k == "Lab" and (self.tech < 2 or not self.rich and len(self.army) < 6):
                continue
            if k == "Shipyard":
                pts = sites(k, self.home, radius=38, limit=1)
                if not pts:
                    self.next_build[k] = self.now+35
                    continue
                self.dock = pts[0]
            if k in ("Factory", "Airfield") and not any(self.ops.on_land(b["at"]) for b in self.bases):
                if not sites(k, self.home, radius=42, limit=1):
                    self.next_build[k] = self.now+16
                    continue
            return k
        if self.rich and n("Factory") == 1 and self.cash >= 3450:
            return "Factory"
        if self.style == 2 and self.income > 1 and n("Airfield") == 1 and self.cash >= 2200:
            return "Airfield"
        if self.tech >= 3 and self.income >= 2 and not n("Orbital") and self.surplus < 40:
            return "Plant"
        if self.pad and not self.mine_hint and self.surplus < 18:
            return "Plant"

    def place(self, b):
        for kit in b.get("queue", ()):
            if kit["kind"] == "Shipyard" and kit["progress"] >= 1 and self.dock:
                where = sites("Shipyard", self.dock, limit=3, radius=28)
                if where:
                    self.order(b, "place", kind="Shipyard", at=where[0])
                    self.dock = None
                    return
        super().place(b)

    def economy(self):
        if self.packing:
            return
        self.restore()
        if self.cutoff:
            return
        self._recover()
        if self.cutoff:
            return
        for b in self.bases:
            self.place(b)
        for v in self.live:
            if v.get("can_sell") and not v.get("repair") and hp(v) < .63 and self.cash > 680:
                self.order(v, "repair")
        def lane(name):
            return next((b for b in self.bases if not b.get("emp") and not any(
                w.get("lane", "main") == name for w in b.get("queue", ()))), None)
        main, defensive = lane("main"), lane("defense")
        keep = 650 if self.rebuild else 0
        if main and not self.rebuild:
            k = self._next_kit()
            if k and self.surplus+self.ops.stats[k]["power"] < 0:
                k = "Plant"
            if k and self.now >= self.next_build.get(k, 0):
                cost = self.ops.stats[k]["cost"]
                if k == "Refinery" and self.cash >= cost:
                    pts = sites(k, self.mine_hint or main["at"], radius=43, limit=2)
                    if pts:
                        self.mine_hint = pts[0]
                    else:
                        if self.pad:
                            self.postponed[self.pad["mine"]] = self.now+27
                            self.pad = None
                        k = None
                if k and self.buy(main, k):
                    self.surplus += self.ops.stats[k]["power"]
                    if k == "Refinery":
                        self.planned = self.mine_hint
                        self.grow_after = self.now + (48, 64, 80, 71)[self.style]
                elif k and self.cash < cost and (self.income or self.supply or k == "Refinery"):
                    keep = max(keep, cost)
        if self.pad and self.journey and not self.rush_guard:
            keep = max(keep, 2500)
        if defensive and self.income and not self.rebuild:
            defense = None
            if self.sky and self.n("Sam") < min(2, self.income):
                defense = "Sam"
            elif self.hold and self.n("Turret") < min(self.income, 2):
                defense = "Turret"
            elif self.rush_guard and self.tech >= 2 and not self.n("Bastion"):
                defense = "Bastion"
            elif self.tech >= 3 and self.income >= 2 and not self.n("Orbital") and self.cash > 4700:
                defense = "Orbital"
            if defense and self.surplus+self.ops.stats[defense]["power"] >= 0:
                self.buy(defensive, defense, 0 if self.hold else keep)
        self._produce(keep)

    def _recover(self):
        if not self.underfunded or self.now-self.last_sale < 14 or self.pending["Hauler"]:
            return
        goods = [u for u in self.live if u.get("can_sell") and not u.get("queue")
                 and u["kind"] in ("Lab", "Academy", "Sam", "Turret", "Shipyard", "Depot", "Bastion", "Airfield")
                 and self.s["holdings"] > 1]
        if goods:
            goal = (650 if self.refs else 2500)-self.cash
            v = min(goods, key=lambda u: (u.get("sale_value", 0) < goal, abs(u.get("sale_value", 0)-goal)))
            self.order(v, "sell")
            self.last_sale = self.now
            self.cutoff = True

    def _produce(self, keep):
        n = self.n
        urgent = self.rush_guard or (len(self.army) < 3 and self.income and not self.rebuild)
        factories = ("Barracks", "Factory", "Airfield", "Shipyard")
        ready = [u for u in self.live if u["kind"] in factories and not u.get("queue") and not u.get("emp")]
        ready.sort(key=lambda u: (u["kind"] == "Barracks", u["kind"] != "Factory"))
        for u in ready:
            factory = u["kind"]
            floor = keep
            pick = []
            if factory == "Factory":
                if not self.any_yard and not n("MCV"):
                    if not self.buy(u, "MCV") and self.income:
                        keep = max(keep, 2850)
                    continue
                if (self.income >= 2 and self.any_yard+self.pending["MCV"] < 2 and self.cash >= 3250
                        and self.now > 125 and not urgent and self.buy(u, "MCV", keep)):
                    continue
                if self.sky and n("Flak") < 2:
                    pick.append("Flak")
                if not n("Scout") or self.style == 0 and n("Scout") < 2 and self.income >= 2:
                    pick.append("Scout")
                if self.tech >= 3 and self.guns and n("Bombard") < 2:
                    pick.append("Bombard")
                if self.tech >= 2 and self.guns and n("Gun") < min(3, 1+n("Tank")//2):
                    pick.append("Gun")
                if self.tech >= 3 and self.rich and n("Siege") < 3:
                    pick.append("Siege")
                pick.append("Tank")
                if not self.recruited["Tank"] and self.income and not self.rebuild:
                    floor = 0
            elif factory == "Shipyard":
                if not n("Cutter") or self.sky and n("Cutter") < 2:
                    pick.append("Cutter")
                if self.enemy_fleet and n("Frigate") < 3:
                    pick.append("Frigate")
                if self.tech >= 2 and n("Cruiser") < 3:
                    pick.append("Cruiser")
                if self.tech >= 3 and n("Carrier") < 2:
                    pick.append("Carrier")
                if not self.recruited["Cutter"] and self.income:
                    floor = 0
            elif factory == "Airfield":
                if self.enemy_fleet and self.tech >= 2 and n("Mariner") < 3:
                    pick.append("Mariner")
                if self.sky and n("Interceptor") < min(3, 1+self.seen["Gunship"]//2):
                    pick.append("Interceptor")
                if self.style == 3 and not n("Lift") and self.aa_count < 3 and self.recruited["Lift"] < 3:
                    pick.append("Lift")
                if self.style == 2 and self.tech >= 2 and not n("Sentinel") and not self.aa_count:
                    pick.append("Sentinel")
                if self.tech >= 3 and self.aa_count < 3 and n("Bomber") < 4:
                    pick.append("Bomber")
                if self.aa_count < 3 and n("Gunship") < (5 if self.style == 2 else 2):
                    pick.append("Gunship")
                if pick and self.income and not self.rebuild and (
                        self.enemy_fleet or not sum(self.recruited[k] for k in AIR+("Lift", "Gunship"))):
                    floor = 0
            else:
                if self.sky and n("Skyguard") < min(4, 1+self.seen["Gunship"]):
                    pick.append("Skyguard")
                cap = (6, 3, 3, 6)[self.style]
                if (not n("Engineer") and self.recruited["Engineer"] < cap and not self.rush_guard
                        and self.now > 27*self.recruited["Engineer"] and
                        (self.style == 3 and n("Lift") or self.supply < 2 or self.style == 0)):
                    pick.append("Engineer")
                    if self.recruited["Engineer"] == 0 or self.style == 3 and n("Lift"):
                        floor = 0
                if self.tech >= 3 and not n("Hero") and self.rich:
                    pick.append("Hero")
                if self.tech >= 2 and self.seen["Rifle"] >= 3 and n("Marksman") < 2:
                    pick.append("Marksman")
                if n("Rocket") < min(6, 2+self.hulls) or urgent:
                    pick.append("Rocket")
                if n("Rifle") < (5 if self.style == 3 else 3) or urgent:
                    pick.append("Rifle")
            if urgent and self.income and not self.rebuild and factory in ("Factory", "Barracks"):
                floor = 0
            for k in pick:
                if k not in self.s["trainable"] or k in AIR and u.get("occupied_slots", 0) >= 5:
                    continue
                if self.buy(u, k, floor):
                    break
                if factory != "Barracks" and self.cash < self.ops.stats[k]["cost"]+floor:
                    break

    def claim(self):
        if self.style == 3:
            self._airlift()
        live = self.live
        self.live = [u for u in live if u["id"] not in self.used and u.get("order") != "board"]
        FieldCommand.claim(self)
        self.live = live

    def _airlift(self):
        lift = next((u for u in self.live if u["kind"] == "Lift" and not u.get("emp")), None)
        if not lift or self.now < self.next_load or lift.get("order") == "unload":
            return
        loading = [u for u in self.live if u.get("order") == "board" and u.get("target") == lift["id"]]
        if loading:
            self.used.update(u["id"] for u in loading)
            return
        bases = [(k, p) for k, p, t, water in self.ops.sites.values()
                 if not water and k in PRIZES and self.now-t < 85]
        if lift.get("passengers"):
            if not bases and self.now < self.lift_wait+22:
                return
            objective = min(bases, key=lambda x: self.hazard(x[1], True)*10+
                            self.hazard(x[1])*3+PRIZES.index(x[0]), default=(None, self.enemy))[1]
            points = [p for p in self.arc(objective, 9.5) if self.ops.on_land(p)]
            if not points:
                return
            def cost(p):
                return 15*self.hazard(p, True)+6*self.hazard(p)+dist(lift["at"], p)*.25
            goal = min(points, key=cost)
            if self.hazard(goal, True) >= 4 and self.now-self.lift_wait < 45:
                return
            self.order(lift, "use", at=goal)
            self.next_load = self.now+9
            return
        squad = [u for u in self.live if u["kind"] in ("Engineer", "Rifle", "Rocket", "Sapper")
                 and u.get("order") not in BUSY+("engineer",) and not u.get("emp") and not u.get("rooted")
                 and dist(u["at"], self.hub) < 35 and self.ops.on_land(u["at"])]
        if not squad or self.rush_guard:
            return
        squad.sort(key=lambda u: (u["kind"] != "Engineer", gap(u, lift)))
        if squad[0]["kind"] != "Engineer" and len(squad) < 4:
            return
        team = [u["id"] for u in squad[:5] if self.ops.island(u["at"]) == self.ops.island(squad[0]["at"])]
        self.grouped["board", lift["id"]].extend(team)
        self.used.update(team)
        self.lift_wait = self.now

    def _probe(self, u, index):
        danger = nearest((v for v in self.dangerous if v["kind"] in HARD+
                          ("Tank", "Rocket", "Gunship", "MCV", "Siege", "House")), u["at"])
        if danger and gap(u, danger) < 11:
            self.move(u, heading(u["at"], danger["at"], -13), "move")
            return
        prey = nearest((e for e in self.s["enemy"] if e["kind"] in ("Engineer", "Hauler", "Mortar", "Marksman")
                        and gap(u, e) < 12), u["at"])
        if prey and hp(u) > .36 and self.hazard(prey["at"]) <= 2:
            self.fight(u, prey)
            return
        prior = self.legs.get(u["id"])
        if prior and (dist(u["at"], prior[0]) < 10 or self.now > prior[1]):
            self.surveyed[tuple(prior[0])] = self.now
            prior = None
        if not prior:
            probes = [self.enemy] + [m["pad"] for m in self.mines]
            probes += [a["at"] for a in self.ops.book["facilities"] if a["service"] == "supply"]
            probes += [p for _, p, t, _ in self.ops.sites.values() if 16 < self.now-t < 85]
            busy = [v[0] for i, v in self.legs.items() if i != u["id"] and v[1] > self.now]
            def cost(p):
                stale = max(0, 76-(self.now-self.surveyed.get(tuple(p), -500)))
                weight = 1.2 if index == 0 else .42
                return (weight*dist(p, self.enemy) + .41*dist(p, u["at"]) + 2*stale +
                        95*any(dist(v, p) < 12 for v in busy) + 9*self.hazard(p) +
                        120*(dist(p, self.s["home"]) < 23) + self.turn*.07*p[1])
            goal = min(probes, key=cost)
            prior = (goal, self.now+12+dist(u["at"], goal)/4)
            self.legs[u["id"]] = prior
        if not self.gale and not u.get("cooldown") and dist(u["at"], prior[0]) < 30:
            self.order(u, "use", at=prior[0])
        self.move(u, prior[0], "move")

    def _objective(self):
        records = [(k, p, t) for k, p, t, _ in self.ops.sites.values()
                   if self.now-t < (9 if k == "MCV" else 105)]
        if self.aim_at and self.now < self.objective_until and any(
                dist(p, self.aim_at) < 5 for _, p, _ in records):
            return self.aim_at
        first = (("Refinery", "MCV", "Factory"), ("Shipyard", "Refinery", "Airfield"),
                 ("Airfield", "Factory", "Orbital"), ("Barracks", "Factory", "Lab"))[self.style]
        def cost(record):
            k, p, t = record
            return (.13*dist(self.hub, p) + .14*(self.now-t) - 19*(k in first) +
                    3*self.hazard(p, self.style == 2) - 14*(k == "Orbital"))
        if records:
            self.aim_at = min(records, key=cost)[1]
            self.objective_until = self.now+12
        else:
            self.aim_at = self.enemy
            self.objective_until = -1
        return self.aim_at

    def _navy(self, fleet, aim):
        ports = [m["pad"] for m in self.mines if m["sea"]]
        coastal = [p for radius in (14, 21, 29, 39) for p in self.arc(aim, radius)
                   if not self.ops.on_land(p)]
        for u in fleet:
            k, p = u["kind"], u["at"]
            target = nearest((v for v in self.s["enemy"]
                              if can_damage(self.ops.stats[k], v, self.ops.enemies)
                              and (v.get("sea") or gap(u, v) < u.get("range", 10)+3)), p)
            if target:
                self.attack(u, target)
                continue
            goals = ports if k in ("Cutter", "Frigate") and ports else coastal or ports
            if not goals:
                continue
            for pt in ports:
                if dist(pt, p) < 8:
                    self.surveyed[tuple(pt)] = self.now
            goal = min(goals, key=lambda pt: (dist(pt, aim)+.27*dist(p, pt)+
                       145*(self.now-self.surveyed.get(tuple(pt), -500) < 39)))
            if dist(p, goal) > 4 and (u.get("order") != "advance" or dist(u.get("dest", p), goal) > 4):
                self.orders.append(dict(cmd="advance", at=list(goal), units=[u["id"]]))

    def _air(self, wing, aim):
        for u in wing:
            k = u["kind"]
            if u.get("flight", "ready") != "ready" or not u.get("rounds", 1):
                continue
            if k == "Sentinel":
                if not u.get("cooldown"):
                    self.order(u, "use", at=aim)
                continue
            choices = [v for v in self.s["enemy"] if
                       can_damage(self.ops.stats[k], v, self.ops.enemies)]
            if k == "Bomber":
                choices = [v for v in choices if v["kind"] in PRIZES+HARD+HEAVY+("Orbital",)]
            if k == "Mariner":
                choices = [v for v in choices if v.get("sea") or v["kind"] in SHIPS]
            if choices:
                def risk(v):
                    return gap(u, v)+.5*dist(v["at"], aim)+11*self.hazard(v["at"], True)-17*(
                        v["kind"] in ("Cruiser", "Airfield", "Orbital", "Bomber"))
                target = min(choices, key=risk)
                if k != "Bomber" or self.hazard(target["at"], True) < 5:
                    self.attack(u, target)
                    continue
            post = self.hub
            if k == "Mariner":
                post = self.raider or next((m["pad"] for m in self.mines if m["sea"]), self.hub)
            if dist(post, u["at"]) > 16:
                self.move(u, post, "move")

    def _escort(self, team):
        if self.rush_guard:
            return
        parties = [(u, self.eng_jobs[u["id"]][0]) for u in self.live
                   if u["kind"] == "Engineer" and u["id"] in self.eng_jobs and u["id"] not in self.used]
        parties += [(u, self.journey[u["id"]][0]["pad"]) for u in self.live
                    if u["kind"] == "MCV" and u["id"] in self.journey]
        for leader, point in parties:
            if leader["kind"] == "Engineer" and self.style != 0:
                continue
            available = [u for u in team if u["id"] not in self.used and u["kind"] in
                         ("Rocket", "Tank", "Rifle", "Skyguard", "Gunship") and self.ops.accessible(u, point)]
            u = nearest(available, leader["at"])
            if u and gap(u, leader) < 38 and not u.get("engaged"):
                self.move(u, heading(leader["at"], point, min(7., dist(leader["at"], point))), "advance")
                self.used.add(u["id"])

    def combat(self):
        aim = self._objective()
        ready = [u for u in self.live if not u.get("emp") and not u.get("rooted")
                 and u.get("order") not in BUSY and u["id"] not in self.used]
        ships = [u for u in ready if u["kind"] in SHIPS]
        planes = [u for u in ready if u["kind"] in AIR]
        if ships:
            self._navy(ships, aim)
        if planes:
            self._air(planes, aim)
        ids = {u["id"] for u in ready}
        team = [u for u in self.army if u["id"] in ids]
        scouts = [u for u in team if u["kind"] == "Scout"]
        for index, u in enumerate(scouts[:2]):
            if not self.rush_guard or gap(u, self.home_ref or u) > 39:
                self._probe(u, index)
                self.used.add(u["id"])
        self._escort(team)
        self.garrison(team)
        force = [u for u in team if u["id"] not in self.used]
        guards = set()
        if self.hold:
            team_cost = lambda u: dist(u["at"], self.protect) + 22*(
                self.sky and u["kind"] not in ("Flak", "Skyguard"))
            size = min(len(force), max(2, 2*len(self.hotspots)+1))
            guards = {u["id"] for u in sorted(force, key=team_cost)[:size]}
        active = [u for u in force if u["id"] not in guards]
        mass = len(active)
        rally = self.ops.bounds(heading(self.hub, aim, min(23., .28*dist(self.hub, aim))))
        ready_count = sum(dist(u["at"], rally) < 26 for u in active)
        quota = (5, 6, 5, 4)[self.style] + 2*bool(self.guns) + (self.now > 185)
        if self.now >= self.wave_until and (self.down or (
                self.now > (36, 54, 45, 20)[self.style]+self.delay and
                (ready_count >= quota or mass >= quota+3 or self.now > 280 and mass >= 4))):
            self.wave_until = self.now + 42 + dist(self.hub, aim)/4
        self.push = self.now < self.wave_until or self.down
        dx, dz = direction(self.hub, aim)
        offset = self.width*self.turn
        back = self.ops.bounds([aim[0]-dz*offset+5*dx, aim[1]+dx*offset+5*dz])
        for u in force:
            uid, kind = u["id"], u["kind"]
            evade = self.ops.sidestep(self.s, u)
            if evade:
                self.move(u, evade, "move")
                continue
            choice = self.pick(u)
            if choice and (uid not in guards or gap(u, choice) <= u.get("range", 0)+2 or
                           dist(self.protect, choice["at"]) < 17):
                if kind == "Rifle" and not self.gale:
                    self.attack(u, choice)
                else:
                    self.fight(u, choice)
                continue
            if uid in guards:
                goal = heading(self.protect, self.danger, 5)
            elif not self.push or self.income and mass < 3 and dist(self.hub, u["at"]) < 26:
                goal = rally
            elif self.style == 3 and kind in ("Tank", "Gunship", "Flak") and dist(aim, u["at"]) > 28:
                goal = back
            elif self.style == 2 and kind == "Gunship" and self.hazard(aim, True) >= 3:
                goal = back
            else:
                goal = aim
            if not self.ops.accessible(u, goal) or self.sweep and goal == aim:
                goal = self.ops.search(self.s, u)
            if goal and dist(u["at"], goal) > 3 and not u.get("engaged"):
                self.move(u, goal)
