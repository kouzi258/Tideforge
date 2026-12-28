"""Independent matched-prefix evaluation. Run once per binary, dataset and policy."""

from cross import duels, forks, positions
from lab import EXE, HERE, ARENA, DEV, TEST, opposite, series
from explore import scenarios, matrix
from recovery import remake, check
from collections import Counter
import argparse
import hashlib
import json
import random

GAMES = 72  # per held-out map and faction
OPENING_SEED = 905281
SCENARIO_SEED = 873860
MOVEMENT_SEED = 742451
ALL = DEV + TEST
WORKERS = 6
ROOT = HERE / "runs"


def fingerprint():
    files = [
        *sorted((ARENA / "bots").glob("*.py")),
        *sorted((ARENA / "sdk").glob("*.py")),
        *sorted(HERE.glob("*.py")),
        HERE / "development.json",
        HERE / "red.json",
    ]

    def digest(p):
        return hashlib.sha256(p.read_bytes()).hexdigest()

    return {"engine": digest(EXE), "files": {p.relative_to(HERE.parent).as_posix(): digest(p) for p in files}}


def freeze():
    manifest = ROOT / "freeze.json"
    ROOT.mkdir(exist_ok=True)
    now = fingerprint()
    if manifest.exists():
        if json.loads(manifest.read_text("utf8")) != now:
            raise RuntimeError("Binary, source or data changed. Choose a new, empty runs directory.")
    else:
        manifest.write_text(json.dumps(now, indent=2), "utf8")
    print("Phoenix", now["files"]["arena/bots/Phoenix.py"], flush=True)


def score(records):
    n = Counter(r["result"] for r in records)
    return [n[k] for k in ("win", "draw", "loss")]


def batch(cases, label, paired=False):
    out = series(list(cases), WORKERS, False)
    if paired:
        check(out)  # compare every simulated frame before takeover
    print(
        label,
        "W/D/L",
        score(out),
        "games with sales",
        sum(bool(r["sales"]) for r in out),
        "rejected",
        sum(sum(r["bad"].values()) for r in out),
        flush=True,
    )
    return out


def regain(rows, name, transfer=forks, modes=("old", "same", "fast", "nosale")):
    print("Original continuations", score([x for x, _ in rows]), "pairs", len(rows), flush=True)
    for mode in modes:
        policy = "Breaker" if mode == "old" else "Phoenix"
        params = {"recycle": 0} if mode == "nosale" else {}

        def trials():
            for j in transfer(rows, name, policy, params, mode, True):
                j["metrics"] = True
                if mode in ("fast", "nosale"):
                    j.update(rapid=2, after=j["bot"]["params"]["takeover"], rival_period=20)
                yield j

        batch(trials(), name + "-" + mode, True)


def ordinary():
    # This is the actual selection set, separate from the held-out trials.
    table = json.loads((HERE / "development.json").read_text("utf8"))
    root = str(ROOT / "initial")
    starts = batch((j | dict(root=root, tag=f"dev_{i:03d}") for i, (j, _, _) in enumerate(table)), "dev-old")
    rows = []
    for ref, (_, t, checksum) in zip(starts, table):
        assert ref["checksum"] == checksum, ref["job"]["tag"]
        assert min(x for x in ref["deficit"] if x is not None) + 30 == t
        rows.append((ref, t))
    regain(rows, "repair", remake, ("same", "fast", "nosale"))


def held():
    batch(duels("unseen", OPENING_SEED, GAMES, TEST), "unseen")
    rows = list(positions("unseen"))
    assert rows, "no eligible positions"
    regain(rows, "compare")


def mobile(seed, n):
    rng = random.Random(seed)
    for i in range(n):
        yield dict(
            module="maneuver",
            params=dict(
                stance=rng.choice([0, 1, 2, 3, 1]),
                roll=rng.choice([1, 2, 2, 0]),
                raid=int(i % 3 != 0),
                paint=i % 2,
                sell=int(i % 3 != 1),
                launch=rng.choice([24, 37, 61, 83]),
            ),
        )


