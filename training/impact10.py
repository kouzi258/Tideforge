"""Offline intent, receipts and economy diagnostics for matched lab.game panels."""
import argparse
from collections import Counter, defaultdict
from itertools import combinations
import json
from math import isfinite
from pathlib import Path
from statistics import median


ARMS = ("off", "shipped:no-ppo", "shipped")
HEADS = ("macro", "recon", "sea")
SCORE = {"win": 1, "draw": .5, "loss": 0}
GROUPS = ("cash_band", "f", "other", "map", "severity")
FOCUS = ("Refinery", "Factory", "Tank", "Academy", "Lab", "Airfield", "Gunship",
         "Mariner", "Lander", "Shipyard", "Gun", "Bombard", "Rifle", "Rocket")


def need(ok, why):
    if not ok:
        raise ValueError(why)


def read(path):
    return json.loads(path.read_bytes())


def avg(values):
    xs = [x for x in values if x is not None]
    return round(sum(xs) / len(xs), 4) if xs else None


def counts(values):
    return dict(sorted(Counter(x for x in values if x is not None).items()))


def group(case, field):
    if field == "cash_band":
        if case.get("blitz"):
            return "blitz"
        m = case["cash"]
        need(4000 <= m <= 50000, "cash outside the standard schedule")
        return ("4000" if m == 4000 else "4001-10000" if m <= 10000 else
                "10001-25000" if m <= 25000 else "25001-49999" if m < 50000 else "50000")
    if field == "severity":
        return case.get("severity", "handoff" if case.get("turnover") else "opening")
    if field == "ef" and field not in case:
        return "gale" if case["f"] == "seawall" else "seawall"
    if field == "other" and field not in case:
        rival = case["rival"]
        return rival if isinstance(rival, str) else rival["module"]
    need(field in case and not isinstance(case[field], (dict, list)), "invalid group " + field)
    return str(case[field])


def inspect(row, tag, case, board, method):
    job = row["job"]
    need(job["tag"] == tag and job.get("label", method) == method, tag + " label mismatch")
    need(all(job[k] == v for k, v in case.items()), tag + " panel mismatch")
    need(all(job[k] == board[k] for k in ("ticks", "limit")), tag + " timing mismatch")
    need(job.get("archive") and job.get("rollout") is None, tag + " needs deterministic archived play")
    need(row["result"] in SCORE and row["checksum"] and 0 < row["seconds"] <= job["limit"] + .051,
         tag + " incomplete result")
    if "turnover" in case:
        need(case["position"][0] == case["turnover"] and row["handoff"] == case["position"],
             tag + " handoff mismatch")
    else:
        need(not row.get("handoff"), tag + " unexpected handoff")
    for field in ("training", "commissioned", "curve"):
        times = [v[0] for v in row[field]]
        need(times == sorted(times) and all(0 <= t <= row["seconds"] for t in times),
             tag + " invalid " + field)
    common = {k: v for k, v in job.items() if k not in ("tag", "bot", "label", "root")}
    return common, row.get("handoff_assets")


def check_arms(specs):
    # A label alone is insufficient to identify the current Helm ablation.
    shared = None
    for label in ARMS:
        if label not in specs:
            continue
        spec = specs[label]
        if spec == "Helm":
            spec = dict(module="Helm")
        need(isinstance(spec, dict), label + " needs an explicit controller")
        params = dict(spec.get("params", {}))
        need(params.pop("model", "shipped") == ("off" if label == "off" else "shipped")
             and params.pop("tactics", True) is (label != "shipped:no-ppo"),
             label + " model/tactics mismatch")
        control = (spec["module"], params)
        need(shared is None or shared == control, "unmatched non-network options")
        shared = control


