"""Pair archived lab decisions, successful orders and observable outcomes before either game ends."""
import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path
from statistics import median
try:
    from . import impact10 as im
except ImportError:
    import impact10 as im


BUILD = set("Barracks Plant Refinery Factory Airfield Shipyard Academy Lab Wall Turret Bastion Citadel Sam Orbital Pulse".split())
UNITS = set(("MCV Hauler Rifle Rocket Engineer Sapper Mortar Marksman Hero Warden Scout Tank Siege "
             "Gun Flak Bombard Barrage Skyguard Sentinel Gunship Bomber Interceptor Mariner Seeker "
             "Lift Lander Carrier Cruiser Frigate Cutter Sub").split())
MOBILE = ("Tank", "Gunship", "Interceptor", "Mariner", "Seeker", "Flak", "Skyguard")
TRACK = ("Refinery", "Factory", "Airfield", "Academy", "Lab", "Orbital", "Pulse", "Sam", *MOBILE)


def read_case(raw):
    row = im.extract(raw)
    row["log_until"] = (raw["strategy"][-1][0]-row["start"] if row["clipped"] else row["duration"])
    return row


def compare(a, b):
    end = min(a["duration"], b["duration"])
    first, after, seen = {}, {}, set()
    clipped = min(a["log_until"], b["log_until"]) < end
    def mark(key, t, x, y):
        seen.add(key)
        if x == y:
            return
        first.setdefault(key, [t, x, y])
        if "macro" in first and t >= first["macro"][0] and key not in ("macro", "intent", "clock", "sea", "recon"):
            after.setdefault(key, round(t-first["macro"][0], 5))

    # Compare the most recently logged intent at each decision, tracking clock
    # differences separately. Disallow carry-forward into a clipped log's tail.
    logs = [{e[0]: e[1:] for e in r["actions"] if e[0] < end} for r in (a, b)]
    state = [None, None]
    for t in sorted(logs[0].keys() | logs[1].keys()):
        if t > min(a["log_until"], b["log_until"]):
            break
        mark("clock", t, t in logs[0], t in logs[1])
        for i, log in enumerate(logs):
            state[i] = log.get(t, state[i])
        if None in state:
            continue
        for head, x, y in zip(im.HEADS, *state):
            if x is not None and y is not None:
                mark(head, t, x, y)
        if all(None not in s for s in state):
            mark("intent", t, *state)

    # Cancel identical kinds at the same timestamp, regardless of action order
    # or the numeric ids of units created in separate simulations.
    by_kind, unknown, attained = [], set(), [{}, {}]
    for stream in ("paid", "mobile"):
        timeline = defaultdict(lambda: [Counter(), Counter()])
        totals = [Counter(), Counter()]
        for i, r in enumerate((a, b)):
            for t, k, _ in r[stream]:
                if t < end:
                    timeline[t][i][k] += 1
                    totals[i][k] += 1
                    if k in TRACK:
                        attained[i].setdefault(stream+"_"+k, t)
        by_kind.append(totals)
        seen.add(stream)
        seen.update(stream+"_"+k for k in (TRACK if stream == "paid" else MOBILE))
        if stream == "paid":
            seen.update(("build", "nonwall_build", "unit"))
        for t, (x, y) in sorted(timeline.items()):
            p, q = x-y, y-x
            if not p and not q:
                continue
            mark(stream, t, p, q)
            if stream == "paid":
                unknown.update((p.keys() | q.keys()) - BUILD - UNITS)
                for label, keys in (("build", BUILD), ("nonwall_build", BUILD-{"Wall"}), ("unit", UNITS)):
                    mark(label, t, *({k: v for k, v in z.items() if k in keys} for z in (p, q)))
            for k in (p.keys() | q.keys()) & set(TRACK):
                mark(stream+"_"+k, t, p[k], q[k])

    def milestone(key, times):
        for i, v in enumerate(times):
            if v is not None and 0 <= v < end:
                attained[i][key] = v
        t = min((d[key] for d in attained if key in d), default=None)
        if t is not None:
            mark(key, t, *(s == t for s in times))
    milestone("factory_evidence", [r["factory_seen"] for r in (a, b)])
    if all(r["metrics"] is not None for r in (a, b)):
        for k in ("occupied_seats", "fort_occupants"):
            seen.add(k)
            milestone(k, [r["milestones"].get(k) for r in (a, b)])
    seen.add("second_refinery_order")
    milestone("second_refinery_order", [([t for t, k, _ in r["paid"] if k == "Refinery"] + [None, None])[1]
                                        for r in (a, b)])
    last = None
    for t in sorted(im.times(a, end) & im.times(b, end)):
        if t >= end:
            continue
        x, y = im.snapshot(a, t), im.snapshot(b, t)
        last = dict(t=t)
        seen.add("earned_250")
        for k in ("earned", "gap", "cash", "active", "tech"):
            if k in x and k in y:
                mark(k, t, x[k], y[k])
                last[k] = y[k]-x[k]
        if abs(x["earned"]-y["earned"]) >= 250:
            mark("earned_250", t, x["earned"], y["earned"])
        if "active" in last:
            mark("two_active", t, x["active"] >= 2, y["active"] >= 2)
            for i, obs in enumerate((x, y)):
                for key, ok in (("two_active", obs["active"] >= 2),
                                ("tech2", obs["tech"] >= 2), ("tech3", obs["tech"] >= 3)):
                    if ok:
                        attained[i].setdefault(key, t)

    def order(decision, event):
        if decision not in seen or event not in seen:
            return "unobserved"
        if decision not in first:
            if clipped:
                return "log_clipped"
            return "event_only" if event in first else "neither"
        if event not in first:
            return "decision_only"
        delay = first[event][0]-first[decision][0]
        return "before" if delay > 0 else "after" if delay < 0 else "same_tick"
    sequence = {d+"_"+e: order(d, e) for d in ("macro", "intent")
                for e in ("paid", "nonwall_build", "unit", "mobile", "earned", "two_active", "occupied_seats")}
    earliest = min((v[0] for v in first.values()), default=None)
    units = {k: [[orders[i][k] for orders in by_kind] for i in range(2)] for k in MOBILE}
    channels = ("clock", *im.HEADS, "paid", "mobile", "factory_evidence", "occupied_seats",
                "fort_occupants", "earned", "gap", "cash", "active", "tech")
    sync = ("none" if "macro" not in first else "both" if all(first["macro"][0] in log for log in logs)
            else "one_updated")
    return dict(seconds=end, clipped=clipped, macro_update=sync,
                earliest=earliest, channels=[k for k in channels if k in first and first[k][0] == earliest],
                first=first, sequence=sequence, since_macro=after, last_delta=last, units=units,
                attained=attained, unknown_orders=sorted(unknown), coverage=sorted(seen))


