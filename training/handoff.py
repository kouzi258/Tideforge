"""State transfer from arbitrary opening policy; no referee metadata exposed."""

from collections import Counter
import importlib
from operations import Operations


def start(spec):
    if isinstance(spec, str):
        return importlib.import_module(spec).Bot()
    return importlib.import_module(spec["module"]).Bot(**spec["params"])


class Bot:
    def __init__(self, takeover, policy, origin):
        self.starter = start(origin)
        self.player = start(policy)
        self.time = takeover
        self.trace = getattr(self.player, "trace", [])
        self.ops = Operations()
        self.trained = Counter()

    def act(self, s):
        if s["seconds"] < self.time:
            self.ops.update(s)
            orders = self.starter.act(s)
            self.trained.update(a["kind"] for a in orders if a["cmd"] == "train")
            return orders
        if self.starter:
            if hasattr(self.player, "ops"):
                self.player.ops = self.ops
            if hasattr(self.player, "recruited"):
                self.player.recruited = self.trained.copy()
            self.starter = None
        return self.player.act(s)
