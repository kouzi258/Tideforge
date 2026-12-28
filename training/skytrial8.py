"""Compare two scouting investments with the Gale ground plan on equal terms."""
from collections import Counter
from math import dist
import os,sys,random,json
from pathlib import Path
import lab,Helm,signal8,panel8,develop8
from elites import dump
RUN=lab.HERE/'runs'
VALUE={'loss':-1,'draw':0,'win':1}
SITES=set(signal8.BACKLINE)|{'MCV','Hauler','Cruiser','Carrier','Gunship','Siege','Bombard'}
def read(p):return json.loads(p.read_bytes())

class Bot(Helm.Bot):
    def __init__(self,field_test=0,**kw):
        super().__init__(**kw)
        self.field_test=field_test
        self.reason=dict(log=[],reports=[],lapses=0.,span=0.,rejects=[],gap=0.)
        self.trial_seen=set()
        self.trial_orders=[]
        self.trial_mark=None
        self.trial_at=0.
        self.trial_seen_at=0.

    def protocols(self):
        start=len(self.orders)
        super().protocols()
        signal8.signal(self,start,self.field_test)

    def act(self,s):
        now=s['seconds']
        r=self.reason
        for t,i,op,k,p in self.trial_orders:
            receipt=s['results'][i]
            if not receipt['ok']:
                r['rejects'].append([t,k,receipt.get('error')])
                continue
            if op=='support' and k=='flare':
                self.trial_mark=(t,p)
            hit=self.trial_mark and p and t>self.trial_mark[0] and t-self.trial_mark[0]<9 and dist(p,self.trial_mark[1])<12
            r['log'].append([t,op,k,p,bool(hit)])
        for v in s['enemy']:
            k=v['kind']
            if not v.get('in_vision'):continue
            if k in ('Base','MCV','Factory','Airfield','Refinery','Shipyard'):self.trial_seen_at=now
            if v['id'] in self.trial_seen:continue
            self.trial_seen.add(v['id'])
            if k not in SITES or not self.trial_mark:continue
            t,p=self.trial_mark
            if t<now<t+9 and dist(p,v['at'])<=12:
                r['reports'].append([now,k,v['id']])
        dt=max(0.,now-max(55.,self.trial_at))
        r['span']+=dt
        if now-self.trial_seen_at>=45:r['lapses']+=dt
        r['gap']=max(r['gap'],now-self.trial_seen_at)
        self.trial_at=now
        # The observer above only writes test telemetry; none is consulted by the planner.
        orders=super().act(s)
        self.trial_orders=[(now,i,o['cmd'],o['protocol'],o.get('at'))for i,o in enumerate(orders)
                           if o.get('cmd')in ('support','unlock')]
        return orders

def deck(seed,size):
    r=random.Random(seed+6718)
    budgets=((4000,4000),(4000,4000),(4001,6500),(6501,9350),(9351,14800),
             (14801,22500),(22501,49999),(50000,50000))
    ids=[]
    for _ in range((size+7)//8):
        items=list(budgets)
        r.shuffle(items)
        ids.extend(items)
    for i,g in enumerate(panel8.devset(size,seed)):
        g.update(f='gale',ef='gale' if i%4==3 else 'seawall',cash=r.randint(*ids[i]))
        if i>=72 and i%2==0:
            mission=r.choice(['swarm','combined','bombard_coast','decoy','screen','bluff'])
            g.update(other='Coast-'+mission,rival=dict(module='soundings8',
                params=dict(mission=mission,release=r.randrange(155,296),cover=r.randrange(3),stance=r.randrange(12,82))),
                map=r.choice(('bay','strait')),side=r.randrange(2))
        yield g

def tally(item,old):
    v=item['maneuvers']
    orders=Counter(k for t,c,k,p,h in v['log'] if c=='support')
    duos=[l for l in v['log']if l[1]=='support' and l[2]in ('run','drop') and l[-1]]
    diff=VALUE[item['result']]-VALUE[old['result']]
    return Counter(dict(games=1,net=VALUE[item['result']],better=int(diff>0),worse=int(diff<0),
        changed=int(item['checksum']!=old['checksum']),flare=int(bool(orders['flare'])),
        strikes=int(bool(orders['run'])),drop=int(bool(orders['drop'])),combo=int(bool(duos)),calls=len(duos),
        reports=int(bool(v['reports'])),deficit45=int(v['lapses']>0),dark_seconds=v['lapses'],
        time=v['span'],refused=len(v['rejects']),errors=sum(item['bad'].values()),**{item['result']:1}))

def summarize(folder):
    data=read(folder/'sky.json')
    out={}
    for group,fn in [('all',lambda g:True),('low',lambda g:g['cash']<=9350),
        ('high',lambda g:g['cash']>9350),('bay',lambda g:g['map']=='bay'),('strait',lambda g:g['map']=='strait')]:
        out[group]=[Counter()for k in range(len(data['arms']))]
        for i,field in enumerate(data['board']):
            if not fn(field):continue
            rows=[read(folder/'films'/f'v{k:02}_{i:04}.json') for k in range(len(data['arms']))]
            for k,q in enumerate(rows):
                assert q['job']['bot']['params']['field_test']==data['arms'][k]
                assert all(field[key]==q['job'][key] for key in field)
                assert q['job']['f']=='gale'
                out[group][k].update(tally(q,rows[0]))
    dump(folder,'summary.json',out)
    print(out['all'],flush=True)
    return out

def run(name='skyroom',size='96',seed='34770901',
        actor='exp8/hg.json:evade3,resist-off,safety63,sentry1,site1',*variants):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    folder=develop8.freeze(name)
    root=folder/'films'
    board=list(deck(int(seed),int(size)))
    arms=[int(v)for v in variants] or [0,1,2]
    assert arms[0]==0
    inputs={k:develop8.digest(lab.HERE/(k+'.py'))for k in ('lab','skytrial8','signal8','panel8','soundings8',
           'march8','challenger','maneuver','brigade','elites')}
    lock=dict(board=board,actor=actor,inputs=inputs,arms=arms,weights=develop8.digest(RUN/actor.partition(':')[0]),ticks=10,limit=620)
    if (folder/'sky.json').is_file():assert read(folder/'sky.json')==lock
    else:dump(folder,'sky.json',lock)
    jobs=[]
    params=panel8.variants(actor)['params']
    for i,g in enumerate(board):
        for k,u in enumerate(arms):
            jobs.append(dict(root=str(root),tag=f'v{k:02}_{i:04}',bot=dict(module='skytrial8',params=dict(params,field_test=u)),
                label='Helm',ticks=10,limit=620,archive=True,record=True,metrics=True,**g))
    jobs.sort(key=lambda g:(g['cash'],g['map']=='strait'),reverse=True)
    lab.series(jobs,2,False)
    summarize(folder)
if __name__=='__main__':run(*sys.argv[1:])
