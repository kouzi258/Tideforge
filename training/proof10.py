"""Independent matched-opening audit. Python 3.10+ and the standard library.

Read a completed panel8 result directory. No bot, simulator, trainer, or
held-out recipe is imported. Directions are always candidate minus reference.
See PROOF_10.md for the estimands, uncertainties and limitations.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path

POINTS = {"win": 1, "draw": 0, "loss": -1}
ALPHA = .05
UNCERTAINTY = {
    "level": .95, "unit": "paired opening", "effect_unit": "percentage points",
    "win": "Signed paired differences, discordance rate times conditional sign balance. "
           "Two simultaneous 97.5% Clopper-Pearson intervals via Bonferroni.",
    "score": "Score = 1 for a win, 1/2 for a draw and 0 for a loss. "
             "Half the sum of win increase and loss reduction. Each signed interval "
             "has 97.5% coverage (four simultaneous 98.75% binomial bounds).",
    "p_win": "Two-sided exact McNemar, wins against everything else. "
             "Holm adjusts the selected method pairs within each table separately.",
    "p_order": "Two-sided sign test among ordered result changes. Does not test magnitude.",
    "limits": "Model-based intervals assume independent matched openings from the same "
              "mixture. Repeated situations, selected opponents and policy tuning limit "
              "generalization. Groups are descriptive. No human win probability is estimated."
}


def need(condition, message):
    if not condition:
        raise ValueError(message)


def read(file):
    return json.loads(file.read_bytes())


def token(value):
    text = json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


@lru_cache(maxsize=8192)
def cp_lower(k, n, tail):
    """Invert P(Bin(n,p) >= k) = tail, in [0, k/n]."""
    if not k:
        return 0.
    if k == n:
        return tail ** (1 / n)
    log_choose = math.lgamma(n + 1) - math.lgamma(k + 1) - math.lgamma(n - k + 1)
    lo, hi = 0., k / n
    for _ in range(52):
        p = (lo + hi) * .5
        term = math.exp(log_choose + k * math.log(p) + (n-k) * math.log1p(-p))
        area = term
        odds = p / (1 - p)
        # The PMF is decreasing on this side of k for every p in this bracket.
        for i in range(k, n):
            if area > tail or term <= area * 1e-16:
                break
            term *= (n - i) / (i + 1) * odds
            area += term
        if area <= tail:
            lo = p
        else:
            hi = p
    return lo


def cp(k, n, alpha):
    if not n:
        return (0., 1.)
    return cp_lower(k, n, alpha / 2), 1 - cp_lower(n - k, n, alpha / 2)


def signed_range(up, down, n, alpha=ALPHA):
    """95% conservative interval for P(+1)-P(-1), including zero changes."""
    d = up + down
    uncertainty = cp(d, n, alpha / 2)
    positive = cp(up, d, alpha / 2)
    ends = [a * (2 * b - 1) for a in uncertainty for b in positive]
    return min(ends), max(ends)


@lru_cache(maxsize=8192)
def sign_p(up, down):
    n, k = up + down, min(up, down)
    if 2 * k >= n - 1:
        return 1.
    term = total = 1
    for i in range(k):
        term = term * (n-i) // (i+1)
        total += term
    return min(1., 2 * total / (1 << n))


def percent(x):
    return round(100 * x, 6)


def paired(a, b, indices, detail):
    # Integer outcome codes preserve every transition, including draw -> loss.
    moves = Counter((a[j]["result"], b[j]["result"]) for j in indices)
    n = len(indices)
    gained = sum(moves[x, "win"] for x in ("draw", "loss"))
    lost = sum(moves["win", x] for x in ("draw", "loss"))
    spared = sum(moves["loss", x] for x in ("win", "draw"))
    added = sum(moves[x, "loss"] for x in ("win", "draw"))
    better = sum(v for (x, y), v in moves.items() if POINTS[x] < POINTS[y])
    worse = sum(v for (x, y), v in moves.items() if POINTS[x] > POINTS[y])
    net = gained - lost + spared - added
    win_interval = signed_range(gained, lost, n)
    score_interval = [(w + l) * .5 for w, l in zip(
        signed_range(gained, lost, n, ALPHA / 2),
        signed_range(spared, added, n, ALPHA / 2))]
    out = dict(n=n, better=better, worse=worse, tied=n-better-worse,
               win_up=gained, win_down=lost, fewer_losses=spared-added,
               delta_net=net, delta_win_pp=percent((gained-lost)/n),
               delta_score_pp=percent(net/(2*n)),
               win_ci95_pp=list(map(percent, win_interval)),
               score_ci95_pp=list(map(percent, score_interval)),
               p_win=sign_p(gained, lost), p_order=sign_p(better, worse),
               same_checksum=sum(a[i]["checksum"] == b[i]["checksum"] for i in indices),
               transition={x:{y:moves[x,y] for y in POINTS} for x in POINTS})
    if detail:
        out["improved_cases"] = [i+1 for i in indices if POINTS[a[i]["result"]] < POINTS[b[i]["result"]]]
        out["regressed_cases"] = [i+1 for i in indices if POINTS[a[i]["result"]] > POINTS[b[i]["result"]]]
    return out


def brief(column, indices):
    rows = [column[i] for i in indices]
    n = len(rows)
    s = Counter(x["result"] for x in rows)
    return dict(n=n, win=s["win"], draw=s["draw"], loss=s["loss"],
                win_pct=percent(s["win"]/n), score_pct=percent((s["win"]+.5*s["draw"])/n),
                net=s["win"]-s["loss"], rejected=sum(r["bad"] for r in rows),
                rival_rejected=sum(r["rival_bad"] for r in rows),
                mean_seconds=round(sum(r["seconds"] for r in rows) / n, 3))


def table(matrix, order, indices, detail=False):
    indices = list(indices)
    pairs = []
    for old, new in combinations(order, 2):
        # The two Helm ablations are always measured toward the complete version.
        if ((old == "shipped" and new in ("off", "shipped:no-ppo")) or
                (old == "shipped:no-ppo" and new == "off")):
            old, new = new, old
        pairs.append(dict(reference=old, candidate=new, **paired(
            matrix[old], matrix[new], indices, detail)))
    running = 0.
    for i, item in enumerate(sorted(pairs, key=lambda r:r["p_win"])):
        running = max(running, min(1., (len(pairs)-i) * item["p_win"]))
        item["p_win_holm"] = running
    return dict(n=len(indices), methods={k:brief(matrix[k], indices) for k in order},
                contrasts=pairs)


def cash_band(q):
    if q.get("blitz"):
        return "blitz"
    m = q["cash"]
    need(4000 <= m <= 50000, "Unexpected starting cash")
    return ("4000" if m == 4000 else "4001-10000" if m <= 10000 else
            "10001-25000" if m <= 25000 else "25001-49999" if m < 50000 else "50000")


def category(case, key):
    if key == "cash_band":
        return cash_band(case)
    if key == "ef" and key not in case:
        return "gale" if case["f"] == "seawall" else "seawall"
    value = case[key]
    need(isinstance(value, (int, float, str, bool, type(None))), f"Non-scalar grouping {key!r}")
    return str(value)


def bot_check(method, spec):
    """A method name alone is insufficient evidence for the ablation."""
    if method not in ("off", "shipped", "shipped:no-ppo"):
        return
    if spec == "Helm":
        spec = dict(module="Helm", params={})
    need(isinstance(spec, dict) and spec.get("module") == "Helm",
         f"{method} needs an explicit Helm spec")
    p = dict(spec.get("params", {}))
    model = p.pop("model", "shipped")
    tactics = p.pop("tactics", True)
    need(model == ("off" if method == "off" else "shipped") and
         tactics is (method != "shipped:no-ppo"), f"{method} model/tactics mismatch")
    return p


def replay_summary(raw, job, tag, item):
    """Journal provenance and result. Full deterministic re-simulation stays with confirm8."""
    first = raw[:raw.index(b"\n")]
    header = json.loads(first)
    end = json.loads(raw.rstrip().rsplit(b"\n", 1)[-1])["end"]
    s = job["side"]
    cfg = header["config"]
    need(header["format"] == "tideforge.orders/2" and header["tick_rate"] == 20 and
         header["initial"] and not cfg.get("human"), f"{tag} expected a simulated order replay")
    enemy = job.get("ef", "gale" if job["f"] == "seawall" else "seawall")
    both = (cfg["faction"], cfg["enemy_faction"])
    need((both[s], both[1-s]) == (job["f"], enemy) and
         cfg["map"] == job["map"] and cfg["limit_seconds"] == job["limit"] and
         bool(cfg.get("blitz")) == bool(job.get("blitz")), f"{tag} setup mismatch")
    if not job.get("blitz"):
        need(cfg["starting_cash"] == job["cash"], f"{tag} starting cash mismatch")
    need(header["labels"][s] == job["label"] and header["labels"][1-s] == job["other"],
         f"{tag} seat mismatch")
    winner = end["winner"]
    outcome = "win" if winner == s else "loss" if winner == 1-s else "draw"
    need(outcome == item["result"] and end["tick"] == round(20*item["seconds"]) and
         end["checksum"] == item["checksum"] and end["result"] != "interrupted",
         f"{tag} result disagrees with replay from the study seat")
    return token({k:v for k,v in header.items() if k != "labels"})


def check_entry(root, tag, item, checks, engines, files):
    name = item.get("replay")
    if checks is None and not files:
        return
    need(name and Path(name).name == name and name.lower().endswith(".tfr"), f"{tag} replay name invalid")
    movie = root / "films" / name
    need(movie.is_file() and movie.stat().st_size > 0, f"{tag} replay missing")
    if checks is not None:
        meta = checks[tag]
        engines.add(meta["engine"])
        need(meta["ticks"] == round(item["seconds"]*20) and meta["checksum"] == item["checksum"],
             f"{tag} verification record mismatch")
        raw = movie.read_bytes()
        need(meta["sha256"] == hashlib.sha256(raw).hexdigest(), f"{tag} replay digest mismatch")
        return replay_summary(raw, item["job"], tag, item)


def payload(data):
    # Compare literal model payloads without importing another program.
    # Generated modules can differ solely in their descriptive SOURCE line.
    _, found, content = data.partition(b"POLICY=")
    return hashlib.sha256(content.strip()).hexdigest() if found else None


def inspect_lock(root, methods, specs, engines):
    """Audit archived declarations against chronotest10's frozen inventory."""
    manifest = root / "lock.json"
    if not manifest.is_file():
        return {}
    locked = read(manifest)
    if "methods" in locked:
        need(methods == locked["methods"], "Columns differ from lock.json")
    if engines and "engine" in locked:
        need(engines == {locked["engine"]}, "Verification engine differs from lock.json")
    archives = locked.get("archives", {})
    examined, models = {}, {}
    for key, spec in specs.items():
        if key not in archives:
            continue
        need(isinstance(spec,dict) and spec["module"] == "chronicle10",
             f"{key} archive wrapper missing")
        params = spec["params"]
        identity = "Phoenix" if key == "Phoenix" else "Helm"
        folder = root / "players" / key
        need(Path(params["folder"]).resolve() == folder.resolve() and
             params == {"entry":identity, "folder":params["folder"]}, f"{key} archive mapping")
        actual = {p.name:hashlib.sha256(p.read_bytes()).hexdigest()
                  for p in sorted(folder.glob("*.py"))}
        need(actual == archives[key] and (identity + ".py") in actual, f"{key} archive changed")
        examined[key] = token(actual)
        if identity == "Helm" and "helm_weights.py" in actual:
            models[key] = payload((folder / "helm_weights.py").read_bytes())
    active = Path(__file__).resolve().parent.parent / "arena/bots/helm_weights.py"
    recorded = locked.get("bots", {}).get("helm_weights.py")
    if recorded and active.is_file():
        raw = active.read_bytes()
        if hashlib.sha256(raw).hexdigest() == recorded:
            for key in ("shipped", "shipped:no-ppo"):
                if key in specs:
                    models[key] = payload(raw)
    return dict(locked_sha256=hashlib.sha256(manifest.read_bytes()).hexdigest(),
                archived_source_sha256=examined, model_payload_sha256=models,
                registered_primary=locked.get("primary"))


