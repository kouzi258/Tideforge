"""共同侦察逻辑。只使用本席视野、合法选址和公开地图，不从裁判读取隐藏目标。"""
from math import dist, hypot
from botkit import data, roster, sites, terrain


def viable(unit):
    return unit.get("keeps_in_play", False)


def direction(a, b):
    x, z = b[0]-a[0], b[1]-a[1]
    scale = max(.01, hypot(x,z))
    return x/scale, z/scale


def relative(s, origin, x, z):
    sign = 1-2*s["side"]
    return [origin[0]+sign*x, origin[1]+sign*z]


def can_damage(weapon, target, enemies):
    k = target["kind"]
    if k not in enemies or k == "Station":
        return False
    armor = enemies[k]["armor"]
    return weapon["weapon"]["vs"].get(armor, {}).get("direct", 0) > 0


class Operations:
    """敌方建筑逐个记录，收车不换编号。视野重新覆盖旧址后才擦除。"""
    values = dict(Turret=14, Bastion=19, Citadel=23, Sam=11, Plant=13, Refinery=14,
                  Factory=16, Barracks=12, Airfield=14, Shipyard=10, Base=10, MCV=12,
                  Orbital=23, Pulse=14, Depot=8, Academy=7, Lab=7)

    def __init__(self):
        self.sites = {}
        self.visited = False
        self.patrol = []
        self.checked = {}
        self.assigned = {}
        self.mission = {}
        self.prev = {}
        self.incoming = {}
        self.seen_air = -1000
        self.seen_water = -1000
        self.focus = None
        self.anchor = None

    def bounds(self, point):
        return [max(-m, min(m, a)) for a,m in zip(point, self.limits)]

    def prepare(self, s):
        book = data(s["map"])
        self.limits = (book["half_x"]-4, book["half_z"]-4)
        self.book = book
        self.stats = roster(s["faction"])
        self.enemies = roster(s["enemy_faction"])
        home = s["enemy_home"]
        offsets = [(0,23),(0,-23),(23,0),(-23,0),(20,20),(-20,-20),(-20,20),(20,-20)]
        if s["map"]=="strait":
            offsets += [(0,45),(0,-45),(-40,0),(40,0),(36,36),(-36,-36),(-36,36),(36,-36),
                        (-15,60),(15,-60),(15,60),(-15,-60)]
        ring = [relative(s, home, x,z) for x,z in offsets]
        mines = [m["pad"] for m in sorted(s["mines"],key=lambda m:dist(home,m["pad"]))]
        key_sites = [home]+ring[:4]+mines[:3]+[book["ports"][1-s["side"]]]+ring[4:]+mines[3:]
        field = [[x,z] for z in range(-self.limits[1]+5,self.limits[1],17)
                 for x in range(-self.limits[0]+5,self.limits[0],17)]
        self.patrol = list(dict.fromkeys(tuple(self.bounds(p)) for p in key_sites+field))
        self.important = len(key_sites)
        self.ground = data(s["map"]+"-grid")
        self.mainland=self.island(s["home"])

    def island(self, pt):
        # The public connected components are computed by the very same
        # 4-neighbour flood fill as the pathfinder, before dynamic obstacles.
        x,z = (int(a+(.5 if a>=0 else -.5)) for a in pt)
        row=z-self.ground["origin"][1]
        if not 0<=row<self.ground['height']:return 0
        for start,end,region in self.ground['land_regions'][row]:
            if start<=x<=end:return region
        return 0

    def on_land(self, pt):
        return self.island(pt)!=0

    def accessible(self,u,pt):
        t=self.stats[u['kind']]
        if t['air'] or t['amphibious']:return True
        return self.island(pt)==self.island(u['at'])!=0

    def offshore(self,pt):
        return self.island(pt)!=self.mainland

    def update(self, s):
        if not self.patrol:
            self.prepare(s)
        now = s["seconds"]
        own = [u for u in s["own"] if u["ready"] and not u.get("aboard")]
        self.anchors = [u for u in own if viable(u)]
        self.active = [e for e in s["enemy"] if viable(e)]
        self.contact = {e["id"]:e for e in s["enemy"]}
        self.incoming = {}
        for e in s["enemy"]:
            uid,k,pos=e["id"],e["kind"],e["at"]
            if uid in self.prev:
                self.incoming[uid]=direction(self.prev[uid],pos)
            if self.enemies.get(k,{}).get("air"):
                self.seen_air=now
            if viable(e):
                self.sites[uid]=(k,pos,now,e.get("sea",False))
                if e.get("sea") or self.offshore(pos):self.seen_water=now
            else:
                self.sites.pop(uid,None)
        self.prev={e["id"]:e["at"] for e in s["enemy"]}
        owned={u["id"] for u in own}
        # A missing contact is not proof of death. Confirm fog at the remembered tile.
        probes=0
        for uid,(kind,pos,seen,water) in list(self.sites.items()):
            if seen==now:continue
            if uid in owned or (kind=="MCV" and now-seen>12):
                del self.sites[uid]
            elif probes<5 and any(dist(pos,u["at"])<22 for u in own):
                sample=terrain(pos,radius=1)
                x,z=sample["origin"]
                probes+=1
                if sample["visible"][round(pos[1])-z][round(pos[0])-x]=="1":
                    del self.sites[uid]
        if not self.visited and any(dist(u["at"],s["enemy_home"])<10 for u in own):
            self.visited=True
        for uid,(pt,until) in list(self.mission.items()):
            u=next((v for v in own if v["id"]==uid),None)
            if u is None or now>=until or dist(u["at"],pt)<=9:
                if u and dist(u["at"],pt)<=9:
                    self.checked[pt]=now
                self.assigned.pop(pt,None)
                del self.mission[uid]
        # Prevent a priority switch from sending every unit to a stale secondary yard.
        front=[u["at"] for u in own if u["kind"] in ("Rocket","Tank","Gunship","Gun")]
        def score(item):
            uid,(kind,p,seen,sea)=item
            value=self.values.get(kind,7)+6*(seen==now)
            reach=min((dist(p,pos) for pos in front),default=0)
            return value-min(14,reach*.22)-min(3,(now-seen)*.06)
        self.focus = max(self.sites.items(),key=score)[0] if self.sites else None
        self.anchor = self.sites[self.focus][1] if self.focus else s["enemy_home"]
        self.threats=[e for e in s["enemy"] if (self.enemies.get(e["kind"],{}).get("military") or e["kind"] in ("Engineer","MCV")) and
                      any(dist(e["at"],u["at"])<30 for u in self.anchors)]
        self.base = next((u["at"] for kind in ("Base","MCV","Factory","Barracks","Refinery")
                         for u in own if u["kind"]==kind),s["home"])

    def search(self,s,u):
        uid,now=u["id"],s["seconds"]
        if uid in self.mission:
            pt=self.mission[uid][0]
            if u["order"] in ("advance","move") and u.get("moving") or u.get("engaged"):return None
            self.checked[pt]=now-20
            self.assigned.pop(pt,None)
            del self.mission[uid]
        flexible = self.stats[u["kind"]]["air"] or self.stats[u["kind"]]["amphibious"]
        best,goal=1e9,None
        for i,p in enumerate(self.patrol):
            if i>=self.important and goal is not None and best<110:break
            if self.checked.get(p,-1000)>now-(160 if i<self.important else 380) or self.assigned.get(p,-1)>now:continue
            if not flexible and not self.accessible(u,p):continue
            if dist(u["at"],p)<=9:
                self.checked[p]=now
                continue
            cost=dist(u["at"],p)+(i*.7 if i<self.important else 110)
            if flexible and i<self.important and self.offshore(p):cost-=110
            if p in self.checked:cost+=80
            if cost<best:best,goal=cost,p
        if goal is None:return None
        limit=now+12+dist(u["at"],goal)*1.6/max(2,self.stats[u["kind"]]["speed"])
        self.assigned[goal]=limit
        self.mission[uid]=(goal,limit)
        return list(goal)

    def deploy(self,s,u,orders,destination=None):
        uid=u["id"]
        if not u["ready"]:return
        if destination and dist(u["at"],destination)>4 and u["order"]=="move" and u.get("moving"):return
        near=destination if destination and dist(u["at"],destination)>4 else u["at"]
        spots=sites("Base",near,limit=3,radius=22,actor=uid)
        if spots:
            pt=spots[0]
            if max(abs(a-b) for a,b in zip(u["at"],pt))<.49:
                orders.append(dict(cmd="use",actor=uid))
            elif u["order"]!="move" or dist(u.get("dest",u["at"]),pt)>1:
                orders.append(dict(cmd="move",units=[uid],at=pt))
        elif u["order"]!="move":
            orders.append(dict(cmd="move",units=[uid],at=self.bounds(relative(s,u["at"],-6,8))))

    def sidestep(self,s,u):
        """Only dodge the vehicles able and close enough to run this unit over."""
        if u.get("sea") or self.stats[u["kind"]]["air"] or u.get("rooted"):return None
        if u["kind"]=="Sapper" and s["faction"]=="gale":return None
        pos=u["at"]
        for e in s["enemy"]:
            k=e["kind"]
            if k not in ("Tank","Siege","MCV","Scout","Hauler","Flak") or e.get("sea") or e.get("rooted"):continue
            level=self.enemies[k]["crush_active" if e.get("alternate") or e.get("active") else "crush"]
            if level<self.stats[u["kind"]]["resist"]:continue
            gap=dist(pos,e["at"])
            if gap>6.8:continue
            dx,dz=direction(e["at"],pos)
            vx,vz=self.incoming.get(e["id"],(0,0))
            alignment=dx*vx+dz*vz
            if gap>3.3 and alignment<.70:continue
            if u["kind"]=="Rocket" and s["faction"]=="seawall" and gap>4.9 and not u.get("cooldown"):continue
            side=1 if dx*vz-dz*vx>.025 else -1 if dx*vz-dz*vx<-.025 else 1 if u["id"]%2 else -1
            if abs(vx)+abs(vz)<.1:vx,vz=dx,dz
            for sign in (side,-side):
                pt=self.bounds([pos[0]+2.4*dx+sign*5.1*vz,pos[1]+2.4*dz-sign*5.1*vx])
                if self.on_land(pt):return pt
        return None

