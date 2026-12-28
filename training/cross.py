"""Recoveries with fully legal openings; no credit, army or vision manipulation."""

from recovery import *
from explore import scenarios
import random
from statistics import mean
from collections import defaultdict


def duels(name, seed, n=36, pairs=DEV):
    # Intentionally crossed priorities: a fleet build into pressure, infantry into a wall, etc.
    sources = ["harbor", "rush", "Breaker", "Nomad", "guard114"]
    foes = ["Breaker", "rush", "harbor", "Roller"]
    rng = random.Random(seed)
    for mi, (m, f) in enumerate(pairs):
        other = list(scenarios(seed + mi, n * 2))
        for i in range(n):
            starter = sources[i % len(sources)] if i % 3 else other[i]
            foe = foes[(i // 4) % 4] if i % 4 < 2 else other[i + n]
            if foe == starter:
                foe = "rush" if starter != "rush" else "Breaker"

            def nick(x):
                return x if isinstance(x, str) else x["params"]["book"]

            yield dict(
                root=str(HERE / "runs" / name),
                tag=f"path{mi}_{i:03d}",
                map=m,
                f=f,
                bot=starter,
                rival=foe,
                label=nick(starter),
                other=nick(foe),
                ef=f if i % 5 == 1 else opposite(f),
                limit=900,
                record=True,
                side=(i // 2) % 2,
            )


def positions(folder):
    used = set()
    for v in fetch(folder):
        if not any(v["deficit"]):
            continue
        t = 30 + min(k for k in v["deficit"] if k is not None)
        if v["seconds"] <= t or v["checksum"] in used:
            continue
        used.add(v["checksum"])
        yield v, t


def forks(rows, root, module, params, label, record):
    for j, (v, t) in zip(remake(rows, root, module, params, label, record), rows):
        j["bot"]["module"] = "handoff"
        j["label"] = "Opening+" + module
        j["bot"]["params"]["origin"] = v["job"]["bot"]
        yield j


if __name__ == "__main__":
    from explore import random

    records = series(list(duels("cross", 30488, 80)), 7, False)
    starts = list(positions("cross"))
    print("Generated", len(starts), "matched pairs", Counter(v["result"] for v, t in starts))
    print("Duration", Counter(v["job"]["map"] for v, t in starts))