def read_panel(root, order=None, groups=None, checks_path=None, files=False):
    """Check only the requested arms. Other arms may still be running."""
    board, methods = read(root / "panel.json"), read(root / "methods.json")
    cases = board["panel"]
    need(cases and board["ticks"] > 0 and board["limit"] > 0, "Empty or invalid panel")
    need(len(methods) == len(set(methods)), "Duplicate method labels")
    order = list(methods if order is None else order)
    need(2 <= len(order) == len(set(order)) and set(order) <= set(methods),
         "Expected distinct method names from methods.json")
    if groups is None:
        groups = ["map", "f", "cash_band"]
    checks = read(checks_path) if checks_path else None
    engines, specs, matrix, shared, params = set(), {}, {}, {}, {}
    headers = {}
    for method in order:
        k = methods.index(method)
        column = []
        for j, case in enumerate(cases):
            tag = f"v{k:02}_{j:04}"
            row = read(root / "films" / (tag + ".json"))
            job = row["job"]
            need(job["tag"] == tag and job["ticks"] == board["ticks"] and
                 job["limit"] == board["limit"], f"{tag} schedule mismatch")
            need(job.get("rollout") is None, f"{tag} training sampler in evaluation")
            need(all(job[key] == value for key, value in case.items()), f"{tag} case mismatch")
            need(row["result"] in POINTS and row["checksum"] and
                 0 < row["seconds"] <= job["limit"] + .051, f"{tag} invalid terminal record")
            if "turnover" in case:
                need(row.get("handoff") and row["handoff"] == case["position"],
                     f"{tag} handoff mismatch")
            spec = job["bot"]
            need(specs.setdefault(method, spec) == spec, f"{tag} policy changed across cases")
            common = {key:value for key,value in job.items() if key not in ("root","tag","label","bot")}
            need(shared.setdefault(j, common) == common, f"{tag} mismatched branch settings")
            header = check_entry(root, tag, row, checks, engines, files)
            need(headers.setdefault(j, header) == header, f"{tag} unequal initial state")
            column.append(dict(result=row["result"], checksum=row["checksum"], seconds=row["seconds"],
                               bad=sum(row.get("bad", {}).values()), rival_bad=sum(row.get("rival_bad", {}).values())))
        matrix[method] = column
        overrides = bot_check(method, specs[method])
        if overrides is not None:
            params[method] = overrides
    need(len({token(x) for x in params.values()}) <= 1, "Unequal non-model settings among ablations")
    need(len(engines) <= 1, "Replay records mix verification binaries")
    need(len(set(token(v) for v in specs.values())) == len(order),
         "Different methods use the same bot declaration")
    fields = ("map","f","ef","side","cash","blitz","rival","delay","after","rapid",
              "rival_period","turnover","overture")
    duplicates = defaultdict(list)
    for j, case in enumerate(cases):
        key = token({name:case.get(name) for name in fields})
        duplicates[key].append(j+1)
    rows = [v for v in duplicates.values() if len(v)>1]
    by_group = {}
    for group in groups:
        parts = defaultdict(list)
        for i, case in enumerate(cases):
            parts[category(case, group)].append(i)
        by_group[group] = {name:table(matrix, order, selection)
                           for name,selection in parts.items()}
    schedule = dict(cases=len(cases), ticks=board["ticks"], limit=board["limit"],
                    panel_sha256=hashlib.sha256((root/"panel.json").read_bytes()).hexdigest(),
                    methods_sha256=hashlib.sha256((root/"methods.json").read_bytes()).hexdigest(),
                    order=order, columns={name:methods.index(name) for name in order},
                    bot_spec_sha256={name:token(spec) for name,spec in specs.items()},
                    repeated_descriptors=rows, checked_replays=len(cases)*len(order) if checks is not None else 0,
                    verification_engine=next(iter(engines),None))
    schedule.update(inspect_lock(root, methods, specs, engines))
    result = dict(schedule=schedule, uncertainty=UNCERTAINTY,
                  overall=table(matrix, order, range(len(cases)), True), groups=by_group)
    result["network"] = next((q for q in result["overall"]["contrasts"] if
                              q["reference"] == "off" and q["candidate"] == "shipped"), None)
    # All cases remain in the headline. Also show the first case per descriptor.
    if rows:
        result["one_per_descriptor"] = table(matrix, order, [g[0]-1 for g in duplicates.values()])
    return result


