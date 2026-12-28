"""Exercise human journals in an isolated directory. No training or real saves."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2] / "arena"
sys.path.insert(0, str(root))
import replay


def run():
    driver, engine = map(Path, sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="tideforge-players-") as temp:
        base = Path(temp)
        subprocess.run([driver.resolve(), root, sys.executable], cwd=base, check=True, timeout=90)
        films = sorted(base.rglob("*.tfr"))
        assert len(films) == 16
        for film in films:
            info = replay.verify(film, exe=engine)
            summary = json.loads(film.with_suffix(".review.json").read_text("utf-8"))
            assert info["checksum"] == summary["result"]["checksum"]
            assert summary["timeline"][0]["tick"] == 0
            assert summary["timeline"][-1]["tick"] == info["tick"]
            with film.open(encoding="utf8") as fd:
                period = 2 if json.loads(next(fd))["config"]["policy"] in ("Phoenix", "Helm") else 20
            assert summary["bot_decisions"] == (info["tick"] + period - 1)//period
        # Both native-precision operation data and a compact training view.
        for opponent, policy, period, blitz in (("破阵", "Breaker", 20, False), ("破阵", "Breaker", 20, True),
                                              ("归潮", "Phoenix", 2, False), ("归潮", "Phoenix", 2, True),
                                              ("领航", "Helm", 2, False), ("领航", "Helm", 2, True)):
            path = next(p for p in films if opponent in p.name and ("决战" in p.name) == blitz)
            flow = [json.loads(line) for line in path.read_text("utf-8").splitlines()]
            batches = flow[1:-1]
            duration = flow[-1]["end"]["tick"]
            assert flow[0]["config"]["human"] and flow[0]["config"]["policy"] == policy
            if policy=="Helm" and not blitz:
                assert flow[0]["config"]["starting_cash"]==11333
            assert any(x["tick"] % 20 for x in batches)
            for side in ("blue", "red"):
                file = base / (side + ".jsonl")
                replay.export(path, file, view=side, replace=True, exe=engine)
                rows = [json.loads(line) for line in file.read_text("utf-8").splitlines()]
                wanted = [x for x in batches if side == "blue" or not x["tick"] % period]
                assert len(rows) == len(wanted)
                for now, (row, source) in enumerate(zip(rows, wanted)):
                    observation = row["observation"]
                    assert observation["tick"] == source["tick"]
                    assert row["actions"] == source["actions" if side == "blue" else "enemy_actions"]
                    assert all(u["id"] for u in observation["own"])
                    assert "last_seen_buildings" in observation
                    if now:
                        assert observation == rows[now-1]["next_observation"]
                    if side == "blue":
                        own = {u["id"] for u in observation["own"]}
                        for action in row["actions"]:
                            if action.get("actor"):
                                assert action["actor"] in own
                assert rows[-1]["next_observation"]["tick"] == duration
            world = base / "world.jsonl"
            info = replay.export(path, world, view="world", every=20, replace=True, exe=engine)
            assert info["verified_ticks"] == duration and info["checksum"] == flow[-1]["end"]["checksum"]
            frames = [json.loads(line) for line in world.read_text("utf-8").splitlines()]
            assert frames[0]["labels"] == ["玩家", opponent + " Bot"]
            assert frames[0]["replayable"]
            assert frames[-1]["type"] == "end"
            decisions = [r for r in frames if r["type"] == "decision"]
            assert [r["record"] for r in decisions] == batches
            assert any(row["type"] == "frame" and row["units"] and
                       all(len(u["at"]) == 2 for u in row["units"]) for row in frames)
            # Off-grid lookup must reconstruct the unsampled tick.
            exact = replay.read_frame(world, 37, history=20, exe=engine)
            assert exact["frame"]["tick"] == 37
            assert exact["verified_ticks"] == duration
        print("Human replays verified", len(films), "journals, both POVs, sampled world and exact frame lookup")


if __name__ == "__main__":
    run()
