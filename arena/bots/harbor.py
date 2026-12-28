"""远港。双矿、反空和堡垒护住生产线，积累火炮和超武。"""
from commander import Commander


class Bot(Commander):
    battle_style="fleet"
    def plan(self,s):
        build=["Refinery","Plant","Barracks","Refinery","Factory","Turret","Plant","Academy",
               "Bastion","Lab","Plant","Sam","Plant","Orbital"]
        mix=["Rifle","Rocket","Skyguard","Rocket"]
        if self.counts["Factory"]:
            mix=["Tank","Rocket","Tank","Rifle","Skyguard","Scout"]
        if s["technology"]==2:
            mix=["Gun","Tank","Rocket","Marksman","Flak"]
        if s["technology"]==3:
            mix=["Bombard","Tank","Barrage","Skyguard","Siege","Rocket","Tank","Flak"]
        return build,mix,28,103 if s["map"]=="bay" else 124,23