def show(result):
    meta = result["schedule"]
    print(f"{meta['cases']} matched openings, {meta['ticks']} ticks per step, {meta['limit']} s limit")
    shared = defaultdict(list)
    for k, value in meta.get("model_payload_sha256", {}).items():
        if value:
            shared[value].append(k)
    for value, keys in shared.items():
        if len(keys) > 1:
            print(f"Same model payload {value[:16]}: {', '.join(keys)} (activation settings may differ)")
    print("method                               W     L     D      win%     score%")
    for k,r in result["overall"]["methods"].items():
        print(f"{k:32} {r['win']:5} {r['loss']:5} {r['draw']:5} {r['win_pct']:9.3f} {r['score_pct']:10.3f}")
    print("candidate minus reference, pp. 95% simultaneous binomial bounds within each effect")
    for p in result["overall"]["contrasts"]:
        a, b = p["win_ci95_pp"]
        c, d = p["score_ci95_pp"]
        print(f"{p['candidate']} - {p['reference']}  W {p['delta_win_pp']:+.2f} [{a:+.2f}, {b:+.2f}]  "
              f"score {p['delta_score_pp']:+.2f} [{c:+.2f}, {d:+.2f}]  "
              f"improved/regressed {p['better']}/{p['worse']}  win flips {p['win_up']}/{p['win_down']}  "
              f"p={p['p_win']:.5g}, Holm={p['p_win_holm']:.5g}")
    if meta["repeated_descriptors"]:
        print("Caution: repeated opening descriptors. Sensitivity table included in JSON.")
    print("Interpretation assumes independently sampled matched openings. Subgroups are descriptive.")


