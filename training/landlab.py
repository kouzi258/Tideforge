"""Real game transport exercises. Modes are declared only to the boat's own seat."""
import lab
from Helm import Bot as Helm
from math import dist
from collections import Counter
from pathlib import Path
import sys,json

class Passive:
    def __init__(self):
        self.observed=[]
        self.markers=set()
    def act(self,s):
        # Deploy and let the boat approach a real coastline.
        for u in s['enemy']:
            if u['kind']=='Lander':
                assert not {'passengers','free_seats','cargo','occupied','order','dest','aboard'} & u.keys()
                self.observed.append([s['seconds'],u])
        if s['tick']==0:
            mcv=next(v for v in s['own'] if v['kind']=='MCV')
            units=[u['id'] for u in s['own'] if u['kind']!='MCV']
            return [dict(cmd='use',actor=mcv['id']),dict(cmd='hold',units=units)]
        return []

class Bot(Helm):
    def __init__(self,role='land',**cfg):
        super().__init__(transport=role,embark_at=0,wait_island=16,model='off',**cfg)
        self.horizon=58
        self.pinned=False
    def decide_build(self,lane):
        if lane!='main':return
        for k in ('Refinery','Plant','Shipyard'):
            if not self.n(k):return k
    def prospect(self):return 0
    def build_troops(self,hold,short):
        for u in self.live:
            if u['kind']=='Shipyard' and not self.n('Lander') and not self.recruited['Lander'] and not u.get('queue'):
                if self.buy(u,'Lander'):
                    self.boat_tickets.append(self.transport)
                    self.dispatched=self.now
                    self.dock_intent='none'
        return 0
    def combat(self):
        if self.now<self.horizon+78:
            if self.now==0:
                self.orders.append(dict(cmd='hold',units=[v['id'] for v in self.army]))
            return
        return super().combat()
    def convoy(self,boat,trip):
        if trip['phase']=='out' and self.now<self.horizon:
            if trip['mode']=='feint' and not self.pinned:
                # Order the very same rendezvous, withdraw the passengers before
                # embarkation. The vessel retains its physical dock waypoint.
                if self.passengers(boat,trip):
                    self.orders.append(dict(cmd='stop',units=list(trip['picked'])))
                    self.release_convoy(trip)
                    trip.update(phase='out')
                    self.pinned=True
            return
        return super().convoy(boat,trip)

def run(map,faction,role,root,step=10):
    attacker=Bot(role)
    observer=Passive()
    prefix=map+'_'+faction+'_'+role
    if not root.exists():root.mkdir(parents=True)
    count=Counter()
    examples={}
    landings=[]
    stages=[]
    begun=False
    with lab.tf.Env(exe=lab.EXE,ticks=step,replay_dir=root) as env:
        a=env.reset(map=map,faction=faction,opponent='external',record=True,starting_cash=12000,
                    limit_seconds=315,labels=[role,'Coast observer'])
        b=env.observe(1)
        while not a['terminated'] and not a['truncated']:
            lab.botkit._query=lambda k,q:getattr(env,k)(**q,side=0)
            orders=attacker.act(a)
            enemy=observer.act(b)
            boat=next((u for u in a['own'] if u['kind']=='Lander'),None)
            if boat and boat.get('passengers'):begun=True
            if boat and begun and not boat.get('passengers'):
                landings.append([a['seconds'],boat['at']])
                begun=False
            if boat and a['tick']%100==0:stages.append([a['seconds'],boat['at'],boat.get('order'),len(boat['passengers'])])
            a,_,t,d,extra=env.step(orders,ticks=step,enemy_actions=enemy)
            b=extra['other']
            for order,r in zip(orders,a['results']):
                if not r['ok']:
                    key=order['cmd']+':'+r['error']
                    count[key]+=1
                    examples.setdefault(key,[a['seconds'],order,r])
        row=dict(role=role,map=map,f=faction,transport=attacker.boat_events,landings=landings,observed=observer.observed,
            track=stages,bad=count,examples=examples,score=a['result'],replay=env.replay.name,checksum=a['checksum'])
    (root/(prefix+'.json')).write_text(json.dumps(row,ensure_ascii=False),'utf8')
    return row

def identical_approach(a,b):
    """An unloaded boat and a loaded boat are compared before actual contact."""
    reach=lambda r:next(x[0] for x in r['transport'] if x[1]=='approach')
    assert reach(a)==reach(b)
    before=lambda r:[entry for entry in r['observed'] if entry[0]<=reach(r)]
    assert before(a) and before(a)==before(b), (a['map'],a['f'],before(a),before(b))
    assert not a['landings'] and len(b['landings'])==1
    assert next(x[3]for x in b['transport'] if x[1]=='landed')==6
    return len(before(a))

def island_stages(case):
    phases=[x for x in case['transport'] if x[1] in ('loaded','island-cache','leave-island','landed')]
    assert [x[1] for x in phases]==['loaded','island-cache','leave-island','loaded','landed']
    assert len(case['landings'])==2 and all(x[3]==6 for x in phases if x[1]!='leave-island')
    assert phases[2][0]-phases[1][0]>=16
    assert len({x[2] for x in phases})==1
    picked=[set(x[3]) for x in case['transport'] if x[1]=='board']
    assert len(picked)==2 and picked[0]==picked[1]

def test(name):
    out=lab.HERE/'runs'/name
    for m in ('bay','strait'):
        for f in ('seawall','gale'):
            pair=[]
            for role in (['feint','land'] if m=='bay' else ['feint','land','island']):
                r=run(m,f,role,out)
                print(m,f,role,r['landings'],len(r['observed']),r['bad'],r['transport'][:8],flush=True)
                assert not r['bad'],r['examples']
                if role in ('feint','land'):pair.append(r)
                if role=='island':island_stages(r)
            a,b=pair
            twin=identical_approach(a,b)
            print('match',twin,flush=True)
if __name__=='__main__':test(sys.argv[1])
