"""Independent adversarial openings using the old economy. Parameters never see the opponent identifier."""

from Breaker import Bot as Breaker
from math import dist
from operations import direction, can_damage
from botkit import sites


def step(a, b, amount):
    return [x + amount * d for x, d in zip(a, direction(a, b))]


class Bot(Breaker):
    def __init__(self, stance=0, roll=0, raid=True, paint=False, sell=0, launch=55, air=0):
        super().__init__()
        self.stance = stance
        self.roll = roll
        self.raid = raid
        self.paint = paint
        self.sell = sell
        self.launch = launch
        self.air = air
        self.homebase = None
        self.zone = None
        self.out = False
        self.ever = False
        self.garrisoned = set()
        self.ward = set()
        self.back = 0
        self.evacuated = set()
        self.early = None

    def deploy(self):
        if self.homebase is None:
            self.homebase = self.s["home"]
            self.zone = min(self.ops.book["towns"], key=lambda p: dist(self.homebase, p))
            self.mine = min(self.s["mines"], key=lambda m: dist(m["pad"], self.enemy))
            self.early = min(self.s["mines"], key=lambda m: dist(m["pad"], self.homebase))
        livebase = [u for u in self.live if u["kind"] == "Base"]
        self.ever = self.ever or bool(livebase)
        if (
            self.roll
            and not self.out
            and self.primary_income
            and self.count["Plant"]
            and self.now > self.launch
        ):
            for b in livebase:
                if b["queue"]:
                    continue
                self.order(b, "use")
                self.out = True
                self.back = self.now + (95 if self.big else 41)
                return
        for u in self.live:
            if u["kind"] != "MCV":
                continue
            p = u["at"]
            if self.out and self.now < self.back:
                targets = [
                    e
                    for e in self.s["enemy"]
                    if e["kind"] in ("Rocket", "Rifle", "Scout", "Tank", "Mortar", "Engineer", "Hauler")
                    and not e.get("sea")
                    and dist(p, e["at"]) < 16
                ]
                if targets and u["hp"] > 900:
                    t = min(
                        targets, key=lambda e: dist(p, e["at"]) - (5 if e["kind"] in ("Rocket", "Tank") else 0)
                    )
                    if u.get("target") != t["id"]:
                        self.grouped["crush", t["id"]].append(u["id"])
                    continue
                if self.roll == 1:
                    pt = step(self.zone, self.enemy, 6)
                else:
                    pt = self.mine["load"]
                if dist(p, pt) > 7 and u["hp"] > 1050:
                    self.move(u, pt, "move")
                    continue
                self.back = self.now - 1
            if self.stance in (1, 3) and not self.ever:
                goal = step(self.early["pad"], self.zone, 13)
                if dist(p, goal) > 5 and self.now < 16:
                    self.move(u, goal, "move")
                    continue
            self.ops.deploy(self.s, u, self.orders)

    def economy(self):
        reserve = set()
        if self.paint and self.now < 115:
            for b in self.live:
                if (
                    b["kind"] == "Barracks"
                    and not b["queue"]
                    and self.count["Engineer"] + self.pending["Engineer"] < 2
                    and self.buy(b, "Engineer")
                ):
                    reserve.add(b["id"])
        if self.sell:
            for b in self.live:
                if (
                    not b.get("can_sell")
                    or b["kind"] in ("Base", "Refinery", "Barracks")
                    or b.get("queue")
                    or self.s["holdings"] < 3
                ):
                    continue
                threatened = any(
                    dist(e["at"], b["at"]) < 12 and self.ops.enemies.get(e["kind"], {}).get("military")
                    for e in self.s["enemy"]
                )
                if threatened and b["hp"] / b["max_hp"] < 0.45:
                    self.order(b, "sell")
                    reserve.add(b["id"])
                    self.evacuated.add(b["id"])
                    break
        original = self.live
        self.live = [u for u in original if u["id"] not in reserve]
        super().economy()
        self.live = original

    def claim(self):
        if not self.paint or self.now > 180:
            return super().claim()
        for u in self.live:
            if u["kind"] != "Engineer" or u["order"] == "engineer":
                continue
            choices = [v for v in self.s["enemy"] if v.get("keeps_in_play") and v["kind"] != "MCV"]
            if choices:
                prize = min(choices, key=lambda v: dist(u["at"], v["at"]) - 9 * (v["kind"] == "Refinery"))
                self.grouped["engineer", prize["id"]].append(u["id"])
            else:
                self.move(u, self.mine["unload"], "move")

    def combat(self):
        if self.now > 230:
            return super().combat()
        army = self.army
        handled = set()
        near = [
            h
            for h in self.s["own"] + self.s["neutral"]
            if h["kind"] == "House" and dist(h["at"], self.zone) < 2
        ]
        if self.stance and self.now < 95:
            for u in army:
                if (
                    u["kind"] not in ("Rifle", "Rocket")
                    or len(self.ward) >= self.stance * 2
                    and u["id"] not in self.ward
                ):
                    continue
                self.ward.add(u["id"])
                handled.add(u["id"])
                if u["order"] == "garrison":
                    continue
                if near and near[0].get("free_seats", 6) > 0:
                    self.grouped["garrison", near[0]["id"]].append(u["id"])
                elif not near and dist(u["at"], self.zone) > 7:
                    self.move(u, self.zone)
                else:
                    handled.discard(u["id"])
        if self.raid:
            for u in army:
                if u["kind"] not in ("Scout", "Gunship"):
                    continue
                handled.add(u["id"])
                d = lambda v: dist(u["at"], v["at"])
                heavy = [
                    v
                    for v in self.s["enemy"]
                    if v["kind"] in ("Rocket", "Turret", "Flak", "Tank") and d(v) < 11
                ]
                targets = [
                    v for v in self.s["enemy"] if v["kind"] in ("Hauler", "Engineer", "Refinery") and d(v) < 16
                ]
                if heavy and u["hp"] / u["max_hp"] < 0.5:
                    self.move(u, step(u["at"], min(heavy, key=d)["at"], -17), "move")
                elif targets:
                    self.attack(u, min(targets, key=d))
                elif self.now < 90:
                    self.move(u, self.mine["load"], "move")
                else:
                    handled.discard(u["id"])
        self.army = [u for u in army if u["id"] not in handled]
        super().combat()
        self.army = army
