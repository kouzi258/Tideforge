"""Explore real attacks and decoys built from legal orders at equal cash.
The red-team player cannot see drop targets, enemy cash or fogged production.
Leave the earlier archived enemies unmodified to preserve old openings.
"""
import random,sys,json
from collections import Counter
from pathlib import Path
import lab,Helm,panel8
from elites import dump

# Unit intents trigger production prerequisites. Facilities are not gifted.
TASKS={
    'bombard_coast':('Cruiser','Cruiser','Frigate','Cruiser','Gunship'),
    'screen':('Frigate','Cruiser','Cutter','Cruiser','Sub'),
    'submerged':('Sub','Sub','Frigate','Cruiser','Gunship'),
    'carrier':('Cruiser','Carrier','Carrier','Frigate'),
    'swarm':('Gunship',)*5+('Interceptor','Gunship'),
    'island':('Lander','Cruiser','Sub','Frigate','Cruiser'),
    'false_port':('Lander','Tank','Tank','Gun','Scout','Tank'),
    'decoy':('Lander','Gunship','Gunship','Gunship','Interceptor'),
    'combined':('Gunship','Cruiser','Gunship','Cruiser','Frigate'),
    'flak_trap':('Gunship','Flak','Tank','Flak','Gun','Tank'),
    'battery':('Tank','Gun','Gun','Barrage','Flak','Gun'),
    'bluff':('Frigate','Scout','Tank','Gunship','Gunship','Gunship'),
}

class Bot(Helm.Bot):
    def __init__(self,mission,stance,release,cover):
        super().__init__(model='off',purchase='off',opening_plan='free',
                         transport='none',development=0,transition='off',
                         portfolio=0,escort_yard=0,steering=4,roaming='legacy')
        self.red_plan=TASKS[mission]
        self.red_mission=mission
        self.red_stance=stance
        self.red_limit=release
        self.red_umbrella=cover
        self.red_accepted=0
        self.reason=[]
    def mandate(self):
        if self.now>self.red_limit or self.red_accepted>=len(self.red_plan):return None
        if self.scare and self.local_force>max(1500,1.6*self.mobile_value) and self.cash<3000:return None
        return self.red_plan[self.red_accepted]
    def port_line(self,target):
        stats=self.ops.stats
        requirements=['Refinery','Plant']
        if self.red_umbrella==1:requirements.append('Barracks')
        requirements.append(stats[target]['factory'])
        requirements.extend(stats[target]['requires'])
        if self.red_umbrella!=1 and self.red_accepted:requirements.append('Barracks')
        if target=='Gunship' and self.n('Gunship')>=2 and self.cash>3200 and self.n('Airfield')<2:
            requirements.append('Airfield')
        count=Counter()
        for k in requirements:
            count[k]+=1
            if self.n(k)>=count[k]:continue
            if k=='Barracks' and self.overseas:continue
            if self.industrial()+stats[k]['power']<0 and k!='Plant':return 'Plant'
            return k
    def decide_build(self,channel):
        target=self.mandate()
        if not target or (self.down and self.now>78) or not self.bases:return super().decide_build(channel)
        demand=self.port_line(target)
        if channel=='defense':
            if self.n('Plant') and self.n('Refinery') and self.red_umbrella==2 and not self.n('Turret'):
                return 'Turret'
            if self.cash>2750 or self.scare:return super().decide_build(channel)
            return None
        if demand and (demand not in self.s['trainable'] or self.no_site.get(demand,0)>self.now):
            if demand=='Shipyard' and self.no_site.get(demand,0)>self.now:self.red_limit=self.now
            return super().decide_build(channel)
        if demand:return demand
        if self.cash>4000 or self.income<1:return super().decide_build(channel)

    def build_troops(self,hold,short):
        target=self.mandate()
        if not target or self.down:return super().build_troops(hold,short)
        requirement=self.port_line(target)
        bill=self.ops.stats[requirement or target]['cost']
        for base in self.live:
            if base.get('queue') or base.get('emp') or base['id'] in self.sold:continue
            if base['kind']==self.ops.stats[target]['factory'] and target in self.s['trainable']:
                if self.buy(base,target):
                    if target=='Lander':
                        self.boat_tickets.append('island' if self.red_mission=='island' else 'feint')
                        self.dispatched=self.now
                    self.reason.append([self.now,target,self.cash])
                    self.red_accepted+=1
                    return
            if base['kind']=='Barracks':
                if self.air_risk>.43 and self.n('Skyguard')<2:self.buy(base,'Skyguard')
                elif self.red_umbrella and self.n('Rocket')<3:self.buy(base,'Rocket',bill if not self.scare else 0)
                elif not self.n('Engineer') and self.recruited['Engineer']<2:self.buy(base,'Engineer',bill)
                elif self.n('Rifle')<6:self.buy(base,'Rifle',bill)
    def map_orders(self):
        super().map_orders()
        if self.now>self.red_stance and not self.push:
            self.push=True
            self.march_time=self.now
        if self.mandate() and self.cash<4000:self.do_expand=False

def deck(seed,count):
    rng=random.Random(seed)
    for i in range(count):
        s=i//len(TASKS)
        m=list(TASKS)[i%len(TASKS)]
        f=['seawall','gale'][s%2]
        scenario=(s//2+i%len(TASKS))%4
        lo,hi=[(4000,6100),(6101,10500),(10501,18400),(18401,50000)][scenario]
        cash=4000 if lo==4000 and rng.randrange(2) else rng.randint(lo,hi)
        rival=dict(module='soundings8',params=dict(mission=m,stance=rng.choice([8,26,64,91]),
                                                release=rng.randint(167,285),cover=rng.randrange(3)))
        yield dict(map=['bay','strait'][(s%2+s//4+s//2+i)%2],f=f,ef=f if rng.random()<.28 else lab.opposite(f),
                   cash=cash,side=rng.randrange(2),other=m,rival=rival)
def review(root):
    stats={}
    for n,name in enumerate(json.loads((root/'methods.json').read_bytes())):
        metrics=Counter()
        for path in (root/'films').glob(f'v{n:02}_*.json'):
            q=json.loads(path.read_bytes())
            metrics[q['result']]+=1
            orders=Counter(x[1]for x in q.get('opposing_maneuvers',[]))
            if orders:metrics['realized']+=1
            for key in ('Cruiser','Carrier','Sub','Gunship','Lander','Barrage','Tank'):
                if orders[key]:metrics[key]+=1
            for key,values in q['evidence'].items():metrics['saw_'+key]+=1
        stats[name]=metrics
    dump(root,'activity.json',stats)
    print(json.dumps(stats),flush=True)

if __name__=='__main__':
    name,seed,n,workers,ticks,limit=sys.argv[1:7]
    panel8.play(name,sys.argv[7:],list(deck(int(seed),int(n))),int(workers),int(ticks),int(limit))
    review(lab.HERE/'runs'/name)
