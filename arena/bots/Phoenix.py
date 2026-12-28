"""归潮 · Tideforge 0.11.7.

只读取本席观测和公开地图。主时钟负责经济、推进与整队，两次计划间可在下一次
观测时躲避履带或响应矿线警报。一次调用只能使用目前可见的目标编号。
本文件可直接作为 league.py 的 --bot Phoenix 使用。依赖同目录的破阵基础动作、
operations 地形记忆、决战的 blitz 指挥和 SDK。无需训练文件。
"""

from collections import Counter
from math import dist
from itertools import combinations

from botkit import sites
from Breaker import Bot as Legacy, COMBAT
from operations import direction, can_damage

# 选用本方阵营和地图尺度，不依赖对手名称或席位。
COMMON = {
    "armor": 0,
    "arrest": 1,
    "bend": 0,
    "brace": 0,
    "plan_ticks": 10,
    "contest": 0,
    "counter": 1,
    "cover_for": 16,
    "eco": 105,
    "capture_income": 1,
    "engineer": 3,
    "escort": 0,
    "escort_range": 28,
    "escort_time": 26,
    "escort_yard": 0,
    "evade": 2,
    "fan": 4,
    "finish": 1,
    "flank": 0,
    "flip": 0,
    "grid": 1,
    "guard": 6,
    "cover_seconds": 75,
    "jump": 0,
    "levy": 2,
    "liquidation": 2,
    "sentries": 1,
    "lookout": 2,
    "lure": 1,
    "march": 27,
    "memory": 24,
    "mixed": 2,
    "mobility": 1,
    "offset": 0,
    "opening": 1,
    "patience": 1,
    "policy": 0,
    "post": 1,
    "pressure": 1,
    "pull": 0,
    "quarters": 2,
    "response_mode": 2,
    "raid": 1,
    "hauler_defence": 2,
    "rearguard": 0,
    "recycle": 1,
    "rescue": 2,
    "reserve": 300,
    "respect": 1,
    "rewatch": 1,
    "sacrifice": 0,
    "salvo": 0,
    "spears": 5,
    "staging_distance": 9,
    "stay": 1,
    "surge": 2,
    "tower": 2,
    "tunnel": 0,
    "wallpos": 15,
    "walltime": 22,
    "works": 1,
}
COAST = {
    "escort_range": 52,
    "escort_time": 20,
    "escort_yard": 2,
    "cover_seconds": 0,
    "march": 17,
    "rearguard": 4,
    "staging_distance": 12,
    "wallpos": 17,
    "walltime": 16,
    "works": 0,
}
LARGE = {}


def gap(u, v):
    return dist(u["at"], v["at"])


def hp(u):
    return u["hp"] / u["max_hp"]


def nearest(items, p):
    return min(items, key=lambda v: dist(p, v["at"]), default=None)


def between(a, b, f):
    return [x + (y - x) * f for x, y in zip(a, b)]


def heading(a, b, d):
    return [x + v * d for x, v in zip(a, direction(a, b))]


