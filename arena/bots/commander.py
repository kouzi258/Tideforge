"""Shared economy, scouting and fire control for the two demonstration policies."""
from collections import Counter
from math import dist
from botkit import sites, roster
from operations import Operations, can_damage, viable


class Commander:
    def __init__(self):
        self.queue_index = 0
        self.next_wave = 0
        self.rally_at = None
        self.ops=Operations()
        self.hunting=False
        self.placements = {
            "Plant":(-10,0), "Barracks":(7,10), "Factory":(0,10), "Academy":(-9,10),
            "Lab":(-16,5), "Turret":(14,-5), "Bastion":(16,5), "Sam":(10,-9),
            "Orbital":(-17,-9), "Depot":(11,1), "Airfield":(-12,18),
        }

    def plan(self, s):
        raise NotImplementedError

    def target_site(self, s, kind):
        side = s["side"]
        x,z = self.ops.base
        sign = 1-2*side
        if kind=="Refinery":
            mines = sorted(s["mines"],key=lambda m:dist(m["at"],self.ops.base))
            mineral = mines[1] if self.counts[kind] and s["map"]=="bay" else mines[0]
            anchor = mineral["at"]
        else:
            dx,dz = self.placements.get(kind,(0,0))
            anchor = [x+sign*dx,z+sign*dz]
        positions=sites(kind,anchor,radius=42,limit=12)
        if not positions:
            return None
        return next((p for p in positions if dist(p,self.ops.base)>=7),positions[0])

    def economy(self, s, orders, build, mix, start_production):
        own = s["own"]
        options = set(s["trainable"])
        cash = s["economy"]["cash"]
        base = next((u for u in own if u["kind"]=="Base" and u["ready"]),None)
        # A factory is a route back into the construction game after losing an HQ.
        if not base and not self.counts["MCV"]:
            plant=next((u for u in own if u["kind"]=="Factory" and u["ready"]),None)
            scheduled=any(w["kind"]=="MCV" for u in own for w in u.get("queue",()))
            if plant and not scheduled:
                if "MCV" in options:
                    orders.append(dict(cmd="train",actor=plant["id"],kind="MCV"))
                    cash-=self.stats["MCV"]["cost"]
                elif self.counts["Refinery"] and self.counts["Hauler"]:
                    cash-=self.stats["MCV"]["cost"]
        if self.hunting and self.counts["Refinery"]:
            build=["Plant","Airfield"]+build
        if not s["economy"]["online"]:build=["Plant"]*(self.counts["Plant"]+1)+build
        need=Counter()
        for kind in build:
            need[kind]+=1
            if kind == 'Refinery' and need[kind] > 1 and not sites(kind, self.ops.base, radius=42, limit=1):
                continue
            if self.counts[kind]<need[kind]:
                break
        else:
            kind=None
        if base and base["queue"]:
            w=base["queue"][0]
            if w["progress"]==1:
                point=self.target_site(s,w["kind"])
                if point is not None:
                    orders.append(dict(cmd="place",actor=base["id"],kind=w["kind"],at=point))
        elif base and kind:
            if kind in options:
                orders.append(dict(cmd="train",kind=kind,actor=base["id"]))
            if kind in options or self.stats[kind]["cost"]>cash:
                cash-=self.stats[kind]["cost"]
        for u in own:
            if u["kind"] in ("Base","Bastion","Refinery") and u["ready"] and u["hp"]<u["max_hp"]*.68 and not u.get("repair") and cash>=120:
                orders.append(dict(cmd="repair",actor=u["id"]))
        if s["seconds"] < start_production:
            return
        busy={u["kind"] for u in own if len(u.get("queue",()))>=1}
        if self.counts["Hauler"]<self.counts["Refinery"] and "Refinery" not in busy and \
                "Hauler" in options and cash>=self.stats["Hauler"]["cost"] and self.counts["Hauler"]<4:
            orders.append(dict(cmd="train",kind="Hauler"))
            cash-=self.stats["Hauler"]["cost"]
        if self.hunting and self.counts["Airfield"] and self.counts["Gunship"]<5:
            if "Airfield" not in busy and "Gunship" in options and cash>=self.stats["Gunship"]["cost"]:
                orders.append(dict(cmd="train",kind="Gunship"))
            return
        if not base:
            mix=[k for k in mix if self.counts[self.stats[k]["factory"]]] or ["Rocket","Tank"]
        # Wait to afford the next expensive unit instead of spending every credit on rifles.
        for _ in range(2):
            task=mix[self.queue_index%len(mix)]
            producer=self.stats[task]["factory"]
            if task not in options or cash<self.stats[task]["cost"] or producer in busy:
                break
            orders.append(dict(cmd="train",kind=task))
            self.queue_index+=1
            cash-=self.stats[task]["cost"]
            busy.add(producer)

    def combat(self,s,orders,first_wave,interval):
        enemy = s["enemy"]
        own = s["own"]
        now = s["seconds"]
        visible_core=self.ops.contact.get(self.ops.focus)
        goal=self.ops.anchor
        army=[u for u in own if u["ready"] and not u.get("aboard") and
              self.stats.get(u["kind"],{}).get("military")]
        if not self.hunting and now>=max(first_wave,self.next_wave):
            group=[u["id"] for u in army if u["order"] in ("stop","hold") and not u.get("engaged") and self.ops.accessible(u,goal)]
            if group:
                orders.append(dict(cmd="advance",units=group,at=goal))
            self.next_wave=now+interval
        if not self.hunting and now>=first_wave and self.rally_at!=goal:
            for u in own:
                if u["ready"] and u["kind"] in ("Factory","Barracks"):
                    orders.append(dict(cmd="rally",actor=u["id"],at=goal,advance=True))
            self.rally_at=goal
        for u in own:
            if u["kind"]=="Orbital" and u["ready"] and u["cooldown"]<=0 and s["economy"]["online"] and s["technology"]==3:
                orders.append(dict(cmd="use",actor=u["id"],at=goal))
        focus=[]
        for u in army:
            kind=u["kind"]
            unit_id=u["id"]
            if u.get("emp",0)>0 or u["order"] in ("rush","dive","salvo"):
                continue
            evade=self.ops.sidestep(s,u)
            if evade:
                orders.append(dict(cmd="move",units=[unit_id],at=evade))
                continue
            if now>=first_wave and self.ops.visited and not u.get("engaged"):
                if not self.ops.sites or not self.ops.accessible(u,goal):
                    pt=self.ops.search(s,u)
                    if pt:orders.append(dict(cmd="advance",units=[unit_id],at=pt))
                elif u["order"]=="stop" or (u["order"]=="advance" and dist(u.get("dest",goal),goal)>14):
                    orders.append(dict(cmd="advance",units=[unit_id],at=goal))
            if not enemy:continue
            if visible_core and kind in ("Tank","Rocket","Siege","Gun","Bombard","Barrage","Gunship") and can_damage(self.stats[kind],visible_core,self.enemy_stats) \
                    and u.get("target")!=visible_core["id"] and dist(u["at"],goal)<self.stats[kind]["weapon"]["range"]+5:
                focus.append(unit_id)
            if u["cooldown"]>0 or u.get("active",0)>0:
                continue
            closest=min(enemy,key=lambda t:dist(u["at"],t["at"]))
            gap=dist(u["at"],closest["at"])
            if kind=="Scout" and s["faction"]=="seawall" and gap<=28:
                orders.append(dict(cmd="use",actor=unit_id,at=closest["at"]))
            elif kind=="Tank" and gap<13:
                target=self.enemy_stats.get(closest["kind"],{})
                attack_infantry=target.get("infantry",False)
                want=not attack_infantry if s["faction"]=="gale" else attack_infantry and gap<8
                if want!=u.get("alternate",False):
                    orders.append(dict(cmd="use",actor=unit_id))
            elif kind=="Sapper" and s["faction"]=="gale":
                options=[e for e in enemy if not e.get("sea") and e["kind"]!="Sub" and
                         not self.enemy_stats.get(e["kind"],{}).get("air") and dist(e["at"],u["at"])<=20]
                if options:
                    enemy_unit=max(options,key=lambda t:t["max_hp"])
                    orders.append(dict(cmd="use",actor=unit_id,target=enemy_unit["id"]))
            elif kind in ("Gun","Bombard","Barrage"):
                a=self.stats[kind]["ability"]
                aim=goal if visible_core else closest["at"]
                if a["min_range"]+.4<=dist(u["at"],aim)<=a["max_range"]-.4:
                    orders.append(dict(cmd="use",actor=unit_id,at=aim))
            elif kind in ("Rocket","Rifle","Scout","Flak","Siege","Marksman","Skyguard") \
                    and gap<self.stats[kind]["weapon"]["range"]+2:
                orders.append(dict(cmd="use",actor=unit_id))
        if focus:
            orders.append(dict(cmd="attack",units=focus,target=visible_core["id"]))

    def protocols(self, s, orders, rush):
        """Use only the agency and vision in our own observation."""
        state = s.get("protocols")
        if not state:
            return
        if s["faction"]=="seawall":
            plan = (("hull","dome","blackout","recovery","swarm") if rush else
                    ("recovery","swarm","grid","hull","dome"))
        else:
            plan = (("pursuit","frenzy","drop","bounty","mines") if rush else
                    ("bounty","racks","flare","run","pursuit"))
        choice = next((p for p in plan if p in state["learnable"]), None)
        if choice:
            orders.append(dict(cmd="unlock", protocol=choice))
        ready = set(state["ready"])
        if not ready:
            return
        def send(code, at):
            if code in ready:
                orders.append(dict(cmd="support", protocol=code, at=at))
        def military(u):
            return self.stats.get(u["kind"],{}).get("military",False)
        army = [u for u in s["own"] if u["ready"] and not u.get("aboard") and military(u)]
        contacts = [u for u in s["enemy"] if u["kind"]!="Wall" and u.get("in_vision", False)]
        engaged = [u for u in army if u.get("engaged")]
        if engaged:
            lead = max(engaged,key=lambda u:u["max_hp"])
            send("dome", lead["at"])
            if lead["kind"] in ("Rifle","Rocket","Tank","Scout","Gun","Sapper","Skyguard","Barrage","Siege"):
                send("frenzy", lead["at"])
        if "swarm" in ready:
            damaged = [u for u in s["own"] if u["ready"] and not u.get("aboard") and
                       self.stats.get(u["kind"],{}).get("class")!="infantry"]
            if damaged:
                unit = max(damaged, key=lambda u:u["max_hp"]-u["hp"]+500*bool(u.get("emp")))
                if unit["max_hp"]-unit["hp"]>200 or unit.get("emp"):
                    send("swarm",unit["at"])
        if "flare" in ready and s["seconds"]>30:
            send("flare",self.ops.anchor)
        if not contacts:
            return
        def rank(u):
            return (viable(u), u["max_hp"])
        target = max(contacts,key=rank)
        mechanical = [u for u in contacts if self.enemy_stats.get(u["kind"], {}).get("class") in ("vehicle","ship","aircraft")
                      or u["kind"] in ("Turret","Sam","Bastion","Citadel","Orbital","Pulse")]
        if mechanical:
            send("blackout",max(mechanical,key=rank)["at"])
        if "run" in ready:
            # Account for the whole footprint, not only the centre bomb.
            x,z=target["at"]
            dx,dz=x-self.ops.base[0],z-self.ops.base[1]
            length=max(1,(dx*dx+dz*dz)**.5)
            hits=[(x+i*3.55*dx/length,z+i*3.55*dz/length) for i in range(-3,4)]
            if all(dist(u["at"],p)>6 for u in s["own"] if not u.get("aboard") for p in hits):
                send("run", target["at"])
        if "drop" in ready or "mines" in ready:
            # Use confirmed dry land. A tracked unit may be outside the current field of view.
            land = [u for u in contacts if not u.get("sea") and u["kind"] in
                    ("Rifle","Rocket","Tank","Gun","Factory","Barracks","Sapper","Siege","Barrage")]
            if land:
                send("drop",max(land,key=rank)["at"])
                tank=next((u for u in land if u["kind"] in ("Tank","Gun","Siege","Barrage")),None)
                if tank:
                    send("mines",tank["at"])

    def act(self,s):
        if s.get("blitz"):
            from blitz import Battle
            if not hasattr(self,"battle"):
                self.battle=Battle(getattr(self,"battle_style","guard"))
            return self.battle.act(s)
        self.ops.update(s)
        self.hunting=self.ops.visited and (not self.ops.sites or self.ops.offshore(self.ops.anchor))
        self.stats=roster(s["faction"])
        self.enemy_stats=roster(s["enemy_faction"])
        self.counts=Counter(u["kind"] for u in s["own"])
        orders=[]
        for u in s["own"]:
            if u["kind"]=="MCV" and u["ready"]:
                self.ops.deploy(s,u,orders)
        build,mix,start,first,period=self.plan(s)
        self.protocols(s, orders, first<60)
        self.economy(s,orders,build,mix,start)
        self.combat(s,orders,first,period)
        return orders[:64]

