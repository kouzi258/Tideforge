"""Verify full replay hashes, timeline lengths and score orientation with the release engine."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
import subprocess
from pathlib import Path
from phoenix_frames import BASE, EXE, RUNS, load


def sha(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def test(log):
    data = load(log)
    film = log.parent / data["replay"]
    r = subprocess.run([str(EXE), "--verify-replay", str(film)], capture_output=True, timeout=120)
    if r.returncode != 0:
        raise RuntimeError((log.name, r.stderr.decode("utf8", errors="replace"), r.stdout[:320]))
    result = json.loads(r.stdout)
    tick = round(data["seconds"] * 20)
    assert result["ok"] and result["verified_ticks"] == tick and result["tick"] == tick, (
        log.name,
        result,
        tick,
    )
    assert result["checksum"] == data["checksum"], (log.name, result, data["checksum"])
    expected = (
        "draw"
        if result["result"] == "draw"
        else "win"
        if result["winner"] == data["job"].get("side", 0)
        else "loss"
    )
    assert expected == data["result"], (log.name, expected, data["result"])
    return dict(ticks=tick, checksum=result["checksum"], file=sha(film))


def audit(workers):
    out = BASE / "build" / "audit.json"
    out.parent.mkdir(exist_ok=True)
    stamp = sha(EXE)
    files = sorted(RUNS.glob("*/*.json"))
    before = load(out) if out.is_file() else {}
    checked = before.get("verified", {}) if before.get("engine") == stamp else {}

    def key(p):
        return p.relative_to(RUNS).as_posix()

    def dump():
        tmp = out.with_suffix(".tmp")
        tmp.write_text(json.dumps(dict(engine=stamp, verified=checked), sort_keys=True, indent=1), "utf8")
        tmp.replace(out)

    def needs_check(f):
        row = checked.get(key(f))
        if not row:
            return True
        info = load(f)
        return row["checksum"] != info["checksum"] or sha(f.parent / info["replay"]) != row["file"]

    with ThreadPoolExecutor(max_workers=workers) as pool:
        tasks = {pool.submit(test, f): f for f in files if needs_check(f)}
        for future in as_completed(tasks):
            checked[key(tasks[future])] = future.result()
            if len(checked) % 50 == 0:
                dump()
                print(len(checked), "/", len(files), flush=True)
    assert len(checked) == len(files) and sha(EXE) == stamp
    dump()
    print("Complete", len(files), "games", sum(v["ticks"] for v in checked.values()), "ticks")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--workers", type=int, default=4)
    audit(cli.parse_args().workers)
