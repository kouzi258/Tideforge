"""Seat-local evidence available immediately before Helm commits a yard.

All distances use the current map, contacts have bounded lifetimes, and a
predicted raid destination is never itself counted as an enemy sighting.
"""

from math import dist, isfinite


FEATURES = [
    "decision_time", "coastal_detour", "yard_health", "claim_eta", "seconds_saved",
    "working_mines", "claim_funding", "power_in_transit", "yard_replacement",
    "income_edge_est", "cash_edge_est", "unscouted_share", "industry_age",
    "raid_economy_seen", "raid_pad_checked", "hauler_trace", "open_hauler",
    "lane_wall", "retiring_screen", "yard_elsewhere", "raid_batteries",
    "raid_mobile_fire", "sapper_trace", "raid_support",
    "home_pressure", "home_cover", "counterattack_edge_est",
    "claim_checked", "claim_centrality", "claim_route_fire", "claim_landing_fire",
    "claim_support", "claim_garrison", "enemy_access", "nearby_supply",
]

_TOWERS = ("Turret", "Bastion", "Citadel", "House")
_SCREEN = ("Scout", "Rifle", "Rocket", "Tank", "Flak", "Sapper")


def _edge(a, b, scale):
    return (a-b) / max(1., abs(a)+abs(b)+scale)


def _fade(age, ttl):
    return max(0., 1.-max(0., age)/ttl)


def _fire(weapon, armor):
    hit = weapon["vs"].get(armor, {}).get("direct", 0)
    return hit * max(1, weapon.get("guns", 1)) / max(.2, weapon["interval"])


