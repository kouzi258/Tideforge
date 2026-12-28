"""Local Tideforge environment. Python 3.10+, standard library only."""
from __future__ import annotations

from collections import Counter
from functools import lru_cache
import json
import os
from pathlib import Path
import subprocess

ARENA = Path(__file__).resolve().parents[1]
ROOT = ARENA.parent
DATA = ARENA / "data"


class BridgeError(RuntimeError):
    def __init__(self, response):
        self.response = response
        self.code = response.get("error", "unknown")
        super().__init__(f"{self.code} - {response.get('message', '')}")


@lru_cache(maxsize=16)
def data(key):
    """Read a bundled table. Treat the returned cached data as immutable."""
    if key not in ("actions", "baselines", "benchmarks", "bay", "bay-grid", "constants", "damage", "protocols",
                   "gale", "schema", "seawall", "strait", "strait-grid"):
        raise ValueError("unknown table")
    return json.loads((DATA / (key + ".json")).read_text(encoding="utf-8"))


@lru_cache(maxsize=2)
def roster(faction="seawall"):
    if faction not in ("seawall", "gale"):
        raise ValueError(faction)
    return {r["kind"]: r for r in data(faction)}


def baselines():
    return data("baselines")["baselines"]


def resolve_exe(exe=None):
    if exe is None:
        exe = os.getenv("TIDEFORGE_MCP")
    if exe is not None:
        path = Path(exe).expanduser().resolve()
        if path.is_file():
            return path
        raise FileNotFoundError(path)
    for path in (ROOT / "TideforgeMCP.exe", ROOT / "build/Release/TideforgeMCP.exe"):
        if path.is_file():
            return path
    raise FileNotFoundError("找不到 TideforgeMCP.exe，请先构建 Release 或指定 --exe。")


def encode(value):
    return (json.dumps(value, ensure_ascii=False, allow_nan=False, separators=(",", ":")) + "\n").encode("utf-8")


class Env:
    """One deterministic, paused-between-decisions simulation per subprocess.

    reset returns a dictionary. step returns (obs, reward, terminated, truncated, info).
    In external duels, only the referee should have this object. Give each player
    just its own observation, never the info for the other player.
    """
    def __init__(self, exe=None, *, ticks=20, replay_dir=None, view="full", transport="engine"):
        self.exe = resolve_exe(exe)
        self.ticks = ticks
        self.view = view
        self.match = None
        self.tick = 0
        self.replay = None
        self.replay_dir = Path(replay_dir).resolve() if replay_dir else None
        if transport not in ("engine","mcp"):
            raise ValueError("transport 应为 engine 或 mcp")
        self.transport = transport
        self._sequence = 0
        cmd = [str(self.exe), "--engine" if transport == "engine" else "--stdio"]
        if self.replay_dir is not None:
            cmd.extend(["--record-dir", str(self.replay_dir)])
        self.process = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))

        if self.transport == "mcp":
            try:
                self._rpc("initialize", {"protocolVersion": "2025-11-25", "capabilities": {},
                                         "clientInfo": {"name":"tideforge-python", "version":data("constants")["version"]}})
                self.process.stdin.write(encode({"jsonrpc":"2.0", "method":"notifications/initialized"}))
                self.process.stdin.flush()
            except BaseException:
                self.close()
                raise

    def _rpc(self, method, params):
        self._sequence += 1
        reply = self._exchange(dict(jsonrpc="2.0", id=self._sequence, method=method, params=params))
        if reply.get("id") != self._sequence:
            raise RuntimeError("MCP 响应标识不匹配")
        if "error" in reply:
            raise RuntimeError(str(reply["error"]))
        return reply["result"]

    def _exchange(self, request):
        p = self.process
        if p.poll() is not None:
            raise RuntimeError(f"推演程序已退出，代码 {p.returncode}")
        raw = encode(request)
        if len(raw) > 1024 * 1024:
            raise ValueError("单条消息不得超过 1 MiB")
        p.stdin.write(raw)
        p.stdin.flush()
        line = p.stdout.readline()
        if not line:
            raise RuntimeError(f"推演进程中断，代码 {p.poll()}")
        return json.loads(line)

    def _call(self, op, **args):
        if self.transport == "mcp":
            if args.get("side",0) != 0 or "enemy_actions" in args:
                raise ValueError("双脚本裁判需要本地 engine 通道")
            args.pop("side", None)
            args.pop("labels", None)
            out = self._rpc("tools/call", {"name":"arena_"+op, "arguments":args})["structuredContent"]
        else:
            out = self._exchange({"op":op, "args":args})
        if not out["ok"]:
            raise BridgeError(out)
        if "record_error" in out:
            raise OSError(out["record_error"])
        return out

    def reset(self, *, opponent="standard", faction="seawall", enemy_faction=None,
              map="bay", limit_seconds=900, record=False, labels=None, blitz=False, starting_cash=None):
        args = dict(opponent=opponent, faction=faction, map=map, limit_seconds=limit_seconds,
                    record=record, replace=True, view=self.view)
        if starting_cash is not None:
            args["starting_cash"] = starting_cash
        if blitz:
            args["blitz"] = True
        if enemy_faction is not None:
            args["enemy_faction"] = enemy_faction
        if labels is not None:
            args["labels"] = labels
        obs = self._call("new", **args)
        self.match, self.tick = obs["match"], obs["tick"]
        self.replay = None
        if record:
            root = self.replay_dir or (Path(os.environ["APPDATA"]) / "Tideforge/Tideforge/Arena")
            self.replay = root / obs.pop("replay")
        return obs

    def observe(self, side=0, *, view=None):
        obs = self._call("observe", match=self.match, side=side, view=view or self.view)
        obs.pop("replay", None)
        return obs

    def sites(self, kind, near=None, *, side=0, limit=8, radius=26, actor=None):
        args = {} if near is None else {"near": near}
        if actor is not None:
            args["actor"] = actor
        return self._call("sites", match=self.match, side=side, kind=kind, radius=radius,
                          limit=limit, **args)["sites"]

    def terrain(self, center=None, *, side=0, radius=10):
        args = {} if center is None else {"center": center}
        return self._call("terrain", match=self.match, side=side, radius=radius, **args)

    def units(self, *, side=0, team="own", kind=None, ids=None, near=None, radius=None, limit=16, offset=0):
        kwargs = dict(kind=kind, ids=ids, near=near, radius=radius)
        return self._call("units", match=self.match, side=side, team=team, limit=limit, offset=offset,
                          **{k:v for k,v in kwargs.items() if v is not None})

    def inspect(self, actor, *, side=0):
        return self._call("inspect", match=self.match, actor=actor, side=side)

    def step(self, actions, *, ticks=None, enemy_actions=None):
        args = {}
        if enemy_actions is not None:
            args["enemy_actions"] = enemy_actions
        obs = self._call("step", match=self.match, tick=self.tick,
                         ticks=ticks if ticks is not None else self.ticks,
                         actions=actions, view=self.view, **args)
        self.tick = obs["tick"]
        obs.pop("replay", None)
        info = {"results": obs["results"], "result": obs["result"], "tick": self.tick}
        if "other" in obs:
            info["other"] = obs.pop("other")
            info["other"].pop("replay", None)
        for k in ("checksum", "showmanship", "decisions", "final_economies"):
            if k in obs:
                info[k] = obs[k]
        return obs, obs["reward"], obs["terminated"], obs["truncated"], info

    def close(self):
        p = self.process
        if not p.stdin.closed:
            try:
                p.stdin.close()
            except BrokenPipeError:
                pass
        try:
            p.wait(timeout=5)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
        p.stdout.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()


