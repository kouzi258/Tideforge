"""Referee for two local, trusted policy processes with independent seat views."""
from contextlib import ExitStack
import json
from pathlib import Path
from queue import Queue, Empty
import subprocess
import sys
from threading import Thread
from time import monotonic

from tideforge import ARENA, BridgeError, Env, encode, baselines

BOTS = ARENA / "bots"
LIMIT = 384 * 1024


def locate(bot):
    path = Path(bot)
    if not path.is_file() and path.name == str(path) and path.suffix == "":
        path = BOTS / f"{path}.py"
    if not path.is_file() or path.suffix.lower() != ".py":
        raise FileNotFoundError(f"未找到 Python bot {bot}")
    return path.resolve()


class Player:
    def __init__(self, path, timeout):
        self.path = path
        self.timeout = timeout
        self.inbox = Queue()
        self.process = subprocess.Popen(
            [sys.executable, "-I", "-B", "-X", "utf8", "-u", ARENA/"sdk/worker.py", path],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=sys.stderr,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        self.reader = Thread(target=self._receive, daemon=True)
        self.reader.start()
        try:
            if self._message(monotonic()+max(5.0, timeout)).get("ready") is not True:
                raise RuntimeError(f"{path.name} 初始化失败")
        except BaseException:
            self.close()
            raise

    def _receive(self):
        while True:
            line = self.process.stdout.readline(LIMIT + 1)
            self.inbox.put(line)
            if not line or len(line)>LIMIT:
                break

    def _message(self, end):
        try:
            remaining = end-monotonic()
            if remaining <= 0:
                raise Empty()
            line = self.inbox.get(timeout=remaining)
        except Empty:
            raise TimeoutError(f"{self.path.name} 决策超时。可用 --timeout 设置秒数") from None
        if not line:
            raise RuntimeError(f"{self.path.name} 意外退出，请检查上面的脚本错误")
        if len(line)>LIMIT:
            raise ValueError(f"{self.path.name} 消息超过 384 KiB")
        return json.loads(line)

    def _send(self, msg):
        self.process.stdin.write(encode(msg))
        self.process.stdin.flush()

    def decide(self, obs, env):
        end = monotonic()+self.timeout
        self._send(obs)
        for _ in range(33):
            reply = self._message(end)
            if "actions" in reply:
                return reply["actions"]
            key = reply.get("query")
            if key not in ("sites", "terrain", "inspect", "units"):
                raise ValueError("未知的查询方法")
            if _ == 32:
                raise ValueError(f"{self.path.name} 每步最多 32 次额外查询")
            # The seat is never chosen by a player. Neither query advances time.
            try:
                value = getattr(env, key)(side=obs["side"], **reply["args"])
            except (BridgeError, ValueError, TypeError) as e:
                self._send({"error":str(e)})
            else:
                self._send({"value":value})
        raise RuntimeError("policy error")

    def close(self):
        p = self.process
        if not p.stdin.closed:
            try:
                p.stdin.close()
            except BrokenPipeError:
                pass
        try:
            p.wait(timeout=.3)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
        self.reader.join(timeout=1)
        p.stdout.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()


def watch(exe, path):
    """The user explicitly selected --watch."""
    game=exe.with_name("Tideforge.exe")
    if not game.is_file():
        raise FileNotFoundError(f"未找到 {game}")
    subprocess.Popen([game,"--watch",path], cwd=game.parent)


def match(opts, directory, index, which, arena, faction, rival_faction, swap=False, script=None, entry=None):
    external = which == "external"
    challenger = locate(entry or opts.bot)
    rival = locate(script or opts.rival) if external else None
    label = rival.stem if rival else next(b["name"] for b in baselines() if b["id"] == which)
    labels = [challenger.stem, label]
    scripts = [challenger, rival]
    forces = [faction, rival_faction]
    side = int(swap)
    if swap:
        for pair in (labels, scripts, forces):
            pair.reverse()
    prefix = f"{index:02d}-{arena}-{faction}-{which}"
    start = monotonic()
    with ExitStack() as stack:
        env = stack.enter_context(Env(exe=opts.exe, ticks=opts.ticks, view=opts.view, replay_dir=directory, transport=opts.transport))
        players = [stack.enter_context(Player(p,opts.timeout)) for p in scripts if p is not None]
        obs = [env.reset(map=arena, faction=forces[0], enemy_faction=forces[1], opponent=which,
                         limit_seconds=opts.seconds, starting_cash=getattr(opts,"cash",None), record=opts.record, labels=labels, blitz=getattr(opts,"blitz",False))]
        if external:
            obs.append(env.observe(1))
        if opts.watch:
            watch(env.exe, env.replay)
        logs = []
        if opts.dataset:
            for i in range(len(players)):
                path = directory/f"{prefix}-side{i}.steps.jsonl"
                logs.append(stack.enter_context(path.open("xb")))
        accepted = [0, 0]
        rejected = [0, 0]
        count = 0
        while True:
            # Both decisions see the same simulation frame; no order is applied yet.
            orders = [bot.decide(o,env) for bot,o in zip(players,obs)]
            first,_,terminated,truncated,info = env.step(orders[0],enemy_actions=orders[1] if external else None)
            after = [first,info["other"]] if external else [first]
            count += 1
            for i,new in enumerate(after):
                results = new["results"]
                passed = sum(r["ok"] for r in results)
                accepted[i] += passed
                rejected[i] += len(results)-passed
                if logs:
                    transition = dict(observation=obs[i], actions=orders[i], results=results, reward=new["reward"],
                                      next_observation=new, terminated=terminated, truncated=truncated)
                    logs[i].write(encode(transition))
            obs = after
            if terminated or truncated:
                break
        mine = obs[side]
        me,them = mine["final_economies"][side],mine["final_economies"][1-side]
        return dict(number=index, **({"blitz":True} if mine.get("blitz") else {"starting_cash":mine.get("starting_cash",4000)}), bot=challenger.stem, opponent=which, rival=label, map=arena, side=side,
                    faction=faction, enemy_faction=rival_faction, result=mine["result"], reward=mine["reward"],
                    tick=mine["tick"], seconds=mine["seconds"], decisions=count,
                    accepted=accepted[side], rejected=rejected[side], rival_accepted=accepted[1-side] if external else None,
                    rival_rejected=rejected[1-side] if external else None, earned=me["earned"], enemy_earned=them["earned"],
                    kills=me["kills"],losses=me["losses"],crushed=me["crushed"],sea_income=me["sea_income"],
                    rival_kills=them["kills"],rival_losses=them["losses"],rival_crushed=them["crushed"],
                    checksum=mine["checksum"], replay=env.replay.name if env.replay else "",
                    showmanship=mine["showmanship"],wall_seconds=round(monotonic()-start,3))
