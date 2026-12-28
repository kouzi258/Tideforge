"""铸潮 0.11.4 · 破阵。前压与续战，使用 Bot SDK 的己方视野和公开地图。"""
from collections import Counter, defaultdict
from math import dist, cos, sin, pi
from botkit import sites
from operations import Operations, viable, relative, direction, can_damage

COMBAT = {"Rifle","Rocket","Tank","Scout","Siege","Marksman","Sapper","Flak",
          "Skyguard","Gunship","Gun","Warden","Barrage","Mortar","Hero","Bombard"}


SEA_PLAN = ("hull","dome","blackout","aviation","survey")
GALE_PLAN = ("pursuit","frenzy","drop","bounty","mines")


class Bot:
    def __init__(self):
        self.ops=Operations()
        self.recruited=Counter()
        self.engineering={}
        self.mine_hint=None
        self.fallback={}
        self.placement={}
        self.last_danger=-1000
        self.push=False
        self.march_time=90
        self.gathered=set()
        self.departed=set()
        self.rolling={}
        self.wing=set()
        self.extension=None
        self.search_cast=0
        self.next_build={}
        self.last_flak=-1000
        self.regroup=False
        self.last_crossing=-1000
        self.flight_legs={}
        self.last_ship=-1000
        self.last_bombardment=-1000
        self.raider=None
        self.harbor_checks={}

    def act(self,s):
        if s.get("blitz"):
            from blitz import Battle
            if not hasattr(self,"battle"):
                self.battle=Battle("spear")
            return self.battle.act(s)
        self.s=s
        self.ops.update(s)
        self.now=s["seconds"]
        self.big=s["map"]=="strait"
        self.gale=s["faction"]=="gale"
        self.home=self.ops.base
        self.enemy=s["enemy_home"]
        self.own=s["own"]
        self.live=[u for u in self.own if u["ready"] and not u.get("aboard")]
        self.army=[u for u in self.live if u["kind"] in COMBAT]
        self.count=Counter(u["kind"] for u in self.own)
        self.pending=Counter(w["kind"] for u in self.own for w in u.get("queue",()))
        self.orders=[]
        self.guard_post=None
        self.cash=s["economy"]["cash"]
        self.primary_income=[u for u in self.live if u["kind"]=="Refinery"]
        self.grouped=defaultdict(list)
        self.threats=self.ops.threats
        if self.threats:self.last_danger=self.now
        self.alert=self.now-self.last_danger<9
        self.sky=self.now-self.ops.seen_air<48
        self.sweep=self.ops.visited and not self.ops.sites
        self.water=(self.now-self.ops.seen_water<105 or
                    any(self.ops.offshore(pt) for _,pt,_,_ in self.ops.sites.values()))
        self.expedition=self.water or (self.sweep and self.now>90)
        self.remote=self.water and self.ops.offshore(self.ops.anchor)
        if any(self.ops.enemies.get(v["kind"],{}).get("class")=="ship" for v in s["enemy"]):
            self.last_ship=self.now
        raiders=[v for v in s["enemy"] if v["kind"] in ("Cruiser","Carrier","Frigate")
                 and any(dist(v["at"],a["at"])<40 for a in self.ops.anchors)]
        if raiders:
            self.last_bombardment=self.now
            self.raider=min(raiders,key=lambda v:dist(v["at"],self.home))["at"]
        self.coast_alert=self.now-self.last_bombardment<23
        self.maritime=self.ops.visited and not self.ops.active and self.now-self.last_ship<110
        if self.maritime:
            self.expedition=True
            self.check_harbor()
        if self.big and any(v["kind"] in COMBAT and dist(v["at"],self.home)<dist(v["at"],self.enemy)
                            for v in s["enemy"]):
            self.last_crossing=self.now
        if any(v["kind"] in ("Sam","Flak","Skyguard","Interceptor") for v in s["enemy"]):
            self.last_flak=self.now
        self.entrenched=(self.now>300 and self.now-self.last_flak<90 and
                         bool(self.ops.sites) and not self.remote)
        # A failed attack must not leave the next mine undefended for the
        # whole saving period. Rally reinforcements until they form a squad.
        if len(self.army)>=9 or not self.primary_income or self.remote:
            self.regroup=False
        elif (self.push and len(self.army)<5 and not self.ops.active and not self.sweep
              and (self.alert or (self.now>155 and self.now-self.last_crossing<18))):
            self.regroup=True
        self.deploy()
        self.economy()
        self.claim()
        self.protocols()
        self.combat()
        for (cmd,target),ids in self.grouped.items():
            if ids:self.orders.append(dict(cmd=cmd,target=target,units=ids))
        return self.orders[:64]

    def where(self, x,z, home=None):
        return self.ops.bounds(relative(self.s,home or self.home,x,z))

    def order(self, u, cmd, **args):
        self.orders.append(dict(cmd=cmd,actor=u["id"],**args))

    def move(self,u,pt,cmd="advance",tolerance=2.2):
        pt=self.ops.bounds(pt)
        if not self.ops.accessible(u,pt):return
        if u.get("order")==cmd and dist(pt,u.get("dest",pt))<=tolerance:return
        self.orders.append(dict(cmd=cmd,units=[u["id"]],at=pt))


    def attack(self,u,e):
        if u.get("target")!=e["id"] or u["order"]!="attack":
            self.grouped[("attack",e["id"])].append(u["id"])

    def deploy(self):
        for rig in self.live:
            if rig["kind"]!="MCV":continue
            uid=rig["id"]
            targets=[v for v in self.s["enemy"] if v["kind"] in {"Rifle","Rocket","Mortar","Marksman","Tank","Scout"}
                     and not v.get("sea") and dist(rig["at"],v["at"])<12]
            if targets and self.s.get("holdings",0)>1 and rig["hp"]>rig["max_hp"]*.44 and not rig.get("sea"):
                victim=min(targets,key=lambda v:dist(v["at"],rig["at"]))
                if dist(victim["at"],rig["at"])<6.5 and len([v for v in targets if v["kind"]=="Rocket"])<4:
                    if rig.get("target")!=victim["id"]:
                        self.grouped[("crush",victim["id"])].append(uid)
                    continue
            dest=None
            if self.count["Base"]:
                if uid not in self.rolling:
                    far=max((u["at"] for u in self.live if u["kind"]=="Refinery"),
                            key=lambda pt:dist(self.home,pt),default=self.home)
                    goal=self.where(-8,11,far) if dist(self.home,far)>22 else self.where(-4,-31)
                    self.rolling[uid]=(goal,self.now)
                goal,start=self.rolling[uid]
                if self.now-start<30 and dist(rig["at"],goal)>10 and not self.alert:
                    self.move(rig,goal,"move")
                    continue
                if self.now-start<40:dest=goal
            self.ops.deploy(self.s,rig,self.orders,dest)

    def buy(self,u,kind,keep=0):
        stats=self.ops.stats[kind]
        if (self.cash<stats["cost"]+keep or kind not in self.s["trainable"] or
                u["kind"]!=stats["factory"] or (kind=="MCV" and self.pending[kind])):
            return False
        self.order(u,"train",kind=kind)
        self.cash-=stats["cost"]
        self.pending[kind]+=1
        self.recruited[kind]+=1
        return True

    def construction(self,base):
        at=base["at"]
        offsets={"Plant":(-11,3),"Barracks":(19,-3),"Factory":(2,14),"Airfield":(-9,15),
                 "Academy":(-15,-10),"Lab":(-3,-15),"Turret":(8,1),"Sam":(5,8),
                 "Bastion":(12,4),"Citadel":(14,-10),"Orbital":(-8,-17)}
        for index,w in enumerate(base["queue"]):
            if w["progress"]<1:continue
            k=w["kind"]
            if k=="Refinery":
                anchor=self.s["mines"][self.extension[0]]["pad"] if self.extension else self.mine_hint or at
            elif k=="Turret" and self.threats:
                dx,dz=direction(at,self.threats[0]["at"])
                anchor=self.ops.bounds([at[0]+8*dx,at[1]+8*dz])
            else:anchor=self.where(*offsets.get(k,(0,0)),home=at)
            options=sites(k,anchor,radius=56 if k=="Refinery" else 34,limit=8)
            # After an unplaced kit survives a tick the previous site may be
            # blocked by an unseen unit. Space out retries on a unique mine pad.
            key=(base["id"],k)
            previous,last=self.placement.get(key,(None,-1000))
            if previous and self.now-last<7:
                if k=="Refinery" and self.now-last<2.5:continue
                elif k!="Refinery":
                    distant=[p for p in options if dist(p,previous)>5]
                    if not distant:options=sites(k,self.where(-10,10,at),radius=42,limit=8)
                    else:options=distant
            if options:
                self.order(base,"place",kind=k,at=options[0])
                self.placement[key]=options[0],self.now
                self.fallback.pop(k,None)
            else:
                self.fallback.setdefault(k,self.now)
                if self.now-self.fallback[k]>10:
                    self.order(base,"cancel",index=index)
                    self.next_build[k]=self.now+15
                    self.fallback.pop(k,None)
                    break

    def expand(self):
        # Every active mine keeps its original truck. Send an extra one to survey
        # and extend the build radius. Use the same worker at the next empty pad.
        refs=self.primary_income
        self.mine_hint=None
        if not refs or self.count["Base"]==0 or self.now<((65 if self.big else 85) if self.gale else (93 if self.big else 88)):return 0
        taken={u.get("mine") for u in refs}
        bound={u.get("worker") for u in refs if u.get("worker")}
        free=[u for u in self.live if u["kind"]=="Hauler" and u["id"] not in bound]
        limit=2 if self.now<175 else 3 if self.now<300 else 4
        if self.extension and self.extension[0] in taken:
            self.extension=None
        if len(refs)>=limit:
            if free and free[0].get("anchored"):self.order(free[0],"use")
            return 0
        if self.pending["Refinery"]:return 0
        if self.extension is None:
            available=[m for m in self.s["mines"] if m["mine"] not in taken and
                       dist(m["pad"],self.home)<dist(m["pad"],self.enemy)+20]
            if not available:return 0
            def price(m):
                return dist(self.home,m["pad"])+(10 if m["sea"] else 0)+self.next_build.get(m["mine"],0)
            best=min(available,key=price)
            self.extension=(best["mine"],self.now)
        index,began=self.extension
        pad=self.s["mines"][index]["pad"]
        if sites("Refinery",pad,limit=1,radius=2):
            self.mine_hint=pad
            return 2500
        if self.now-began>100 and not self.pending["Refinery"]:
            self.next_build[index]=self.next_build.get(index,0)+50
            self.extension=None
            return 0
        if not free:
            if not self.pending["Hauler"] and not self.alert:
                for ref in refs:
                    if ref.get("worker") and not ref["queue"] and self.buy(ref,"Hauler"):break
            return 650 if not self.alert and self.now<began+30 else 0
        truck=free[0]
        d=dist(pad,truck["at"])
        if truck.get("anchored"):
            if d>17 or self.now-began>30:self.order(truck,"use")
        elif 8.1<=d<=10 and truck.get("can_toggle_beacon"):
            self.order(truck,"use")
        elif truck["order"]!="move" or d>16 and self.now-began<3:
            locations=[]
            g=self.ops.ground
            for j in range(20):
                p=[round(pad[0]+9*cos(j*pi/10)),round(pad[1]+9*sin(j*pi/10))]
                if self.ops.bounds(p)!=p or dist(p,truck["at"])<1:continue
                r,c=p[1]-g["origin"][1],p[0]-g["origin"][0]
                layer=g["ground"] if self.ops.on_land(p) else g["water"]
                if all(layer[i][c-2:c+3]=="11111" for i in range(r-2,r+3)):
                    locations.append(p)
            if locations:self.move(truck,min(locations,key=lambda p:dist(p,truck["at"])),"move",.8)
        return 2500 if not self.alert else 0

    def economy(self):
        s=self.s
        bases=[u for u in self.live if u["kind"]=="Base"]
        for base in bases:self.construction(base)
        def have(kind):return self.count[kind]+self.pending[kind]
        econ=s["economy"]
        rigs=have("Base")+have("MCV")
        refineries=have("Refinery")
        # Do not spend the strike budget on a second yard as soon as the
        # account passes 3,500. Replacing a lost yard remains unconditional.
        siege_fund=(refineries>=3 and s["technology"]==3 and not have("Orbital")
                    and self.now>360 and len(self.army)>=9 and not self.alert)
        rigs_needed=not rigs or (rigs<2 and not siege_fund and self.now>250 and refineries>=2 and
                                  not self.alert and len(self.army)>=10 and self.cash>=3500)
        reserve=0
        factories=[u for u in self.live if u["kind"]=="Factory"]
        if factories and rigs_needed:
            if not self.buy(min(factories,key=lambda u:len(u["queue"])),"MCV"):
                if refineries and have("Hauler"):reserve=2850

        for u in self.live:
            if u["kind"]=="Refinery" and not u.get("worker") and not u["queue"] and not self.pending["Hauler"]:
                self.buy(u,"Hauler")
            if u["kind"] in {"Base","Factory","Refinery","Barracks","Airfield","Turret","Bastion","Citadel"}:
                if u["hp"]<u["max_hp"]*.72 and self.cash>=150 and not u.get("repair"):
                    self.order(u,"repair")

        if not econ["online"] and bases and not self.pending["Plant"]:
            # A ready unplaced kit is handled by construction(). Release a
            # blocked line if it keeps the entire base in a brownout.
            for base in bases:
                for slot,job in enumerate(base["queue"]):
                    if job["lane"]=="main" and job["progress"]<1 and job["kind"] not in ("Plant","Refinery"):
                        self.order(base,"cancel",index=slot)
                        return
        air_bridge=self.expedition and have("Gunship")<2 and refineries
        if not reserve and (not air_bridge or self.pending["Refinery"] or self.mine_hint):reserve=self.expand()
        # Coastal artillery outranges riflemen and rockets. Fund a dedicated
        # response before the barracks can consume every ore delivery.
        self.emergency_air=None
        if self.coast_alert and have("Gunship")<2 and rigs and econ["online"]:
            strip=next((b for b in self.live if b["kind"]=="Airfield" and not b["queue"]),None)
            if strip:
                if self.buy(strip,"Gunship"):self.emergency_air=strip["id"]
                elif self.cash<self.ops.stats["Gunship"]["cost"]:reserve=self.ops.stats["Gunship"]["cost"]
        if self.regroup and not self.coast_alert and have("Barracks") and not self.pending["MCV"] and rigs and econ["online"]:
            if len(self.army)+self.pending["Rocket"]+self.pending["Rifle"]<4:
                for barracks in self.live:
                    if barracks["kind"]!="Barracks" or barracks["queue"]:continue
                    guard="Rifle" if not have("Rifle") or have("Rocket")>=2 else "Rocket"
                    if self.buy(barracks,guard):
                        self.guard_post=barracks["id"]
                        break
        # The two tabs operate independently. Count committed construction as well as
        # existing power consumption, so a tower does not shut off its own supply.
        free=econ["power"]-econ["used"]+sum(self.ops.stats[k]["power"]*n for k,n in self.pending.items())
        primary=next((b for b in bases if not any(q["lane"]=="main" for q in b["queue"])),None)
        defense=next((b for b in bases if not any(q["lane"]=="defense" for q in b["queue"])),None)
        def build(kind):
            if self.now<self.next_build.get(kind,0):return False
            if kind=="Refinery":
                options=sites(kind,self.mine_hint or self.home,radius=64,limit=1)
                if not options:return False
                self.mine_hint=options[0]
            return self.buy(primary,kind)
        if defense and not reserve:
            if self.sky and not have("Sam") and free>=7:self.buy(defense,"Sam")
            elif self.alert and free>=6 and have("Turret")==0:self.buy(defense,"Turret")
            elif s["technology"]>=2 and self.alert and free>=15 and not have("Bastion"):self.buy(defense,"Bastion")

        # Paid opening followed by a rolling budget. Never sell the last barracks
        # to finance a final volley. A stalled attack should still have income.
        if primary and (not reserve or self.mine_hint or free<8):
            need=None
            if not refineries:need="Refinery"
            elif free<0:need="Plant"
            elif not have("Barracks") and not self.remote:need="Barracks"
            elif not have("Plant") and (self.now>=(45 if self.gale else 82 if self.big else 74) or self.alert or self.sky):need="Plant"
            elif free<8 and have("Plant"):need="Plant"
            elif self.mine_hint and free>=8:need="Refinery"
            elif self.expedition and not have("Airfield"):need="Airfield"
            elif air_bridge:reserve=self.ops.stats["Gunship"]["cost"]
            elif self.now>95 and not have("Airfield") and (self.recruited["Rocket"]>=6 or refineries>=2):need="Airfield"
            elif self.now>148 and not have("Factory"):need="Factory"
            elif self.now>205 and not have("Academy"):need="Academy"
            elif self.now>295 and not have("Lab"):need="Lab"
            elif (s["technology"]==3 and self.now>360 and not have("Orbital") and defense
                  and (self.cash>4500 or siege_fund)):
                need="Plant" if free < -self.ops.stats["Orbital"]["power"] else "Orbital"
            if need:
                cost=self.ops.stats[need]["cost"]
                if need=="Orbital":
                    if not self.buy(defense,need) and self.cash<cost:reserve=cost
                elif not build(need) and not self.alert and (refineries or self.cash>=cost):
                    if self.cash<cost and (need in ("Barracks","Airfield","Factory","Refinery","Plant") or len(self.army)>=10):
                        reserve=cost

        # Range outranks replacement aircraft into entrenched anti-air. Keep a
        # worker and the emergency defence budget ahead of the siege battery.
        if (self.entrenched and not reserve and not self.alert and factories and
                not self.pending["MCV"] and refineries>=2 and s["technology"]>=2 and len(self.army)>=4):
            gun="Bombard" if s["technology"]==3 else "Gun"
            free_factory=next((f for f in factories if not f["queue"]),None)
            if free_factory and have(gun)<2:
                if self.buy(free_factory,gun):factories.remove(free_factory)
                elif self.cash<self.ops.stats[gun]["cost"]:reserve=self.ops.stats[gun]["cost"]
        for u in self.live:
            k=u["kind"]
            if u["id"] in (self.guard_post,self.emergency_air):continue
            if k=="Factory" and u not in factories:continue
            if k not in ("Barracks","Factory","Airfield"):continue
            if len(u["queue"])>=(2 if k=="Barracks" and self.now<90 else 1):continue
            if k=="Barracks":
                if self.sky and have("Skyguard")<min(6,2+len([v for v in self.s["enemy"] if self.ops.enemies.get(v["kind"],{}).get("air")])):
                    if self.buy(u,"Skyguard"):continue
                if not self.alert and (self.gale or self.now>=(90 if self.big else 100)) and self.recruited["Engineer"]<2 and self.recruited["Rocket"]>=2*self.recruited["Engineer"]:
                    if self.buy(u,"Engineer",reserve):continue
                if self.now>82 and have("Airfield") and have("Gunship")==0 and not self.alert and self.water:continue
                if self.remote and not self.alert:continue
                if have("Rocket")<13 or self.alert:
                    if s["technology"]>1 and have("Mortar")*3<have("Rocket") and self.buy(u,"Mortar",reserve):continue
                    if not self.buy(u,"Rocket",reserve) and self.alert and self.cash>=120:
                        self.buy(u,"Rifle",reserve)
                elif self.count["Rifle"]<5 and self.cash>600:self.buy(u,"Rifle",reserve)
            elif k=="Airfield":
                if (self.entrenched and not self.expedition and not self.alert):continue
                if have("Gunship")<(16 if self.expedition else 6):self.buy(u,"Gunship",0 if air_bridge and not rigs_needed else reserve)
            elif not self.pending["MCV"]:
                if self.sky and have("Flak")<3:self.buy(u,"Flak",reserve)
                elif have("Scout")<(3 if self.expedition else 1):self.buy(u,"Scout",reserve)
                elif self.remote and not self.alert:continue
                elif s["technology"]==3 and have("Bombard")<3:self.buy(u,"Bombard",reserve)
                elif s["technology"]>=2 and have("Gun")<4:self.buy(u,"Gun",reserve)
                elif self.cash>1000:self.buy(u,"Tank",reserve)

    def claim(self):
        # Send different engineers to different supply points. Never use a map
        # feature as an actor ID: wait for discovery before issuing capture.
        s=self.s
        stations=[tuple(p) for p in self.ops.book["stations"]]
        taken={tuple(u["at"]) for u in self.live if u["kind"]=="Station"}
        seen=[u for u in s["neutral"]+s["enemy"] if u["kind"]=="Station"]
        busy=set()
        for u in self.live:
            if u["kind"]!="Engineer":continue
            uid=u["id"]
            goal=self.engineering.get(uid)
            if goal in taken or goal in busy:goal=None
            if goal is None:
                open_sites=[p for p in stations if p not in taken and p not in busy]
                if open_sites:
                    goal=min(open_sites,key=lambda p:dist(u["at"],p))
                    self.engineering[uid]=goal
            if goal:busy.add(goal)
            if u["order"]=="engineer" or not goal:continue
            station=next((q for q in seen if dist(q["at"],goal)<2),None)
            if station:
                self.grouped[("engineer",station["id"])].append(uid)
            elif dist(u["at"],goal)>6:self.move(u,list(goal),"move")
            else:self.engineering.pop(uid,None)

    def protocols(self):
        state=self.s["protocols"]
        plan=GALE_PLAN if self.gale else SEA_PLAN
        if self.water and not self.gale:plan=("aviation","survey","hull","dome","blackout")
        tech=next((p for p in plan if p in state["learnable"]),None)
        if tech:self.orders.append(dict(cmd="unlock",protocol=tech))
        ready=state["ready"]

        def cast(code,pt):
            if code in ready:self.orders.append(dict(cmd="support",protocol=code,at=pt))
        contacts=[e for e in self.s["enemy"] if e.get("in_vision")]
        battle=[u for u in self.army if u.get("engaged") or u.get("hit_ago",20)<1.5]
        if battle:
            hub=max(battle,key=lambda u:sum(dist(v["at"],u["at"])<8 for v in self.army))
            cast("dome",hub["at"])
            if not self.ops.stats[hub["kind"]]["air"]:cast("frenzy",hub["at"])
            if self.ops.on_land(hub["at"]):cast("drop",hub["at"])
        machines=[v for v in contacts if v["kind"] in ("MCV","Turret","Bastion","Citadel","Scout","Tank","Flak","Sam","Orbital")]
        if machines and battle:
            cast("blackout",max(machines,key=lambda v:sum(dist(z["at"],v["at"])<9 for z in machines))["at"])
        if "survey" in ready:
            self.search_cast+=1
            cast("survey",self.ops.patrol[self.search_cast%self.ops.important] if self.ops.visited else self.enemy)
        if "mines" in ready:
            target=next((v for v in machines if not v.get("sea") and v["kind"] in ("MCV","Scout","Tank")),None)
            if target and self.ops.on_land(target["at"]):cast("mines",target["at"])
        for u in self.live:
            if (u["kind"]=="Orbital" and u["cooldown"]<=0 and self.ops.sites
                    and self.s["economy"]["online"] and not u.get("emp") and self.s["technology"]==3):
                # Blind fire only on a recent, stationary contact. Count nearby
                # supporting power and AA so one launch opens a way in.
                points=[(pt,3 if k in ("Factory","Sam","Plant","Orbital","Airfield") else 2)
                        for k,pt,t,_ in self.ops.sites.values() if k!="MCV" and self.now-t<65]
                if points:
                    def value(p):
                        return sum(w*max(0,1-dist(p,q)/17) for q,w in points)
                    self.order(u,"use",at=max((p for p,_ in points),key=value))

    def choose(self,u):
        spec=self.ops.stats[u["kind"]]
        pos=u["at"]
        best,choice=-1000,None
        for enemy in self.s["enemy"]:
            k=enemy["kind"]
            d=dist(enemy["at"],pos)
            if d>max(15.0,spec["weapon"]["range"]+5.5):continue
            if not can_damage(spec,enemy,self.ops.enemies):continue
            if enemy.get("sea") and k=="Sub":continue
            if k=="House" and not enemy.get("fort"):continue
            ranking=9 if viable(enemy) else 2
            if k=="MCV":ranking=30 if d<11 else 13
            if k in ("Turret","Citadel","Bastion"):ranking=24
            if k in ("Tank","Siege","Scout","Gun","Mortar","Barrage","Bombard","Hero","Engineer"):ranking=19
            if k in ("Rocket","Rifle","Sapper","Marksman","Warden"):ranking=16
            if k in ("Sam","Skyguard","Flak"):ranking=29 if u["kind"]=="Gunship" else 10
            if k=="Hauler":ranking=16 if d<7 else 6
            if k=="Plant":ranking=17
            if k in ("Factory","Barracks","Refinery","Airfield"):ranking=13
            if k=="Engineer" and any(dist(o["at"],enemy["at"])<12 for o in self.ops.anchors):ranking=48
            if k=="Wall":ranking=-20
            if u["kind"] in ("Scout","Rifle","Marksman") and self.ops.enemies[k]["infantry"]:ranking+=14
            if u["kind"] in ("Rocket","Tank") and self.ops.enemies[k]["class"]=="vehicle":ranking+=8
            if u["kind"]=="Rocket" and self.ops.enemies[k]["infantry"]:ranking-=6
            if k=="Base" and enemy["hp"]<800:ranking+=7
            if enemy["id"]==u.get("target"):ranking+=2
            score=ranking-d*1.1+4*(1-enemy["hp"]/enemy["max_hp"])
            if d>spec["weapon"]["range"]+1.7:score-=5
            if score>best:choice,best=enemy,score
        return choice

    def engage(self,u,v):
        k=u["kind"]
        d=dist(u["at"],v["at"])
        if not u.get("cooldown") and not u.get("emp"):
            fire=False
            if k=="Rocket" and d<=(15.5 if self.gale else 12.45):fire=True
            if k in ("Rifle","Gunship","Skyguard") and d<10:fire=True
            if k=="Scout" and self.gale and d<16:fire=True
            if k=="Tank":
                switch=self.ops.enemies[v["kind"]]["infantry"] and not self.gale or self.gale and v["kind"] in ("MCV","Tank","Siege")
                if switch!=u.get("alternate",False):fire=True
            if fire:self.order(u,"use")
            if k=="Scout" and not self.gale:self.order(u,"use",at=v["at"])
        self.attack(u,v)

    def flank(self,u):
        if not self.big or self.now>177:return False
        if self.gale:rear=self.where(19,-25,self.enemy)
        elif self.s["enemy_faction"]=="gale":rear=self.where(26,-23,self.enemy)
        else:rear=self.where(27,-21,self.enemy)
        rally=self.where(-54,-36,self.enemy)
        uid=u["id"]
        if not self.push:
            route=0 if uid not in self.wing and dist(u["at"],rally)>9 else 1
            if route:self.wing.add(uid)
            self.move(u,rear if route else rally,"move")
            return True
        return False

    def check_harbor(self):
        # Enemy vessels imply a possible dock. Investigate the public port and
        # its neighboring offshore pads, without inventing a confirmed contact.
        port=self.ops.book["ports"][1-self.s["side"]]
        locations=[port]+sorted((m["pad"] for m in self.s["mines"] if m["sea"]),
                                key=lambda p:dist(p,port))
        self.sea_goal=None
        for pt in locations:
            if any(dist(u["at"],pt)<9 for u in self.army):
                self.harbor_checks[tuple(pt)]=self.now
            if self.sea_goal is None and self.now-self.harbor_checks.get(tuple(pt),-1000)>120:
                self.sea_goal=pt

    def patrol_coast(self,u):
        # Keep the first helicopter on the island and mine sweep. Two others
        # circle the boundary in opposite directions to intercept mobile rigs.
        aircraft=[v["id"] for v in self.army if v["kind"]=="Gunship"]
        rank=aircraft.index(u["id"])
        if rank not in (1,2):return False
        x,z=(n-8 for n in self.ops.limits)
        ring=[[-x,-z],[x,-z],[x,z],[-x,z]]
        uid=u["id"]
        if uid not in self.flight_legs:
            nearest=min(range(4),key=lambda i:dist(u["at"],ring[i]))
            self.flight_legs[uid]=(nearest+(rank-1)*2)%4
        leg=self.flight_legs[uid]
        if dist(u["at"],ring[leg])<6:
            leg=(leg+(1 if rank==1 else -1))%4
            self.flight_legs[uid]=leg
        self.move(u,ring[leg])
        return True

    def combat(self):
        # Stage the entire column on the flank. A scout seeing a building
        # must not pull the rest of the column back to our starting position.
        fast_opponent=self.s["enemy_faction"]=="gale"
        start=(92 if self.gale else 119 if fast_opponent else 114) if self.big else 53
        muster=66 if fast_opponent else 70
        if self.big or self.gale:
            if self.big and not self.gale and fast_opponent:
                # If a raiding party crosses the midpoint, shorten the assembly
                # window. The first returning defenders otherwise pin us at home.
                if self.now-self.last_crossing<50:start=114
                if self.push:start=self.march_time
            if self.now>=start:
                self.push=True
                self.march_time=start
        elif not self.push:
            center=self.where(20,-5 if fast_opponent else -6)
            escorts=sum(u["kind"] in ("Tank","Rifle","Scout") and dist(u["at"],center)<=14 for u in self.army)
            volley=sum(u["kind"]=="Rocket" and dist(u["at"],center)<=11 for u in self.army)
            if (self.now>=muster and volley>=6 and escorts>=2) or self.now>muster+4:
                self.push=True
                self.march_time=self.now
            start=self.march_time
        else:start=self.march_time
        target=self.ops.anchor
        searching=self.sweep
        rally=self.where(32 if self.big else 23,1) if self.gale or self.big else self.where(27,-5)
        reserve=[u for u in self.army if u["id"] not in self.departed and u["kind"] not in ("Gunship","Scout")]
        if self.now>start+4 and not searching and len(reserve)>=6:
            self.departed.update(u["id"] for u in reserve)
        for u in self.army:
            uid=u["id"];k=u["kind"];p=u["at"]
            if u["order"] in ("salvo","rush","dive","board","crush"):continue
            evade=self.ops.sidestep(self.s,u)
            if evade:
                self.move(u,evade,"move")
                continue
            if self.flank(u):continue
            if not self.big and not self.gale and not self.push:
                front=k in ("Rifle","Tank","Scout")
                # Limit pursuit while mustering. Spread the firing line against
                # a fast raiding faction, keep a tighter escort in a mirror.
                z=-5+(uid%5-2)*1.7 if fast_opponent else -7+uid%3
                slot=self.where(20+(4 if front else 0),z)
                direct=self.choose(u)
                if direct and dist(p,direct["at"])<self.ops.stats[k]["weapon"]["range"]+1 and dist(p,slot)<9:
                    self.engage(u,direct)
                elif dist(slot,p)>2.8:
                    self.move(u,slot,"move" if fast_opponent else "advance")
                elif u["order"]!="hold":
                    self.orders.append(dict(cmd="hold",units=[uid]))
                continue
            direct=self.choose(u)
            if direct is not None:
                self.engage(u,direct)
                continue
            if self.coast_alert and k=="Gunship" and dist(p,self.home)<95:
                self.move(u,self.raider)
                continue
            if self.maritime and self.sea_goal and k in ("Scout","Gunship"):
                self.move(u,self.sea_goal)
                continue
            if self.alert and self.threats:
                nearest=min(self.threats,key=lambda v:dist(v["at"],p))
                if dist(p,nearest["at"])<(55 if self.big else 31) or (k=="Gunship" and not self.ops.active):
                    self.move(u,nearest["at"])
                    continue
            if self.regroup and not self.sweep and self.count["Barracks"] and k not in ("Scout","Gunship"):
                if dist(p,self.home)<42:
                    guard=self.where(15+(3 if k in ("Tank","Rifle") else 0),uid%5-2)
                    if dist(p,guard)>4:self.move(u,guard)
                    continue
            if not self.push or (self.now>start+4 and uid not in self.departed and k not in ("Gunship","Scout")
                                 and not searching and self.count["Refinery"] and not self.ops.active):

                if uid not in self.gathered:
                    self.move(u,rally)
                    self.gathered.add(uid)
                continue
            if searching or not self.ops.accessible(u,target):
                if not searching and self.remote and not self.ops.stats[k]["air"] and not self.ops.stats[k]["amphibious"]:
                    if dist(p,self.home)<40:continue
                if self.big and searching and k=="Gunship" and self.patrol_coast(u):continue
                goal=self.ops.search(self.s,u)
                if goal:self.move(u,goal)
                continue
            if u.get("engaged"):continue
            if uid not in self.departed or u["order"]=="stop" or dist(u.get("dest",target),target)>15 or u["order"]=="move":
                self.move(u,target)
                self.departed.add(uid)
