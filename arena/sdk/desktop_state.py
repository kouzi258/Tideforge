"""Data-only save states for the installed human sparring partners.

Fields are fixed by the constructors of the shipped policies. Observations,
map caches and derived per-turn values are rebuilt by the next decision.
No module names, bytecode, dynamic imports or executable objects in saves.
"""
from collections import Counter
from math import isfinite


def freeze(value, depth=0):
    if depth > 18:
        raise ValueError("policy state too deep")
    inner = lambda v: freeze(v, depth + 1)
    if value is None or type(value) in (int, bool, str):
        return value
    if type(value) is float and isfinite(value):
        return value
    if type(value) in (list, set, tuple):
        values = sorted(value, key=repr) if type(value) is set else value
        return [type(value).__name__, [inner(v) for v in values]]
    if type(value) in (dict, Counter):
        return [type(value).__name__, [[inner(k), inner(v)] for k, v in value.items()]]
    raise TypeError("unsupported desktop state value")


def thaw(value, depth=0):
    if depth > 18:
        raise ValueError("policy state too deep")
    if value is None or type(value) in (bool, int, str, float):
        if type(value) is float and not isfinite(value):
            raise ValueError("non-finite policy number")
        return value
    if type(value) is not list or len(value) != 2 or type(value[1]) is not list:
        raise ValueError("invalid policy value")
    tag, data = value
    inner = lambda v: thaw(v, depth + 1)
    if tag in ("dict", "Counter"):
        result = {inner(k): inner(v) for k, v in data}
        return Counter(result) if tag == "Counter" else result
    if tag in ("list", "tuple", "set"):
        return {"list": list, "tuple": tuple, "set": set}[tag](inner(v) for v in data)
    raise ValueError("unknown desktop state value")


def fields(obj, template):
    return {k: freeze(vars(obj)[k]) for k in vars(template) if k != "ops"}


def assign(obj, template, values):
    keys = set(vars(template)) - {"ops"}
    if set(values) != keys:
        raise ValueError("incompatible policy fields")
    for name in keys:
        value = thaw(values[name])
        if name == "model" and value != vars(template)[name]:
            raise ValueError("desktop policy cannot change weights")
        vars(obj)[name] = value



# Only the exact published 0.11.8 preview layout can omit these fields.
# Rebuild transient effects from empty queues, preserving the original
# normal-mode evasion preference. Model paths are still checked by assign.
HELM_PREVIEW_NEW=frozenset("""
    blitz_evasion extra_spreads first_spread warnings
    post_active post_at post_cleared post_contact post_echo post_hits
    post_orders post_power post_wounds sentry
    shift_aim shift_cost shift_deadline shift_epoch shift_funded shift_last
    shift_log shift_next shift_plan shift_producer shift_progress shift_started transition
    rescout verify_next verify_trip grid_policy grid_focus
    investment_mode commitment invested sale_policy siting fleet_cover fleet_reserve lead_line
""".split())

def preview_fields(blank,values):
    keys=set(vars(blank))-{'ops'}
    if set(values)!=keys-HELM_PREVIEW_NEW:return values
    # Idle flags are the normal installed defaults, never data from disk.
    additions={k:freeze(vars(blank)[k]) for k in HELM_PREVIEW_NEW}
    return {**additions,**values}

class State:
    def __init__(self, policy, name):
        self.policy = policy
        self.name = name
        self.blank = type(policy)()

    def battle_blank(self):
        from blitz import Battle
        return Battle("spear" if self.name in ("Breaker", "Phoenix", "Helm") else getattr(self.policy, "battle_style", "guard"))

    def read(self):
        battle = hasattr(self.policy, "battle")
        obj = self.policy.battle if battle else self.policy
        blank = self.battle_blank() if battle else self.blank
        saved = {"layout": 1, "policy": self.name, "blitz": battle,
                 "agent": fields(obj, blank), "operations": fields(obj.ops, blank.ops)}
        if battle and self.name in ("Phoenix", "Helm"):
            # Rapid responses run outside the shared sudden-death combat planner.
            saved["response"] = fields(self.policy, self.blank)
        return saved

    def write(self, saved, context):
        if saved["layout"] != 1 or saved["policy"] != self.name:
            raise ValueError("different desktop policy")
        if saved["blitz"]:
            if not context.get("blitz"):
                raise ValueError("wrong opening")
            if self.name in ("Phoenix", "Helm"):
                response=saved["response"]
                if self.name=="Helm":response=preview_fields(self.blank,response)
                assign(self.policy, self.blank, response)
            self.policy.battle = self.battle_blank()
            obj, blank = self.policy.battle, self.battle_blank()
        else:
            obj, blank = self.policy, self.blank
        fields_to_load=saved["agent"]
        if not saved["blitz"] and self.name=="Helm":
            fields_to_load=preview_fields(blank,fields_to_load)
        assign(obj, blank, fields_to_load)
        # Rebuild local read-only tables from the match context. Reapply the
        # exact patrol order and sighting history after initialization.
        obj.ops.prepare(context)
        assign(obj.ops, blank.ops, saved["operations"])
