"""For matched trials only. This wrapper does not read the opposing seat."""

from Breaker import Bot as Old
from importlib import import_module


class Bot:
    def __init__(self, takeover, policy):
        self.previous = Old()
        self.current = import_module(policy["module"]).Bot(**policy["params"])
        self.takeover = takeover
        self.trace = getattr(self.current, "trace", [])

    def act(self, s):
        if s["seconds"] < self.takeover:
            return self.previous.act(s)
        if self.previous is not None:
            # Only transfer intelligence collected through the old seat's legitimate queries.
            self.current.ops = self.previous.ops
            self.current.recruited = self.previous.recruited.copy()
            self.previous = None
        return self.current.act(s)
