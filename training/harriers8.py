"""Development opponent. Send a detached tank patrol after money or power.

Choose objectives from legal sightings, last-seen structures and public
mine pads. Never use a replay, hidden assets or the other seat's actions.
"""
from math import dist
from challenger import Bot as Reserve
from operations import can_damage

class Bot(Reserve):
    def __init__(self,strength=1,angle=0,power=0,**kw):
        super().__init__(route=0,**kw)
        self.strength=strength
        self.angle=angle
        self.power=power
        self.trips={}
        self.visits={}

    def economy(self):
        primary=next((u for u in self.live if u['kind']=='Base' and not u.get('queue')),None)
        keep=set()
        n=lambda k:self.count[k]+self.pending[k]
        if (primary and self.now<170 and self.primary_income and not n('Factory') and
            self.now>18 and self.s['economy']['online']):
            grid=self.s['economy']
            enough=grid['power']-grid['used']+self.ops.stats['Factory']['power']>=0
            if enough or not self.pending['Plant']:
                if self.buy(primary,'Factory' if enough else 'Plant'):keep.add(primary['id'])
        if n('Base') and self.now<350:
            for u in self.live:
                if u['kind']!='Factory' or u.get('queue') or n('Tank')>=self.strength+int(self.now>200):continue
                if self.buy(u,'Tank'):keep.add(u['id'])
        saved=self.live
        self.live=[u for u in saved if u['id'] not in keep]
        try:super().economy()
        finally:self.live=saved

    def combat(self):
        all_units=self.army
        column=[u for u in all_units if u['kind']=='Tank' and not u.get('emp')][:self.strength]
        self.army=[u for u in all_units if u not in column]
        try:super().combat()
        finally:self.army=all_units
        if not column:return
        objectives={'Plant':18 if self.power else 8,'Hauler':22,'Refinery':15,'Rocket':15,
                    'Airfield':9,'Engineer':8,'Barracks':6,'Shipyard':5}
        sites=[(p,objectives[k])for k,p,t,water in self.ops.sites.values()
               if k in objectives and not water and self.now-t<155]
        pads=[m['pad'] for m in self.s['mines'] if not m.get('sea')]
        for i,u in enumerate(column):
            p=u['at']
            choices=[a for a in self.s['enemy'] if a['kind'] in objectives and
                     dist(p,a['at'])<19 and can_damage(self.ops.stats['Tank'],a,self.ops.enemies)]
            if choices:
                e=min(choices,key=lambda a:dist(p,a['at'])-objectives[a['kind']])
                self.attack(u,e)
                continue
            if u['id'] not in self.trips:
                branch=[a for a in self.ops.book['towns'] if dist(self.enemy,a)<dist(self.home,self.enemy)*.85]
                flank=sorted(branch,key=lambda v:v[1]) if branch else []
                self.trips[u['id']]=(self.now,flank[-1 if self.angle>0 else 0] if flank and self.angle else None)
            started,via=self.trips[u['id']]
            if via and (self.now-started>65 or dist(via,p)<14):
                self.trips[u['id']]=(started,None)
                via=None
            if via:
                self.move(u,via,'move')
                continue
            if sites:
                goal=min(sites,key=lambda v:dist(p,v[0])-v[1]*2)[0]
            elif pads:
                for a in pads:
                    if dist(a,p)<16:self.visits[tuple(a)]=self.now
                goal=min(pads,key=lambda v:dist(v,self.enemy)+.38*dist(v,p)+
                         max(0,130-(self.now-self.visits.get(tuple(v),-999)))*3)
            else:goal=self.enemy
            self.move(u,goal,'advance' if self.now-started>73 else 'move')
