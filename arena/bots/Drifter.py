"""搜捕测试。基地车沿海岸换向，侦察到追兵才调整航向。仅使用己方视野。"""
from math import dist


class Bot:
    def __init__(self):
        self.index = 0
        self.goal = None
        self.switch_after = 0
        self.direction = 1

    def act(self, s):
        rig = next((u for u in s["own"] if u["kind"] == "MCV" and u["ready"]), None)
        if not rig:
            return []
        sign = 2*s["side"] - 1
        route = ([(282,-189),(284,190),(11,192),(-283,189),(-277,-188),(6,-190)]
                 if s["map"] == "strait" else
                 [(73,-47),(71,48),(-70,47),(-68,-47)])
        path = [[x*sign,z*sign] for x,z in route]
        pos = rig["at"]
        if dist(pos,path[self.index]) < 8:
            self.index = (self.index + self.direction) % len(path)
        pursuit = [u for u in s["enemy"] if dist(u["at"],pos)<19]
        if pursuit and self.switch_after < s["seconds"]:
            # Only reverse if the current route would take us closer to them.
            target = path[self.index]
            if min(dist(t["at"],target) for t in pursuit) < dist(pos,target):
                self.direction = -self.direction
                self.index = (self.index + self.direction) % len(path)
                self.switch_after = s["seconds"] + 12
        dest = path[self.index]
        if dest == self.goal and rig["order"] == "move":
            return []
        self.goal = dest
        return [dict(cmd="move",units=[rig["id"]],at=dest)]
