"""Two optional, seat-local Helm experiments. No simulator or data files opened here."""

from math import dist

from Helm import Bot as HelmBot
from strongpoint import BUSY, INDIRECT, MOBILE, fixed_arc


BATTERIES = ("House", "Turret", "Bastion", "Citadel", "Sam")
LONG = ("Mortar", "Marksman")
MANOEUVRES = ("move", "attack", "advance", "patrol")


def direct(stats, armor):
    return stats["weapon"]["vs"].get(armor, {}).get("direct", 0)


class BastionMixin:
    """Put before Helm in the MRO. Names are kept separate from Helm options."""

    def __init__(self, *args, drop_guard=True, house_guard=True, **opts):
        super().__init__(*args, **opts)
        self.drop_guard = bool(drop_guard)
        self.house_guard = bool(house_guard)
        self._posts = {}
        self._last_foot = {}
        self._windows = {}
        self._pending_drop = None
        self._drops = []
        self._drop_recheck = -1.
        self._bastion_log = {}

    def act(self, s):
        if not (self.drop_guard or self.house_guard) or s.get("blitz"):
            return super().act(s)
        now = s["seconds"]
        self._observe_posts(s, now)
        if self.drop_guard and (self._pending_drop or self._drops):
            self._watch_drop(s, now)
        orders = super().act(s)
        if self.drop_guard:
            for i, q in enumerate(orders):
                if q.get("cmd") == "support" and q.get("protocol") == "drop":
                    return self._choose_drop(s, orders, i, now)
        return orders

    def _report(self, now, event, *values):
        if now - self._bastion_log.get(event, -999) >= 6:
            self._bastion_log[event] = now
            self.intel_log(event, *values)

    def _observe_posts(self, s, now):
        # Contacts, including legal marks, are usable intel. Marks alone never
        # authorize support placement. Do not use enemy passengers or orders.
        visible = {v["id"]: v for v in s["enemy"]}
        for row in (s["own"], s["neutral"]):
            for v in row:
                self._posts.pop(v["id"], None)
                self._windows.pop(v["id"], None)
        for uid, (k, _, t) in list(self._posts.items()):
            if now - t > (48 if k == "House" else 72):
                self._posts.pop(uid)
                self._windows.pop(uid, None)
        for evidence in self._windows.values():
            for key, (_, until) in list(evidence.items()):
                if key in visible or now > until:
                    del evidence[key]
        for uid, v in visible.items():
            k, p = v["kind"], v["at"]
            if k not in BATTERIES:
                continue
            self._posts[uid] = (k, p, now)
            if k != "House" or not v.get("in_vision"):
                continue
            evidence = self._windows.setdefault(uid, {})
            # A missing infantryman beside an occupied house is a clue, not
            # proof. Forget on reappearance or timeout. No hidden crew IDs.
            for key, (kind, at, t) in self._last_foot.items():
                if key not in visible and 0 < now-t <= 1.2 and dist(p, at) <= 5.6:
                    evidence[key] = (kind, now+27.)
            # Only exposed samples are available. A low outbound arc near
            # a window suggests a mortar. A crossing shell may fool us briefly.
            for trail in s.get("trails", ()):
                pts = trail["samples"]
                if trail["kind"] != "arc" or len(pts) < 2:
                    continue
                near = dist(pts[-1][:2], p)
                if (1.4 <= near <= 4.6 and pts[-1][2] <= 4.5 and
                        dist(pts[0][:2], p) > near+.12 and pts[0][2] > pts[-1][2]):
                    evidence[None] = ("Mortar", now+10.)
        self._last_foot = {uid: (v["kind"], v["at"], now)
                           for uid, v in visible.items()
                           if v["kind"] in LONG and v.get("in_vision")}

    def _house_arc(self, uid, armor, now):
        enemy = self.ops.enemies
        # Unknown crew: a modest cushion for soft targets, not the longest
        # hypothetical range on every route. Only extend vs susceptible armor.
        radius = fixed_arc(enemy, "House") + (.9 if armor in ("Cloth", "Light") else 0.)
        for kind, until in self._windows.get(uid, {}).values():
            if now <= until and direct(enemy[kind], armor):
                radius = max(radius, enemy[kind]["weapon"]["range"] + 3)
        return radius

    def _watch_drop(self, s, now):
        # The referee returns one result per *final* order in the same order.
        if self._pending_drop:
            index, rec = self._pending_drop
            replies = s.get("results", ())
            if index < len(replies) and replies[index].get("ok"):
                self._drops.append(rec)
            self._pending_drop = None
        self._drops = [r for r in self._drops if now-r["t"] <= 215]
        if not self._drops:
            return
        rec = self._drops[-1]
        age = now-rec["t"]
        if age > 21 or rec["lost"]:
            return
        # Landing warning lasts 56 ticks (2.8 s). Count only new reinforcement
        # IDs near the landing. Boarding a carrier/house does not count as loss.
        alive = {u["id"]: u for u in s["own"] if u.get("reinforcement")}
        if age <= 6:
            rec["squad"].update(i for i, u in alive.items()
                                if i not in rec["old"] and dist(u["at"], rec["at"]) < 12)
        if age >= 6 and len(rec["squad"]) >= 3 and len(rec["squad"] & alive.keys()) <= 1:
            rec["lost"] = True
            self._report(now, "drop-loss", rec["at"])

    def _drop_risk(self, pt, threats, now, air_only):
        risk = 0.
        for rec in self._drops:
            if dist(pt, rec["at"]) < 19 and now-rec["t"] <= 215:
                risk += 6. if rec["lost"] else 2.
        for kind, center, radius, power, aa in threats:
            d = dist(pt, center)
            if d <= radius + 3.5:
                risk += power * (1 if d <= radius+2.5 else .6)
                # Drop has no plane. AA instead reduces prospective air cover.
                if aa and air_only:
                    risk += 1.2
        return risk

    def _drop_threats(self, s, now):
        enemy = self.ops.enemies
        threats = []
        for uid, (kind, p, t) in list(self._posts.items()):
            if kind == "House":
                threats.append((kind, p, self._house_arc(uid, "Cloth", now), 6., False))
                continue
            if t < now and uid not in self.ops.sites:
                # Helm's own vision probe or recapture cleared the old site.
                self._posts.pop(uid)
                continue
            power = {"Turret": 6., "Bastion": 7., "Citadel": 9., "Sam": 0.}[kind]
            threats.append((kind, p, enemy[kind]["weapon"]["range"], power, kind == "Sam"))
        for v in s["enemy"]:
            kind = v["kind"]
            if kind in BATTERIES or not v["ready"] or kind not in enemy:
                continue
            stats = enemy[kind]
            aa = direct(stats, "Air") or direct(stats, "ArmoredAir")
            hit = direct(stats, "Cloth")
            if hit or aa:
                power = min(3., .7+hit/110) if hit else 0.
                threats.append((kind, v["at"], stats["weapon"]["range"], power, bool(aa)))
            if kind in ("MCV", "Hauler", "Tank", "Siege"):
                threats.append((kind, v["at"], 4., 3., False))
        return threats

    def _choose_drop(self, s, orders, index, now):
        q = orders[index]
        hub = q["at"]
        if now < self._drop_recheck:
            return orders[:index] + orders[index+1:]
        threats = self._drop_threats(s, now)
        allies = [u for u in s["own"] if u["ready"] and not u.get("aboard") and
                  self.ops.stats.get(u["kind"], {}).get("military") and dist(u["at"], hub) <= 32]
        ground = [u["at"] for u in allies if not self.ops.stats[u["kind"]]["air"]]
        targets = [v for v in s["enemy"] if v.get("in_vision") and dist(v["at"], hub) <= 28
                   and v["kind"] in ("Plant", "Hauler", "Refinery", "Engineer", "Gun", "Mortar", "Sam")]
        # Keep the original cast when safe. Only use real currently friendly
        # locations and contacts with a visible *coordinate* for alternatives.
        candidates = [u["at"] for u in allies] + [v["at"] for v in targets]
        if any(u["at"] == hub and u["ready"] and not u.get("aboard") for u in s["own"]):
            candidates.insert(0, hub)
        best, score = None, -999.
        seen = set()
        for p in candidates:
            if tuple(p) in seen or not self.ops.on_land(p):
                continue
            seen.add(tuple(p))
            backup = sum(dist(p, a) < 11 for a in ground)
            risk = self._drop_risk(p, threats, now, not backup)
            if p == hub and risk < 2.:
                best = p
                break
            value = any(dist(p, v["at"]) <= 9 for v in targets)
            if risk >= 3.5 or (not value and (not backup or dist(hub, p) > 17)):
                continue
            utility = min(2, backup) + 2*value - risk - .09*dist(hub, p)
            if utility > score:
                best, score = p, utility
        if best is None:
            self._report(now, "drop-hold", list(hub))
            self._drop_recheck = now+1.25
            return orders[:index] + orders[index+1:]
        if best != hub:
            self._report(now, "drop-shift", list(hub), list(best))
            orders = orders[:index] + [dict(q, at=list(best))] + orders[index+1:]
        self._pending_drop = (index, dict(t=now, at=list(best), lost=False, squad=set(),
                              old={u["id"] for u in s["own"] if u.get("reinforcement")}))
        return orders

    def route_around(self, s, commands, c):
        out = super().route_around(s, commands, c)
        if not self.house_guard:
            return out
        houses = [(key, p) for key, (kind, p, _) in c["forts"].items()
                  if kind == "House" and key in self._posts]
        if not houses or len(out) >= 64:
            return out
        return self._outer_ring(s, out, c, houses)

    def _outer_ring(self, s, commands, c, houses):
        # Preserve Helm's ordinary tower/house pass and breach decisions.
        # Only inspect the extra band of exposure that its 12.2 estimate misses.
        now = s["seconds"]
        blocked, plans, change, breach = set(), {}, {}, {}
        for q in commands:
            for uid in q.get("units", ()):
                if q["cmd"] not in MANOEUVRES or q.get("queue") or uid in plans:
                    blocked.add(uid)
                else:
                    plans[uid] = q
        team = [u for u in s["own"] if u["ready"] and u["kind"] in MOBILE+INDIRECT and not u.get("aboard")]
        base = fixed_arc(self.ops.enemies, "House")
        for u in team:
            uid, p, kind = u["id"], u["at"], u["kind"]
            if (uid in blocked or u.get("emp") or u.get("rooted") or
                    u.get("queued_orders") or u.get("order") in BUSY):
                continue
            q = plans.get(uid, {})
            action = q.get("cmd", u.get("order"))
            if action not in MANOEUVRES:
                continue
            target = self.ops.contact.get(q.get("target", u.get("target")))
            goal = q.get("at") or (target["at"] if target else u.get("dest", p))
            armor = self.ops.stats[kind]["armor"]
            for key, center in houses:
                r = self._house_arc(key, armor, now)
                d = dist(p, center)
                if r <= base or d > r+4. or d < base-1.:
                    continue
                gap = self.segment_gap(p, goal, center)
                if gap > r+.75 or (dist(goal, center) > d+.3 and gap >= d-.15 and dist(goal, center) >= r+1):
                    continue
                if d > r+.5 and ((target and dist(p, target["at"]) <= u.get("range", 0)+.3)
                                 or (kind in INDIRECT and u.get("range", 0) > r+1.5)):
                    continue
                if key not in breach:
                    breach[key] = self.breach_strength(team, self.ops.contact.get(key), "House", center, c["forts"])
                if breach[key]:
                    continue
                v = self.bypass_point(u, center, r, key, goal, now, c)
                if not v:
                    continue
                # Limit the first leg, not the final angle. Rejecting a long
                # turn altogether would walk straight through the outer band.
                step = dist(p, v)
                if step > 6.5:
                    leg = [x+(y-x)*6.5/step for x, y in zip(p, v)]
                    if (self.ops.accessible(u, leg) and dist(leg, center) >= min(d+1., r+.8)
                            and all(i == key or dist(leg, a) > fixed_arc(self.ops.enemies, k)+2.3
                                    for i, (k, a, _) in c["forts"].items())):
                        v = leg
                if d > r and dist(p, v)+dist(v, goal)-dist(p, goal) > 14.:
                    continue
                if (u.get("order") == "move" and u.get("moving") and
                        dist(u.get("dest", p), v) < 2 and not q):
                    continue
                change[uid] = v
                self._report(now, "house-margin", key, kind, round(r, 2))
                break
            if len(commands)+len(change) >= 64:
                break
        if not change:
            return commands
        kept = []
        for q in commands:
            ids = q.get("units", ())
            remaining = [uid for uid in ids if uid not in change]
            if not ids or len(remaining) == len(ids):
                kept.append(q)
            elif remaining:
                kept.append(dict(q, units=remaining))
        return kept + [dict(cmd="move", units=[uid], at=pt) for uid, pt in change.items()]


class Bot(BastionMixin, HelmBot):
    pass