def equal():
    pool = list(scenarios(SCENARIO_SEED, 22)) + list(mobile(MOVEMENT_SEED, 10))
    for name, bot, ticks in [("old", "Breaker", 20), ("same", "Phoenix", 20), ("fast", "Phoenix", 2)]:

        def matches():
            for j in matrix(
                "matched", name, bot, pool, TEST, limit=960, record=True, ticks=ticks, metrics=True
            ):
                idx = int(j["tag"][-3:])
                j["side"] = (idx // 2) % 2
                j["ef"] = j["f"] if idx % 4 == 2 else opposite(j["f"])
                yield j

        batch(matches(), "holdout " + name)


def head():
    def draws():
        for m, f in TEST:
            for foe in ["Breaker", "rush", "harbor", "Roller", "Nomad", "guard114"]:
                for side in [0, 1]:
                    yield dict(
                        root=str(ROOT / "duel"),
                        tag=f"{m}_{f}_{foe}_{side}",
                        map=m,
                        f=f,
                        bot="Phoenix",
                        rival=foe,
                        side=side,
                        ticks=2,
                        limit=1080,
                        record=True,
                        metrics=True,
                    )

    batch(draws(), "duel")


def native():
    def draws(blitz):
        for m, f in ALL:
            for other in [opposite(f)] if blitz else [f, opposite(f)]:
                for base in ["impossible_full", "impossible_attack"]:
                    yield dict(
                        root=str(ROOT / ("blitz" if blitz else "native")),
                        tag=f"{m}_{f}_{other}_{base}",
                        map=m,
                        f=f,
                        ef=other,
                        bot="Phoenix",
                        rival=base,
                        blitz=blitz,
                        limit=1200,
                        ticks=2,
                        record=True,
                        metrics=True,
                    )

    batch(draws(False), "full")
    batch(draws(True), "blitz")


def pace():
    # Same native opponent, no randomness, same match budget, no coded handicap.
    for name, ticks in [("old", 20), ("same", 20), ("fast", 2)]:

        def draws():
            for m, f in ALL:
                for other in [f, opposite(f)]:
                    yield dict(
                        root=str(ROOT / "clock"),
                        tag=f"{name}_{m}_{f}_{other}",
                        map=m,
                        f=f,
                        ef=other,
                        bot="Breaker" if name == "old" else "Phoenix",
                        rival="impossible_full",
                        limit=1200,
                        ticks=ticks,
                        record=True,
                        metrics=True,
                    )

        batch(draws(), "clock " + name)


def handicap():
    def matches(seconds, bot, ticks):
        for m, f in TEST:
            for opponent in ("Breaker", "Roller", "rush", "harbor", "impossible_full"):
                yield dict(
                    root=str(ROOT / "delay"),
                    tag=f"{seconds}_{bot}_{m}_{opponent}",
                    bot=bot,
                    map=m,
                    f=f,
                    rival=opponent,
                    ticks=ticks,
                    rival_period=20,
                    delay=seconds,
                    limit=1080,
                    metrics=True,
                    record=True,
                )

    for s in [20, 40]:
        for b, t in [("Breaker", 20), ("Phoenix", 2)]:
            batch(matches(s, b, t), f"delay {s} {b}")


if __name__ == "__main__":
    groups = {
        "dev": ordinary,
        "prefix": held,
        "native": native,
        "duel": head,
        "equal": equal,
        "delay": handicap,
        "pace": pace,
    }
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workers", type=int, default=6)
    parser.add_argument("group", nargs="*", help=" ".join(groups))
    args = parser.parse_args()
    WORKERS = max(1, args.workers)
    freeze()
    for key in args.group or groups:
        groups[key]()
    assert fingerprint() == json.loads((ROOT / "freeze.json").read_text("utf8"))
