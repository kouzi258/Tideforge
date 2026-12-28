"""Mutable opening and midgame tactics for the adversarial archive.

No match identity, enemy balance, script name, or simulator internals are used.
All waypoints are calculated from the public map and our own observations.
"""
from math import dist
from maneuver import Bot as Raider, step
from operations import can_damage
from botkit import sites

NAVY = ('Cruiser', 'Frigate', 'Carrier', 'Cutter', 'Sub')
TROOPS = ('Rifle','Rocket','Sapper','Tank','Scout','Engineer','Skyguard','Mortar')

class Bot(Raider):
    def __init__(self, route=0, fleet=0, aim=0, flank=0, delay=0, switch=130, bold=40,
                 wing=0, lure=0, stance=0, paint=0, sell=0, push=0, escort=0, **kw):
        super().__init__(stance=stance, paint=paint, sell=sell)
        self.route=route
        self.fleet=fleet
        self.aim=aim
        self.offset_sign=flank
        self.delay=delay
        self.switch=switch
        self.bold=bold
        self.flight_build=wing
        self.lure=lure
        self.accelerate=push
        self.escort=escort
        self.phase=0
        self.waypoints=[]
        self.stash=None
        self.packed=False
        self.raided=False
        self.last_stop=-100
        self.reason=[]
        self.peer=None
        self.retarget=0
        self.disposed=False

    def log(self,what,*detail):
        if len(self.reason)<32:self.reason.append([self.now,what,*detail])

    def deploy(self):
        side=self.s['side']
        if self.homebase is None:
            self.homebase=self.s['home']
            self.zone=min(self.ops.book['towns'],key=lambda p:dist(self.homebase,p))
            self.mine=min(self.s['mines'],key=lambda m:dist(m['pad'],self.enemy))
            self.early=min(self.s['mines'],key=lambda m:dist(m['pad'],self.homebase))
            self.port=self.ops.book['ports'][1-side]
            water=[m['pad'] for m in self.s['mines'] if m['sea']]
            self.isle=min(water,key=lambda p:dist(p,self.homebase)*(.72 if self.offset_sign else 1)+dist(p,self.enemy)*(.9 if self.offset_sign else .35))
            self.harbor=min(water,key=lambda p:dist(p,self.port))
            self.stash=step(self.harbor,[0,0],11)
            if self.route==2:
                self.waypoints=[self.isle,self.harbor,self.port]
            elif self.route==1:
                self.waypoints=[self.where(0,self.offset_sign*18,step(self.homebase,self.enemy,dist(self.homebase,self.enemy)*.55))] if self.offset_sign else []
            elif self.route in (3,4):
                dest=self.isle if self.route==3 else min([m['pad']for m in self.s['mines']if m['mine']!=self.early['mine']],key=lambda v:dist(v,self.zone))
                self.stash=step(dest,self.homebase,11)
            elif self.route==5:
                self.stash=step(self.isle,self.homebase,12)
        if self.route==0 or self.phase==3:
            return super().deploy()
        hq=next((v for v in self.live if v['kind']=='Base'),None)
        if hq:
            self.ever=True
            if self.phase>=2:
                self.phase=3
                return
            when=self.switch if self.route==5 else self.delay
            if self.now<when or self.packed:return
            if self.route==5 or self.delay>0:
                self.order(hq,'use')
                self.packed=True
                self.log('abandon',hq['at'])
                if self.route==5:self.phase=2
                if self.sell:
                    obj=next((u for u in self.live if u.get('can_sell') and u['kind']in('Turret','Barracks','Factory') and not u.get("queue")),None)
                    if obj:
                        self.order(obj,'sell')
                        self.disposed=True
                self.live=[u for u in self.live if u['id']!=hq['id'] and not (self.sell and obj and u['id']==obj['id'])]
            return
        rig=next((u for u in self.live if u['kind']=='MCV'),None)
        if rig is None:return
        if not self.packed and self.route in (1,2,5) and (self.delay or self.route==5) and self.now<5:
            self.ops.deploy(self.s,rig,self.orders)
            return
        p=rig['at']
        if self.route in (3,4,5):self.phase=2
        if self.phase<2:
            if not self.phase:
                self.phase=1
                self.started=self.now
                self.log("depart",p)
            # Ignore impossible early reports. Targets must be close, on our shore and visible.
            victims=[u for u in self.s['enemy'] if u['kind'] in TROOPS+('Hauler',) and u['kind']!='Sapper'
                     and not u.get('sea') and dist(p,u['at'])<16 and not rig.get('sea')]
            money=[u for u in victims if u['kind']=='Hauler']
            shed=next((u for u in self.s['enemy'] if u['kind']=='Barracks'),None)
            if self.now-self.started>max(40,dist(self.homebase,self.enemy)/4+45)+(65 if self.route==2 else 0) or rig['hp']<rig['max_hp']*self.bold*.01 or (self.raided and self.aim==0 and not money and self.now>self.last_stop+1):
                self.phase=2
                self.log('retreat',p)
            elif money and (self.aim!=1 or not shed) or victims and (self.aim or not self.waypoints) and dist(p,self.enemy)<42:
                enemy=min(victims,key=lambda e:dist(p,e['at'])-12*(e['kind']=='Hauler')*(self.aim!=1)-4*(e['kind']=='Rocket'))
                if enemy['kind']=='Hauler':
                    if not self.raided:self.log('miner',p)
                    self.raided=True
                    self.last_stop=self.now
                if rig.get('target')!=enemy['id'] or rig.get('order')!='crush':
                    self.grouped['crush',enemy['id']].append(rig['id'])
                return
            elif self.aim==1 and shed and dist(p,shed['at'])<36:
                if self.peer is None:self.log("gate",p)
                self.peer=shed['at']
                self.move(rig,step(shed['at'],self.homebase,5.5),'move',1)
                return
            else:
                while self.waypoints and dist(p,self.waypoints[0])<7:self.waypoints.pop(0)
                goal=self.waypoints[0] if self.waypoints else self.mine['load'] if not self.aim else self.enemy
                self.move(rig,goal,'move',1)
                if not self.waypoints and dist(p,goal)<5 and not self.aim and self.now-self.started>22:self.phase=2
                return
        if dist(p,self.stash)>4 and self.now<255:
            self.move(rig,self.stash,'move',1)
        else:self.ops.deploy(self.s,rig,self.orders)

    def economy(self):
        if self.route==5 and self.packed and self.phase==2 and self.count['Base']:return
        if not (self.fleet or self.flight_build) or self.now>=self.switch and self.fleet==2:
            return super().economy()
        hq=next((b for b in self.live if b['kind']=='Base'),None)
        if hq:
            for idx,q in enumerate(hq["queue"]):
                kind=q["kind"]
                if q["progress"]<1:continue
                center=self.ops.book['ports'][self.s['side']] if kind=='Shipyard' and not self.ops.offshore(hq['at']) else hq["at"]
                spot=sites(kind,center,radius=64,limit=2)
                if spot:self.order(hq,'place',kind=kind,at=spot[0])
                elif self.now>self.fallback.setdefault(kind,self.now)+8:self.order(hq,'cancel',index=idx)
        for ref in self.primary_income:
            if not ref.get('worker') and not ref.get('queue') and not self.pending["Hauler"]:self.buy(ref,'Hauler')
        n=lambda k:self.count[k]+self.pending[k]
        plan=['Refinery','Plant']
        if self.flight_build==2:plan.append('Barracks')
        if self.fleet:plan+=['Shipyard']
        if self.flight_build:plan+=['Airfield']
        if not self.ops.offshore(self.home):plan.append('Barracks')
        if self.fleet==2:plan+=['Airfield']
        if self.fleet!=2 or self.flight_build:plan+=['Academy','Plant','Lab','Plant']
        if self.flight_build:plan+=['Airfield']
        if self.fleet==3:plan+=['Shipyard']
        needs=0
        if hq and not hq['queue']:
            for i,k in enumerate(plan):
                if n(k)>plan[:i].count(k):continue
                if self.s['economy']['used']-self.ops.stats[k]['power']>self.s['economy']['power'] and k!='Plant':k='Plant'
                if not self.buy(hq,k):needs=self.ops.stats[k]['cost']
                break
        if not n("Plant") or not n('Refinery'):return
        for u in self.live:
            if u.get("queue"):continue
            if u["kind"]=="Shipyard":
                if self.fleet==2 and n('Frigate'):continue
                k='Frigate' if not self.recruited['Frigate'] else 'Carrier' if self.s['technology']>=3 and self.fleet==3 else 'Cruiser'
                self.buy(u,k,0 if not n('Cruiser')else needs)
            elif u['kind']=='Airfield' and self.flight_build:
                self.buy(u,'Bomber' if self.s['technology']>=3 and self.flight_build==2 else 'Gunship',0 if n('Gunship')<4 else needs)
            elif u['kind']=='Barracks' and self.cash>needs+1300:
                self.buy(u,'Engineer' if not self.recruited['Engineer'] else 'Rocket',needs+1050)

    def combat(self):
        army=self.army
        handled=set()
        if self.accelerate and self.now<self.switch or self.escort and self.phase==1:
            for u in army:
                if u['kind']=='Scout' and self.lure and self.now<self.switch and self.now%40<17:
                    self.move(u,self.where(0,26*self.offset_sign,step(self.enemy,self.homebase,26)),'move')
                elif u['kind']in ('Rocket','Rifle') and self.stance:continue
                else:
                    v=self.choose(u)
                    if v and dist(v["at"],u["at"])<14:self.attack(u,v)
                    else:self.move(u,self.mine['unload'] if self.accelerate==1 else self.enemy)
                handled.add(u['id'])
        self.army=[u for u in army if u['id'] not in handled]
        super().combat()
        self.army=army
        for u in self.live:
            k=u['kind']
            if k not in NAVY+('Bomber',):continue
            if u.get('flight','ready')!='ready':continue
            choices=[e for e in self.s['enemy']if can_damage(self.ops.stats[k],e,self.ops.enemies)and dist(e['at'],u['at'])<u['range']+13]
            if choices:
                target=min(choices,key=lambda e:dist(e['at'],u['at'])-12*(e['kind']in('Hauler','Refinery','Airfield','Plant','Turret')))
                self.attack(u,target)
            else:
                pt=self.port if k=='Frigate' else self.mine['pad']
                if k=='Frigate' and self.lure:pt=step(self.port,self.enemy, -10)
                elif k in ('Cruiser','Carrier'):pt=step(self.mine['pad'],self.port,18)
                elif k=='Bomber':pt=self.ops.anchor
                # Ships use the water pathfinder, not the infantry region graph.
                if dist(u['at'],pt)>5 and not u.get('moving'):
                    self.orders.append(dict(cmd="advance",units=[u['id']],at=self.ops.bounds(pt)))
