"""Paired deficit trials. A lane may switch policy only AFTER a recorded deficit."""

from lab import *
from defendset import *
from collections import Counter


def fetch(name):
    return [json.loads(p.read_text("utf8")) for p in sorted((HERE / "runs" / name).glob("*.json"))]


def prefix(file, tick):
    signatures = []
    with file.open(encoding="utf8") as f:
        header = json.loads(next(f))
        for line in f:
            r = json.loads(line)
            if r["tick"] >= tick:
                break
            signatures.append(r["states"])
    return "".join(signatures)[: 16 * tick]


def suite(names):
    ids = set()
    for name in names:
        for v in fetch(name):
            if v["job"]["bot"] != "Breaker" or not any(v["deficit"]) or not v["replay"]:
                continue
            j = v["job"]
            end = min(x for x in v["deficit"] if x is not None) + 30
            key = j["map"], j["f"], j.get("side", 0), j.get("delay", 0), json.dumps(j["rival"], sort_keys=True)
            if key in ids or v["seconds"] <= end:
                continue
            ids.add(key)
            yield v, int(end)


def remake(rows, folder, module, params, label="run", record=True):
    for idx, (ref, start) in enumerate(rows):
        p = ref["job"]
        yield p | dict(
            root=str(HERE / "runs" / folder),
            tag=f"{label}_{idx:03d}",
            record=record,
            bot=dict(module="relay", params=dict(takeover=start, policy=dict(module=module, params=params))),
            label="Breaker+" + module,
            source=p["root"] + "/" + p["tag"] + ".json",
        )


def check(reports):
    for v in reports:
        j = v["job"]
        r = json.loads(Path(j["source"]).read_text("utf8"))
        t = round(j["bot"]["params"]["takeover"] * 20)
        old = prefix(Path(r["job"]["root"]) / r["replay"], t)
        new = prefix(Path(j["root"]) / v["replay"], t)
        assert len(old) == len(new) == 16 * t and old == new, (j["tag"], t)


def replay_trials(module, params, folder, sets=("opening", "hard_set", "baseline"), label="retake"):
    rows = list(suite(sets))
    v = series(list(remake(rows, folder, module, params, label)), 7, False)
    check(v)
    print(folder, len(v), Counter((ref["result"], g["result"]) for (ref, t), g in zip(rows, v)), flush=True)
    return v


if __name__ == "__main__":
    replay_trials("V1", {}, "retake")