def features(bot, yard, plan, original, offer):
    """Return fixed-order floats in [-1, 1]. No orders, queries or state writes."""
    ops, now = bot.ops, bot.now
    ours, theirs = ops.stats, ops.enemies
    start, raid, point = yard["at"], plan["raid"], offer["point"]
    mine = next(m for m in bot.mines if m["mine"] == offer["mine"])
    pad = mine["pad"]
    span = max(1., bot.span)
    coast = original == "coast" and dist(start, raid) >= .4*span
    legs = [start, plan["seam"], plan["port"], raid] if coast else [start, raid]
    path = tuple(zip(legs, legs[1:]))
    moving = ours["MCV"]
    speed_key = "speed_strait" if bot.big else "speed_bay"
    speed = max(1., yard.get("travel_speed") or moving.get(speed_key, moving["speed"]))
    raid_eta = sum(dist(a, b) for a, b in path) / speed
    eta = offer.get("distance", dist(start, point)) / speed

    # A deployed yard stops contributing power during travel. Count its
    # production again at landing, and budget only completed income cycles.
    power = bot.wealth["power"] - bot.wealth["used"]
    transit = power - (ours["Base"]["power"] if yard["kind"] == "Base" else 0)
    horizon = min(63., eta+7.)
    funds = bot.cash + int(horizon//10)*250*bot.income + int(horizon//5)*30*bot.supply
    cost = ours["Refinery"]["cost"]
    if transit+ours["Base"]["power"]+ours["Refinery"]["power"] < 0 and not bot.pending.get("Plant"):
        cost += ours["Plant"]["cost"]
    cost = offer.get("cost", cost)
    funds = offer.get("funds", funds)
    insured = float(bot.any_yard > 1 or bool(bot.pending.get("MCV")))
    if not insured and any(u["kind"] == "Factory" and not u.get("emp") for u in bot.live):
        insured = .8*min(1., funds/max(1., moving["cost"]))

    def checked(m):
        return _fade(now-bot.surveyed.get(m["mine"], -1000.), 50.)

    probe = min(bot.mines, key=lambda m: dist(m["pad"], raid))
    surveyed = checked(probe) if dist(probe["pad"], raid) < 24 else 0.
    seen = truck = wall = moved = enemy_access = sapper = 0.
    battery = active = road = landing = 0.
    for uid, (kind, p, t, health, sea) in bot.roster_seen.items():
        age = now-t
        if age > 110:
            continue
        spec = theirs.get(kind)
        if not spec:
            continue
        fixed = kind in _TOWERS
        # Helm clears a static site when we re-observe the empty tile.
        if spec.get("class") == "building" and kind not in ("House", "Wall") and uid not in ops.sites:
            continue
        weight = _fade(age, 95 if fixed or spec.get("class") == "building" else 18)
        if not weight:
            continue
        near = dist(p, raid)
        if kind in ("Refinery", "Barracks", "Factory", "Airfield") and near < 22:
            seen = max(seen, weight * (1. if kind == "Refinery" else .65))
        if kind in ("MCV", "Base", "Barracks", "Factory", "Airfield"):
            enemy_access = max(enemy_access, weight*_fade(dist(p, pad), .62*span))
        if kind in ("MCV", "Base"):
            moved = max(moved, weight*min(1., near/(.36*span)))
        if kind == "Hauler" and near < 22 and not sea:
            truck = max(truck, weight)
        if kind == "Wall" and near < 14:
            wall = max(wall, _fade(age, 30))
        if not fixed and not spec.get("military"):
            continue
        # Occupants are private. Use the same AT-infantry prior as Helm.
        w = theirs["Rocket"]["weapon"] if kind == "House" else spec["weapon"]
        reach = w["range"] + (3 if kind == "House" else 0)
        along = min(bot.segment_gap(a, b, p) for a, b in path)
        if kind == "Sapper" and not sea and along < 20:
            sapper = max(sapper, weight)
        margin = 4. if fixed else 12.
        factor = weight*(.5+.5*health)
        damage = _fire(w, moving["armor"]) * factor
        if along < reach+margin:
            if fixed:
                battery += damage
            else:
                active += damage
        if bot.segment_gap(start, point, p) < reach+margin:
            road += damage
        if min(dist(p, point), dist(p, pad)) < reach+margin:
            landing += factor*max(_fire(w, ours["Base"]["armor"]), _fire(w, ours["Hauler"]["armor"]))

    # Only current visual contacts can confirm an exposed hauler. A light
    # screen falling back toward the objective is a cue, not proof of a trap.
    prey = retreat = 0.
    for v in bot.s["enemy"]:
        if not v.get("in_vision") or v.get("sea") or not v.get("ready"):
            continue
        k, p = v["kind"], v["at"]
        if (k == "Hauler" and dist(p, raid) <= 22 and not v.get("anchored")
                and theirs[k]["resist"] <= moving["crush"]):
            if bot.blocked_lane(v):
                wall = 1.
            else:
                prey = 1.
        if k not in _SCREEN or dist(p, start) > 48:
            continue
        dx, dz = ops.incoming.get(v["id"], (0., 0.))
        away = ((p[0]-start[0])*dx + (p[1]-start[1])*dz)/max(.1, dist(start, p))
        toward = ((raid[0]-p[0])*dx + (raid[1]-p[1])*dz)/max(.1, dist(p, raid))
        retreat = max(retreat, min(away, toward))

    # Estimate cover by units that can reach each objective in time. Do not
    # count packed passengers, future purchases or AA-only units as escorts.
    raid_help = claim_help = cover = posts = army = 0.
    for u in bot.live:
        if (u.get("emp") or u.get("aboard") or u.get("flight", "ready") != "ready"
                or u.get("rounds") == 0):
            continue
        k, p = u["kind"], u["at"]
        if k in _TOWERS:
            weight = min(1., len(u.get("passengers", ()))/2) if k == "House" else float(power >= 0)
            if dist(p, pad) < 24:
                posts += weight
            if any(dist(p, ref["at"]) < 21 for ref in bot.refs):
                cover += 800*weight
            continue
        spec = ours.get(k)
        if not spec or not spec["military"] or spec["class"] == "building":
            continue
        w = spec["weapon"]
        if not any(_fire(w, a) > 0 for a in ("Light", "Heavy", "Fort")):
            continue
        value = spec["cost"]*u["hp"]/max(1., u["max_hp"])
        if spec["class"] != "ship":
            army += value
        if any(dist(p, ref["at"]) < 20 for ref in bot.refs):
            cover += value
        if u.get("rooted") or u.get("order") in ("board", "garrison", "salvo", "rush", "dive"):
            continue
        pace = u.get("travel_speed") or spec.get(speed_key, spec["speed"])
        for on_raid, destination, delay in ((True, raid, raid_eta), (False, pad, eta)):
            gap = max(0., dist(p, destination)-w["range"])
            if gap and not ops.accessible(u, destination):
                continue
            support = value*_fade(gap/max(.1, pace), min(24., delay+8.))
            if on_raid:
                raid_help += support
            else:
                claim_help += support

    estimate = bot.estimate
    pressure = max(bot.mine_risk, float(bot.guard_alarm), bot.local_force/2200.)
    supply = max((_fade(dist(f["at"], pad), 42.) for f in ops.book["facilities"]
                  if f["service"] == "supply"), default=0.)
    raw = [
        now/240., coast, yard["hp"]/max(1., yard["max_hp"]), eta/55., (raid_eta-eta)/90.,
        bot.income/4., _edge(funds, cost, 0.), transit/40., insured,
        _edge(bot.stream, estimate["stream"], 20.), _edge(bot.cash, estimate["bank"], 1250.),
        estimate["dark"], estimate["stale"]/80.,
        seen, surveyed, truck, prey, wall, retreat, moved, battery/250.,
        active/300., sapper, raid_help/2600.,
        pressure, cover/2400., _edge(army, estimate["ground"]+estimate["planes"], 1300.),
        checked(mine), offer.get("central", 0.), road/300., landing/300.,
        claim_help/2300., posts/2., enemy_access, supply,
    ]
    if len(raw) != len(FEATURES) or not all(isfinite(x) for x in raw):
        raise ValueError("Invalid pre-departure features")
    return [round(max(-1., min(1., float(x))), 7) for x in raw]
