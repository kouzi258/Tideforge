"""Short local defence against gunfire through or around an ore fence.

One inexpensive escort can watch an uncovered mine for a limited interval.
A disappearing target does not pull that escort away from its assigned post.
All threat estimates and wounds use the acting seat only.
"""
from math import dist
from operations import can_damage

ESCORTS=('Tank','Rocket','Gunship','Warden','Rifle','Flak','Skyguard','Marksman','Siege')
STOPS=('garrison','crush','board','rush','dive','build_fort','salvo','ground')
def midpoint(p,q):
    return [(v+w)*.5 for v,w in zip(p,q)]

class OreGuard:
    def __init__(self,sentry=0,**options):
        super().__init__(**options)
        self.sentry=sentry
        self.post_at=None
        self.post_contact=None
        self.post_power=False
        self.post_wounds={}
        self.post_echo={}
        self.post_cleared=set()
        self.post_active={}
        self.post_hits=0
        self.post_orders=0

    def read_outpost(self):
        self.post_at=None
        self.post_contact=None
        self.post_power=False
        if not self.sentry or self.s.get('blitz') or self.now>230:return
        present={u['id']:u for u in self.live if u['kind']=='Hauler' and not u.get('anchored')}
        ids=[(b['mine'],present.get(b.get('worker'))) for b in self.refs if b.get('mine') is not None and b['mine']>=0]
        if not ids and self.sentry>=2 and self.pending['Refinery'] and self.now<32 and not self.extension:
            site=self.mine_hint or self.home
            ids=[(min(self.mines,key=lambda m:dist(m['pad'],site))['mine'],None)]
        offers=[]
        for i,worker in ids:
            m=self.mines[i]
            if m['sea'] or (not worker and self.refs):continue
            center=midpoint(m['load'],m['unload'])
            if worker and dist(worker['at'],center)>15:continue
            seen=[]
            for e in self.s['enemy']:
                desc=self.ops.enemies.get(e['kind'],{})
                if not desc.get('military') or e.get('sea') or e.get('emp'):continue
                gun=desc.get('weapon',{})
                value=gun.get('vs',{}).get(self.ops.stats['Hauler']['armor'],{}).get('direct',0)
                if value<3 or gun.get('range',0)>15:continue
                d=dist(e['at'],center)
                if d<gun['range']+10:seen.append((d-gun['range']-value*.035,e['id'],e))
            hit=False
            if worker:
                uid=worker['id']
                hit=self.post_wounds.get(uid,worker['hp'])>worker['hp']+.1
                self.post_wounds[uid]=worker['hp']
                if hit:self.post_hits+=1
            # A passing scout buys a short alert. A worker actually losing HP
            # justifies waiting long enough for a heavier follow-up.
            if hit or seen:
                old=self.post_echo.get(i,-100.)
                self.post_echo[i]=max(old,self.now+(19 if hit else 7))
            recent=self.post_echo.get(i,-100)>self.now
            if recent:self.post_cleared.add(i)
            speed=self.ops.enemies['Scout'].get('speed_'+self.s['map'],10.)
            eta=max(0,(dist(self.enemy,center)-19)/speed)
            watch=(self.sentry>=2 and i not in self.post_cleared and self.income<2 and
                   self.now>=max(5,eta-11) and self.now<max(31,eta+14))
            if not (recent or watch):continue
            cover=any(u['kind'] in ('Turret','Bastion','Citadel','House') and
                      (u['kind']!='House' or u.get('passengers')) and not u.get('emp') and
                      dist(u['at'],center)<10 for u in self.live)
            if not seen and cover:continue
            # An identified opening squad elsewhere makes an unseen raid less likely.
            if not recent and any(k=='Scout' and self.now-t<6 and dist(at,center)>72
                    for k,at,t,h,water in self.roster_seen.values()):continue
            threat=min(seen)[2] if seen else None
            priority=5*hit+3*bool(seen)+int(recent)+int(worker is not None)
            offers.append((priority,-i,center,threat,cover,hit))
        if not offers:return
        _,index,center,threat,cover,hit=max(offers,key=lambda v:v[:2])
        self.post_at=center
        self.post_contact=threat['id'] if threat else None
        self.post_power=bool(self.sentry>=3 and not cover and not self.n('Turret') and self.bases
                         and (hit or threat and not self.ops.enemies[threat['kind']]['air'])
                         and any(dist(b['at'],center)<38 for b in self.bases))
        if self.post_power:self.post_echo[-index]=max(self.post_echo.get(-index,0),self.now+9)

    def priority_build(self,channel):
        if self.post_power and channel=='defense' and 'Turret' in self.s['trainable'] and self.industrial()>=6:
            return 'Turret'
        return super().priority_build(channel)

    def hold_outpost(self,units):
        if self.post_at is None or not self.sentry:
            self.post_active.clear()
            return
        center=self.post_at
        threat=next((e for e in self.s['enemy'] if e['id']==self.post_contact),None)
        def service(u):
            k=u['kind']
            if k not in ESCORTS or u['id'] in self.used or u.get('order') in STOPS:return
            if u.get('emp') or u.get('rooted') or u.get('aboard') or u.get('queued_orders'):return
            if not self.ops.accessible(u,center):return
            desc=self.ops.stats[k]
            d=dist(center,u['at'])
            if d>min(48,u.get('travel_speed',4)*9):return
            if u.get('engaged') and d>16:return
            if threat and not can_damage(desc,threat,self.ops.enemies):return
            if not threat and k not in ('Rocket','Tank','Gunship'):return
            # A single rocket team normally covers a scout. Keep scouts
            # themselves free, and avoid recalling a distant raiding column.
            armor=self.ops.enemies[threat['kind'] if threat else 'Scout']['armor']
            hit=desc['weapon']['vs'].get(armor,{}).get('direct',0)
            if hit<10:return
            trade=(0 if k=='Rocket' else 2 if k=='Tank' else 3)
            return d/max(1,u.get('travel_speed',4))+trade+8/(1+.03*hit)-(2 if u['id'] in self.post_active else 0)
        choices=[(v,u['id'],u)for u in units if (v:=service(u)) is not None]
        count=2 if threat and (threat['kind'] in ('Tank','Siege','Gunship') or self.scare) else 1
        last=self.post_active
        self.post_active={}
        for _,uid,u in sorted(choices)[:count]:
            where=threat['at'] if threat else self.enemy
            r=max(.1,dist(center,where))
            post=self.ops.bounds([a+(b-a)*min(.6,6/r)for a,b in zip(center,where)])
            if not self.ops.accessible(u,post):post=self.ops.bounds(center)
            # Never chase bait across the map. Stop at the outer firing line.
            if threat and dist(center,where)<=self.ops.stats[u['kind']]['weapon']['range']+5:
                self.attack(u,threat)
            elif dist(post,u['at'])>2.6:
                self.move(u,post,'advance',1.5)
            elif u['order']!='hold':
                self.orders.append(dict(cmd='hold',units=[uid]))
            self.used.add(uid)
            self.post_active[uid]=self.now
            if uid not in last:
                self.post_orders+=1
                self.explain('mine-guard',uid,u['kind'],self.post_contact)
