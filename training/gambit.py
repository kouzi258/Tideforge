"""Opponent generator for attacks on starting economy, flanks, and late pivots."""

from commander import Commander
from operations import relative, can_damage
from math import dist
from botkit import sites

BOOK = {
    "assault": ("Barracks Barracks Refinery Plant Turret Factory", "Rifle Rocket Rocket Rifle"),
    "infantry": ("Barracks Refinery Plant Barracks Turret", "Rocket Rifle Rocket Rocket"),
    "air": ("Refinery Plant Airfield Barracks Turret", "Gunship Gunship Gunship Rocket"),
    "armor": ("Refinery Plant Factory Barracks Turret", "Scout Tank Tank Rocket"),
    "wall": ("Refinery Barracks Plant Turret Turret Factory", "Rocket Rocket Rifle Scout"),
    "boom": ("Refinery Plant Barracks Refinery Factory Turret", "Rocket Rifle Scout"),
    "take": ("Refinery Barracks Plant Turret Airfield", "Engineer Rocket Engineer Rifle Gunship"),
    "raid": ("Refinery Barracks Plant Factory", "Rifle Rifle Rocket Scout Scout"),
    "capture": ("Barracks Refinery Plant Turret Factory", "Engineer Engineer Rocket Rifle Scout"),
    "sapper": ("Barracks Refinery Plant Turret", "Sapper Sapper Rocket Rifle"),
    "tech": ("Refinery Plant Barracks Turret Factory Academy", "Rocket Skyguard Gun"),
}


class Bot(Commander):
    def __init__(self, book="raid", start=8, lane=0, objective="mine", home=0, stance=0):
        super().__init__()
        self.book = book
        self.start = start
        self.lane = lane
        self.objective = objective
        self.defend = home
        self.stance = stance
        self.crossed = set()
        self.planned = {}
        self.journey = {}
        self.placements["Barracks"] = (10 + home * 4, lane * 0.4)

    def plan(self, s):
        build, mix = BOOK[self.book]
        if s["seconds"] > 160:
            mix += " Skyguard Rocket Tank Gunship"
            if self.counts["Airfield"]:
                mix = "Gunship Gunship " + mix
        return (
            build.split() + ["Plant", "Airfield", "Factory", "Academy", "Sam", "Lab"],
            mix.split(),
            0,
            self.start,
            7,
        )

    def combat(self, s, orders, first_wave, interval):
        if s["seconds"] > 200 and self.book != "capture":
            return super().combat(s, orders, first_wave, interval)
        team = [
            u
            for u in s["own"]
            if u["ready"] and not u.get("aboard") and self.stats.get(u["kind"], {}).get("military")
        ]
        contacts = s["enemy"]
        goal = s["enemy_home"]
        mine = min(s["mines"], key=lambda m: dist(goal, m["pad"]))
        p = mine["load"] if self.objective == "mine" else goal
        if self.ops.visited and self.ops.sites:
            p = self.ops.anchor
        midpoint = [(a + b) * 0.5 for a, b in zip(s["home"], goal)]
        via = relative(s, midpoint, 0, self.lane * (2.3 if s["map"] == "strait" else 1))
        now = s["seconds"]
        stations = self.ops.book["stations"]
        for j, u in enumerate(team):
            pos = u["at"]
            uid = u["id"]
            k = u["kind"]
            if u["order"] in ("rush", "dive", "crush", "salvo"):
                continue

            def walk(pt, cmd="advance"):
                pt = self.ops.bounds(pt)
                if u["order"] != cmd or dist(pt, u.get("dest", pos)) > 3:
                    orders.append(dict(cmd=cmd, at=pt, units=[uid]))

            if k == "Engineer":
                if u["order"] == "engineer":
                    continue
                if self.book == "take":
                    if uid not in self.planned:
                        self.planned[uid] = sorted(stations, key=lambda x: dist(x, pos))[
                            len(self.planned) % len(stations)
                        ]
                    dest = self.planned[uid]
                    target = next(
                        (
                            e
                            for e in s["neutral"] + contacts
                            if e["kind"] == "Station" and dist(e["at"], dest) < 2
                        ),
                        None,
                    )
                else:
                    target = min(
                        (
                            e
                            for e in contacts
                            if e["kind"] in ("Refinery", "Barracks", "Plant", "Factory", "Airfield")
                        ),
                        key=lambda e: dist(pos, e["at"]),
                        default=None,
                    )
                    dest = mine["pad"]
                if target:
                    orders.append(dict(cmd="engineer", units=[uid], target=target["id"]))
                else:
                    walk(dest, "move")
                continue
            nearby = [
                e
                for e in contacts
                if dist(pos, e["at"]) <= 14 and can_damage(self.stats[k], e, self.enemy_stats)
            ]

            def score(e):
                a = e["kind"]
                value = 14 if a in ("Rocket", "Rifle", "Tank", "Scout", "Gunship", "Engineer", "Turret") else 4
                if self.objective == "mine" and a in ("Hauler", "Refinery"):
                    value = 27 if a == "Hauler" else 19
                if self.objective == "power" and a in ("Plant", "Barracks", "Airfield"):
                    value = 20
                if self.objective == "yard" and a in ("Base", "MCV"):
                    value = 25
                return value - dist(e["at"], pos) * 1.15 - 4 * e["hp"] / e["max_hp"]

            e = max(nearby, key=score, default=None)
            if e:
                gap = dist(e["at"], pos)
                if not u.get("cooldown"):
                    if k in ("Rocket", "Gunship") or k == "Rifle" and s["faction"] == "gale":
                        orders.append(dict(cmd="use", actor=uid))
                    if (
                        k == "Tank"
                        and s["faction"] == "seawall"
                        and self.enemy_stats[e["kind"]]["infantry"] != u.get("alternate", False)
                    ):
                        orders.append(dict(cmd="use", actor=uid))
                    if k == "Sapper":
                        orders.append(dict(cmd="use", actor=uid, target=e["id"]))
                        continue
                if k == "Tank" and self.stance and e.get("resist", 99) <= u.get("crush", 0) and gap < 7:
                    orders.append(dict(cmd="crush", units=[uid], target=e["id"]))
                    continue
                if e["id"] != u.get("target") or u["order"] != "attack":
                    orders.append(dict(cmd="attack", target=e["id"], units=[uid]))
                continue
            if now < self.start and (k != "Scout" or not self.stance):
                loc = relative(s, s["home"], 4 + self.defend * 3, (-6 if self.stance else 3) + j % 4)
                if dist(pos, loc) > 3:
                    walk(loc)
                continue
            if (
                self.lane
                and uid not in self.crossed
                and now < self.start + (63 if s["map"] == "strait" else 18)
            ):
                if dist(pos, via) > 7:
                    walk(via, "move")
                    continue
                self.crossed.add(uid)
            if dist(pos, p) < 7 and not e:
                p = self.ops.anchor
            walk(p)