def extract(row):
    job = row["job"]
    start = job.get("turnover", 0)
    duration = round(row["seconds"] - start, 5)
    need(duration > 0, job["tag"] + " has no control interval")
    hand = row.get("handoff")
    base = hand[1] if hand else [0, 0, 0, 0, 0, job["cash"], 1]
    rival = hand[2] if hand else [0] * 7
    received = row["earned"][0] - base[0]
    opposed = row["earned"][1] - rival[0]
    def since(events):
        return [(round(t-start, 5), *tail) for t, *tail in events if t >= start]
    strategy = since(row.get("strategy", ()))
    actions = []
    for event in strategy:
        if event[1] != "decision" or len(event) < 3 or not isinstance(event[2], str):
            continue
        heads = event[2].split("+")
        need(len(heads) <= 3, "unknown decision schema in " + job["tag"])
        actions.append((event[0], *heads, *([None] * (3 - len(heads)))))
    need(all(a[0] < b[0] for a, b in zip(actions, actions[1:])), job["tag"] + " unordered decisions")
    paid = since(row["training"])
    mobile = since(row["commissioned"])
    curve = {t: (a, b) for t, a, b in since(row["curve"])}
    if hand and 0 in curve:
        need(curve[0] == (base, rival), job["tag"] + " inconsistent opening snapshot")
    # Each contact channel records a sparse snapshot of the player's ready units.
    # Accepted Tank orders also require a ready Factory at the time of purchase.
    factory = [v["first"] - start for v in row.get("evidence", {}).values()
               if v["first"] >= start and v.get("owned", {}).get("Factory", 0)]
    factory += [t for t, k, _ in paid if k == "Tank"]
    metrics = row.get("metrics", {}) if job.get("metrics") and not hand else None
    ending = curve.get(duration)
    return dict(tag=job["tag"], result=row["result"], checksum=row["checksum"],
                start=start, duration=duration, base=base, rival=rival, handoff=bool(hand),
                factory_initial=((row.get("handoff_assets") or {}).get("factory") if hand
                                 else None if job.get("blitz") else 0),
                factory_seen=min(factory, default=None), actions=actions, paid=paid, mobile=mobile,
                clipped=len(row.get("strategy", ())) >= 260,
                allocation=next((r[2] for r in strategy if r[1] == "allocation"), None),
                dispatch=[(r[0], r[4]) for r in since(row.get("intelligence", ()))
                          if r[1] == "dispatch" and len(r) > 4 and isinstance(r[4], str)],
                boat=since(row.get("transport", ())), curve=curve, metrics=metrics,
                milestones=row.get("milestones", {}) if metrics is not None else {},
                received=received, opposed=opposed, net=received-opposed,
                end_cash=ending[0][5] if ending else None,
                end_army_gap=ending[0][1]-ending[1][1] if ending else None,
                end_mines=ending[0][2] if ending else None,
                bad=sum(row.get("bad", {}).values()))


def score(rows):
    outcomes = Counter(r["result"] for r in rows)
    return dict(n=len(rows), **{k: outcomes[k] for k in SCORE},
                score=avg(SCORE[r["result"]] for r in rows))


def mix(rows, detail):
    out = dict(with_decisions=sum(bool(r["actions"]) for r in rows),
               possibly_clipped=sum(r["clipped"] for r in rows),
               allocations=counts(r["allocation"] for r in rows))
    for i, head in enumerate(HEADS, 1):
        paths = [[a[i] for a in r["actions"] if a[i] is not None] for r in rows]
        item = dict(first=counts(p[0] for p in paths if p),
                    later=counts(x for p in paths for x in p[1:]),
                    changed_games=sum(len(set(p)) > 1 for p in paths))
        if detail:
            item.update(games_with_action=counts(x for p in paths for x in set(p)),
                        games_with_later=counts(x for p in paths for x in set(p[1:])),
                        switches=counts(a + ">" + b for p in paths for a, b in zip(p, p[1:]) if a != b))
        out[head] = item
    if detail:
        out.update(first_joint=counts("+".join(k for k in r["actions"][0][1:] if k is not None)
                                      for r in rows if r["actions"]),
                   dispatch=counts(x for r in rows for _, x in r["dispatch"]),
                   boat_intent=counts(x[2] for r in rows for x in r["boat"] if x[1] == "intent"),
                   boat_events=counts(x[1] for r in rows for x in r["boat"]))
    return out


