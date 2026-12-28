"""Optional Helm experiment for lab.game. No model, deployment or suite writes."""
if __name__ == "__main__":
    import sys
    from pathlib import Path

    arena = Path(__file__).resolve().parents[1] / "arena"
    sys.path[:0] = [str(arena / "bots"), str(arena / "sdk")]

import Helm
import helm_net as net


ARMS = {"prospect": "expand", "industry": "column", "flight": "wing"}


class Bot(Helm.Bot):
    """Audit by default. Opt in with bridge=True for a single procurement quote."""

    def __init__(self, bridge=False, **opts):
        super().__init__(**opts)
        self._eco_enabled = bridge
        self._eco_note = None

    def pick_plan(self):
        rule = net.MACRO[self.rule()]
        index = len(self.reasons)
        super().pick_plan()
        self._eco_note = None
        if index < len(self.reasons) and self.reasons[index][1] == "decision":
            # Preserve both the positional fields and the 260-event log limit.
            self._eco_note = dict(rule=rule, arm=ARMS.get(net.MACRO[self.posture]),
                                  enabled=self._eco_enabled, offer=None)
            self.reasons[index].append(self._eco_note)

    def purchase_goal(self):
        original = super().purchase_goal()
        if not self._eco_enabled or original != (None, None):
            return original
        arm = ARMS.get(net.MACRO[self.posture])
        if (not arm or self.purchase != "auto" or self.budget_plan != "normal"
                or self.s.get("blitz") or self.down or not self.income or not self.bases
                or self.scare or self.crisis or self.guard_alarm or self.uncovered
                or self.shift_plan or self.commitment or self.fleet_reserve or self.route_order):
            return original
        if self.model not in ("off", None) and net.read_model(self.model).get("procurement"):
            return original
        # Preserve initial build order. This also avoids requesting a new
        # land-access query for a sea base with no known onshore producer.
        if not any(self.count[k] for k in ("Factory", "Barracks", "Airfield")):
            return original
        previous = self.budget_plan
        try:
            self.budget_plan = arm
            goal, bill = super().purchase_goal()
        finally:
            self.budget_plan = previous
        if not bill or self.pending[bill]:
            return original
        cost = self.ops.stats[bill]["cost"]
        if cost <= self.cash and bill not in self.s["trainable"]:
            return original
        if goal == "Refinery":
            if not self.do_expand or not self.mine_hint or self.pending["Refinery"]:
                return original
        elif self.do_expand and (self.mine_hint or self.extension) and not self.pending["Refinery"]:
            return original
        # priority_build can bypass the normal one-mine construction cushion.
        if self.income == 1 and bill in ("Factory", "Academy", "Lab") and self.cash < cost + 650:
            return original
        if self._eco_note is not None and self._eco_note["offer"] is None:
            self._eco_note["offer"] = [self.now, goal, bill]
        return goal, bill


def windows(row):
    """Yield per-decision observations, never treating a quote as a purchase."""
    if not row["job"].get("archive"):
        raise ValueError("archive=True is required for engine purchase receipts")
    strategy = row["strategy"]
    decisions = [r for r in strategy if r[1] == "decision"]
    for i, event in enumerate(decisions):
        meta = next((item for item in event[3:] if isinstance(item,dict) and "rule" in item),None)
        if meta is None:
            raise ValueError("expected a lab result produced by eco10.Bot")
        if i+1 == len(decisions) and len(strategy) >= 260:
            break  # censored by the strategy log, not a long final decision
        stop = decisions[i+1][0] if i+1 < len(decisions) else row["seconds"]
        macro = event[2].split("+")[0]
        offer = meta["offer"]
        paid = None
        if offer:
            start, _, bill = offer
            paid = next((t for t, k, _ in row["training"] if k == bill and start <= t < stop), None)
        yield dict(start=event[0], stop=stop, macro=macro, changed=macro != meta["rule"],
                   receipt=paid, **meta)


def _check():
    """Engine-free, deterministic fixtures for the parent scheduler."""
    from collections import Counter
    from types import SimpleNamespace

    b = Bot(bridge=False, model="off")
    b.s = dict(technology=1, trainable=["Tank"])
    b.bases, b.income, b.now, b.cash, b.stream = [1], 2, 110, 2200, 50
    b.crisis = b.guard_alarm = b.scare = b.down = b.uncovered = False
    b.posture = net.MACRO.index("industry")
    b.count, b.pending, b.reading = Counter(Factory=1), Counter(), Counter()
    b.fort_line, b.any_yard, b.air_risk, b.enemy_foot = False, 1, 0, 0
    b.do_expand = b.overseas = False
    b.ops = SimpleNamespace(stats={"Tank": dict(factory="Factory", cost=1000, requires=[])})
    assert b.purchase_goal() == (None, None)
    b._eco_enabled = True
    assert b.purchase_goal() == ("Tank", "Tank") and b.budget_plan == "normal"
    for key in ("down", "scare", "guard_alarm", "shift_plan", "commitment", "route_order"):
        previous = getattr(b, key)
        setattr(b, key, True)
        assert b.purchase_goal() == (None, None)
        setattr(b, key, previous)
    b.do_expand, b.mine_hint = True, [1, 2]
    assert b.purchase_goal() == (None, None)
    meta = dict(rule="screen", arm="column", enabled=True, offer=[110, "Tank", "Tank"])
    events = [[110, "decision", "industry+coast+none", meta],
              [130, "decision", "screen+coast+none", dict(meta, offer=None, arm=None)]]
    row = dict(job=dict(archive=True), strategy=events, seconds=145,
               training=[[109, "Tank", 1000], [130, "Tank", 1000]])
    first, second = windows(row)
    assert first["changed"] and first["receipt"] is None and not second["changed"]
    row["training"].insert(1, [110, "Tank", 1000])
    assert next(windows(row))["receipt"] == 110


if __name__ == "__main__":
    _check()
    print("eco10 fixtures passed")