def train_mask(obs):
    """Exact train eligibility at this instant; order matches the roster file."""
    options = set(obs["trainable"])
    return [int(k in options) for k in roster(obs["faction"])]


_header = ("elapsed", "gale", "enemy_gale", "large", "east", "cash", "earned", "power_delta",
           "population", "reserved", "kills", "losses", "tech", "visible_enemies",
           "our_command_health", "threats_at_home", "our_strikes_pending", "enemy_strikes_pending")


def feature_names():
    entities = ("own", "visible_enemy")
    kinds = list(roster()) + ["Station", "House"]
    return list(_header) + [f"{group}.{kind}" for group in entities for kind in kinds] + [
        "can_train." + k for k in roster()] + [
        "own_holdings", "visible_holdings", "exposed_holdings", "can_rebuild_command"]


def features(obs):
    """Fixed order baseline vector. No fogged enemies, end-of-game scores or hidden cash."""
    e = obs["economy"]
    own, enemy = obs["own"], obs["enemy"]
    home = obs["home"]
    command_health = sum(u["hp"] / u["max_hp"] for u in own if u["kind"] in ("Base", "MCV"))
    threatened = sum((u["at"][0]-home[0])**2 + (u["at"][1]-home[1])**2 <= 35**2 for u in enemy)
    warnings = Counter(w["side"] for w in obs["warnings"])
    result = [obs["tick"]/obs["limit_ticks"], float(obs["faction"] == "gale"),
              float(obs["enemy_faction"] == "gale"), float(obs["map"] == "strait"), float(obs["side"]),
              # Retain the original scale and column order for the first 175 features.
              e["cash"]/6200, e["earned"]/10000, (e["power"]-e["used"])/100, e["pop"]/100,
              e["reserved"]/100, e["kills"]/100, e["losses"]/100, obs["technology"]/3,
              len(enemy)/100, command_health/3, threatened/100, warnings[obs["side"]]/2,
              warnings[1-obs["side"]]/2]
    for group in (own, enemy):
        counts = Counter(u["kind"] for u in group)
        result.extend(counts[k]/100 for k in (*roster(), "Station", "House"))
    result.extend(float(x) for x in train_mask(obs))
    sites=[u for u in own if u.get("keeps_in_play")]
    visible=sum(bool(u.get("keeps_in_play")) for u in enemy)
    exposed=sum(any((v["at"][0]-u["at"][0])**2+(v["at"][1]-u["at"][1])**2<=18**2
                    for v in enemy if not v.get("keeps_in_play") or v["kind"]=="MCV") for u in sites)
    result.extend((len(sites)/20,visible/20,exposed/20,float("MCV" in obs["trainable"])))
    return result