def associations(rows):
    # Policy windows are endogenous. Do not use an action as the treatment label.
    groups = {h: defaultdict(Counter) for h in HEADS}
    for row in rows:
        actions = row["actions"]
        for j, (t, macro, recon, sea) in enumerate(actions):
            if j + 1 == len(actions) and row["clipped"]:
                continue
            end = actions[j+1][0] if j+1 < len(actions) else row["duration"]
            stop = min(t+36, end)
            if stop <= t:
                continue
            for head, key in zip(HEADS, (macro, recon, sea)):
                if key is None:
                    continue
                c = groups[head][key]
                c["windows"] += 1
                c["seconds"] += stop-t
            for k in {k for p, k, _ in row["paid"] if t <= p < stop}:
                groups["macro"][macro]["paid_" + k] += 1
            if recon is not None:
                sent = {k for p, k in row["dispatch"] if t <= p < stop}
                groups["recon"][recon]["any_dispatch"] += bool(sent)
                groups["recon"][recon]["matching_dispatch"] += recon in sent
            if sea is not None:
                logs = [e for e in row["boat"] if t <= e[0] < stop]
                for k in {e[1] for e in logs}:
                    groups["sea"][sea]["event_" + k] += 1
                groups["sea"][sea]["matching_intent"] += any(
                    e[1] == "intent" and e[2] == sea for e in logs)
                groups["sea"][sea]["paid_Lander"] += any(
                    t <= p < stop and k == "Lander" for p, k, _ in row["paid"])
    for d in groups.values():
        for c in d.values():
            c["seconds"] = round(c["seconds"], 3)
    return groups


def bills(rows):
    kinds, ready = defaultdict(list), defaultdict(list)
    for i, row in enumerate(rows):
        for t, k, amount in row["paid"]:
            kinds[k].append((i, t, amount))
        for t, k, _ in row["mobile"]:
            ready[k].append((i, t, 0))
    def table(data):
        out = {}
        for k, observations in sorted(data.items()):
            games = Counter(i for i, _, _ in observations)
            first = {}
            for i, t, _ in observations:
                first.setdefault(i, t)
            item = dict(games=len(games), two_plus=sum(v >= 2 for v in games.values()),
                        count=len(observations), median_first=median(first.values()))
            if data is kinds:
                item["list_cost"] = sum(v for _, _, v in observations)
            out[k] = item
        return out
    return dict(accepted=table(kinds), commissioned_mobile=table(ready))


def economy(rows):
    curves = [r for r in rows if r["curve"]]
    observed = [r for r in rows if r["metrics"] is not None]
    initial = [r for r in rows if r["handoff"]]
    # A full-game maximum includes the predecessor. Only fresh starts provide
    # attributable ready-building maxima. Use post-handoff curves separately.
    peaks = []
    for r in curves:
        workers = [a[2] for t, (a, _) in r["curve"].items() if t > 0]
        if workers:
            peaks.append((r["base"][2], max(workers)))
    return dict(after_seconds=avg(r["duration"] for r in rows),
                earned=avg(r["received"] for r in rows), enemy_earned=avg(r["opposed"] for r in rows),
                income_gap=avg(r["net"] for r in rows),
                start=dict(handoffs=len(initial), mine_count=avg(r["base"][2] for r in initial),
                           cash=avg(r["base"][5] for r in initial),
                           army_gap=avg(r["base"][1] - r["rival"][1] for r in initial),
                           prior_income_gap=avg(r["base"][0] - r["rival"][0] for r in initial)),
                finish=dict(curves=len(curves), missing_curve=len(rows) - len(curves),
                            n=sum(r["end_cash"] is not None for r in rows),
                            cash=avg(r["end_cash"] for r in rows), active=avg(r["end_mines"] for r in rows),
                            army_gap=avg(r["end_army_gap"] for r in rows)),
                fresh_start_metrics=dict(n=len(observed),
                    refineries_ready_peak=counts(r["metrics"].get("refineries", 0) for r in observed),
                    assigned_peak=counts(r["metrics"].get("mines", 0) for r in observed)),
                post_curve=dict(n=len(peaks), higher_than_start=sum(p > a for a, p in peaks),
                                assigned_peak=counts(p for _, p in peaks)),
                factory_evidence=dict(confirmed_ready=sum(r["factory_seen"] is not None for r in rows),
                    unknown=sum(r["factory_seen"] is None for r in rows),
                    absent_at_start=sum(r["factory_initial"] == 0 for r in rows),
                    absent_then_confirmed=sum(r["factory_initial"] == 0 and r["factory_seen"] is not None
                                              for r in rows)))


