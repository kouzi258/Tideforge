"""Contingency plans based on confirmed capability, never on opponent labels."""
from math import dist,exp
from Phoenix import heading,nearest,gap,hp
from operations import can_damage,direction

class Reserve:
    def __init__(self,rescue=True,watchpost=True,safety=0,**opts):
        super().__init__(**opts)
        self.rescue=rescue
        self.safety=safety
        self.coast_review=-1000.
        self.beach_from=None
        self.beach_access=False
        self.watchpost=watchpost
        self.last_alert=-1000.
        self.respond_to=None
        self.last_heading={}
        self.last_proof={}
        self.guard_alarm=False
        self.homing=False
        self.asset_priority=None
        self.rescue_signal=False
        self.recovery_zone=None
        self.incursion={}
        self.retreat_after={}
        self.last_relief=-1000.
        self.lifeline=False

    def read_capacity(self):
        self.asset_priority=None
        self.recovery_zone=None
        self.lifeline=False
        if not self.rescue:return
        # Engineers cannot capture a command building or a superweapon.
        # A factory opens a route to a fresh yard even if the enemy is afloat.
        n=self.n
        broken=not self.any_yard and not n('MCV') and not n('Factory')
        only_foot=broken and not n('Airfield') and not n('Shipyard')
        self.lifeline=only_foot and bool(n('Barracks') or n('Engineer'))
        if self.lifeline!=self.rescue_signal:
            self.rescue_signal=self.lifeline
            self.explain('reserve-on' if self.lifeline else 'reserve-off',self.cash)
        if not self.lifeline:return
        posts=[u['at'] for u in self.live if u['kind'] in ('Engineer','Barracks')]
        anchor=posts[0] if posts else self.hub
        assets={'Factory':45,'Airfield':38,'Shipyard':29,'Plant':17 if self.spare_power<0 else 8,
                'Refinery':34 if not self.income else 18,'Barracks':12,'Turret':16,'Bastion':17,
                'Citadel':25,'Lab':5,'Academy':7,'Sam':8}
        candidates=[]
        for uid,(k,p,seen,wet) in self.ops.sites.items():
            if k not in assets or self.now-seen>135:continue
            teeth=sum(max(0,20-dist(a,p))*exp((t-self.now)/24) for e,a,t,h,w in self.roster_seen.values()
                      if e in ('Turret','Bastion','Citadel','House','Tank','Rifle','Gunship','Marksman','Hero'))
            # Keep the landing option even if guarded. Help has to engage the
            # defenders before an engineer can take it.
            utility=assets[k]-.14*dist(p,anchor)-.052*(self.now-seen)-.42*teeth
            candidates.append((-utility,uid,p,k))
        if candidates:
            self.asset_priority=min(candidates)
            self.recovery_zone=self.asset_priority[2]
            self.target_house=self.asset_priority

    def emergency_crew(self,b,tech,troops):
        # Called only if no MCV path, airfield or shipyard remains. One
        # engineer, enough escort to reach a beach and a finite garrison.
        if not self.lifeline:return []
        n=self.n
        eng=n('Engineer')
        fire=n('Rocket')+n('Mortar')
        order=self.asset_priority
        viable=bool(order or self.supply<2 or not self.income)
        if self.air_risk>.43 and n('Skyguard')<2 and self.aa_committed()<self.aa_budget:
            return ['Skyguard']
        if order and not eng and (fire>=2 or self.cash>=850 or not self.scare):
            return ['Engineer']
        if tech>=2 and self.enemy_static and n('Mortar')<3:return ['Mortar']
        if fire<3 or self.local_force>780 and fire<5:return ['Rocket']
        if not eng and viable:return ['Engineer']
        if troops<8 and not self.remote and self.enemy_foot>350:return ['Rifle']
        if troops<8 and self.scare:return ['Rocket']
        return []

    def movement_sample(self,s):
        now=s['seconds']
        for v in s['enemy']:
            if v['kind'] not in ('MCV','Base'):continue
            uid,p=v['id'],v['at']
            if v['kind']=='Base':
                self.last_heading.pop(uid,None)
                self.last_proof.pop(uid,None)
                continue
            last=self.last_heading.get(uid)
            if last and .28<=now-last[0]<=4:
                vec=direction(last[1],p)
                speed=dist(p,last[1])/(now-last[0])
                if speed>.5:
                    self.last_proof[uid]=(now,vec,speed)
            if not last or now-last[0]>=.28:
                self.last_heading[uid]=(now,p)

    def incursion_watch(self):
        self.respond_to=None
        self.guard_alarm=False
        self.homing=False
        if not self.watchpost or not self.proactive or self.now>235:return
        if not self.any_yard or not self.refs:return
        trial=[]
        for uid,(kind,p,t,h,sea) in self.roster_seen.items():
            if kind!='MCV' or h<.1 or self.now-t>26:continue
            ref=nearest(self.refs,p)
            at=ref['at']
            d=dist(p,at)
            v=self.ops.incoming.get(uid)
            if v and t==self.now and abs(v[0])+abs(v[1])>.25:
                vec=direction(p,at)
                self.incursion[uid]=(t,v[0]*vec[0]+v[1]*vec[1])
            when,approach=self.incursion.get(uid,(-100.,0.))
            closing=when>=self.now-15 and approach>.55
            if self.watchpost>=2:
                proof=self.last_proof.get(uid)
                if proof and self.now-proof[0]<=22:
                    vec=direction(p,at)
                    closing=vec[0]*proof[1][0]+vec[1]*proof[1][1]>.65
                    if closing:
                        p=self.ops.bounds([a+v*min(d*.8,(self.now-t)*proof[2]) for a,v in zip(p,proof[1])])
                        d=dist(p,at)
                committed=(not self.production['Base'] and not self.reading['Refinery'] and
                           dist(p,self.enemy)>.15*self.span and closing)
                if not committed and not (sea and d<85) and d>=36:continue
                if self.now-t>14 and not (committed and self.stranded):continue
                if d>max(95,self.span*.86):continue
                trial.append((d,uid,p,at,closing))
                continue
            if d>self.span*.78 or d>160:continue
            if d>55 and not (closing or sea and d<115):continue
            if d>55 and self.production['Base']>.41:continue
            if self.now-t>13 and d>64 and not self.stranded:continue
            trial.append((d,uid,p,at,closing))
        if not trial:return
        d,uid,p,at,closing=min(trial)
        self.respond_to=(uid,p,at,d,closing)
        self.guard_alarm=self.watchpost>=2 and d<125 and (closing or d<48)
        self.homing=self.watchpost>=2 and self.now<125 and not self.production['Base'] and not self.reading['Refinery']
        if self.now-self.last_alert>25:
            self.last_alert=self.now
            self.intel_log('intercept',uid,[round(i) for i in p],int(d),int(closing))

    def position_guard(self,team):
        # Return a small anti-armor detachment, not the entire attacking wave.
        # Keep the scout free to distinguish a feint from a real incursion.
        if not self.respond_to:return
        uid,p,at,d,closing=self.respond_to
        v=self.ops.contact.get(uid)
        batch=[u for u in team if u['kind'] in ('Tank','Rocket','Gunship','Sapper') and
               u['id'] not in self.used and not u.get('emp') and not u.get('engaged')]
        n=3 if d<55 else 2
        if self.watchpost>=2:
            if self.watchpost==2 and not self.big:return
            if not self.homing and d>46:return
            if self.watchpost>=4:n=5 if self.homing else 2
            elif not self.homing:n=1
        def eta(u):
            speed=self.ops.stats[u['kind']]['speed']
            return dist(at,u['at'])/max(1,speed)-(2 if u['kind']=='Tank' else 0)
        for u in sorted(batch,key=eta)[:n]:
            if v and gap(u,v)<25:continue
            if d>80 and dist(at,u['at'])>d*1.24 and not self.stranded:continue
            if self.watchpost>=2 and (v and gap(u,v)<26 or not self.homing and gap(u,{'at':at})>42):continue
            post=heading(at,p,min(12.,max(3.,d*.23)))
            if not self.ops.accessible(u,post):post=at
            if not self.ops.accessible(u,post):continue
            if dist(u['at'],post)>4:
                self.move(u,post,'advance')
            elif u.get('moving') and u.get('order') not in ('attack','hold'):
                self.orders.append(dict(cmd='hold',units=[u['id']]))
            self.used.add(u['id'])

    def afloat_only(self):
        return not any(self.n(k) for k in ('Factory','Airfield','Barracks','MCV','Base'))

    def patrol_need(self,dock):
        """An anti-ship missile does zero damage to air and shore units."""
        if not self.safety&1 or not self.n('Shipyard'):return 0
        only=self.afloat_only()
        sea_force=self.reading['Frigate']+.7*self.reading['Sub']+self.reading['Cruiser']
        if sea_force>.4 and not self.n('Frigate'):return 0
        air=self.air_risk>.35 or self.estimate['planes']>=600
        foot=any(v['kind'] in ('Rifle','Rocket','Mortar','Engineer','Scout','Sapper','Hero') and
                 gap(v,dock)<32 for v in self.contacts)
        if only and self.s['technology']==1:
            return min(6,2+int(air)+int(self.estimate['planes']/920))
        if air and (only or self.n('Sam')+self.n('Skyguard')<2 or self.n('Cruiser')):
            return min(3,1+int(self.estimate['planes']/1600))
        if foot and (self.scare or only) and self.n('Tank')<2:return 1
        if not sea_force and not self.anti_ship and not self.n('Cutter') and (
                self.cash>=4600 and self.now>=80 and self.dock_intent=='none'):
            return 1
        return 0

    def isolated_dock(self):
        # A generic 2500 refinery reserve is pointless if no yard can buy one.
        if not self.safety&1 or not self.count['Shipyard'] or not self.afloat_only():return False
        for b in self.live:
            if b['kind']!='Shipyard' or b.get('emp') or b.get('queue') or b['id'] in self.sold:continue
            if self.n('Cutter')<self.patrol_need(b) and self.buy(b,'Cutter'):
                self.explain('coastal-reserve',b['id'],'Cutter')
                return True
        return False

    def land_access(self):
        if not self.safety&2 or not self.bases:return False
        if any(self.n(k) for k in ('Barracks','Airfield','Factory')):return True
        # A floating yard still projects a construction circle onto a beach.
        # Ask the same placement API used by players, never a world-state query.
        b=self.bases[0]
        position=(b['id'],*map(round,b['at']))
        if self.now<self.coast_review and self.beach_from==position:return self.beach_access
        from botkit import sites
        self.coast_review=self.now+9
        self.beach_from=position
        self.beach_access=bool(sites('Barracks',b['at'],radius=45,limit=1))
        return self.beach_access

    def leave_anchorage(self,b):
        if not self.safety&2 or self.now<42 or self.now-self.last_route<73:return False
        if not self.income or not self.bases or self.ops.on_land(b['at']) or self.land_access():return False
        if self.any_yard>1 or self.cash<1100 or self.n('Barracks') or self.n('Factory') or self.n('Airfield'):return False
        if self.anti_ship and (self.surface or self.naval_contact) and not self.n('Cruiser'):return False
        return self.now>88 or self.estimate['ground']>550 or self.air_risk>.32

    def yard_at_risk(self,b):
        if not self.safety&4 or self.s.get('blitz') or self.any_yard>1 or self.now<32:return False
        fire=0
        guns=0
        for e in self.contacts:
            stat=self.ops.enemies[e['kind']]['weapon']
            damage=stat['vs'].get(self.ops.stats['Base']['armor'],{}).get('direct',0)
            if not damage or e.get('emp') or gap(b,e)>stat['range']+2.8:continue
            guns+=1
            fire+=damage*max(1,stat.get('guns',1))/max(.2,stat['interval'])
        if guns<2 or fire<65:return False
        # Three seconds to pack, then enough time to clear the line of fire.
        ttl=b['hp']/max(1,fire)
        hit=self.damage.get(b['id'],0)>0 or self.wound>15 or self.shock>900
        screened=self.mobile_value>self.local_force*1.12 and len(self.cover)>=3
        return (hit and 2.9<ttl<(8 if screened else 16) and
                (hp(b)<.83 or not screened and (self.scare or self.shock>1150)))

    def insurance(self):
        return (self.safety&4 and self.any_yard==1 and self.income and not self.n('MCV')
                and not self.s.get('blitz') and self.cash>=5350 and self.now>49 and
                (self.local_force>1150 or self.shock>1000 or self.anti_ship or
                 any(hp(u)<.64 for u in self.bases)))