def self_test():
    # Pure arithmetic. No game, panel, or file is accessed.
    need(abs(cp(0, 20, .05)[1] - (1-.025**.05)) < 1e-12, "CP upper bound")
    need(abs(cp(1, 2, .05)[0] - (1-math.sqrt(.975))) < 1e-12, "CP inversion")
    need(abs(sign_p(9, 1) - 22/1024) < 1e-12 and sign_p(0, 0) == 1, "exact tails")
    need(signed_range(0, 0, 64)[0] < 0 < signed_range(0, 0, 64)[1], "ties")
    def rows(labels):
        return [dict(result=k, checksum="sample", bad=0, rival_bad=0, seconds=10) for k in labels]
    a = rows(["loss", "draw", "win", "win", "loss", "loss", "draw", "draw"])
    b = rows(["win", "win", "win", "loss", "draw", "draw", "loss", "draw"])
    view = table({"off":a,"shipped":b}, ["shipped","off"], range(8), True)
    q = view["contrasts"][0]
    need(q["candidate"]=="shipped" and q["win_up"]==2 and q["win_down"]==1, "direction")
    need(q["improved_cases"]==[1,2,5,6] and q["regressed_cases"]==[4,7], "case mapping")
    need(q["delta_net"]==2 and q["delta_win_pp"]==12.5 and q["delta_score_pp"]==12.5, "effect sizes")
    rev = paired(b,a,range(8),True)
    for key in ("win_ci95_pp","score_ci95_pp"):
        need(q[key]==[-s for s in reversed(rev[key])], "interval symmetry")
    print("proof10 arithmetic checks passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", nargs="?", type=Path, help="Directory containing methods.json, panel.json and films/")
    parser.add_argument("--order", nargs="+", help="Optional subset of method labels in historical order")
    parser.add_argument("--group", nargs="*", help="Scalar fields in panel rows, or cash_band. Supply no values to disable.")
    parser.add_argument("--checks", type=Path, help="Validate replay bytes against a confirm8 verification table")
    parser.add_argument("--files", action="store_true", help="Check that each selected replay exists")
    parser.add_argument("--output", type=Path, help="Save the complete audit as a new JSON report")
    parser.add_argument("--self-test", action="store_true", help="Synthetic arithmetic checks only")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return
    if args.root is None:
        parser.error("root is required")
    try:
        result = read_panel(args.root, args.order, args.group, args.checks, args.files)
        show(result)
        if args.output:
            # Never overwrite a run's input or a previous audit.
            with args.output.open("x", encoding="utf-8") as out:
                json.dump(result, out, ensure_ascii=False, indent=1, allow_nan=False)
                out.write("\n")
    except (KeyError, ValueError, OSError, TypeError) as error:
        raise SystemExit(f"proof10 cannot certify this panel: {error}") from error


if __name__ == "__main__":
    main()