def snapshot(row, age):
    # Use only observations made before (or at) the common deadline. No
    # extrapolation of income to a later time or from the opponent's holdings.
    if age in row["curve"]:
        a, b = row["curve"][age]
        own = a[0] - row["base"][0]
        return dict(age=age, earned=own, gap=own-(b[0]-row["rival"][0]),
                    active=a[2], army_gap=a[1]-b[1], cash=a[5], tech=a[6])
    return dict(age=age, earned=row["milestones"][str(int(age))+"s_earned"])


def times(row, bound):
    t = {age for age in row["curve"] if 0 < age <= bound}
    if not row["curve"]:
        t.update(d for d in (60, 120, 180) if d <= bound and str(d)+"s_earned" in row["milestones"])
    return t


def timed(rows, stops, moments):
    # Commands submitted exactly on the deadline do not receive an extra tick.
    accepted, commissioned, snapshots = Counter(), Counter(), []
    total, second, ready = 0, 0, 0
    for r, stop, moment in zip(rows, stops, moments):
        orders = Counter(k for t, k, _ in r["paid"] if t < stop)
        accepted.update(orders.keys())
        second += orders["Refinery"] >= 2
        ready += r["factory_seen"] is not None and r["factory_seen"] < stop
        total += sum(v for t, _, v in r["paid"] if t < stop)
        commissioned.update({k for t, k, _ in r["mobile"] if t <= stop})
        if moment is not None:
            snapshots.append(snapshot(r, moment))
    return dict(n=len(rows), mean_seconds=avg(stops),
                accepted_games={k: accepted[k] for k in FOCUS},
                refinery_paid_twice=second, factory_ready_lower_bound=ready,
                commissioned_games={k: commissioned[k] for k in ("Tank", "Gunship", "Lander")},
                mean_order_cost=round(total/len(rows), 3) if rows else None,
                observed=dict(n=len(snapshots), with_curve=sum("active" in x for x in snapshots),
                              **{k: avg(x.get(k) for x in snapshots)
                                 for k in ("age", "earned", "gap", "active", "army_gap", "cash", "tech")}))


def landmark(rows, horizon):
    live = [r for r in rows if r["duration"] >= horizon]
    early = [r for r in rows if r["duration"] < horizon]
    moments = [max(times(r, horizon), default=None) for r in live]
    return dict(horizon=horizon, ended_before=score(early),
                at_risk=timed(live, [horizon]*len(live), moments))


def summary(rows, horizon, detail=False):
    out = dict(**score(rows), intent=mix(rows, detail), rejected=sum(r["bad"] for r in rows),
               at_horizon=landmark(rows, horizon))
    if not detail:
        out["whole_period"] = dict(
            mean_seconds=avg(r["duration"] for r in rows), earned=avg(r["received"] for r in rows),
            income_gap=avg(r["net"] for r in rows),
            buyers=counts(k for r in rows for k in {x[1] for x in r["paid"]} if k in FOCUS),
            fielded=counts(k for r in rows for k in {x[1] for x in r["mobile"]} if k in FOCUS))
    if detail:
        out.update(economy=economy(rows), orders=bills(rows),
                   posthoc_action_windows=associations(rows),
                   by_result={k: dict(n=len(part), economy=economy(part), orders=bills(part))
                              for k in SCORE if (part := [r for r in rows if r["result"] == k])})
        if any(r["handoff"] for r in rows):
            out["handoff_conversion"] = {}
            for key, predicate in (("has_factory", lambda r: r["factory_initial"] and r["factory_initial"] > 0),
                                   ("no_factory", lambda r: r["factory_initial"] == 0),
                                   ("one_mine", lambda r: r["base"][2] == 1),
                                   ("multiple_mines", lambda r: r["base"][2] >= 2)):
                part = [r for r in rows if r["handoff"] and predicate(r)]
                if part:
                    out["handoff_conversion"][key] = dict(
                        **score(part), economy=economy(part), at_horizon=landmark(part, horizon))
    return out