class FieldCommand(Legacy):
    """负责整队、协防、驻军、工程师和经济分配。"""

    def __init__(self, **override):
        super().__init__()
        self.override = override
        self.cfg = None
        self.trace = []
        self.memory = {}
        self.past = {}
        self.unseen = {}
        self.scout_next = {}
        self.last_hot = -1000
        self.last_recycle = -1000
        self.last_raid = -1000
        self.last_expand = -1000
        self.journey = {}
        self.dry_since = None
        self.eng_jobs = {}
        self.avoid = {}
        self.release = {}
        self.garrison_time = {}

    def act(self, s):
        if self.cfg is None:
            self.cfg = (
                COMMON
                | (LARGE if s["map"] == "strait" else COAST if s["faction"] == "seawall" else {})
                | self.override
            )
        if s.get("blitz"):
            return super().act(s)
        self.used = set()
        orders = super().act(s)
        self.past = {u["id"]: u["hp"] for u in self.own}
        return orders

    def note(self, event, *values):
        if len(self.trace) < 160:
            self.trace.append([self.now, event, *values])

    def military(self, e):
        return self.ops.enemies.get(e["kind"], {}).get("military", False) or e["kind"] in ("MCV", "Hauler")

    def read_front(self):
        now = self.now
        c = self.cfg
        self.refs = self.primary_income
        self.bases = [u for u in self.live if u["kind"] == "Base"]
        self.mines = self.s["mines"]
        self.income = sum(bool(u.get("worker")) for u in self.refs)
        self.wealth = self.s["economy"]
        self.supply = sum(u.get("service") == "supply" for u in self.live)
        if self.income or not self.refs or self.pending["Hauler"]:
            self.dry_since = None
        elif self.dry_since is None:
            self.dry_since = now
        self.damage = {u["id"]: self.past.get(u["id"], u["hp"]) - u["hp"] for u in self.live}
        self.s["home"]
        self.hub = self.refs[0]["at"] if self.refs else self.home
        self.core = [
            u
            for u in self.live
            if u["kind"] in ("Base", "MCV", "Barracks", "Factory", "Airfield", "Refinery", "Hauler", "Plant")
            and not u.get("anchored")
        ]
        self.contacts = [v for v in self.s["enemy"] if self.military(v)]
        for v in self.contacts:
            self.memory[v["id"]] = (v["kind"], v["at"], now)
        self.memory = {i: q for i, q in self.memory.items() if now - q[2] <= max(50, c["memory"])}
        self.hotspots = []
        for e in self.contacts:
            if e["kind"] == "Hauler" and e.get("anchored"):
                continue
            a = nearest(self.core, e["at"])
            if not a:
                continue
            d = gap(a, e)
            if (
                d < 32
                or d < 58
                and self.big
                and e["kind"] in ("Gunship", "Bomber", "Engineer", "Rocket", "Tank", "MCV")
            ):
                self.hotspots.append((e, a, d))
        self.hotspots.sort(
            key=lambda z: (
                z[2]
                - (8 if z[0]["kind"] == "Engineer" else 0)
                - (5 if z[1]["kind"] in ("Hauler", "Refinery") else 0)
            )
        )
        if self.hotspots:
            self.last_hot = now
            self.danger = self.hotspots[0][0]["at"]
            self.protect = self.hotspots[0][1]["at"]
        elif not hasattr(self, "protect"):
            self.protect = self.hub
        self.crisis = bool(self.hotspots and self.hotspots[0][2] < 20)
        self.hold = now - self.last_hot < c["memory"]
        self.scare = self.crisis and (
            len(self.hotspots) >= 3
            or any(e["kind"] in ("Engineer", "MCV", "Tank") for e, _, _ in self.hotspots)
        )
        self.seen = Counter(k for k, p, t in self.memory.values() if now - t < 30)
        self.rebuild = not self.income and bool(self.refs) and not self.pending["Hauler"]
        self.crossing = [
            p
            for k, p, t in self.memory.values()
            if now - t < c["memory"]
            and dist(p, self.hub) < (92 if self.big else 27)
            and k in ("Tank", "MCV", "Rocket", "Rifle", "Engineer", "Gunship")
        ]
        self.anchor_mine = min(self.mines, key=lambda m: dist(m["pad"], self.enemy))
        self.any_yard = self.count["Base"] + self.count["MCV"]
        self.dangerous = [
            e
            for e in self.s["enemy"]
            if self.military(e) or e["kind"] in ("Turret", "Bastion", "Citadel", "House")
        ]
        self.oldest_sight = max([t for k, p, t in self.memory.values()] + [-100])
        for m in self.mines:
            if any(dist(m["pad"], u["at"]) <= 11 for u in self.live):
                self.unseen[m["mine"]] = now
        self.cutoff = False
        self.sold = set()
        self.packing = set()
        self.using = set()

    def deploy(self):
        self.read_front()
        c = self.cfg
        # Retreating or redeploying keeps the same MCV identity, with no speculative income.
        for u in self.bases:
            uid = u["id"]
            hurt = self.damage[uid] > 0
            isolated = not any(dist(v["at"], u["at"]) < 19 for v in self.army)
            if (
                c["mobility"]
                and self.now - self.last_expand >= 40
                and not u["queue"]
                and self.count["Plant"]
                and self.refs
            ):
                dest = None
                if hurt and hp(u) < 0.54 and isolated and self.scare:
                    cover = max(self.refs, key=lambda b: min((gap(e, b) for e in self.contacts), default=0))
                    dest = heading(cover["at"], self.s["home"], 11)
                    if dist(dest, u["at"]) < 14:
                        dest = heading(u["at"], self.danger, -35)
                elif (
                    self.big
                    and not self.hold
                    and self.income
                    and len(self.refs) < 4
                    and self.now >= c["eco"]
                    and self.wealth["cash"] >= 1250
                    and (self.wealth["power"] - self.wealth["used"] >= 18 or len(self.bases) > 1)
                    and (c["mobility"] > 1 or len(self.bases) > 1)
                    and not self.pending["Refinery"]
                ):
                    free = [
                        m
                        for m in self.mines
                        if m["mine"] not in {r["mine"] for r in self.refs}
                        and all(
                            dist(m["pad"], p) > 27 for k, p, t in self.memory.values() if self.now - t < 30
                        )
                        and dist(m["pad"], self.enemy) > dist(m["pad"], u["at"]) * 0.75
                        and not any(dist(m["pad"], p) < 7 for k, p, *_ in self.ops.sites.values())
                    ]
                    if free:
                        m = min(free, key=lambda m: dist(m["pad"], u["at"]) + m["sea"] * 7)
                        if dist(u["at"], m["pad"]) > 22:
                            dest = heading(m["pad"], u["at"], 11)
                            self.extension = (m["mine"], self.now)
                if dest is not None:
                    self.order(u, "use")
                    self.packing.add(uid)
                    self.journey[uid] = (self.ops.bounds(dest), self.now + 50)
                    self.last_expand = self.now
                    self.note("pack", uid, dest)
                    break
        ready = self.live
        for u in ready:
            if u["kind"] != "MCV":
                continue
            uid = u["id"]
            if uid in self.journey:
                dest, limit = self.journey[uid]
                if self.now < limit and dist(dest, u["at"]) > 5:
                    self.move(u, dest, "move", 1)
                    self.using.add(uid)
                    continue
                del self.journey[uid]
        self.live = [u for u in ready if u["id"] not in self.using]
        super().deploy()
        self.live = ready
        self.bases = [b for b in self.bases if b["id"] not in self.packing]

    def sellable(self, u):
        k = u["kind"]
        if (
            not u.get("can_sell")
            or u.get("sale_value", 0) <= 0
            or u.get("queue")
            or k in ("Base", "MCV", "Orbital", "Pulse", "Wall")
            or u.get("occupied_slots")
            or self.s["holdings"] <= 1
            or u.get("worker")
            or self.s.get("blitz")
        ):
            return False
        if k == "Refinery" and self.count[k] <= 1:
            return False
        if k == "Factory" and not self.any_yard:
            return False
        if (
            k == "Barracks"
            and self.count[k] == 1
            and (not self.any_yard or len(self.army) < 3 and self.supply)
        ):
            return False
        if k in ("Academy", "Lab") and any(
            self.pending[q] and self.ops.stats[q]["tier"] >= 2 for q in self.pending
        ):
            return False
        if k == "Plant" and self.wealth["power"] - self.wealth["used"] < self.ops.stats[k]["power"]:
            return False
        return True

    def recycle(self):
        mode = self.cfg["recycle"]
        if not mode or self.now - self.last_recycle < 2 or self.packing:
            return
        items = [u for u in self.live if self.sellable(u)]
        if not items:
            return
        target = None
        why = ""
        # Do not treat a refund as spendable until the next observation.
        if (
            self.rebuild
            and self.cash < 650
            and not self.supply
            and not any(u["kind"] == "Hauler" for u in self.live)
        ):
            choices = []
            for u in items:
                k = u["kind"]
                if k in ("Turret", "Bastion", "Sam") and self.crisis and hp(u) > 0.36:
                    continue
                if k == "Barracks" and self.count[k] == 1 and self.cash >= 490:
                    continue
                choices.append(u)

            def penalty(u):
                k = u["kind"]
                return (
                    self.ops.stats[k]["cost"]
                    * (1 if self.count[k] > 1 else 1.5)
                    * (3 if k == "Barracks" else 1)
                )

            if self.s["holdings"] >= 2:
                plans = [
                    p
                    for n in range(1, min(3, self.s["holdings"] - 1, len(choices)) + 1)
                    for p in combinations(choices, n)
                    if self.cash + sum(u["sale_value"] for u in p) >= 650
                    and self.wealth["power"] - self.wealth["used"]
                    >= sum(self.ops.stats[u["kind"]]["power"] for u in p)
                ]
                if plans:
                    target = min(min(plans, key=lambda p: sum(penalty(u) for u in p)), key=penalty)
                    why = "worker"
        if not target and self.crisis:
            for u in items:
                cap = any(
                    e["kind"] == "Engineer" and gap(u, e) < 4.6 and self.damage[u["id"]] <= 0
                    for e in self.contacts
                )
                imminent = self.damage[u["id"]] > 0 and (
                    hp(u) < (0.15 if mode == 1 else 0.32) or u["hp"] < 1.3 * self.damage[u["id"]]
                )
                if (
                    cap
                    and not any(gap(u, v) < 8 for v in self.army)
                    and u["kind"] not in ("Turret", "Sam", "Bastion")
                ):
                    target = u
                    why = "capture"
                    break
                if (
                    imminent
                    and hp(u) < 0.5
                    and (u["kind"] not in ("Turret", "Bastion", "Sam") or u["hp"] <= self.damage[u["id"]])
                ):
                    target = u
                    why = "evacuate"
                    break
        if target:
            self.order(target, "sell")
            self.sold.add(target["id"])
            self.last_recycle = self.now
            self.note("sell", target["kind"], target["id"], why, target["sale_value"])
            self.cutoff = True

    def place(self, b):
        # Protect the loading lane, not an arbitrary radius around spawn.
        for index, q in enumerate(b["queue"]):
            if q["progress"] < 1:
                continue
            k = q["kind"]
            pt = b["at"]
            if k == "Refinery":
                pt = self.mine_hint or pt
            elif k in ("Turret", "Bastion", "Sam", "Citadel"):
                if self.hit_line:
                    x = self.hit_line
                elif self.refs:
                    x = min(self.refs, key=lambda r: sum(gap(r, b) < 17 for b in self.live if b["kind"] == k))
                else:
                    x = b
                m = self.mines[x["mine"]] if x["kind"] == "Refinery" else None
                pt = heading(m["unload"] if m else x["at"], self.enemy, 6 if self.cfg["tower"] == 1 else 9)
            elif k == "Barracks":
                if self.big:
                    near = min(self.ops.book["towns"], key=lambda p: dist(p, b["at"]))
                    pt = heading(near, b["at"], 10) if dist(near, b["at"]) <= 35 else b["at"]
                else:
                    pt = heading(self.hub, self.enemy, 9 + self.cfg["staging_distance"] * 0.4)
            else:
                offsets = dict(
                    Plant=(-10, 7),
                    Factory=(-4, -13),
                    Airfield=(-9, -5),
                    Lab=(-15, -9),
                    Academy=(-13, 0),
                    Orbital=(-12, 13),
                )
                pt = self.where(*offsets.get(k, (-8, 8)), home=pt)
            key = (b["id"], k)
            previous, last = self.placement.get(key, (None, -100))
            if previous and self.now - last < 2.5:
                continue
            options = sites(k, self.ops.bounds(pt), radius=64 if k == "Refinery" else 35, limit=12)
            if k != "Refinery":
                # The terrain book gives static footprints even before the building is seen.
                forbidden = self.ops.book["towns"] + [r["at"] for r in self.ops.book["facilities"]]
                options = [p for p in options if all(dist(p, a) > 10 for a in forbidden)] or options
                if previous and self.now - last < 12:
                    alternatives = sites(k, heading(b["at"], previous, -9), radius=32, limit=12)
                    options = [p for p in alternatives if all(dist(p, a) > 10 for a in forbidden)] or options
            if previous and self.now - last < 12 and k != "Refinery":
                options = [p for p in options if dist(previous, p) > 3] or options
            if options:
                self.order(b, "place", kind=k, at=options[0])
                self.placement[key] = options[0], self.now
                self.fallback.pop(k, None)
            else:
                self.fallback.setdefault(k, self.now)
                if self.now - self.fallback[k] > 9:
                    self.order(b, "cancel", index=index)
                    self.next_build[k] = self.now + 20
                    self.fallback.pop(k, None)
                    break

    def restore(self):
        # Idle prospectors take a shift before we order a replacement truck.
        gaps = [u for u in self.refs if not u.get("worker")]
        if not gaps or self.pending["Hauler"]:
            return False
        u = min(gaps, key=lambda b: sum(gap(v, b) < 15 for v in self.contacts))
        spare = nearest([x for x in self.live if x["kind"] == "Hauler" and x.get("order") != "mine"], u["at"])
        if spare:
            if spare.get("anchored"):
                self.order(spare, "use")
            else:
                self.orders.append(dict(cmd="mine", units=[spare["id"]], mine=u["mine"]))
            self.extension = None
            return True
        if self.buy(u, "Hauler"):
            self.note("truck", u["id"])
            return True
        if self.rebuild and self.cash < 650 and not self.supply:
            # Avoid selling usable buildings when an unfinished order suffices.
            candidates = [
                (self.ops.stats[q["kind"]]["cost"], i, v)
                for v in self.live
                for i, q in enumerate(v.get("queue", ()))
                if q["kind"] not in ("Plant", "Refinery", "MCV", "Engineer", "Hauler")
                and (
                    q["progress"] < 0.65 or q["kind"] in ("Lab", "Academy", "Factory", "Orbital", "Airfield")
                )
            ]
            if candidates:
                price, i, v = min(
                    candidates, key=lambda p: (p[0] + self.cash < 650, abs(650 - self.cash - p[0]))
                )
                self.order(v, "cancel", index=i)
                self.note("refund", v["kind"], price)
                self.cutoff = True
                return True
        return False

    def economy(self):
        c = self.cfg
        now = self.now
        self.hit_line = next((r for r in self.refs if any(gap(v, r) < 19 for v in self.contacts)), None)
        self.mine_hint = self.mines[self.extension[0]]["pad"] if self.extension else None
        if self.packing:
            return
        armed = self.restore()
        if self.cutoff:
            return
        self.recycle()
        if self.cutoff:
            return
        for b in self.bases:
            self.place(b)
        n = lambda k: self.count[k] + self.pending[k]
        for u in self.live:
            if not u.get("can_sell"):
                continue
            repairing = u.get("repair", False)
            if repairing and (self.rebuild or (self.cash < 220 and not self.scare)):
                self.order(u, "repair")
            elif (
                not repairing
                and hp(u) < 0.75
                and self.cash >= (180 if self.crisis else 850)
                and not self.rebuild
            ):
                self.order(u, "repair")
        free = (
            self.wealth["power"]
            - self.wealth["used"]
            + sum(self.ops.stats[k]["power"] * v for k, v in self.pending.items())
        )
        main = next((b for b in self.bases if not any(q["lane"] == "main" for q in b["queue"])), None)
        defense = next((b for b in self.bases if not any(q["lane"] == "defense" for q in b["queue"])), None)
        barracks = [u for u in self.live if u["kind"] == "Barracks" and len(u["queue"]) < 1]
        factories = [u for u in self.live if u["kind"] == "Factory" and not u["queue"]]
        strips = [u for u in self.live if u["kind"] == "Airfield" and not u["queue"]]
        reserve = 0
        resources = bool(self.income or self.supply or self.pending["Hauler"] or self.pending["Refinery"])
        can_wait = resources or self.count["Engineer"] > 0
        if self.rebuild and not armed and (resources or self.cash >= 650):
            reserve = 650
        if not self.any_yard and factories and not n("MCV"):
            if self.buy(factories[0], "MCV"):
                factories.pop(0)
            elif resources and (not self.crisis or len(self.army) > 3):
                reserve = 2850
        if (
            not resources
            and self.cash < 2500
            and not self.count["Engineer"]
            and not self.pending["Engineer"]
            and barracks
            and self.cash >= 490
        ):
            if self.buy(barracks[0], "Engineer"):
                barracks.pop(0)
        if (
            self.income
            and not armed
            and not self.hold
            and now >= c["eco"]
            and not self.pending["Refinery"]
            and len(self.refs) < 5
        ):
            if self.big:
                if self.extension and self.extension[0] in {u["mine"] for u in self.refs}:
                    self.extension = None
                if not self.journey and (
                    not self.extension
                    or not self.bases
                    or dist(self.mine_hint or self.hub, self.bases[0]["at"]) > 30
                ):
                    reserve = max(reserve, super().expand())
                if self.extension:
                    pt = self.mines[self.extension[0]]["pad"]
                    self.mine_hint = pt if sites("Refinery", pt, limit=1, radius=2) else None
            elif (
                main
                and len(self.refs) < (2 if now < 210 else 3)
                and now >= self.next_build.get("Refinery", 0)
            ):
                opts = sites("Refinery", self.home, radius=50, limit=1)
                self.mine_hint = opts[0] if opts else None
        # Do not reserve the price of a building at a site that cannot be used.
        if not self.refs:
            self.mine_hint = None
        if self.hold and not self.pending["Refinery"]:
            self.mine_hint = None
        if defense and self.refs and not self.rebuild:
            d = None
            if self.sky and n("Sam") < min(2, len(self.refs)) and free >= 7:
                d = "Sam"
            elif free >= 6 and not n("Turret") and (self.crisis or c["tower"] and n("Barracks")):
                d = "Turret"
            elif self.scare and n("Turret") < 2 and free >= 6 and self.cash > 850:
                d = "Turret"
            elif self.hold and self.s["technology"] >= 2 and free >= 18 and not n("Bastion"):
                d = "Bastion"
            if d and self.now >= self.next_build.get(d, 0) and self.buy(defense, d):
                free += self.ops.stats[d]["power"]
        tech = self.s["technology"]
        if main and not self.rebuild:
            k = None
            if free < 0:
                k = "Plant"
            elif c["opening"] == 2 and not n("Barracks"):
                k = "Barracks"
            elif not n("Refinery"):
                k = "Refinery"
            elif not n("Barracks") and self.ops.on_land(main["at"]):
                k = "Barracks"
            elif not n("Plant") and (
                self.now >= (36 if self.crisis or c["tower"] else 73) or free < 0 or self.sky
            ):
                k = "Plant"
            elif n("Plant") and free < 7:
                k = "Plant"
            elif self.mine_hint and free >= 8 and not self.hold and not self.pending["Refinery"]:
                k = "Refinery"
            elif (self.expedition or now > 135 or self.coast_alert) and not n("Airfield"):
                k = "Airfield"
            elif now > 169 and not n("Factory"):
                k = "Factory"
            elif now > 235 and not n("Academy") and (len(self.army) >= 6 or self.cash >= 3100):
                k = "Academy"
            elif now > 330 and tech >= 2 and not n("Lab") and len(self.army) >= 6:
                k = "Lab"
            elif free < 18 and now > 300 and tech >= 2 and n("Plant") < 5:
                k = "Plant"
            if k and self.now >= self.next_build.get(k, 0):
                if k == "Refinery" and self.cash >= 2500:
                    opt = sites(k, self.mine_hint or self.home, radius=64, limit=1)
                    if not opt:
                        k = None
                    else:
                        self.mine_hint = opt[0]
                if (
                    k
                    and not self.buy(main, k)
                    and self.cash < self.ops.stats[k]["cost"]
                    and can_wait
                    and not self.crisis
                ):
                    reserve = max(reserve, self.ops.stats[k]["cost"])
        if (
            tech == 3
            and defense
            and free >= 40
            and self.cash > 4500
            and not n("Orbital")
            and not any(a["cmd"] == "train" and a.get("actor") == defense["id"] for a in self.orders)
        ):
            self.buy(defense, "Orbital")
        if self.sky and barracks and n("Skyguard") < min(6, 2 + self.seen["Gunship"]):
            if self.buy(barracks[0], "Skyguard"):
                barracks.pop(0)
        # Do not let a second mine or a technology reservation starve a wiped-out army.
        if (
            c["rearguard"]
            and self.income
            and not self.rebuild
            and now >= 65
            and self.any_yard
            and not self.expedition
        ):
            survivors = len(self.army) + sum(
                self.pending[k] for k in ("Rocket", "Rifle", "Skyguard", "Tank", "Flak", "Gunship")
            )
            if barracks and survivors < c["rearguard"] and (reserve or not self.hold):
                kind = "Rocket" if n("Rocket") < 2 or self.sky or n("Rocket") <= n("Rifle") else "Rifle"
                if self.buy(barracks[0], kind):
                    barracks.pop(0)
        if not self.rebuild and strips and (self.expedition or self.coast_alert or not self.entrenched):
            if n("Gunship") < (16 if self.expedition else 7):
                if not self.buy(strips[0], "Gunship", reserve) and not self.hold and self.expedition:
                    reserve = max(reserve, 1050)
        if (
            self.cash > 3700
            and len(self.army) > 8
            and self.income >= 2
            and factories
            and n("MCV") + n("Base") < 2
            and self.now > 250
        ):
            if self.buy(factories[0], "MCV"):
                factories.pop(0)
        for u in factories:
            if self.pending["MCV"]:
                break
            task = (
                "Flak"
                if self.sky and n("Flak") < 3
                else "Scout"
                if n("Scout") < 1
                else "Bombard"
                if tech >= 3 and n("Bombard") < 3
                else "Gun"
                if tech >= 2 and n("Gun") < 3
                else "Tank"
            )
            if task != "Tank" or n("Tank") < 7:
                self.buy(u, task, reserve)
        for b in barracks:
            workers = c["engineer"] if now < 155 else max(c["engineer"], 4 if self.income else 3)
            no_cover = self.seen["Tank"] + self.seen["Scout"] > 0 and n("Rocket") < 2
            if (
                not self.crisis
                and not no_cover
                and self.recruited["Engineer"] < workers
                and n("Engineer") < 2
                and self.now >= self.recruited["Engineer"] * 32
                and self.buy(b, "Engineer", reserve)
            ):
                continue
            if self.income and not self.scare and (self.now > 60 or len(self.army) > 8):
                reserve = max(reserve, c["reserve"])
            if self.hold and not self.rebuild:
                reserve = 0
            if self.expedition and not self.hold and n("Airfield") and n("Gunship") < 1:
                continue
            if len(self.army) >= 29 and not self.hold:
                continue
            if n("Rocket") >= 15 and not self.hold and tech < 2:
                continue
            rifle = self.seen["Rifle"] + self.seen["Rocket"] + self.seen["Sapper"]
            want = (
                c["mixed"]
                and n("Rifle") < min(9, 1 + c["mixed"] + rifle // 2 + n("Rocket") // 3)
                and n("Rocket") >= 2
            )
            plan = ["Rocket", "Rifle"]
            if want:
                plan.reverse()
            if tech >= 2 and n("Mortar") < min(5, 1 + n("Rocket") // 3):
                plan.insert(0, "Mortar")
            if self.gale and c["armor"] > 1 and self.crisis and n("Sapper") < 2 and len(self.hotspots) >= 3:
                plan.insert(0, "Sapper")
            if tech >= 3 and n("Hero") == 0 and self.cash >= 2800:
                plan.insert(0, "Hero")
            for task in plan:
                if task == "Rifle" and plan[0] == "Rocket" and not self.hold:
                    continue
                if self.buy(b, task, reserve):
                    break

    def claim(self):
        own_stations = [u["at"] for u in self.live if u["kind"] == "Station"]
        facilities = self.ops.book["facilities"]
        seen = self.s["neutral"] + self.s["enemy"]
        busy = set()
        for u in self.live:
            if u["kind"] != "Engineer" or u.get("emp"):
                continue
            uid = u["id"]
            pos = u["at"]
            task = self.eng_jobs.get(uid)
            if task and (any(dist(task[0], q) < 2 for q in own_stations) or self.now > task[1]):
                self.avoid[tuple(task[0])] = self.now + 35
                task = None
            if task:
                busy.add(tuple(task[0]))
            if u["order"] == "engineer":
                continue
            opportunities = [
                e
                for e in self.s["enemy"]
                if e["ready"]
                and e["kind"] in ("Barracks", "Factory", "Refinery", "Plant", "Airfield", "Academy")
                and gap(e, u) < 14
            ]
            if opportunities:
                b = min(opportunities, key=lambda e: gap(e, u) - (6 if e["kind"] == "Refinery" else 0))
                self.grouped[("engineer", b["id"])].append(uid)
                continue
            if not task:
                choices = []
                for obj in facilities:
                    p = obj["at"]
                    key = tuple(p)
                    if (
                        key in busy
                        or any(dist(p, q) < 2 for q in own_stations)
                        or self.avoid.get(key, 0) > self.now
                    ):
                        continue
                    weight = 0 if obj["service"] == "supply" else (46 if self.big else 30)
                    if obj["service"] != "supply" and self.supply < 1:
                        weight += 75
                    if obj["service"] == "workshop" and self.count["Tank"]:
                        weight -= 10
                    danger = sum(dist(p, ep) < 19 and self.now - t < 22 for k, ep, t in self.memory.values())
                    choices.append((dist(pos, p) + weight + 60 * danger, p))
                if not choices:
                    if self.ops.sites:
                        self.move(u, self.ops.anchor, "move")
                    continue
                dest = min(choices)[1]
                task = (dest, self.now + max(40, dist(pos, dest) / 3 + 20))
                self.eng_jobs[uid] = task
                busy.add(tuple(dest))
            dest = task[0]
            obj = next((v for v in seen if v["kind"] == "Station" and dist(v["at"], dest) < 2), None)
            if obj:
                self.grouped[("engineer", obj["id"])].append(uid)
            elif dist(pos, dest) <= 6:
                self.avoid[tuple(dest)] = self.now + 90
                self.eng_jobs.pop(uid, None)
            else:
                self.move(u, dest, "move")

    def danger_score(self, u, v):
        k = v["kind"]
        d = gap(u, v)
        w = self.ops.stats[u["kind"]]["weapon"]
        armor = self.ops.enemies.get(k, {}).get("armor")
        shot = w["vs"].get(armor, {}).get("direct", 0)
        if shot <= 0:
            return -1000
        p = 6 if v.get("keeps_in_play") else 11
        if k in (
            "Rifle",
            "Rocket",
            "Tank",
            "Scout",
            "Hero",
            "Sapper",
            "Mortar",
            "Bombard",
            "Gun",
            "Gunship",
            "Barrage",
        ):
            p = 21
        if k in ("Turret", "Bastion", "Citadel"):
            p = 19
        if k == "Engineer":
            p = 48 if any(gap(v, x) < 11 for x in self.core) else 18
        if k == "MCV":
            p = 34 if d < 7 else 14
        if k == "Hauler":
            p = 14 if d < 10 else 6
        if k == "Skyguard" and u["kind"] == "Gunship":
            p = 32
        if k in ("Sam", "Flak") and self.count["Gunship"]:
            p = 26
        if k == "Rocket" and u["kind"] in ("Rifle", "Scout", "Tank", "Mortar"):
            p += 9
        if k == "Sapper" and d < 8:
            p += 12
        if k == "Plant":
            p = 12
        if k in ("Barracks", "Factory", "Refinery"):
            p = 10
        if k in ("Wall", "Station"):
            p = -9
        if u["kind"] == "Rocket" and k in ("Tank", "MCV", "Scout", "Siege", "Flak"):
            p += 12
        if u["kind"] == "Rocket" and k == "Rifle":
            p -= 6
        return (
            p
            + min(10, shot / max(1, v["hp"]) * 8)
            + 2 * (v["id"] == u.get("target"))
            - d * 1.3
            - 10 * (d > u.get("range", 8) + 1.8)
        )

    def pick(self, u):
        best = -40
        choice = None
        for e in self.s["enemy"]:
            if gap(u, e) > max(14, u.get("range", 8) + 4):
                continue
            if e["kind"] == "House":
                if u["kind"] in ("Rocket", "Tank", "Mortar", "Gun", "Bombard", "Siege", "Barrage", "Gunship"):
                    score = 22 - gap(u, e)
                else:
                    continue
            else:
                score = self.danger_score(u, e)
            if score > best:
                best = score
                choice = e
        return choice

    def fight(self, u, e):
        k = u["kind"]
        a = e["kind"]
        d = gap(u, e)
        if u.get("emp"):
            return
        ready = not u.get("cooldown")
        if (
            k == "Sapper"
            and self.gale
            and ready
            and d <= 20
            and not e.get("sea")
            and not self.ops.enemies.get(a, {}).get("air")
            and e.get("in_vision")
        ):
            self.order(u, "use", target=e["id"])
            return
        if (
            k == "Tank"
            and self.cfg["armor"]
            and d <= 5
            and not u.get("rooted")
            and not e.get("sea")
            and a != "Sapper"
            and self.ops.enemies.get(a, {}).get("resist", 99)
            <= u.get("crush", self.ops.stats[u["kind"]]["crush"])
            and self.seen["Rocket"] < 3
        ):
            self.grouped["crush", e["id"]].append(u["id"])
            return
        if ready:
            if k == "Tank":
                alt = (
                    self.ops.enemies.get(a, {}).get("infantry", False)
                    if not self.gale
                    else a in ("Tank", "Siege", "MCV", "Turret", "Scout", "Bastion")
                )
                if alt != u.get("alternate", False):
                    self.order(u, "use")
            elif (
                k == "Rocket"
                and d <= 13.5
                or k == "Rifle"
                and d <= (10 if self.gale else 7.5)
                or k == "Gunship"
                and d <= 11
                or k == "Skyguard"
                and d < 15
                or k == "Scout"
                and self.gale
            ):
                self.order(u, "use")
            elif k == "Scout" and not self.gale:
                self.order(u, "use", at=e["at"])
        self.attack(u, e)

    def garrison(self, team):
        if not self.cfg["quarters"]:
            return
        # A neutral building is useful if it overlooks a resource or a live fight.
        houses = [h for h in self.live + self.s["neutral"] if h["kind"] == "House" and h.get("ready")]
        for h in houses:
            pts = h["at"]
            hid = h["id"]
            close = [e for e in self.contacts if gap(e, h) < 19]
            strategic = any(gap(h, x) < 16 for x in self.core)
            if close:
                self.garrison_time[hid] = self.now
            past = self.now - self.garrison_time.get(hid, -1000)
            incoming = sum(u.get("order") == "garrison" and u.get("target") == hid for u in self.live)
            seats = h.get("free_seats", max(0, 6 - incoming))
            aboard = len(h.get("passengers", []))
            if (
                aboard
                and not close
                and past > 28
                and self.push
                and not self.hold
                and not strategic
                and aboard >= 3
            ):
                if self.now - self.release.get(hid, -1000) > 38:
                    self.order(h, "use")
                    self.release[hid] = self.now
                continue
            if self.now - self.release.get(hid, -1000) < 30 or seats <= 0:
                continue
            if not (
                close
                or strategic
                or any(dist(pts, m["pad"]) < 14 for m in self.mines)
                or self.cfg["quarters"] >= 2
                and self.big
                and dist(pts, self.home) < 39
            ):
                continue
            limit = min(
                seats, 6 if close else max(0, (2 if self.cfg["quarters"] == 1 else 4) - aboard - incoming)
            )
            foot = [
                u
                for u in team
                if u["kind"] in ("Rifle", "Rocket", "Mortar", "Skyguard")
                and u["id"] not in self.used
                and gap(u, h) < (12 if close else 24)
                and not u.get("rooted")
                and self.ops.accessible(u, pts)
            ]
            foot.sort(key=lambda u: gap(u, h) - (3 if u["kind"] == "Rocket" else 0))
            for u in foot[:limit]:
                self.grouped["garrison", hid].append(u["id"])
                self.used.add(u["id"])

    def sweep_car(self, u):
        # Circulate between plausible economic sites. Do not assume a shadow still exists.
        uid = u["id"]
        p = u["at"]
        now = self.now
        nearby = [e for e in self.contacts if gap(u, e) < 14 and e["kind"] not in ("Engineer", "Hauler")]
        heavy = [
            e
            for e in self.dangerous
            if gap(u, e) < 13
            and e["kind"] in ("Tank", "Rocket", "House", "Turret", "Bastion", "Citadel", "Hero", "Siege")
        ]
        mines = [v for v in self.contacts if v["kind"] == "Hauler" and not v.get("anchored")]
        prey = nearest([v for v in self.contacts if v["kind"] == "Engineer"] + mines, p)
        if not u.get("cooldown") and not u.get("emp"):
            if self.gale and (prey or nearby):
                self.order(u, "use")
            if not self.gale:
                points = [
                    m["pad"]
                    for m in self.mines
                    if 12 < dist(p, m["pad"]) < 34 and now - self.unseen.get(m["mine"], -150) > 14
                ]
                if points:
                    self.order(u, "use", at=min(points, key=lambda x: dist(x, self.enemy)))
                elif heavy:
                    self.order(u, "use", at=heavy[0]["at"])
        if heavy or len(nearby) > 2 or nearby and hp(u) < 0.48:
            self.scout_next[uid] = now + 5
            # Use the nearest supporting gun, house or coast as an escape route.
            cover = [
                v
                for v in self.live
                if v["kind"] in ("House", "Rocket", "Tank", "Turret") and 7 < gap(u, v) < 55
            ]
            if cover:
                retreat = nearest(cover, p)["at"]
            else:
                danger = nearest(heavy or nearby, p)["at"]
                retreat = heading(p, danger, -19)
            self.move(u, retreat, "move")
            return
        if now < self.scout_next.get(uid, 0) and u.get("moving"):
            return
        if prey and gap(u, prey) < 17:
            self.attack(u, prey)
            self.last_raid = now
            return
        if nearby and gap(u, nearest(nearby, p)) < 9:
            self.attack(u, nearest(nearby, p))
            return
        if now < 65 and self.cfg["raid"] == 1:
            self.move(u, self.anchor_mine["load"], "move")
            return
        if self.sweep:
            goal = self.ops.search(self.s, u)
            if goal:
                self.move(u, goal, "move")
            return

        def score(m):
            at = m["pad"]
            age = min(95, now - self.unseen.get(m["mine"], -120))
            known = any(dist(at, x) < 13 and now - t < 90 for k, x, t, _ in self.ops.sites.values())
            danger = sum(
                dist(at, x) < 17 and now - t < 26
                for k, x, t in self.memory.values()
                if k in ("Tank", "Rocket")
            )
            return age * 0.9 + known * 35 - dist(p, at) * 0.22 - dist(at, self.enemy) * 0.12 - 35 * danger

        m = max(self.mines, key=score)
        self.move(u, m["load"], "move")

    def move(self, u, pt, cmd="advance", tolerance=2.2):
        if u.get("order") == cmd and u.get("moving") and dist(u.get("dest", pt), pt) < max(4, tolerance):
            return
        if u.get("order") == "stop" and dist(u["at"], pt) < 1.7:
            return
        return super().move(u, pt, cmd, tolerance)

    def combat(self):
        c = self.cfg
        now = self.now
        mobile = [
            u for u in self.army if u["order"] not in ("rush", "dive", "crush", "salvo", "board", "garrison")
        ]
        self.garrison(mobile)
        strength = len(mobile) + sum(len(u.get("passengers", ())) for u in self.live if u["kind"] == "House")
        march = c["march"] * (1.12 if self.big else 0.84)
        if not self.push and (now >= march and (strength >= 6 or not self.income) or now >= march + 38):
            self.push = True
            self.march_time = now
        # Interception budget scales with what has been seen. A solo scout gets a pair.
        post = self.hub
        guards = set()
        if self.hold or self.crossing:
            if not self.hold:
                self.protect = self.hub
                self.danger = min(self.crossing, key=lambda p: dist(p, self.hub))
            post = self.protect
            n = len(self.hotspots)
            if n == 1 and self.hotspots[0][0]["kind"] in ("Scout", "Engineer", "Hauler", "Rifle"):
                budget = 2
            elif n > 0:
                budget = min(len(mobile), max(c["guard"], 2 * n + 1))
            else:
                budget = c["guard"]

            def guard_cost(u):
                v = self.hotspots[0][0] if self.hotspots else None
                air = v and self.ops.enemies.get(v["kind"], {}).get("air")
                return dist(u["at"], post) + (100 if air and u["kind"] not in ("Flak", "Skyguard") else 0)

            for u in sorted((u for u in mobile if u["id"] not in self.used), key=guard_cost)[:budget]:
                if dist(u["at"], post) < (95 if self.big else 42) or self.scare and not self.ops.active:
                    guards.add(u["id"])
        elif self.big and not self.push and c["guard"]:
            post = self.hub
            self.danger = self.enemy
            guards = {
                u["id"]
                for u in sorted(mobile, key=lambda u: dist(u["at"], post) + 30 * (u["kind"] == "Scout"))[
                    : c["guard"]
                ]
            }
        for u in mobile:
            uid = u["id"]
            k = u["kind"]
            p = u["at"]
            if uid in self.used:
                continue
            guarding = uid in guards
            if (
                k == "Scout"
                and c["raid"]
                and not guarding
                and (now < 170 or self.sweep or c["raid"] == 2)
                and strength > 3
            ):
                self.sweep_car(u)
                continue
            evade = self.ops.sidestep(self.s, u)
            if evade:
                self.move(u, evade, "move")
                continue
            choice = self.pick(u)
            if choice and (
                not guarding
                or gap(u, choice) <= u.get("range", self.ops.stats[u["kind"]]["weapon"]["range"]) + 3
                or dist(choice["at"], post) < 17
            ):
                self.fight(u, choice)
                continue
            if guarding:
                d = dist(post, self.danger)
                pt = heading(post, self.danger, min(d, 9 if k in ("Tank", "Scout", "Rifle") else 6))
                if dist(p, pt) > 3:
                    self.move(u, pt)
                elif u["order"] not in ("stop", "hold") and not u.get("engaged"):
                    self.orders.append(dict(cmd="hold", units=[uid]))
                continue
            if self.coast_alert and k == "Gunship" and dist(p, self.home) < 120:
                self.move(u, self.raider)
                continue
            if self.maritime and self.sea_goal and k in ("Scout", "Gunship"):
                self.move(u, self.sea_goal)
                continue
            if self.sweep or not self.ops.accessible(u, self.ops.anchor):
                if self.big and self.sweep and k == "Gunship" and self.patrol_coast(u):
                    continue
                if self.remote and not self.ops.accessible(u, self.ops.anchor) and dist(p, self.hub) < 45:
                    continue
                goal = self.ops.search(self.s, u)
                if goal:
                    self.move(u, goal)
                continue
            if not self.push:
                if self.big and c["tunnel"] == 1 and not self.hold and self.flank(u):
                    continue
                front = k in ("Rifle", "Tank", "Scout")
                a = heading(self.hub, self.enemy, c["staging_distance"] + (3 if front else 0))
                point = self.where(0, (uid % 5 - 2) * 1.85, a)
                if dist(p, point) > 3.4:
                    self.move(u, point)
                elif u["order"] != "hold":
                    self.orders.append(dict(cmd="hold", units=[uid]))
                continue
            if u.get("engaged"):
                continue
            # Opponent's last observed economy is preferable to an empty spawn.
            target = self.ops.anchor
            if c["pressure"] and not self.ops.sites and not self.ops.visited:
                target = (
                    self.anchor_mine["pad"]
                    if now - self.march_time <= (75 if self.big else 18)
                    else self.enemy
                )
            # Do not feed newly spawned individual units after a rout.
            if self.income and not self.ops.active and strength < 5 and now < 420 and not self.sweep:
                if dist(p, self.hub) < 28:
                    rally = heading(self.hub, self.enemy, 8)
                    if dist(p, rally) > 5:
                        self.move(u, rally)
                    continue
            self.move(u, target)


class Recovery(FieldCommand):
    """断矿后评估出售、撤离和现金流。"""

    def __init__(self, **params):
        super().__init__(**params)
        self.outage = None
        self.funding = None
        self.urgent_until = -1000
        self.ram = {}
        self.last_scuttle = -100
        self.protect = None
        self.danger = None
        self.loss_time = -100
        self.home_mines = 0
        self.regain = -1000
        self.power_alert = False

    def read_front(self):
        if self.protect is None:
            self.protect = self.s["home"]
            self.danger = self.s["enemy_home"]
        super().read_front()
        if self.income < self.home_mines:
            self.loss_time = self.now
        self.home_mines = self.income
        self.stream = self.income * 25 + self.supply * 6
        if self.stream > 0:
            if self.outage is not None:
                self.note("online", self.stream, self.now - self.outage)
                self.regain = self.now
            self.outage = None
            self.funding = None
        elif (
            self.now >= 22
            and not self.pending["Refinery"]
            and not self.pending["Hauler"]
            and self.outage is None
        ):
            self.outage = self.now
        if self.stream < 20 and self.now > 45 or self.scare and len(self.army) < 6:
            self.urgent_until = self.now + 20
        self.recovering = self.now < self.urgent_until
        if self.recovering:
            self.alert = True
        self.down = (
            not self.income and not self.pending["Hauler"] and not self.pending["Refinery"] and self.now >= 22
        )
        self.underfunded = (
            self.down and self.stream == 0 and (self.cash < 650 if self.refs else self.cash < 2500)
        )
        self.laststand = (
            self.underfunded
            and not self.supply
            and not self.count["Engineer"]
            and not self.pending["Engineer"]
        )
        self.power_alert = self.wealth["power"] - self.wealth["used"] < 0

    def deploy(self):
        super().deploy()
        c = self.cfg
        if not c["evade"] or self.packing:
            return
        # A packed yard remains a holding. While mobile, commit only to crushable ground targets.
        for v in self.live:
            if v["kind"] not in ("Base", "MCV"):
                continue
            uid = v["id"]
            near = [
                e
                for e in self.contacts
                if gap(v, e) < 17
                and not e.get("sea")
                and self.ops.enemies[e["kind"]]["resist"] <= 3
                and e["kind"] != "Sapper"
                and not self.ops.enemies[e["kind"]]["air"]
            ]
            if v["kind"] == "Base":
                if v["queue"] or v.get("sea") or self.now - self.last_scuttle < 24:
                    continue
                threat = bool(
                    near and len(near) > 1 and (self.damage[uid] > 0 or min(gap(v, e) for e in near) < 9)
                )
                cheap = self.laststand and not self.refs and self.cash < 490
                if threat and (
                    cheap
                    or (self.down and c["evade"] >= 2)
                    or (self.damage[uid] > 0 and hp(v) < 0.48 and not any(gap(v, u) < 13 for u in self.army))
                ):
                    self.order(v, "use")
                    self.packing.add(uid)
                    self.ram[uid] = self.now + 18
                    self.note("mobile-defense", uid)
                    self.last_scuttle = self.now
                continue
            if uid not in self.ram or self.now > self.ram[uid] or not near or v.get("rooted") or v.get("sea"):
                continue
            if hp(v) < 0.17:
                continue
            e = min(near, key=lambda e: gap(v, e) - 2.4 * sum(gap(e, q) < 3 for q in near))
            self.orders = [a for a in self.orders if a.get("actor") != uid and uid not in a.get("units", [])]
            for key in list(self.grouped):
                if uid in self.grouped[key]:
                    self.grouped[key].remove(uid)
            if v.get("target") != e["id"] or v["order"] != "crush":
                self.grouped["crush", e["id"]].append(uid)
        self.bases = [b for b in self.bases if b["id"] not in self.packing]

    def finance(self):
        # Price a complete plan before selling anything. A partial liquidation must not strand the bot.
        c = self.cfg
        if not c["recycle"] or not c["liquidation"] or not self.laststand or self.packing:
            return False
        if self.now - self.last_recycle < 3 or self.now < 30:
            return False
        if self.refs and any(u["kind"] == "Hauler" for u in self.live):
            return False
        if any(u.get("queue") for u in self.live):
            return False
        if self.cash >= 650 and self.refs:
            return False
        if self.cash >= 490 and self.count["Barracks"] and not self.refs:
            return False
        if self.s["holdings"] < 2:
            return False
        # Production and power are checked on the POST-sale state. Do not sell a working line or an occupied airport.
        options = [
            u
            for u in self.live
            if u.get("can_sell")
            and u.get("sale_value", 0) > 0
            and not u.get("worker")
            and not u.get("occupied_slots")
            and not u.get("queue")
            and u["kind"] not in ("Base", "Orbital", "Pulse", "Wall")
            and not (u["kind"] == "Factory" and not self.any_yard)
            and not (self.crisis and u["kind"] in ("Turret", "Bastion", "Sam") and hp(u) > 0.32)
        ]
        options = sorted(options, key=lambda u: u["sale_value"], reverse=True)[:10]
        plans = []
        for n in range(1, min(3, len(options), self.s["holdings"] - 1) + 1):
            for plan in combinations(options, n):
                kinds = [u["kind"] for u in plan]
                value = sum(u["sale_value"] for u in plan)
                enough = self.cash + value
                unused = (
                    self.wealth["power"]
                    - self.wealth["used"]
                    - sum(self.ops.stats[k]["power"] for k in kinds)
                )
                if unused < min(self.wealth["power"] - self.wealth["used"], 0):
                    continue
                remaining = lambda k: self.count[k] - kinds.count(k)
                can_truck = remaining("Refinery") > 0
                can_man = remaining("Barracks") > 0
                price = 0 if self.down and not self.refs else 1
                if can_truck and enough >= 650:
                    if self.cash >= 650:
                        continue
                    price = 650
                    dest = "Hauler"
                    base = 0
                elif can_man and enough >= 490 and self.cash < 490:
                    price = 490
                    dest = "Engineer"
                    base = 2
                elif (
                    can_man
                    and not self.refs
                    and enough >= 270
                    and self.cash < 270
                    and self.crisis
                    and c["liquidation"] >= 2
                ):
                    price = 270
                    dest = "Rocket"
                    base = 6
                elif self.any_yard and not can_man and enough >= 990 and self.cash < 990:
                    price = 990
                    dest = "Barracks"
                    base = 5
                else:
                    continue
                if "Refinery" in kinds and (c["liquidation"] < 2 or not can_man and not self.any_yard):
                    continue
                if "Barracks" in kinds and not can_man and not self.any_yard:
                    continue
                if "Factory" in kinds and remaining("Factory") == 0 and not self.any_yard:
                    continue
                # Prefer a spare power plant to a production facility.
                penalty = sum(
                    (0.3 if k == "Plant" or remaining(k) > 0 else 2 if k in ("Refinery", "Barracks") else 1)
                    for k in kinds
                )
                plans.append((base + penalty + 0.001 * (enough - price), dest, plan))
        if not plans:
            return False
        _, dest, plan = min(plans, key=lambda e: e[0])
        for u in plan:
            self.order(u, "sell")
            self.sold.add(u["id"])
            self.note("sell", u["kind"], u["id"], dest, u["sale_value"])
        self.last_recycle = self.now
        self.funding = dest
        return True

    def economy(self):
        if self.packing:
            return
        c = self.cfg
        if self.down and c["rescue"]:
            for u in self.live:
                if u.get("repair"):
                    self.order(u, "repair")
            if self.finance():
                return
            # Without resources, first earn an independent source of income.
            b = next((b for b in self.live if b["kind"] == "Barracks" and not b["queue"]), None)
            pending = self.pending["Engineer"] + self.count["Engineer"]
            if (
                not self.refs
                and b
                and not pending
                and not self.pending["Barracks"]
                and self.cash >= 490
                and self.cash < 2500
                and (not self.supply or self.supply < 3 and not self.crisis)
            ):
                if self.buy(b, "Engineer"):
                    self.note("engineer-bridge", self.cash)
                    self.funding = None
                    return
            if self.down and self.refs and not self.supply and b and not pending and 490 <= self.cash < 650:
                if self.buy(b, "Engineer"):
                    self.note("engineer-bridge", self.cash)
                    self.funding = None
                    return
            if (
                not self.refs
                and not b
                and not self.count["Barracks"]
                and self.bases
                and 990 <= self.cash < 2500
                and not self.pending["Barracks"]
                and not self.bases[0]["queue"]
            ):
                if self.buy(self.bases[0], "Barracks"):
                    return
            if b and self.funding == "Rocket" and self.buy(b, "Rocket"):
                self.funding = None
                return
            if (
                self.supply
                and self.refs
                and not self.pending["Hauler"]
                and self.cash < 650
                and not self.scare
            ):
                for base in self.bases:
                    self.place(base)
                return
            if (
                b
                and self.supply
                and not self.refs
                and not pending
                and self.supply < 3
                and not self.crisis
                and self.cash < 490
                and self.recruited["Engineer"] < 5
            ):
                for base in self.bases:
                    self.place(base)
                return
        start = len(self.orders)
        super().economy()
        # Prevent station income from disappearing into a permanent repair order.
        if c["rescue"] and self.down:
            self.orders = self.orders[:start] + [q for q in self.orders[start:] if q["cmd"] != "repair"]

    def claim(self):
        if not self.cfg["capture_income"] or not self.down:
            return super().claim()
        taken = [u["at"] for u in self.live if u["kind"] == "Station"]
        for u in self.live:
            if u["kind"] != "Engineer" or u.get("emp") or u.get("order") == "engineer":
                continue
            uid = u["id"]
            visible = [
                e
                for e in self.s["neutral"] + self.s["enemy"]
                if e["kind"] == "Station" and e.get("service") == "supply"
            ]
            todo = [
                p
                for p in self.ops.book["stations"]
                if not any(dist(p, x) < 2 for x in taken) and self.avoid.get(tuple(p), 0) < self.now
            ]
            if not todo:
                continue

            def score(p):
                prize = next((x for x in visible if dist(x["at"], p) < 2), None)
                return (
                    dist(u["at"], p)
                    + sum(50 for k, z, t in self.memory.values() if self.now - t < 20 and dist(z, p) < 15)
                    - (60 if prize and prize.get("first_claim_available") else 0)
                )

            dest = min(todo, key=score)
            taken.append(dest)
            obj = next((x for x in visible if dist(x["at"], dest) < 2), None)
            if obj:
                self.grouped["engineer", obj["id"]].append(uid)
            elif dist(u["at"], dest) < 6:
                self.avoid[tuple(dest)] = self.now + 120
            else:
                self.move(u, dest, "move")

    def protocols(self):
        state = self.s["protocols"]
        if self.cfg["policy"] and self.now >= 20:
            plan = ["bounty", "mines", "reactor"] if self.gale else ["recovery", "swarm", "grid"]
            if self.down or self.cfg["policy"] == 2:
                item = next((p for p in plan if p in state["learnable"]), None)
                if item:
                    self.orders.append(dict(cmd="unlock", protocol=item))
                    state = self.s["protocols"]
                    self.s["protocols"] = dict(state, learnable=[])
                    super().protocols()
                    self.s["protocols"] = state
                    return
        super().protocols()

    def combat(self):
        if not self.recovering or not self.cfg["stay"]:
            return super().combat()
        # Under siege, split the counterattack from the rear guard. Do not pull
        # a viable raid all the way back across a large map.
        original = self.army
        if (
            self.now > 60
            and self.down
            and not self.crisis
            and self.cfg["stay"] >= 2
            and self.supply
            and len(self.army) < 7
        ):
            self.push = False
            self.garrison([u for u in self.army if u["order"] != "garrison"])
            for u in self.army:
                if u["id"] in self.used or u["order"] in ("garrison", "rush", "crush"):
                    continue
                target = self.pick(u)
                if target:
                    self.fight(u, target)
                elif dist(u["at"], self.hub) > 12:
                    self.move(u, heading(self.hub, self.enemy, 7))
            return
        if self.scare and self.big:
            raid = [
                u
                for u in self.army
                if dist(u["at"], self.hub) > 95
                and dist(u["at"], self.enemy) < 150
                and u["order"] not in ("garrison", "crush", "rush")
            ]
            if raid:
                for u in raid:
                    target = self.pick(u)
                    if target:
                        self.fight(u, target)
                    elif self.ops.sites or not self.sweep:
                        self.move(u, self.ops.anchor)
                    else:
                        pt = self.ops.search(self.s, u)
                        if pt:
                            self.move(u, pt)
                self.army = [u for u in original if u not in raid]
        super().combat()
        self.army = original


class Response(Recovery):
    """局部反应与主决策采用不同的模拟时钟。"""

    def __init__(self, **params):
        super().__init__(**params)
        self.next_plan = 0
        self.front = {}
        self.locks = {}
        self.handled = Counter()

    def sweep_car(self, u):
        if self.cfg["finish"] and self.down and self.ops.active:
            target = self.pick(u)
            if target:
                self.fight(u, target)
                return
        super().sweep_car(u)

    def danger_score(self, u, v):
        score = super().danger_score(u, v)
        if (
            self.cfg["finish"]
            and self.down
            and self.s["holdings"] <= 2
            and v.get("keeps_in_play")
            and score > -90
        ):
            if hp(v) < 0.28 or len(self.ops.sites) == 1:
                score += 16
        return score

    def act(self, s):
        tick = s["tick"]
        blitz = s.get("blitz")
        # Never replay a backlog of missed turns after an external runner advances time.
        plan = tick >= self.next_plan or self.cfg is None
        if plan:
            orders = super().act(s)
            self.next_plan = tick + self.cfg["plan_ticks"]
        else:
            orders = []
        ops = self.battle.ops if blitz else self.ops
        if not ops.patrol:
            return orders
        if not plan and s["enemy"]:
            for v in s["enemy"]:
                if v.get("keeps_in_play"):
                    ops.sites[v["id"]] = (v["kind"], v["at"], s["seconds"], v.get("sea", False))
                if ops.enemies.get(v["kind"], {}).get("air"):
                    ops.seen_air = s["seconds"]
                if not blitz and self.cfg["rewatch"] and self.military(v):
                    self.memory[v["id"]] = (v["kind"], v["at"], s["seconds"])
            if self.cfg["response_mode"]:
                orders = self.react(s, ops)
        self.front = {v["id"]: v["at"] for v in s["enemy"]}
        if plan:
            self.locks = {k: v for k, v in self.locks.items() if tick < v}
        return orders

    def react(self, s, ops):
        tick = s["tick"]
        mode = self.cfg["response_mode"]
        s["seconds"]
        seen = s["enemy"]
        ready = [u for u in s["own"] if u["ready"] and not u.get("aboard")]
        sites = [
            u
            for u in ready
            if u["kind"] in ("Hauler", "Refinery", "Base", "Barracks", "Factory", "Airfield", "MCV")
        ]
        mobiles = [
            e
            for e in seen
            if ops.enemies.get(e["kind"], {}).get("military") or e["kind"] in ("MCV", "Engineer")
        ]
        threats = {e["id"] for e in mobiles if any(gap(e, b) <= 14 for b in sites)}
        current = {v["id"]: v for v in seen}
        # Consecutive observations give a track direction, even between strategic turns.
        old = ops.incoming
        ops.incoming = {
            v["id"]: direction(self.front[v["id"]], v["at"]) for v in seen if v["id"] in self.front
        }
        vehicles = any(e["kind"] in ("MCV", "Tank", "Scout", "Hauler", "Siege", "Flak") for e in seen)
        orders = []
        focused = {}
        for u in ready:
            uid = u["id"]
            kind = u["kind"]
            if (
                kind not in COMBAT
                or self.locks.get(uid, 0) > tick
                or u.get("emp")
                or u["order"] in ("board", "dive", "rush", "salvo", "garrison", "crush", "build_fort")
            ):
                continue
            me = ops.stats[kind]
            if vehicles and not u.get("rooted"):
                pt = ops.sidestep(s, u)
                if pt:
                    if u["order"] != "move" or dist(u.get("dest", pt), pt) > 2.8:
                        orders.append(dict(cmd="move", units=[uid], at=pt))
                        self.locks[uid] = tick + 9
                        self.handled["dodge"] += 1
                    continue
            if mode < 2 or u["order"] == "move":
                continue
            reach = u.get("range", me["weapon"].get("range", 8))
            previous = current.get(u.get("target"))
            engaged = previous and gap(u, previous) <= reach + 0.5
            best = -1
            target = None
            for e in mobiles:
                k = e["kind"]
                eid = e["id"]
                urgent = eid in threats
                if not urgent and mode < 3 and k not in ("Engineer", "Sapper", "Gunship", "Bomber"):
                    continue
                if not urgent and k == "MCV" and mode < 3:
                    continue
                if engaged and previous["id"] != eid and k != "Engineer" and not (urgent and k == "Sapper"):
                    continue
                d = gap(u, e)
                if d > reach + (3 if urgent else 0.6) or not can_damage(me, e, ops.enemies):
                    continue
                if not urgent and mode == 3 and k == "MCV" and d > 6:
                    continue
                rank = (
                    30
                    - d
                    - 4 * hp(e)
                    + 10 * urgent
                    + 24 * (k == "Engineer")
                    + 15 * (k == "Sapper")
                    + 4 * (u.get("target") == eid)
                )
                if rank > best:
                    best = rank
                    target = e
            if not target:
                continue
            k = target["kind"]
            d = gap(u, target)
            if not u.get("cooldown") and (
                kind == "Rocket"
                and s["faction"] == "seawall"
                and k in ("MCV", "Scout", "Tank", "Siege", "Flak")
                and d < 12
                or kind == "Skyguard"
                and ops.enemies[k].get("air")
                and d < 14
            ):
                orders.append(dict(cmd="use", actor=uid))
                self.locks[uid] = tick + 6
                self.handled["skill"] += 1
            if u.get("target") == target["id"] and (u["order"] == "attack" or u.get("engaged")):
                continue
            focused.setdefault(target["id"], []).append(uid)
            self.handled["guard" if target["id"] in threats else "fire"] += 1
            self.locks[uid] = tick + 6
        ops.incoming = old
        orders.extend(dict(cmd="attack", units=ids, target=eid) for eid, ids in focused.items())
        return orders[:64]


class Defence(Response):
    """根据突入的装甲和步兵调整生产，紧急时调动车辆反击。"""

    def __init__(self, **variants):
        super().__init__(**variants)
        self.next_ram = {}
        self.last_gamble = -1000
        self.overrun = -1000
        self.crowd = -1000

    def read_front(self):
        super().read_front()
        self.raiders = [e for e, _, d in self.hotspots if d < 24 and e["kind"] not in ("Hauler", "Engineer")]
        self.massed = [e for e in self.raiders if self.ops.enemies[e["kind"]]["infantry"]]
        self.spear = sum(e["kind"] in ("Scout", "Tank", "MCV", "Gunship") for e in self.raiders)
        self.cover = [u for u in self.army if any(gap(u, a) < 21 for a in self.core)]
        self.deployed = sum(v["kind"] in ("Turret", "Bastion", "Citadel") and hp(v) > 0.32 for v in self.live)
        self.forward = sum(1 for u in self.army if any(gap(u, e) < 18 for e in self.ops.active))
        self.facing_rout = (
            len(self.raiders) >= 3 and len(self.raiders) > len(self.cover) * 1.4 + self.deployed * 1.5
        )
        if self.facing_rout:
            self.overrun = self.now
        if len(self.massed) >= 3 and len(self.massed) >= 2 * self.spear:
            self.crowd = self.now
        self.spare_power = (
            self.wealth["power"]
            - self.wealth["used"]
            + sum(
                self.ops.stats[u["kind"]]["power"]
                for u in self.own
                if not u["ready"] and u["kind"] in self.ops.stats and u["kind"] != "Base"
            )
        )

    def buy(self, u, kind, keep=0):
        cfg = self.cfg
        if kind == "Plant" and cfg["grid"] and self.count["Plant"] and self.spare_power >= 14:
            return False
        if cfg["counter"] and self.now - self.crowd < 12 and not self.down and not self.rebuild:
            if u["kind"] == "Barracks" and kind in ("Rifle", "Rocket", "Engineer"):
                if self.spear and self.count["Rocket"] + self.pending["Rocket"] < self.spear:
                    kind = "Rocket"
                elif self.s["technology"] >= 2 and self.cash >= 520 + keep and self.count["Marksman"] < 3:
                    kind = "Marksman"
                elif not self.spear or len(self.massed) >= 4:
                    kind = "Rifle"
            if kind == "Tank" and self.spear < 2 and self.count["Flak"] < 3:
                kind = "Flak"
        if (
            cfg["counter"] >= 2
            and self.now - self.overrun < 6
            and self.income
            and kind in ("Airfield", "Academy", "Lab", "Factory", "MCV")
            and self.cash < 3100
        ):
            return False
        return super().buy(u, kind, keep)

    def rapid_funds(self):
        c = self.cfg
        if (
            not c["recycle"]
            or not c["levy"]
            or self.now < 45
            or self.now - self.last_gamble < 8
            or self.now - self.last_recycle < 3
            or not self.income
            or not self.facing_rout
            or self.cash >= 690
            or self.s["holdings"] <= 2
            or self.forward >= 4
        ):
            return False
        if self.count["Barracks"] + self.count["Factory"] < 1:
            return False
        # Cash out a tech branch before it is demolished. Keep the grid, last mine,
        # construction unit, occupied hangars and the cheapest production line.
        options = []
        for u in self.live:
            k = u["kind"]
            value = u.get("sale_value", 0)
            if not u.get("can_sell") or u.get("queue") or u.get("occupied_slots") or value < 140:
                continue
            if k == "Plant" and self.spare_power >= self.ops.stats[k]["power"] + 6:
                rank = 0
            elif k in ("Lab", "Academy") and not self.pending["Lab"]:
                rank = 2
            elif k == "Airfield" and not self.count["Gunship"] and self.count["Barracks"]:
                rank = 3
            elif (
                k in ("Factory", "Shipyard")
                and c["levy"] >= 2
                and self.any_yard
                and self.count["Barracks"]
                and not self.pending["MCV"]
            ):
                rank = 4
            else:
                continue
            if self.cash + value < 490:
                continue
            if c["levy"] == 1 and self.damage[u["id"]] <= 0 and rank != 0:
                continue
            options.append((rank + 0.001 * abs(780 - value) - min(3, self.damage[u["id"]] / 30), u))
        if not options:
            return False
        target = min(options, key=lambda a: a[0])[1]
        self.order(target, "sell")
        self.sold.add(target["id"])
        self.last_gamble = self.last_recycle = self.now
        self.note("sell", target["kind"], target["id"], "defend", target["sale_value"])
        return True

    def economy(self):
        if not self.packing and self.rapid_funds():
            return
        super().economy()
        if self.packing or not self.cfg["hauler_defence"]:
            return
        for u in self.live:
            if (
                u["kind"] != "Hauler"
                or u.get("anchored")
                or u.get("sea")
                or u["order"] != "mine"
                or u.get("emp")
            ):
                continue
            uid = u["id"]
            if self.next_ram.get(uid, -100) > self.now:
                continue
            men = [
                e
                for e in self.massed
                if e["kind"] != "Sapper"
                and not e.get("sea")
                and self.ops.enemies[e["kind"]]["resist"] <= u.get("crush", 1)
                and gap(e, u) < (5 if self.cfg["hauler_defence"] == 1 else 8)
            ]
            if not men or not self.facing_rout and self.damage[uid] <= 0:
                continue
            choice = min(men, key=lambda e: gap(e, u) - 1.5 * (e["kind"] == "Rocket"))
            if hp(u) < 0.25 and gap(choice, u) > 3:
                continue
            self.grouped["crush", choice["id"]].append(uid)
            self.next_ram[uid] = self.now + 6
            self.note("truck-defense", uid, choice["id"])

    def deploy(self):
        super().deploy()
        if not self.cfg["surge"] or self.packing or self.now - self.last_scuttle < 20:
            return
        for u in self.bases:
            uid = u["id"]
            if (
                not self.facing_rout
                or self.forward > 3
                or not self.income
                or u.get("queue")
                or u.get("sea")
                or hp(u) < 0.48
            ):
                continue
            nearby = [
                v
                for v in self.raiders
                if not v.get("sea")
                and self.ops.enemies[v["kind"]]["resist"] <= 3
                and gap(v, u) < (12 if self.cfg["surge"] == 1 else 17)
                and v["kind"] != "Sapper"
            ]
            if len(nearby) < 3 or self.s["holdings"] <= 2:
                continue
            if self.cfg["surge"] == 1 and self.damage[uid] <= 0:
                continue
            self.order(u, "use")
            self.packing.add(uid)
            self.ram[uid] = self.now + 12
            self.last_scuttle = self.now
            self.note("relief-charge", uid)
            self.bases = [b for b in self.bases if b["id"] != uid]
            break

    def combat(self):
        if self.cfg["pull"] and self.crisis and not self.ops.active and self.forward == 0:
            self.hold = True
        c = self.cfg
        if c["brace"] and self.now < 85 and not self.sweep and not self.ops.active and not self.hold:
            # Use the income corridor as a rally point until a second wave arrives.
            if not self.big and len(self.army) < 9 and self.now < 44:
                self.push = False
                saved = c["march"]
                c["march"] = 80
                super().combat()
                c["march"] = saved
                return
        super().combat()


class Fieldworks(Defence):
    """短距离交火时，海堤可用前沿野战堡保护驻军。"""

    def __init__(self, **variants):
        super().__init__(**variants)
        self.trench = {}
        self.work_done = set()
        self.retry_at = {}
        self.piling = 0

    def read_front(self):
        super().read_front()
        c = self.cfg
        self.immediate = any(gap(u, e) < 11 for u in self.core for e in self.contacts)
        self.local = (
            self.now < max(110, c["cover_seconds"] + 15)
            and not self.big
            and not self.gale
            and self.ops.on_land(self.home)
        )
        self.works = 0
        if self.local and self.s["holdings"] >= 1 and not self.down:
            self.works = c["works"]
        self.early_threat = (
            not self.big
            and not self.gale
            and not self.down
            and self.now < c["cover_seconds"]
            and not self.sky
        )
        self.camp = heading(self.s["home"], self.enemy, c["wallpos"])
        self.centroid = heading(self.s["home"], self.enemy, c["wallpos"] - 1)
        self.wall_targets = []
        self.built = [h for h in self.live if h.get("fort") and h["kind"] == "House"]
        for i in range(self.works):
            x, z = direction(self.home, self.enemy)
            lateral = (i - (self.works - 1) * 0.5) * 8 + self.cfg["bend"]
            point = self.ops.bounds([round(self.camp[0] - lateral * z), round(self.camp[1] + lateral * x)])
            self.wall_targets.append(point)
            if any(dist(h["at"], point) < 7 for h in self.built):
                self.work_done.add(i)
        if self.works and self.cfg["walltime"] <= self.now < self.cfg["walltime"] + 24:
            self.piling = 260 * (self.works - len(self.work_done))
        else:
            self.piling = 0

    def buy(self, u, kind, keep=0):
        c = self.cfg
        if self.early_threat:
            if (
                c["patience"]
                and (
                    kind == "Engineer"
                    or kind == "Plant"
                    and self.wealth["power"] >= self.wealth["used"]
                    and not self.pending["Turret"]
                    or kind == "Turret"
                )
                and not self.sky
            ):
                if c["patience"] >= 2 or not self.crisis:
                    return False
            if kind in ("Rifle", "Rocket") and self.count["Rocket"] < c["spears"] and self.cash >= 270:
                kind = "Rocket"
            if kind in ("Rifle", "Rocket") and c["patience"]:
                keep = self.piling
        if self.piling and kind not in ("Refinery", "Barracks", "Hauler"):
            keep = max(keep, self.piling)
        return super().buy(u, kind, keep)

    def economy(self):
        if not self.early_threat:
            return super().economy()
        c = self.cfg
        save = c["engineer"], c["tower"], c["reserve"], c["counter"]
        if c["patience"]:
            c["engineer"] = c["tower"] = c["reserve"] = 0
        if c["salvo"]:
            c["counter"] = 0
        super().economy()
        c["engineer"], c["tower"], c["reserve"], c["counter"] = save

    def fortify(self, team):
        c = self.cfg
        for i, pt in enumerate(self.wall_targets):
            if i in self.work_done or self.now > c["walltime"] + 24:
                continue
            uid = self.trench.get(i)
            guy = next((v for v in team if v["id"] == uid), None)
            if not guy:
                guy = nearest(
                    (
                        v
                        for v in team
                        if v["kind"] == "Rifle" and v["id"] not in self.used and not v.get("cooldown")
                    ),
                    pt,
                )
                if not guy:
                    continue
                self.trench[i] = uid = guy["id"]
            self.used.add(uid)
            if guy["order"] == "build_fort":
                continue
            if dist(guy["at"], pt) > 5 or self.now < c["walltime"]:
                if dist(guy["at"], pt) > 2.8:
                    self.move(guy, pt, "move", 1.6)
                continue
            if (
                self.cash < 260
                or self.now < self.retry_at.get(uid, -1)
                or guy.get("cooldown")
                or guy.get("emp")
            ):
                continue
            opts = sites("Turret", pt, radius=7, limit=16)

            def clear(p):
                if dist(guy["at"], p) > 8.7:
                    return False
                if any(dist(e["at"], p) < 3.4 for e in self.live + self.s["enemy"] if e["id"] != uid):
                    return False
                return all(self.ops.on_land([p[0] + x, p[1] + z]) for x in (-2, 0, 2) for z in (-2, 0, 2))

            choice = next((p for p in opts if clear(p)), None)
            if choice is not None:
                self.order(guy, "use", at=choice)
                self.note("fort", uid, choice)
                self.cash -= 260
                self.retry_at[uid] = self.now + 4
        for h in self.built:
            available = h.get("free_seats", 0)
            crew = sorted(
                (
                    u
                    for u in team
                    if u["kind"] in ("Rocket", "Rifle") and u["id"] not in self.used and gap(u, h) < 22
                ),
                key=lambda u: gap(u, h) - (8 if u["kind"] == "Rocket" else 0),
            )
            for u in crew[:available]:
                self.grouped["garrison", h["id"]].append(u["id"])
                self.used.add(u["id"])

    def danger_score(self, u, e):
        score = super().danger_score(u, e)
        if score < -90 or self.cfg["respect"] < 0:
            return score
        if self.cfg["respect"] and e["kind"] == "Rocket":
            score += 15 if self.cfg["respect"] == 1 else 26
        if self.cfg["respect"] == 2 and e.get("active"):
            score += 8
        if gap(u, e) > u.get("range", self.ops.stats[u["kind"]]["weapon"]["range"]) + 1.5:
            score -= 10
        return score

    def combat(self):
        c = self.cfg
        if not self.local or self.down or self.remote or self.sweep:
            return super().combat()
        team = [
            u for u in self.army if u["order"] not in ("board", "garrison", "rush", "dive", "salvo", "crush")
        ]
        self.fortify(team)
        if self.now < c["cover_seconds"] and (not self.immediate or c["arrest"] >= 2):
            rear = 0
            front = 0
            for u in team:
                k = u["kind"]
                uid = u["id"]
                if uid in self.used or k not in ("Rifle", "Rocket", "Tank", "Scout", "Skyguard"):
                    continue
                if k == "Scout" and c["escort"] and not self.hold:
                    self.used.add(uid)
                    self.sweep_car(u)
                    continue
                back = k in ("Rocket", "Skyguard")
                index = rear if back else front
                if back:
                    rear += 1
                else:
                    front += 1
                side = ((index + 1) // 2) * (1 if index % 2 else -1) * c["fan"] + c["bend"]
                lead = (-4 if back else -1) + min(4, side * side * 0.024)
                x, z = direction(self.home, self.enemy)
                pt = self.ops.bounds(
                    [self.centroid[0] + x * lead - z * side, self.centroid[1] + z * lead + x * side]
                )
                if any(dist(pt, a) < 3 for a in self.wall_targets):
                    pt = heading(pt, self.enemy, -3)
                self.used.add(uid)
                q = self.pick(u)
                if q and (
                    gap(u, q) < u.get("range", self.ops.stats[u["kind"]]["weapon"]["range"]) + 1.2
                    or k == "Rocket"
                    and gap(u, q) < 12.25
                    and not u.get("cooldown")
                    or self.immediate
                ):
                    self.fight(u, q)
                    continue
                if u.get("active") and k == "Rocket":
                    continue
                evade = self.ops.sidestep(self.s, u)
                if evade:
                    self.move(u, evade, "move")
                    continue
                if dist(u["at"], pt) > 2.4:
                    self.move(u, pt, "move")
                elif u["order"] not in ("stop", "hold") and not u.get("engaged"):
                    self.orders.append(dict(cmd="hold", units=[uid]))
        super().combat()

    def garrison(self, team):
        if self.local and self.works:
            return
        return super().garrison(team)


class Deployment(Fieldworks):
    """在适合前移的开局中选择第一座基地的展开点。"""

    def __init__(self, **options):
        super().__init__(**options)
        self.opened = False
        self.forward_goal = None
        self.early_sight = False

    def deploy(self):
        c = self.cfg
        if self.count["Base"]:
            self.opened = True
        if self.big or self.gale or self.opened or c["jump"] == 0 or self.now >= 17:
            return super().deploy()
        self.read_front()
        if not self.forward_goal:
            a = self.s["home"]
            d = self.enemy
            dx, dz = direction(a, d)
            self.forward_goal = self.ops.bounds(
                [
                    round(a[0] + dx * c["jump"] - dz * c["offset"]),
                    round(a[1] + dz * c["jump"] + dx * c["offset"]),
                ]
            )
        for u in self.live:
            if u["kind"] != "MCV":
                continue
            if dist(u["at"], self.forward_goal) > 4 and self.now < 11:
                self.move(u, self.forward_goal, "move", 1)
            else:
                self.ops.deploy(self.s, u, self.orders, self.forward_goal)

    def read_front(self):
        super().read_front()
        if self.cfg["jump"] and self.local and not self.opened and self.forward_goal:
            self.hub = self.forward_goal
        if self.cfg["jump"] and self.local and self.cfg["flip"] and self.refs and self.now < 100:
            self.centroid = heading(self.hub, self.enemy, self.cfg["wallpos"])
        if self.local and any(e["kind"] in ("Scout", "Tank", "Rocket", "Engineer") for e in self.contacts):
            self.early_sight = True

    def place(self, b):
        if self.local and self.cfg["contest"] and not self.refs:
            mine = min(
                (m for m in self.mines if not m["sea"]),
                key=lambda m: dist(m["pad"], self.enemy if self.cfg["contest"] == 2 else b["at"]),
            )
            self.mine_hint = mine["pad"]
        super().place(b)

    def buy(self, u, kind, keep=0):
        c = self.cfg
        if (
            self.local
            and c["sacrifice"]
            and not self.down
            and self.now < 55
            and self.count["Barracks"]
            and not self.sky
        ):
            if kind in ("Engineer", "Turret", "Plant") and self.income and not self.crisis:
                return False
            if kind in ("Rocket", "Rifle") and self.count["Rocket"] < 8 and self.cash >= 270:
                kind = "Rocket"
        return super().buy(u, kind, keep)

    def garrison(self, team):
        if self.local and self.cfg["flank"] and self.now < 65:
            for house in self.live + self.s["neutral"]:
                if house["kind"] != "House" or house.get("fort"):
                    continue
                candidates = [
                    u
                    for u in team
                    if u["id"] not in self.used and u["kind"] in ("Rocket", "Rifle") and gap(u, house) < 25
                ]
                for u in sorted(candidates, key=lambda u: gap(u, house))[
                    : min(3, house.get("free_seats", 0))
                ]:
                    self.grouped["garrison", house["id"]].append(u["id"])
                    self.used.add(u["id"])
        return super().garrison(team)


class Bot(Deployment):
    """维持矿线警戒，跟踪本方视野内的移动目标。"""

    def __init__(self, **params):
        super().__init__(**params)
        self.launched = False
        self.sightings = {}
        self.patrol = {}
        self.detected_at = {}
        self.first_intercept = {}
        self.watched_until = -1
        self.exposed_mine = None

    def act(self, s):
        if not s.get("blitz"):
            for v in s["enemy"]:
                if v["kind"] in (
                    "Scout",
                    "Engineer",
                    "MCV",
                    "Tank",
                    "Gunship",
                    "Bomber",
                    "Rocket",
                    "Flak",
                    "Sapper",
                ):
                    uid = v["id"]
                    at = v["at"]
                    t = s["seconds"]
                    old = self.sightings.get(uid)
                    prev = old[1] if old and t - old[2] <= 2 else at
                    self.sightings[uid] = (v["kind"], at, t, prev)
                    if uid not in self.detected_at:
                        self.detected_at[uid] = s["tick"]
            self.sightings = {i: x for i, x in self.sightings.items() if s["seconds"] - x[2] <= 30}
        commands = super().act(s)
        for a in commands:
            if a["cmd"] in ("attack", "crush") and a.get("target") in self.detected_at:
                self.first_intercept.setdefault(a["target"], s["tick"])
        return commands

    def read_front(self):
        super().read_front()
        c = self.cfg
        self.alert_target = None
        self.intercept = None
        self.focus_mine = None
        if not self.refs or not c["lookout"] or (not self.big and c["lookout"] < 3):
            return
        best = 0
        for uid, (kind, p, t, prev) in self.sightings.items():
            if self.now - t > c["cover_for"]:
                continue
            for r in self.refs:
                zone = self.mines[r["mine"]]["unload"]
                d = dist(zone, p)
                approaching = dist(zone, prev) > d + 0.015
                scout = kind in ("Scout", "Engineer", "Gunship", "Bomber")
                cutoff = (85 if self.big else 34) if scout else (35 if self.big else 25)
                if d > cutoff or not approaching and d > cutoff * 0.78:
                    continue
                rank = 88 - d - (self.now - t) * 2.7 + 8 * approaching + 7 * scout
                if rank > best:
                    self.alert_target = next((e for e in self.contacts if e["id"] == uid), None)
                    self.focus_mine = r
                    self.intercept = p
                    best = rank
        if self.focus_mine:
            self.watched_until = self.now + c["cover_for"]
            self.exposed_mine = self.focus_mine["id"]

    def deploy(self):
        super().deploy()
        c = self.cfg
        if self.big or self.gale or not c["escort_yard"] or self.packing or self.launched:
            return
        if self.now < c["escort_time"] or self.now > 108 or self.down or self.sky or self.s["holdings"] < 4:
            return
        if not self.count["Plant"] or not self.count["Barracks"] or not self.income:
            return
        for u in self.bases:
            uid = u["id"]
            if u["queue"] or u.get("sea") or u.get("emp") or hp(u) < 0.77:
                continue
            leg = [
                e
                for e in self.contacts
                if e["kind"] not in ("Sapper", "Hauler")
                and self.ops.enemies[e["kind"]]["resist"] <= 3
                and not e.get("sea")
                and not self.ops.enemies[e["kind"]]["air"]
                and gap(u, e) < 52
            ]
            if any(e["kind"] == "Sapper" and gap(u, e) < 28 for e in self.contacts):
                continue
            if c["escort_yard"] == 1 and not leg:
                continue
            if c["escort_yard"] == 2 and not leg and len(self.army) < 4:
                continue
            if c["escort_yard"] == 3 and not (
                self.hold or self.hotspots or self.now - self.oldest_sight < 12 and len(self.army) <= 6
            ):
                continue
            pt = nearest(leg, u["at"])["at"] if leg else self.enemy
            dest = heading(u["at"], pt, min(c["escort_range"], dist(pt, u["at"])))
            if not self.ops.on_land(dest):
                continue
            self.order(u, "use")
            self.packing.add(uid)
            self.journey[uid] = (dest, self.now + 23)
            self.ram[uid] = self.now + 32
            self.bases = [b for b in self.bases if b["id"] != uid]
            self.launched = True
            self.last_scuttle = self.last_expand = self.now
            self.note("mobile-flank", uid, dest)
            break

    def picket_line(self):
        c = self.cfg
        r = self.focus_mine
        if not c["lookout"] or not self.refs or not self.big and c["lookout"] < 3:
            return
        if not r and c["lookout"] >= 2 and self.big and self.now < 185 and len(self.army) >= 7:
            r = nearest(self.refs, self.home)
        if (
            not r
            or self.down
            or self.forward >= 5
            and not self.alert_target
            or self.facing_rout
            or len(self.raiders) > 2
        ):
            return
        mine = self.mines[r["mine"]]
        zone = mine["unload"]
        pt = self.intercept or self.enemy
        point = heading(zone, pt, min(dist(zone, pt), c["post"] * 3 + 3))
        enemy = self.alert_target
        air = bool(enemy and self.ops.enemies[enemy["kind"]]["air"])
        count = min(3, c["sentries"] + (1 if self.focus_mine else 0))
        # Keep the same sentries if they survived. A decoy must not reset the
        # march for the main group or draw the picket far past the loading lane.
        crew = []
        for u in self.army:
            if u["kind"] not in ("Rocket", "Rifle", "Tank", "Flak", "Scout", "Skyguard", "Gunship") or u[
                "order"
            ] in ("garrison", "rush", "crush", "board", "dive", "salvo", "build_fort"):
                continue
            if dist(u["at"], zone) > (78 if self.big else 28):
                continue
            if enemy and not can_damage(self.ops.stats[u["kind"]], enemy, self.ops.enemies):
                continue
            prior = self.patrol.get(u["id"]) == r["id"]
            priority = (
                0
                if air
                else 13
                if u["kind"] == "Rocket"
                else 7
                if u["kind"] == "Tank"
                else -10
                if u["kind"] == "Scout"
                else 0
            )
            crew.append((dist(u["at"], point) - 10 * prior - priority, u["id"], u))
        sentries = {}
        for _, uid, u in sorted(crew)[:count]:
            sentries[uid] = r["id"]
            self.used.add(uid)
            evade = self.ops.sidestep(self.s, u)
            if evade:
                self.move(u, evade, "move")
                continue
            q = self.pick(u)
            if enemy and (
                gap(u, enemy) < u.get("range", self.ops.stats[u["kind"]]["weapon"]["range"]) + 3.2
                or dist(enemy["at"], zone) < 13
            ):
                q = enemy
            if q and (
                gap(q, u) < u.get("range", self.ops.stats[u["kind"]]["weapon"]["range"]) + 2.5
                or dist(q["at"], zone) < 14
            ):
                self.fight(u, q)
                continue
            if dist(u["at"], point) > 3:
                self.move(u, point)
            elif u["order"] not in ("hold", "stop") and not u.get("engaged"):
                self.orders.append(dict(cmd="hold", units=[uid]))
        self.patrol = sentries
        if (
            c["lure"]
            and self.hold
            and not self.scare
            and len(self.hotspots) <= 1
            and self.now > 25
            and crew
            and self.income
        ):
            self.hold = False
            self.crossing = []

    def fight(self, u, e):
        if u["kind"] == "Sapper" and (
            e["kind"] == "Sub"
            or not self.ops.on_land(e["at"])
            or self.ops.island(e["at"]) != self.ops.island(u["at"])
        ):
            if can_damage(self.ops.stats[u["kind"]], e, self.ops.enemies):
                self.attack(u, e)
            return
        super().fight(u, e)

    def combat(self):
        self.picket_line()
        super().combat()
