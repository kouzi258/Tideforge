"""破阵复赛。仅使用公开 SDK。固定下令间隔或每轮重新抽签，逐局保留战报和录像。"""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
from pathlib import Path
from random import Random
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "sdk"))
from referee import Player, locate
from tideforge import Env, baselines, encode, resolve_exe
from league import verify_series

TEAMS = ("seawall", "gale")
PAIRS = ((0, 1), (1, 0), (0, 0), (1, 1))
CASES = [(m, TEAMS[a], TEAMS[b]) for a, b in PAIRS for m in ("bay", "strait")]
NAMES = {b["id"]: b["name"] for b in baselines()}


def fight(row, args):
    number, key, opponent, step, seed = row
    layout, faction, enemy = CASES[key-1]
    # Identical schedules for the two profiles. No game RNG or enemy clock is changed.
    rng = Random(1009 * seed + key) if seed is not None else None
    tag = f"J{seed:03d}" if rng else f"T{step:03d}"
    filename = f"{number:04d}-{tag}-{layout}-{faction}-vs-{enemy}-{opponent}.tfr"
    label = NAMES[opponent]
    start = time.monotonic()
    with Env(exe=args.exe, view="full", transport=args.transport, replay_dir=args.out) as env, \
            Player(args.bot, 10) as player:
        obs = env.reset(map=layout, faction=faction, enemy_faction=enemy,
                        opponent=opponent, limit_seconds=args.seconds, record=True,
                        labels=[args.bot.stem, label])
        accepted = rejected = decisions = 0
        while True:
            actions = player.decide(obs, env)
            interval = rng.randint(*args.delays) if rng else step
            obs, _, terminal, truncated, _ = env.step(actions, ticks=interval)
            decisions += 1
            passed = sum(bool(x["ok"]) for x in obs["results"])
            accepted += passed
            rejected += len(obs["results"]) - passed
            if terminal or truncated:
                break
        path = env.replay
    path.rename(args.out / filename)
    me, them = obs["final_economies"]
    return dict(number=number, case=key, bot=args.bot.stem, opponent=opponent,
                rival=label, map=layout, side=0, faction=faction, enemy_faction=enemy,
                result=obs["result"], reward=obs["reward"], tick=obs["tick"],
                seconds=obs["seconds"], decisions=decisions, accepted=accepted,
                rejected=rejected, earned=me["earned"], enemy_earned=them["earned"],
                kills=me["kills"], losses=me["losses"], rival_kills=them["kills"],
                rival_losses=them["losses"], crushed=me["crushed"], sea_income=me["sea_income"],
                checksum=obs["checksum"], replay=filename, showmanship=obs["showmanship"],
                interval=step, seed=seed, delays=args.delays if rng else None,
                limit_seconds=args.seconds, wall_seconds=round(time.monotonic()-start, 3))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--bot", default="Breaker")
    p.add_argument("--exe", type=Path)
    p.add_argument("--opponents", choices=NAMES, nargs="+", default=["impossible_full", "impossible_attack"])
    p.add_argument("--ticks", type=int, nargs="+", help="固定间隔，单位为帧。默认 20 帧")
    p.add_argument("--seeds", type=int, nargs=2, metavar=("START", "COUNT"), help="每轮随机变速的首个编号、数量")
    p.add_argument("--delays", type=int, nargs=2, default=[5, 40], help="变速时每次下令间隔的上下限，含端点")
    p.add_argument("--cases", default="12345678", help="按既定顺序选对阵，默认八种全部测试")
    p.add_argument("--out", type=Path, help="新目录，存在则拒绝覆盖")
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--transport", choices=("engine", "mcp"), default="engine")
    p.add_argument("--seconds", type=int, default=900)
    p.add_argument("--skip-verify", action="store_true", help="调试阶段略过自动重放")
    a = p.parse_args()
    if not a.ticks and not a.seeds:
        a.ticks = [20]
    if (not 1 <= a.jobs <= 8 or not 1 <= a.seconds <= 3600 or
            not 1 <= a.delays[0] <= a.delays[1] <= 200 or
            any(not 1 <= x <= 200 for x in a.ticks or ()) or
            not a.cases or set(a.cases)-set("12345678") or
            (a.seeds and (a.seeds[0] < 0 or a.seeds[1] < 1))):
        p.error("请检查局数、地图编号、并发数、时限和下令间隔")
    a.exe = resolve_exe(a.exe)
    a.bot = locate(a.bot)
    a.out = (a.out or HERE / "runs" / datetime.now().strftime("challenge-%Y%m%d-%H%M%S")).resolve()
    a.out.mkdir(parents=True, exist_ok=False)
    clocks = [(t, None) for t in dict.fromkeys(a.ticks or ())]
    if a.seeds:
        clocks += [(None, i) for i in range(a.seeds[0], sum(a.seeds))]
    rows = []
    for opponent in dict.fromkeys(a.opponents):
        for step, seed in clocks:
            for case in dict.fromkeys(a.cases):
                rows.append((len(rows)+1, int(case), opponent, step, seed))
    results = []
    with (a.out / "scores.jsonl").open("xb") as f, ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for score in pool.map(lambda item: fight(item, a), rows):
            results.append(score)
            f.write(encode(score))
            f.flush()
            print(score["number"], score["result"], score["seconds"], score["replay"], flush=True)
    print(dict(Counter(s["result"] for s in results)), "rejected", sum(s["rejected"] for s in results))
    print(a.out)
    if not a.skip_verify:
        verify_series(a.exe, a.out)


if __name__ == "__main__":
    main()