def match_time(pairs, horizon):
    observed, stops = [], []
    for a, b in pairs:
        stop = min(a["duration"], b["duration"], horizon)
        need(bool(a["curve"]) == bool(b["curve"]), "different curve coverage for the same case")
        observed.append(max(times(a, stop) & times(b, stop), default=None))
        stops.append(stop)
    before = timed([a for a, _ in pairs], stops, observed)
    after = timed([b for _, b in pairs], stops, observed)
    return dict(reference=before, candidate=after)


def contrast(left, right, horizon, detail):
    pairs = list(zip(left, right))
    diff = [SCORE[b["result"]]-SCORE[a["result"]] for a, b in pairs]
    first = [(a["actions"][0], b["actions"][0]) for a, b in pairs if a["actions"] and b["actions"]]
    same = [(a, b) for a, b in first if a[0] == b[0] == 0]
    out = dict(n=len(pairs), better=sum(d > 0 for d in diff), worse=sum(d < 0 for d in diff),
               same_checksum=sum(a["checksum"] == b["checksum"] for a, b in pairs),
               delta_score_pp=avg(d*100 for d in diff),
               delta_win_pp=avg(100*((b["result"] == "win") - (a["result"] == "win")) for a, b in pairs),
               first_both_logged=len(first), first_at_start=len(same),
               complete_at_start=sum(None not in a+b for a, b in same),
               joint_changed_at_start=sum(a != b and None not in a+b for a, b in same),
               comparable_at_start={k: sum(None not in (a[i], b[i]) for a, b in same)
                                    for i, k in enumerate(HEADS, 1)},
               different_at_start={k: sum(a[i] != b[i] for a, b in same if None not in (a[i], b[i]))
                                   for i, k in enumerate(HEADS, 1)})
    common = match_time(pairs, horizon)
    old, new = common["reference"], common["candidate"]
    x, y = old["observed"], new["observed"]
    out["common_duration"] = dict(
        seconds=old["mean_seconds"], income_n=x["n"], income_age=x["age"],
        delta_earned=round(y["earned"] - x["earned"], 3) if x["n"] else None,
        active_n=x["with_curve"], delta_active=round(y["active"]-x["active"], 4) if x["with_curve"] else None,
        delta_buyers={k: new["accepted_games"][k]-old["accepted_games"][k] for k in
                      ("Refinery", "Factory", "Tank", "Academy", "Airfield", "Gunship", "Lander")},
        delta_tank_delivered=new["commissioned_games"]["Tank"] - old["commissioned_games"]["Tank"])
    if detail:
        live = [(a, b) for a, b in pairs if min(a["duration"], b["duration"]) >= horizon]
        out.update(first_transition={k: counts(a[i]+">"+b[i] for a, b in same if None not in (a[i], b[i]))
                                     for i, k in enumerate(HEADS, 1)},
                   transitions=counts(a["result"]+">"+b["result"] for a, b in pairs),
                   equal_time=common, both_at_horizon=match_time(live, horizon))
    return out


