"""最小示例。部署、采矿、出步兵，集中攻击已知出生点。"""
from botkit import sites


def act(obs):
    own = obs["own"]
    for u in own:
        if u["kind"] == "MCV" and u["ready"]:
            return [{"cmd":"use", "actor":u["id"]}]
    base = next((u for u in own if u["kind"]=="Base" and u["ready"]), None)
    orders = []
    buildings = {u["kind"] for u in own}
    if base and base["queue"]:
        work = base["queue"][0]
        if work["progress"] == 1:
            kind = work["kind"]
            near = obs["mines"][obs["side"]]["at"] if kind=="Refinery" else None
            choices = sites(kind, near)
            if choices:
                orders.append({"cmd":"place", "actor":base["id"], "at":choices[0]})
    elif base:
        for kind in ("Refinery","Plant","Barracks"):
            if kind not in buildings and kind in obs["trainable"]:
                orders.append({"cmd":"train","kind":kind})
                break
    if "Rifle" in obs["trainable"] and not any(u.get("queue") for u in own if u["kind"]=="Barracks"):
        orders.append({"cmd":"train","kind":"Rifle"})
    idle = [u["id"] for u in own if u["kind"] in ("Tank","Scout","Rocket","Rifle") and u["order"]=="stop"]
    if idle and obs["seconds"] >= 42:
        # 军队和兵营失去主基地后仍可继续战斗。
        target=next((v["at"] for v in obs["enemy"] if v.get("keeps_in_play")),obs["enemy_home"])
        orders.append({"cmd":"advance","units":idle,"at":target})
    return orders

