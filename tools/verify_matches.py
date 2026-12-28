"""Re-simulate every published match from an installed Tideforge package.

Run with Python 3.10+, for example
    python tools/verify_matches.py ../play-0.11.6 --jobs 4 --out verify.jsonl
No bot code is executed. Score files are expressed from the script's side;
the replay winner is an absolute player index.
"""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
import json
from pathlib import Path
import subprocess
import sys
import time


def schedule(game):
    arena = game / "arena"
    matches = {}
    for table in [arena / "benchmarks" / "scores.jsonl",
                  *sorted((arena / "challenge_results").glob("*/scores.jsonl")),
                  *sorted((arena / "blitz").glob("*/scores.jsonl"))]:
        for line in table.read_bytes().splitlines():
            score = json.loads(line)
            path = table.parent / score["replay"]
            if path in matches or not path.is_file() or path.parent != table.parent:
                raise ValueError(f"Missing or duplicated replay at {path}")
            matches[path] = score
    picks = arena / "replays"
    for path in sorted(picks.glob("*.tfr")):
        matches[path] = None
    for path in sorted(picks.glob("*.jsonl")):
        peer = path.with_suffix(".tfr")
        if peer not in matches:
            raise ValueError(f"Missing reference for {path}")
        end = json.loads(peer.read_bytes().splitlines()[-1])["end"]
        matches[path] = dict(end, side=0)
    tfr = {p for p in matches if p.suffix == ".tfr"}
    published = {p for root in (arena / "benchmarks", arena / "challenge_results", arena / "blitz", picks)
                 for p in root.rglob("*.tfr")}
    if tfr != published or not published:
        raise ValueError("Unindexed match files or missing replays")
    return matches


def verify(game, path, score):
    proc = subprocess.run([game / "TideforgeMCP.exe", "--verify-replay", path],
                          cwd=game, capture_output=True, timeout=180)
    if proc.returncode:
        raise ValueError((proc.stdout + proc.stderr).decode("utf8", "replace")[-1000:])
    engine = json.loads(proc.stdout)
    if not engine["ok"] or engine["tick"] != engine["verified_ticks"]:
        raise ValueError(f"Incomplete verification {engine}")
    if score:
        side = score["side"]
        winner = engine["winner"]
        result = "draw" if winner not in (0, 1) else "win" if winner == side else "loss"
        if result != score["result"]:
            raise ValueError(f"Expected {score['result']} but got {result}")
        for key in ["checksum", "tick", "decisions", "showmanship"]:
            if key in score and score[key] != engine[key]:
                raise ValueError(f"{key}: {score[key]} != {engine[key]}")
    return dict(file=path.relative_to(game).as_posix(), **engine)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--out", type=Path, help="Write a JSONL verification log")
    args = parser.parse_args()
    game = args.game.resolve()
    matches = schedule(game)
    start = time.monotonic()
    result = []
    errors = []
    print(f"Checking {len(matches)} recordings from {game}", flush=True)
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        jobs = {pool.submit(verify, game, p, s): p for p, s in matches.items()}
        for n, job in enumerate(as_completed(jobs), 1):
            try:
                result.append(job.result())
            except Exception as e:
                errors.append(str(jobs[job]) + " " + str(e))
                print(errors[-1], file=sys.stderr, flush=True)
            if n % 50 == 0:
                print(f"{n}/{len(matches)} in {time.monotonic()-start:.1f}s", flush=True)
    if args.out:
        args.out.write_bytes("".join(json.dumps(r, ensure_ascii=False) + "\n"
                                     for r in sorted(result, key=lambda r:r["file"])).encode())
    print(Counter(Path(row["file"]).parent.name for row in result))
    print(f"{len(result)} recordings, {sum(r['verified_ticks'] for r in result)} ticks, "
          f"{len(errors)} failures in {time.monotonic()-start:.1f}s")
    if errors:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
