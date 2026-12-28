"""Improved archived opponent. Keep brigade.py unchanged to replay the first search."""
from brigade import Bot as Probe
from botkit import sites
from math import dist

class Bot(Probe):
    def __init__(self, **kw):
        super().__init__(**kw)
        self.attempts={}
        self.afloat=False
        self.returning=False
        self.switch_home=None

    def act(self,s):
        orders=super().act(s)
        orders=[x for x in orders if x['cmd']!='place']
        if self.route and self.packed and self.phase==2 and self.count['Base']:return orders
        for b in self.live:
            if b['kind']!='Base' or any(a['cmd']=='use' and a.get('actor')==b['id'] for a in orders):continue
            for i,q in enumerate(b['queue']):
                if q['progress']<1 or any(a['cmd']=='cancel' and a.get('actor')==b['id'] for a in orders): continue
                k=q['kind']
                key=(b['id'], k)
                past,t,n=self.attempts.get(key,(None,-999,0))
                if self.now-t>15:n=0
                if self.now-t<1.9:continue
                if n>=4 or any(not self.count[u] for u in self.ops.stats[k]['requires']):
                    orders.append(dict(cmd='cancel',actor=b['id'],index=i))
                    self.attempts.pop(key,None)
                    if k=='Airfield':self.flight_build=0
                    if k=='Shipyard':self.fleet=0
                    break
                center=b['at']
                if k=='Refinery' and self.mine_hint:center=self.mine_hint
                if k=='Shipyard' and not b.get('sea'):center=self.ops.book['ports'][self.s['side']]
                if k=='Barracks':center=self.where(11,4)
                spot=sites(k,center,radius=64,limit=28)
                if not spot and center!=b['at']:spot=sites(k,b['at'],radius=42,limit=10)
                if spot:
                    chosen=spot[0] if not n else max(spot,key=lambda p:dist(p,past)) if past else spot[-1]
                    orders.append(dict(cmd='place',kind=k,at=chosen,actor=b['id']))
                else:chosen=None
                self.attempts[key]=(chosen,self.now,n+1)
                break
        return orders[:64]

    def economy(self):
        if self.fleet or self.flight_build:
            if self.primary_income and self.count['Plant'] and not self.count['Barracks'] and self.cash>1750 and not self.ops.offshore(self.home):
                b=next((u for u in self.live if u['kind']=='Base' and not u['queue']),None)
                if b and self.buy(b,'Barracks'):return
        super().economy()
        if self.fleet or self.flight_build:
            for b in self.live:
                if b['kind']!='Barracks' or b['queue'] or any(o.get('actor')==b['id'] for o in self.orders):continue
                n=len(self.army)
                if n<7 or self.cash>4000:
                    self.buy(b, 'Skyguard' if self.sky and not self.count['Skyguard'] else
                             'Rocket' if self.count['Rocket']<4 else 'Rifle',0 if n<5 else 1250)

    def combat(self):
        if self.count['MCV'] and self.phase==1 and self.escort:self.push=True
        if self.now>8 and self.accelerate:self.push=True
        super().combat()
