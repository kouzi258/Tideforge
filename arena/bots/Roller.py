"""铁辙。前沿集结、收车反冲锋和矿区反攻，专门检验密集步兵推进。"""
from math import dist
from botkit import roster, sites
from operations import Operations, relative


class Bot:
    def __init__(self):
        self.ops=Operations()
        self.formed=set()
        self.scattered=set()
        self.recruits=0
        self.push=False
        self.rolled=False
        self.returned=False
        self.deadline=0
        self.last_contact=0

    def act(self,s):
        self.ops.update(s)
        own=s["own"]
        now=s["seconds"]
        home=s["home"]
        big=s["map"]=="strait"
        def offset(x,z):return relative(s,home,x,z)
        def first(k):
            return next((u for u in own if u["kind"]==k and u["ready"]),None)
        orders=[]
        cash=s["economy"]["cash"]
        stats=roster(s["faction"])
        def train(u,k):
            nonlocal cash
            if not u or k not in s["trainable"] or cash<stats[k]["cost"]:return False
            orders.append(dict(cmd="train",actor=u["id"],kind=k))
            cash-=stats[k]["cost"]
            return True
        army=[u for u in own if u["ready"] and stats.get(u["kind"],{}).get("military") and not u.get("aboard")]
        hostile=[e for e in s["enemy"] if e["kind"] in ("Rifle","Rocket","Scout","Tank","Mortar","Engineer","Marksman","Sapper")
                 and not e.get("sea") and dist(e["at"],home)<38]
        if hostile:self.last_contact=now
        base,rig,yard=first("Base"),first("MCV"),first("Barracks")
        rally=offset(-7,14) if big else offset(10,-10)
        flank=offset(-12,15) if big else offset(15,-12)
        if base:
            if base["queue"]:
                job=base["queue"][0]
                if job["progress"]>=1:
                    name=job["kind"]
                    area={"Barracks":offset(-10,-10),"Plant":offset(-14,-2)}.get(name,base["at"])
                    legal=sites(name,area,radius=44,limit=1)
                    if legal:orders.append(dict(cmd="place",actor=base["id"],kind=name,at=legal[0]))
            elif not self.rolled and s["holdings"]>=2 and (now>=(70 if big else 42) or len(hostile)>=4):
                self.rolled=True
                self.deadline=now+42
                orders.append(dict(cmd="use",actor=base["id"]))
            else:
                for k in ("Barracks","Plant","Refinery"):
                    if not any(u["kind"]==k for u in own):
                        if k!="Refinery" or self.recruits>=6:train(base,k)
                        break
        if yard and len(yard["queue"])<2:
            if self.recruits<6 or first("Refinery") or self.rolled:
                k="Rocket" if self.recruits>=6 and self.recruits%3!=1 else "Rifle"
                if train(yard,k):self.recruits+=1
        if rig:
            if not self.rolled or self.returned:
                self.ops.deploy(s,rig,orders)
            else:
                targets=[v for v in hostile if not rig.get("sea") and v.get("resist",stats[v["kind"]]["resist"])<=rig["crush"]]
                if rig["hp"]<rig["max_hp"]*.24 or now>=self.deadline or s["holdings"]==1:
                    self.returned=True
                    self.ops.deploy(s,rig,orders)
                elif targets:
                    def priority(v):
                        cluster=sum(dist(v["at"],w["at"])<3 for w in targets)
                        return dist(v["at"],rig["at"])-cluster*1.65-6*(v["kind"]=="Rocket")
                    mark=min(targets,key=priority)
                    if rig.get("target")!=mark["id"] or rig["order"]!="crush":
                        orders.append(dict(cmd="crush",units=[rig["id"]],target=mark["id"]))
                elif rig["order"]!="move" and dist(rig["at"],flank)>2:
                    orders.append(dict(cmd="move",units=[rig["id"]],at=flank))
        if (now>=(156 if big else 90) and now-self.last_contact>7) or now>=(214 if big else 143):
            self.push=True
        reserve=[]
        for u in army:
            uid=u["id"]
            if u.get("engaged"):continue
            if not self.push:
                if uid not in self.formed:
                    reserve.append(uid)
                    self.formed.add(uid)
                continue
            if self.ops.visited and not self.ops.sites:
                pt=self.ops.search(s,u)
            else:pt=self.ops.anchor
            if pt and self.ops.accessible(u,pt) and (uid not in self.scattered or u["order"]=="stop" or dist(u.get("dest",pt),pt)>12):
                orders.append(dict(cmd="advance",units=[uid],at=pt))
                self.scattered.add(uid)
        if reserve:orders.append(dict(cmd="move",units=reserve,at=rally))
        return orders[:64]
