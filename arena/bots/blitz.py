"""巅峰决战指挥。使用本席观察、公开地图和兵种表，正常局仍由原脚本控制。"""
from collections import Counter, defaultdict
from math import dist
from operations import Operations, relative, viable

GUNS = {"Bombard","Barrage","Gun","Carrier","Cruiser","Mortar","Bomber"}
DEFENSE = {"Citadel","Bastion","Sam","Turret"}
PRIORITY = {"Bombard":24,"Carrier":21,"Citadel":22,"Barrage":20,"Hero":17,
            "Orbital":16,"Cruiser":16,"Factory":15,"Airfield":13,"Barracks":12,
            "Shipyard":12,"Bastion":12,"Sam":14,"Base":11,"Pulse":10}

class Battle:
    def __init__(self, style):
        self.style=style
        self.ops=Operations()
        self.path={}
        self.last_shot=-60
        self.scans=0
        self.stock=0

    def act(self,s):
        self.ops.update(s)
        self.s=s
        self.now=s["seconds"]
        self.gale=s["faction"]=="gale"
        self.units=[u for u in s["own"] if u["ready"] and not u.get("aboard")]
        self.deploy=[u for u in self.units if not viable(u) and u['kind'] in self.ops.stats and 'order' in u]
        # The brief view omits the derived range and movement layer.
        self.deploy=[dict(u,layer=u.get("layer",2 if self.ops.stats[u["kind"]]["air"] else
                                      1 if self.ops.stats[u["kind"]]["sea"] else 0),
                          range=u.get("range",self.ops.stats[u["kind"]]["weapon"].get("range",0)))
                     for u in self.deploy]
        self.enemy=[e for e in s["enemy"] if e["kind"] not in ("Station","House","Wall")]
        self.port=self.ops.book["ports"][1-s["side"]]
        self.group=defaultdict(list)
        self.orders=[]
        self.change_protocol()
        self.fire_support()
        self.recruit()
        self.direct()
        for (cmd,pt),ids in self.group.items():
            self.orders.append(dict(cmd=cmd,at=list(pt),units=ids))
        return self.orders[:64]

    def change_protocol(self):
        state=self.s["protocols"]
        if self.gale:
            plan=("racks","flare","run","pursuit","frenzy")
        else:
            plan=("aviation","survey","turnaround","hull","dome") if self.style=="fleet" else ("hull","dome","blackout","aviation","survey")
        can=next((k for k in plan if k in state["learnable"]),None)
        if can:self.orders.append(dict(cmd="unlock",protocol=can))
        visible=[u for u in self.enemy if u.get("in_vision")]
        fighting=[u for u in self.deploy if u.get("engaged") and u["layer"]==0]
        for code in state["ready"]:
            pos=None
            if code in ("frenzy","dome","drop") and fighting:
                best=max(fighting,key=lambda u:sum(dist(v["at"],u["at"])<9 for v in fighting))
                if code!="drop" or self.ops.on_land(best["at"]):pos=best["at"]
            if code in ("blackout","run") and visible:
                pos=max(visible,key=lambda e:sum(dist(v["at"],e["at"])<10 for v in visible))["at"]
            if code in ("survey","flare"):pos=self.ops.anchor
            if pos:self.orders.append(dict(cmd="support",protocol=code,at=pos))

    def fire_support(self):
        # Target structures known from sensors or public superweapon broadcasts.
        sites=[(k,p) for k,p,t,_ in self.ops.sites.values() if k!="MCV" and t>self.now-75]
        def fire_score(item):
            kind,pos=item
            score=PRIORITY.get(kind,5)
            if self.style=="fleet" and kind in ("Factory","Shipyard","Orbital"):score+=10
            if self.style=="spear" and kind in ("Citadel","Airfield"):score+=8
            return score+sum(9 for k,p in sites if dist(pos,p)<11)
        for u in self.units:
            k=u["kind"]
            if u.get("cooldown") or "emp" in u:continue
            if k=="Sentinel":
                choices=(self.s["enemy_home"],self.port,self.ops.anchor)
                self.orders.append(dict(cmd="use",actor=u["id"],at=choices[self.scans%3]))
                self.scans+=1
            if k in ("Pulse","Orbital") and sites and self.now-self.last_shot>6:
                target=max(sites,key=fire_score)[1]
                if k=="Pulse":
                    crowd=[x for x in self.enemy if x["kind"] in DEFENSE or x["kind"] in ("Siege","Barrage","Flak")]
                    if crowd:target=max(crowd,key=lambda e:sum(dist(v["at"],e["at"])<12 for v in crowd))["at"]
                self.orders.append(dict(cmd="use",actor=u["id"],at=target))
                self.last_shot=self.now

    def recruit(self):
        # Leave the factory free for normal replacements between extra orders.
        if self.now<self.stock:return
        self.stock=self.now+4
        counts=Counter(u["kind"] for u in self.s["own"])
        for u in self.units:counts.update(w["kind"] for w in u.get("queue",()))
        room=100-self.s["economy"]["pop"]-self.s["economy"]["reserved"]
        if room<=0:return
        mixes={"spear":[("Bombard",3),("Flak",4),("Siege",5),("Gunship",5),("Rocket",6),("Cruiser",3)],
               "fleet":[("Carrier",3),("Cruiser",4),("Gunship",8),("Skyguard",4),("Flak",4),("Bombard",3)],
               "rush":[("Gunship",6),("Tank",7),("Rocket",7),("Barrage",4),("Interceptor",4)],
               "guard":[("Skyguard",5),("Gun",5),("Bombard",4),("Cruiser",4),("Gunship",5)]}
        queue=mixes.get(self.style,mixes["guard"])
        if self.gale:queue=[("Bomber",4),("Bombard",3),("Interceptor",3)]+queue
        for kind,limit in queue:
            if counts[kind]>=limit or kind not in self.s["trainable"]:continue
            producer=self.ops.stats[kind]["factory"]
            if not any(u["kind"]==producer and not u.get("queue") for u in self.units):continue
            self.orders.append(dict(cmd="train",kind=kind))
            break

    def direct(self):
        home=self.s["home"]
        aim=self.s["enemy_home"]
        land=[(k,p) for k,p,_,sea in self.ops.sites.values() if not sea and self.ops.on_land(p)]
        if land and (self.ops.visited or self.now>(100 if self.s["map"]=="strait" else 16)):
            aim=min(land,key=lambda q:dist(q[1],home)-PRIORITY.get(q[0],4)*1.6)[1]
        big=self.s["map"]=="strait"
        alerts=[v for v in self.ops.threats if not viable(v)]
        # Keep the armour together. A screen covers the guns while the fleet
        # races to sea and the aircraft get their own target list.
        wait={"rush":0,"fleet":21,"guard":29,"spear":5}.get(self.style,8)
        for u in self.deploy:
            k,p=u["kind"],u["at"]
            if u.get("flight","ready")!="ready" or u.get("order") in ("salvo","dive") or "emp" in u:continue
            if u.get("active") and u.get("order")=="hold":continue
            if k=="Sentinel":continue
            if self.evade(u):continue
            if self.skill(u):continue
            if k=="Engineer":
                targets=[v for v in self.s.get("neutral",()) if v.get("service") in ("workshop","hospital")]
                if targets and u.get("order")!="engineer":
                    self.orders.append(dict(cmd="use",actor=u["id"],target=min(targets,key=lambda v:dist(v["at"],p))["id"]))
                continue
            if u.get("engaged") and k not in ("Bomber","Interceptor"):continue
            if u["layer"]==1:
                ships=[v for v in self.enemy if v.get("sea") or self.ops.enemies.get(v["kind"],{}).get("class")=="ship"]
                target=min(ships,key=lambda v:dist(p,v["at"]))["at"] if ships else self.port
                if not ships and dist(p,self.port)<15:target=self.ops.anchor
                self.travel(u,target)
            elif u["layer"]==2:
                sky=[v for v in self.enemy if self.ops.enemies.get(v["kind"],{}).get("air")]
                if k=="Interceptor":
                    target=min(sky,key=lambda v:dist(p,v["at"]))["at"] if sky else relative(self.s,home,22,0)
                elif alerts and k in ("Gunship","Seeker","Mariner"):
                    target=min(alerts,key=lambda v:dist(v["at"],p))["at"]
                elif k=="Bomber" and self.ops.sites:
                    target=max(self.ops.sites.values(),key=lambda v:PRIORITY.get(v[0],5)-dist(v[1],p)*.09)[1]
                elif self.style=="fleet" and self.now<(44 if big else 14):target=self.port
                else:target=self.ops.anchor
                if self.ops.visited and not self.ops.sites:target=self.ops.search(self.s,u) or target
                self.travel(u,target)
            else:
                if not self.ops.accessible(u,aim):aim=self.s["enemy_home"]
                if alerts and dist(home,p)<42 and (k in ("Flak","Skyguard","Rocket","Siege") or self.style=="guard"):
                    target=min(alerts,key=lambda v:dist(p,v["at"]))["at"]
                    if self.ops.accessible(u,target):self.travel(u,target);continue
                if self.now<wait:continue
                if big and self.style=="spear" and self.now<57 and k in ("Tank","Hero","Siege","Flak","Scout"):
                    if p[0]*(1-2*self.s["side"])<65:
                        self.travel(u,relative(self.s,[0,0],82,-42));continue
                self.travel(u,aim)

    def travel(self,u,target,cmd="advance"):
        target=self.ops.bounds(target)
        uid=u["id"]
        old=self.path.get(uid)
        if old and u.get("order")==cmd and dist(old,target)<7:return
        if dist(u["at"],target)<2:return
        self.path[uid]=target
        self.group[cmd,tuple(target)].append(uid)

    def evade(self,u):
        for strike in self.s["warnings"]:
            if strike["kind"]!="Orbital" or u["layer"]==2:continue
            p=u["at"];d=dist(strike["at"],p)
            if d>=17:continue
            goal=[a+20*(a-b)/max(.1,d) for a,b in zip(p,strike["at"])]
            if self.ops.accessible(u,goal) or u["layer"]==1:
                self.travel(u,goal,"move")
                return True
        return False

    def skill(self,u):
        k=u["kind"]
        if u.get("cooldown") or "emp" in u or not self.enemy:return False
        pos=u["at"]
        ability=self.ops.stats[k]["ability"]
        if self.gale and k=="Interceptor" and u.get("rounds"):
            ground=[v for v in self.enemy if v["kind"] in ("Bombard","Barrage","Siege","Carrier","Cruiser","Gun","Sam","Citadel","Airfield") and dist(pos,v["at"])<41.8]
            if ground:
                def impact(e):
                    nearby=sum(1 for v in ground if dist(v["at"],e["at"])<5)
                    return (e["kind"]=="Bombard")*12+nearby*3+(e["hp"]<670)*6-dist(pos,e["at"])*.25
                victim=max(ground,key=impact)
                if impact(victim)>0 or u["hp"]<u["max_hp"]*.55:
                    self.orders.append(dict(cmd="use",actor=u["id"],target=victim["id"]))
                    return True
        if k in GUNS:
            lo,hi=ability.get("min_range",0)+.15,ability.get("max_range",0)-.15
            targets=[v for v in self.enemy if lo<dist(pos,v["at"])<hi and
                     not self.ops.enemies.get(v["kind"],{}).get("air") and v["kind"]!="Sub"]
            if targets:
                target=max(targets,key=lambda e:PRIORITY.get(e["kind"],4)+sum(3 for v in targets if dist(v["at"],e["at"])<5))
                self.orders.append(dict(cmd="use",actor=u["id"],at=target["at"]))
                return True
        if k=="Medic":
            def can_help(e):
                if not self.ops.stats[e["kind"]]["infantry"] or dist(e["at"],pos)>5.95:return False
                if self.gale:return e["id"]!=u["id"] and not e.get("stimulant")
                return e.get("slowed") or e["hp"]<e["max_hp"]-.1
            if not any(can_help(e) for e in self.deploy):return False
        if k not in ("Siege","Tank","Rocket","Flak","Skyguard","Warden","Hero","Gunship","Seeker","Marksman","Scout","Cutter","Medic"):return False
        nearest=min(self.enemy,key=lambda v:dist(v["at"],pos))
        if dist(pos,nearest["at"])>max(8,u.get("range",8)+1):return False
        if k=="Tank" and (not self.gale or u.get("alternate")):return False
        if k=="Warden" and not any(dist(pos,v["at"])<6.95 and (v["kind"] in DEFENSE or self.ops.enemies.get(v["kind"],{}).get("class")=="vehicle") for v in self.enemy):return False
        if ability["aim"]!="self":return False
        self.orders.append(dict(cmd="use",actor=u["id"]))
        return k in ("Siege","Rocket","Flak","Skyguard") and not self.gale