def table(matrix, indices, horizon, detail):
    selected = {name: [column[j] for j in indices] for name, column in matrix.items()}
    methods = {name: summary(rows, horizon, detail) for name, rows in selected.items()}
    contrasts = []
    for a, b in combinations(selected, 2):
        if a in ARMS and b in ARMS and ARMS.index(a) > ARMS.index(b):
            a, b = b, a
        pair = contrast(selected[a], selected[b], horizon, detail)
        if detail:
            pair["improved_cases"], pair["regressed_cases"] = [], []
            for j in indices:
                delta = SCORE[matrix[b][j]["result"]] - SCORE[matrix[a][j]["result"]]
                if delta:
                    pair["improved_cases" if delta > 0 else "regressed_cases"].append(j+1)
        contrasts.append(dict(reference=a, candidate=b, **pair))
    return dict(n=len(indices), methods=methods, contrasts=contrasts)


def brief(r):
    def first(events):
        result = {}
        for t, k, _ in events:
            result.setdefault(k, t)
        return result
    return dict(tag=r["tag"], result=r["result"], seconds=r["duration"], earned=r["received"],
                enemy_earned=r["opposed"], first=r["actions"][0] if r["actions"] else None,
                decisions=len(r["actions"]), clipped=r["clipped"], paid_first=first(r["paid"]),
                commissioned_first=first(r["mobile"]), factory_evidence=r["factory_seen"],
                assigned_end=r["end_mines"], factory_initial=r["factory_initial"])


def read_panel(root, order=None, groups=None, horizon=120, partial=False,
               case_ids=None, detail=False):
    root = Path(root)
    board = read(root / "panel.json")
    labels = read(root / "methods.json")
    cases = board["panel"]
    need(labels and len(labels) == len(set(labels)) and cases, "invalid schedule")
    need(isfinite(horizon) and horizon > 0, "positive horizon required")
    if order is None:
        order = list(ARMS) if set(ARMS) <= set(labels) else labels
    need(order and len(set(order)) == len(order) and set(order) <= set(labels),
         "expected distinct method names from methods.json")
    if groups is None:
        groups = GROUPS
    ids = list(range(len(cases))) if case_ids is None else list(case_ids)
    need(len(set(ids)) == len(ids) and all(0 <= i < len(cases) for i in ids),
         "invalid or duplicate zero-based case id")
    matrix = {name: {} for name in order}
    specs, included, missing = {}, [], {}
    for j in ids:
        tags = {name: f"v{labels.index(name):02}_{j:04}" for name in order}
        absent = [name for name, tag in tags.items() if not (root / "films" / (tag+".json")).is_file()]
        if absent:
            need(partial, f"case {j+1} missing {absent}")
            missing[j+1] = absent
            continue
        shared = None
        for name, tag in tags.items():
            row = read(root / "films" / (tag+".json"))
            check = inspect(row, tag, cases[j], board, name)
            need(shared is None or shared == check, tag + " unmatched settings or handoff assets")
            shared = check
            bot = row["job"]["bot"]
            need(specs.setdefault(name, bot) == bot, tag + " controller changed between cases")
            matrix[name][j] = extract(row)
        included.append(j)
    need(included, "no complete cases across the selected methods")
    check_arms(specs)
    output = dict(schema="impact10/v1", panel=root.name, scheduled=len(cases), requested=len(ids),
                  included=len(included), missing=missing, horizon=horizon, order=list(order),
                  evidence="matched schedule and archived JSON, no replay or prefix verification",
                  overall=table(matrix, included, horizon, True), groups={})
    for key in groups:
        groupset = defaultdict(list)
        for j in included:
            groupset[group(cases[j], key)].append(j)
        output["groups"][key] = {k: table(matrix, part, horizon, False)
                                  for k, part in sorted(groupset.items())}
    if detail:
        output["cases"] = [dict(number=j+1, start=cases[j].get("turnover", 0),
                                cash=cases[j]["cash"], map=cases[j]["map"], faction=cases[j]["f"],
                                other=group(cases[j], "other"), source=cases[j].get("source"),
                                methods={name: brief(col[j]) for name, col in matrix.items()})
                           for j in included]
    return output


