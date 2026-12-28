"""Extract public, referee-only frames from a finished, validated arena film."""

from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys

BASE = Path(__file__).resolve().parents[1]
EXE = Path(os.environ.get("TIDEFORGE_MCP", BASE / "stage" / "TideforgeMCP.exe"))
DATA = BASE / "arena" / "data"
CACHE = BASE / "build" / "frame_cache"
ARCHIVE = BASE / "arena" / "phoenix"
RUNS = BASE / "training" / "runs"


def load(p):
    return json.loads(p.read_text("utf-8"))


def report(folder, tag):
    return load(RUNS / folder / (tag + ".json"))


def read_result(row):
    return json.loads(row.decode("utf-8"))


def collect(folder, tag, save=True):
    g = report(folder, tag)
    j = g["job"]
    who = j.get("side", 0)
    replay = RUNS / folder / g["replay"]
    sha = hashlib.sha256(replay.read_bytes()).hexdigest()
    slug = f"{folder}-{tag}"
    dest = CACHE / (slug + ".json")
    if dest.exists() and (cached := load(dest))["file_hash"] == sha:
        return cached
    cmd = [str(EXE), "--replay-data", str(replay), "world", "20"]
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE)
    frames = []
    events = []
    last = 0
    try:
        for raw in proc.stdout:
            d = read_result(raw)
            if d["type"] == "decision":
                r = d["record"]
                orders = r["enemy_actions" if who else "actions"]
                receipts = r["enemy_results" if who else "results"]
                for a, result in zip(orders, receipts):
                    k = a["cmd"]
                    if result.get("ok") and (
                        k in ("sell", "place", "garrison", "engineer", "crush", "support")
                        or k == "train"
                        and a.get("kind") in ("Hauler", "MCV", "Hero", "Engineer", "Refinery")
                    ):
                        events.append(
                            [r["tick"] / 20, k, a.get("kind", ""), a.get("actor", a.get("target", 0))]
                        )
                continue
            if d["type"] != "frame":
                continue
            units = []
            for u in d["units"]:
                if u.get("aboard"):
                    continue
                x, z = u["at"]
                side = -1 if u["side"] < 0 else int(u["side"] != who)
                units.append(
                    [
                        u["id"],
                        side,
                        u["kind"],
                        round(x, 1),
                        round(z, 1),
                        round(u["hp"] * 100 / u["max_hp"]),
                        len(u.get("passengers", [])),
                        u.get("order", ""),
                        int(bool(u.get("worker"))),
                    ]
                )
            cs = []
            for side in [who, 1 - who]:
                e = d["sides"][side]["economy"]
                cs.append([e["earned"], e["cash"], e["kills"], e["losses"], e["power"], e["used"]])
            frames.append([d["seconds"], cs, units])
            last = d["tick"]
    finally:
        proc.stdout.close()
        if proc.poll() is None and sys.exc_info()[0]:
            proc.terminate()
        result = proc.wait()
    assert result == 0 and abs(last / 20 - g["seconds"]) < 1.01, (result, slug, last, g["seconds"])
    out = {
        "slug": slug,
        "file_hash": sha,
        "frames": frames,
        "events": events,
        "meta": {
            k: g[k]
            for k in (
                "result",
                "seconds",
                "checksum",
                "sales",
                "earned",
                "kills",
                "curve",
                "deficit",
                "metrics",
                "trace",
                "milestones",
                "interrupts",
            )
        },
        "map": j["map"],
        "f": j["f"],
        "ef": j.get("ef", "seawall" if j["f"] == "gale" else "gale"),
        "side": who,
        "takeover": j["bot"]["params"].get("takeover", 0) if isinstance(j["bot"], dict) else 0,
    }
    if save:
        CACHE.mkdir(parents=True, exist_ok=True)
        dest.write_text(json.dumps(out, ensure_ascii=False, separators=(",", ":")), "utf8")
    return out


if __name__ == "__main__":
    for case in sys.argv[1:]:
        info = collect(*case.split("/"))
        print(case, len(info["frames"]), info["frames"][-1][0], info["meta"]["seconds"], flush=True)