def describe(values):
    return dict(n=len(values), median=median(values) if values else None, mean=im.avg(values))


def summary(rows):
    def events(key):
        return {k: describe([r[key][k][0] if key == "first" else r[key][k] for r in rows if k in r[key]])
                for k in sorted({k for r in rows for k in r[key]})}
    result = dict(n=len(rows), seconds=describe([r["seconds"] for r in rows]),
                  clipped=sum(r["clipped"] for r in rows),
                  macro_update=im.counts(r["macro_update"] for r in rows),
                  coverage=im.counts(k for r in rows for k in r["coverage"]),
                  earliest=im.counts("+".join(r["channels"]) or "none" for r in rows),
                  first=events("first"), since_macro=events("since_macro"),
                  sequence={k: im.counts(r["sequence"][k] for r in rows) for k in rows[0]["sequence"]},
                  unknown_orders=sorted({k for r in rows for k in r["unknown_orders"]}))
    result["last_delta"] = {k: describe([r["last_delta"][k] for r in rows if k in (r["last_delta"] or {})])
                            for k in ("t", "earned", "gap", "active", "cash", "tech")}
    def event_text(x):
        return (",".join(f"{k}*{n}" for k, n in sorted(x.items())) or "-") if isinstance(x, dict) else x
    result["first_pair"] = {k: im.counts(">".join(map(event_text, r["first"][k][1:]))
                              for r in rows if k in r["first"])
                            for k in (*im.HEADS, "paid", "build", "nonwall_build", "unit", "mobile")}
    result["units"], result["attained"] = {}, {}
    for i, label in enumerate(("reference", "candidate")):
        result["attained"][label] = {
            k: describe([r["attained"][i][k] for r in rows if k in r["attained"][i]])
            for k in sorted({k for r in rows for side in r["attained"] for k in side})}
        stats = result["units"][label] = {}
        for k in MOBILE:
            pairs = [r["units"][k][i] for r in rows]
            stats[k] = dict(ordered=sum(p for p, q in pairs), delivered=sum(q for p, q in pairs),
                            ordered_games=sum(p > 0 for p, q in pairs),
                            ordered_no_delivery_games=sum(p > 0 and q == 0 for p, q in pairs))
    return result


def panel(root, reference=None, candidates=None, detail=False):
    root = Path(root)
    labels, board = im.read(root/"methods.json"), im.read(root/"panel.json")
    im.need(len(labels) == len(set(labels)) >= 2 and board["panel"], "invalid panel")
    reference = reference or ("shipped" if "shipped" in labels else labels[0])
    candidates = candidates or [m for m in labels if m != reference]
    order = [reference, *candidates]
    im.need(len(set(order)) == len(order) and set(order) <= set(labels), "invalid method selection")
    series, specs = {m: [] for m in candidates}, {}
    for j, case in enumerate(board["panel"]):
        for name in order:
            tag = f"v{labels.index(name):02}_{j:04}"
            raw = im.read(root/"films"/(tag+".json"))
            check = im.inspect(raw, tag, case, board, name)
            bot = raw["job"]["bot"]
            im.need(specs.setdefault(name, bot) == bot, tag + " changed controller")
            row = read_case(raw)
            if name == reference:
                shared, baseline = check, row
            else:
                im.need(check == shared, tag + " unmatched case or prefix")
                series[name].append(dict(number=j+1, **compare(baseline, row)))
    im.check_arms(specs)
    data = {m: summary(values) for m, values in series.items()}
    if detail:
        for m, values in series.items():
            data[m]["cases"] = values
    return dict(schema="receipt10/v1", panel=root.name, reference=reference, candidates=data)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("--reference")
    p.add_argument("--candidate", nargs="+")
    p.add_argument("--detail", action="store_true")
    p.add_argument("--output", type=Path)
    args = p.parse_args()
    report = panel(args.root, args.reference, args.candidate, args.detail)
    text = json.dumps(report, ensure_ascii=False, separators=(",", ":"), allow_nan=False)
    if args.output:
        with args.output.open("x", encoding="utf-8") as dst:
            dst.write(text+"\n")
    else:
        print(text)


if __name__ == "__main__":
    main()
