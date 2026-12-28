"""疾潮。兵营前置，初始部队先动，随后用便宜的兵和装甲维持压力。"""
from commander import Commander


class Bot(Commander):
    battle_style="rush"
    def plan(self,s):
        build=["Refinery","Barracks","Plant","Factory","Refinery","Academy","Plant","Turret"]
        mix=["Rocket","Rifle","Rifle","Rocket"]
        if self.counts["Factory"]:
            mix=["Rocket","Scout","Rifle","Tank","Rocket","Rifle","Tank","Skyguard"]
        if s["technology"]>=2:
            mix=["Gun","Tank","Rocket","Tank","Marksman","Skyguard","Rocket"]
            if s["faction"]=="gale":
                mix.extend(["Sapper","Sapper"])
        return build,mix,16,23 if s["map"]=="bay" else 15,12
