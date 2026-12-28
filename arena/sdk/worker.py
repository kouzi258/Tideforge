"""Run one *trusted* Python policy in its own interpreter. This is not a sandbox."""
import importlib.util
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import botkit
from tideforge import encode, json

wire = sys.stdout.buffer
sys.stdout = sys.stderr
sys.stderr.reconfigure(encoding="utf-8", errors="replace")


def post(data):
    wire.write(encode(data))
    wire.flush()


def read():
    line = sys.stdin.buffer.readline()
    if not line:
        raise SystemExit()
    return json.loads(line)


def query(key, args):
    post({"query": key, "args": args})
    reply = read()
    if "error" in reply:
        raise ValueError(reply["error"])
    return reply["value"]


def main():
    path = Path(sys.argv[1]).resolve()
    sys.path.insert(1, str(path.parent))
    spec = importlib.util.spec_from_file_location("competitor", path)
    script = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = script
    spec.loader.exec_module(script)
    policy = script.Bot() if hasattr(script, "Bot") else script
    if not callable(getattr(policy, "act", None)):
        raise TypeError("请定义 act(obs) 函数或 Bot.act 方法")
    botkit._query = query
    state = None
    if sys.argv[2:] == ["--desktop"] and path.stem in ("Breaker", "rush", "harbor", "Phoenix", "Helm"):
        from desktop_state import State
        state = State(policy, path.stem)
    post({"ready": True})
    while True:
        obs = read()
        if state is not None and obs.get("desktop") == "checkpoint":
            post({"saved": state.read()})
            continue
        if state is not None and obs.get("desktop") == "restore":
            state.write(obs["saved"], obs["context"])
            post({"restored": True})
            continue
        actions = policy.act(obs)
        if not isinstance(actions, list) or len(actions) > 64 or any(not isinstance(x, dict) for x in actions):
            raise ValueError("act(obs) 应返回至多 64 个动作对象组成的列表")
        post({"actions": actions})


if __name__ == "__main__":
    main()
