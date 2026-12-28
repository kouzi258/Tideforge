"""Advance under observation, reinforce contested garrisons, and break a static line.

The public terrain, line of sight and the commander's own sightings are the only
inputs. An enemy building in fog is a possible firing coordinate, never a live ID.
"""
from math import dist,exp
from Phoenix import heading,nearest,gap,hp
from operations import can_damage
from botkit import sites
import gridstrike

SHELL={'Gun':(6,21,6),'Barrage':(7,26,10),'Bombard':(10,50,11),'Mortar':(4,20,6),'Cruiser':(8,30,8)}
WEIGHT=dict(Orbital=23,Pulse=18,Sam=10,Bastion=14,Citadel=19,Turret=13,House=10,Base=9,
            Shipyard=10,Airfield=15,Factory=13,Barracks=10,Plant=15,Academy=14,
            Lab=14,Refinery=16,Depot=5,Wall=1)
HEAVY=('MCV','Tank','Rocket','Gun','Barrage','Bombard','Gunship','Hero','Siege','Frigate','Cruiser')
BUILDERS=('Barracks','Turret','Bastion','Citadel','Sam')
class Front:
    def __init__(self,frontier=1,salvos=True,**opts):
        super().__init__(**opts)
        self.frontier=frontier
        self.salvos=salvos
        self.outpost=None
        self.outpost_id=None
        self.relieved=-1000.
        self.front_ended=-1000.
        self.last_build=-1000.
        self.front_online=False
        self.aimed={}
        self.last_standby=-1000.
        self.halt_fire={}
        self.post_count=0
        self.standard=[]
        self.clearance={}
        self.last_spotlight=-1000.
        self.last_concentration=-1000.
        self.last_ascent=-1000.
        self.battery_aim=None
        self.screen_until=0.
        self.screen_destination=None

    def forward_site(self,k):
        if not self.front_online or k not in BUILDERS or not self.outpost:return
        post,site,aim,born=self.outpost
        if self.scare or self.down:return
        if k=='Barracks':return heading(site,aim,-8)
        if k=='Sam':return heading(site,aim,-5)
        return heading(site,aim,6 if k=='Turret' else 3)

    def advance_construction(self):
        self.front_online=False
        if not self.frontier:return 0
        now=self.now
        live={u['id']:u for u in self.live}
        if self.outpost:
            post,p,aim,since=self.outpost
            front=live.get(post)
            carrier=live.get(self.outpost_id)
            expires=now-since>(154 if self.big else 104)
            if (not front or not front.get('passengers') or expires or self.down or
                    self.outpost_id and not carrier or self.scare and not self.income):
                if carrier and carrier.get('anchored') and not carrier.get('emp'):self.order(carrier,'use')
                if carrier:self.using.add(carrier['id'])
                self.outpost=self.outpost_id=None
                self.front_ended=now
                self.intel_log('release-beacon',post)
                return 0
        if not self.bases:return 0
        if not self.outpost:
            if (now-self.front_ended<80 or self.post_count>=2 or self.scare or self.hold or self.down or
                self.income<1 or now<55 or self.rebuild or self.extension or self.pending['Refinery'] or
                self.naval_contact or self.overseas or self.estimate['ships']>1400):return 0
            if self.developing and self.income<2 and self.now>65:return 0
            if self.capital and self.income<2 and self.cash<4750 and self.now>75:return 0
            if self.cash<1050 or self.frontier==1 and self.income<2 and self.cash<4750:return 0
            posts=[]
            for h in self.live:
                if h['kind']!='House' or h.get('fort') or len(h.get('passengers',()))<2 or hp(h)<.45:continue
                p=h['at']
                if dist(p,self.enemy)>.56*self.span or min(gap(h,b) for b in self.bases)<24:continue
                # Houses already sighting production and undefended extensions
                # have priority over isolated garrisons in empty towns.
                goals=[q for k,q,t,wet in self.ops.sites.values() if k in WEIGHT and not wet and now-t<100 and dist(p,q)<58]
                if not goals:continue
                danger=sum(1 for k,q,t,hp0,w in self.roster_seen.values() if k in HEAVY and now-t<14 and dist(p,q)<26)
                if danger>=4:continue
                goal=min(goals,key=lambda q:dist(q,p))
                posts.append((danger+.01*dist(goal,p),h['id'],p,goal))
            if not posts:return 0
            _,post,p,aim=min(posts)
            self.outpost=(post,p,aim,now)
            self.post_count+=1
            self.intel_log('outpost',post,[round(z)for z in p])
        post,p,aim,since=self.outpost
        carrier=live.get(self.outpost_id)
        if not carrier:
            if self.pending['Hauler']:return 0
            pool=[u for u in self.live if u['kind']=='Hauler' and u.get('order')!='mine' and
                  u['id'] not in self.using and u['id'] not in self.fugitives]
            if not pool:
                producer=nearest([v for v in self.refs if v.get('worker') and not v.get('queue')],p)
                if not producer or now-since>16:
                    self.outpost=None
                    self.front_ended=now
                    return 0
                if self.buy(producer,'Hauler'):return 0
                return 650
            carrier=nearest(pool,p)
            self.outpost_id=carrier['id']
        uid=carrier['id']
        self.using.add(uid)
        if carrier.get('emp'):return 0
        if carrier.get('anchored'):
            if dist(p,carrier['at'])<14:
                self.front_online=True
                if now-self.relieved>70:
                    self.relieved=now
                    self.intel_log('beacon-online',post,uid)
                return 0
            self.order(carrier,'use')
            return 0
        if 5<=dist(carrier['at'],p)<11 and carrier.get('can_toggle_beacon'):
            self.order(carrier,'use')
        elif not carrier.get('moving') or now-since<1:
            goal=heading(p,aim,-9)
            if dist(goal,carrier['at'])<2:goal=self.where(2,8 if (int(now)//3)%2 else -8,p)
            self.move(carrier,goal,'move',1.2)
        return 0

    def reinforce_post(self,lane):
        if not self.front_online or self.scare or self.now-self.last_build<6:return None
        post,p,aim,t=self.outpost
        close=[u['kind'] for u in self.live if u['kind'] in BUILDERS and dist(u['at'],p)<22]
        if lane=='main' and 'Barracks' not in close and not self.pending['Barracks'] and self.cash>=650:return 'Barracks'
        if lane=='defense':
            towers=sum(close.count(k) for k in ('Turret','Bastion','Citadel'))
            if towers>=2:return None
            if self.s['technology']>=2 and not self.pending['Bastion'] and self.cash>1750:return 'Bastion'
            if not towers and not self.pending['Turret'] and self.cash>=660:return 'Turret'
        return None

    def batteries(self):
        if not self.salvos:return
        guns=[u for u in self.live if u['id'] not in self.used and u['kind'] in SHELL and not u.get('emp')
              and u.get('order') not in ('board','salvo','garrison','rush','dive')]
        if not guns:return
        targets=[]
        # A short barrage suppresses the defences while spotters recheck them.
        # A remembered target is not an excuse to walk into the line of fire.
        for obj in self.s['enemy']:
            k=obj['kind']
            if k not in WEIGHT or k=='Wall':continue
            targets.append((obj['at'],k,WEIGHT[k]+3*(1-hp(obj)),obj))
        for ghost in self.s.get('last_seen_buildings',[]):
            k=ghost['kind']
            age=self.now-ghost['seen_tick']/20.
            if k not in WEIGHT or k in ('Wall','House') or age>(12 if k=='Base' else 46):continue
            targets.append((ghost['at'],k,WEIGHT[k]*exp(-age/48.),None))
        if not targets:
            for u in guns:
                if u.get('order')=='ground':self.orders.append(dict(cmd='hold',units=[u['id']]))
            return
        self.aimed={k:t for k,t in self.aimed.items() if self.now-t<4}
        friends=[u for u in self.live if not self.ops.stats.get(u['kind'],{}).get('air')]
        near={}
        blocked=set()
        for u in guns:
            k=u['kind']
            v=self.ops.stats[k]
            uid=u['id']
            reach=v['weapon']['range']
            inside,outside,radius=SHELL[k]
            if u.get('order')=='ground' and u.get('dest'):
                if any(dist(q['at'],u['dest'])<radius-1 for q in friends if q!=u):
                    self.orders.append(dict(cmd='hold',units=[uid]))
                    self.used.add(uid)
                    continue
            # A direct threat that is already inside minimum distance overrides
            # any remote firing order. Retreat towards the closest escort.
            close=nearest([e for e in self.contacts if e['kind'] in HEAVY or e['kind'] in
                           ('Rifle','Sapper','Scout')],u['at'])
            if close and gap(close,u)<max(6,inside-1) and k in ('Bombard','Gun','Barrage'):
                self.move(u,heading(u['at'],close['at'],-10),'move')
                self.used.add(uid)
                continue
            ready=not u.get('cooldown') and (k!='Mortar' or self.gale)
            suitable=[]
            for p,typ,worth,seen in targets:
                d=dist(u['at'],p)
                if seen and not can_damage(v,seen,self.ops.enemies):continue
                if d>max(reach,outside if ready else 0)-.12:continue
                if d<inside and (not seen or k in ('Gun','Barrage','Bombard')):continue
                key=tuple(round(z/4) for z in p)
                # The firing sector suppresses multiple salvos, but its four-cell
                # quantization is too coarse for friendly-fire clearance.
                location=tuple(p)
                if location not in near:
                    near[location]=min([dist(p,t['at']) for t in friends]+[120])
                # Shelling a ghost or using a spread salvo always needs a clear
                # impact area. Friendly structures count just like friendly troops.
                use=ready and inside+.25<=d<=outside-.25 and near[location]>radius and key not in self.aimed
                # Incendiary mortar rounds need land. Keep ordinary fire
                # available on a coastal structure within normal range.
                if use and k=='Mortar' and not self.ops.on_land(p):use=False
                if not use and (d>reach-.1 or near[location]<3.8):continue
                if (not seen and near[location]<max(5,radius*.7)) or key in blocked:continue
                value=worth+2*(seen is not None)+3*(typ in ('Bastion','Citadel','Turret') and d>12)
                if typ=='Sam' and self.count['Gunship']:value+=5
                if typ=='Plant' and self.airdenied:value+=4
                if typ=='Plant' and seen and self.grid_focus:value+=gridstrike.bonus(self,u,seen)
                if typ in ('Barracks','Refinery') and self.now<120:value+=3
                if typ=='House' and self.garrisoned==0:value+=4
                suitable.append((value-.07*d,key,use,p,typ,seen))
            if not suitable:continue
            _,key,use,p,typ,seen=max(suitable,key=lambda q:q[0])
            if use:
                self.order(u,'use',at=list(p))
                self.aimed[key]=self.now
                self.intel_log('salvo',k,typ,'visible' if seen else 'memory')
                if k in ('Bombard','Cruiser','Barrage'):blocked.add(key)
            elif seen:
                self.attack(u,seen)
            elif u.get('order')!='ground' or dist(p,u.get('dest',p))>1.5:
                self.orders.append(dict(cmd='ground',units=[uid],at=list(p)))
                self.intel_log('suppress',k,typ)
            self.used.add(uid)