def self_test():
    """Small in-memory checks. Never imports a bot or opens a panel."""
    row = dict(job=dict(tag="a", cash=4000, metrics=True), result="win", seconds=80,
               checksum="a", strategy=[[0, "decision", "pressure+economy+none"],
                                        [20, "decision", "industry+track+land"]],
               intelligence=[[1, "dispatch", "Scout", 3, "economy", [0, 0]]],
               training=[[20, "Factory", 2000], [60, "Tank", 1000]], commissioned=[[67, "Tank", 2]],
               metrics=dict(mines=1, refineries=1), milestones={"60s_earned": 1250},
               earned=[1500, 900], curve=[])
    a = extract(row)
    need(landmark([a], 120)["ended_before"]["win"] == 1, "early victory counted as at risk")
    need(landmark([a], 60)["at_risk"]["accepted_games"]["Tank"] == 0, "window boundary")
    need(landmark([a], 60)["at_risk"]["observed"]["earned"] == 1250, "native income missing")
    need(associations([a])["macro"]["industry"]["paid_Factory"] == 1, "wrong decision window")
    need(associations([a])["recon"]["economy"]["matching_dispatch"] == 1, "dispatch missing")
    need(a["factory_seen"] == 60 and not a["curve"], "factory or native curve inference")
    own, enemy = [900, 3400, 1, 4, 1000, 800, 1], [700, 2000, 1, 4, 900, 400, 1]
    end = [1500, 1400, 2, 4, 1000, 500, 1]
    h = dict(row, job=dict(row["job"], turnover=20), handoff=[20, own, enemy],
             handoff_assets=dict(factory=0), curve=[[0, own, enemy], [20, own, enemy],
                 [80, end, [900, 1800, 1, 3, 600, 400, 1]]],
             training=[[2, "Tank", 1000], *row["training"]])
    b = extract(h)
    need(b["received"] == 600 and b["net"] == 400 and b["duration"] == 60, "prefix income")
    need(b["metrics"] is None and len(b["paid"]) == 2 and b["actions"][0][1] == "industry",
         "inherited data leaked")
    c = dict(b, result="loss", duration=30, curve={0: (own, enemy)}, paid=[], mobile=[], checksum="c")
    report = table({"shipped": {0: b}, "shipped:no-ppo": {0: c}}, [0], 60, True)
    pair = report["contrasts"][0]
    need(pair["delta_score_pp"] == 100 and pair["improved_cases"] == [1], "pair direction")
    need(pair["both_at_horizon"]["candidate"]["n"] == 0, "early end")
    need(pair["equal_time"]["candidate"]["accepted_games"]["Tank"] == 0, "unequal exposure")
    json.dumps(report, allow_nan=False)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("root", type=Path, nargs="?")
    ap.add_argument("--order", nargs="+", help="Method labels. Defaults to the Helm triad when present.")
    ap.add_argument("--group", nargs="*", help="Group by case fields. Omit values to disable grouping.")
    ap.add_argument("--case", nargs="+", type=int, help="Zero-based panel indices (filename suffixes)")
    ap.add_argument("--horizon", type=float, default=120, help="Seconds since control began")
    ap.add_argument("--partial", action="store_true", help="Use complete-case intersection only")
    ap.add_argument("--detail", action="store_true", help="Add compact per-case drilldown")
    ap.add_argument("--output", type=Path, help="Create a new JSON file instead of writing to stdout")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        self_test()
        print('{"self_test":"passed"}')
        return
    if args.root is None:
        ap.error("supply a panel directory")
    try:
        data = read_panel(args.root, args.order, args.group, args.horizon, args.partial, args.case, args.detail)
        encoded = json.dumps(data, ensure_ascii=False, separators=(",", ":"), allow_nan=False)
        if args.output:
            with args.output.open("x", encoding="utf-8") as out:
                out.write(encoded+"\n")
        else:
            print(encoded)
    except (KeyError, TypeError, ValueError, OSError, IndexError) as e:
        raise SystemExit(f"impact10: {e}") from e


if __name__ == "__main__":
    main()
