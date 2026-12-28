"""Compare full training-engine responses before and after a client change.

Usage: python -B tests/player_isolation.py <baseline-exe> <candidate-exe>
No training data, player recordings or running engine sessions are used.
"""
import argparse
from contextlib import ExitStack
import json
from pathlib import Path
import subprocess
import tempfile


def open_engine(path, workspace, stack):
    # Each process has separate pipes and no output directories in the project.
    return stack.enter_context(subprocess.Popen(
        [str(path.resolve(strict=True)), "--engine"], cwd=workspace,
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8",
    ))


def compare(engines, op, **args):
    message = json.dumps({"op": op, "args": args})
    for engine in engines:
        engine.stdin.write(message + "\n")
        engine.stdin.flush()
    old, new = [json.loads(engine.stdout.readline()) for engine in engines]
    if old != new:
        changed = sorted(k for k in old.keys() | new.keys() if old.get(k) != new.get(k))
        raise RuntimeError(f"engine mismatch in {changed} after {message}")
    if old.get("error") == "game_over":
        return None
    if not old.get("ok"):
        raise RuntimeError(f"unexpected engine response to {message}: {str(old)[:250]}")
    return old


def run(engines, opponent, mode):
    large = mode != "bay"
    blitz = mode == "blitz"
    gale = mode == "strait"
    state = compare(engines, "new", opponent=opponent, view="full",
                    faction="gale" if gale else "seawall",
                    enemy_faction="seawall" if gale else "gale",
                    map="strait" if large else "bay", blitz=blitz, replace=True,
                    limit_seconds=420)
    if not blitz:
        rig = next(u["id"] for u in state["own"] if u["kind"] == "MCV")
    count = 0
    for step in range(16):
        actions = []
        if not blitz:
            if step == 0:
                actions.append(dict(cmd="use", actor=rig))
            elif step in (1, 3):
                kind = "Refinery" if step == 1 else "Plant"
                actions.append(dict(cmd="train", kind=kind, actor=rig))
            elif step in (2, 4):
                kind = "Refinery" if step == 2 else "Plant"
                sites = compare(engines, "sites", match=state["match"], kind=kind,
                                near=state["home"])["sites"]
                if sites:
                    actions.append(dict(cmd="place", kind=kind, actor=rig, at=sites[0]))
        if step == 6 or (step == 0 and blitz):
            military = {"Tank", "Rifle", "Rocket", "Scout", "Siege", "Flak"}
            group = [u["id"] for u in state["own"] if u["kind"] in military]
            actions.append(dict(cmd="advance", units=group, at=state["enemy_home"]))
        result = compare(engines, "step", match=state["match"], tick=state["tick"],
                         actions=actions, ticks=200)
        if result is None:
            break
        state = result
        count += 1
        if state.get("finished") or state.get("done") or state.get("winner") in (0, 1, 2):
            break
    if count == 0:
        raise RuntimeError("engine stopped before the first step")
    print(opponent, mode, state["tick"], "identical", flush=True)
    return count, state["tick"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    if args.baseline.samefile(args.candidate):
        parser.error("supply two separate executables")
    with ExitStack() as stack:
        workspace = stack.enter_context(tempfile.TemporaryDirectory())
        engines = [open_engine(p, workspace, stack) for p in (args.baseline, args.candidate)]
        matches = steps = frames = 0
        for rival in compare(engines, "baselines")["baselines"]:
            for mode in ("bay", "strait", "blitz"):
                n, ticks = run(engines, rival["id"], mode)
                matches += 1
                steps += n
                frames += ticks
        if not matches:
            raise RuntimeError("no opponents supplied by the engine")
        print(f"Identical: {matches} matches, {steps} step responses, {frames} ticks")


if __name__ == "__main__":
    main()
