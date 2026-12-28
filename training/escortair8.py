"""Is the first anti-ship aircraft funded in time? Full results include decoys.
The bot's information and its projected balance come from its own observations.
"""
from pathlib import Path
from collections import Counter
import random,json,sys,os
import lab,Helm,turning,panel8,develop8
from elites import dump
RUN=lab.HERE/'runs'
HEAVY={'Cruiser','Carrier'}
SIGNAL=HEAVY|{'Frigate','Sub'}
VALUE={'win':1,'draw':0,'loss':-1}
def read(p):return json.loads(p.read_bytes())
class Bot(Helm.Bot):
    def __init__(self,**kw):
        super().__init__(**kw)
        self.reason=dict(first=None,capital=None,plans=[],budget=0)
    def surface_emergency(self):
        yes=super().surface_emergency()
        if yes:
            changes=self.reason['plans']
            if not changes or changes[-1][1]!=self.payment:
                changes.append([self.now,self.payment,self.cash,self.fleet_reserve])
            if self.fleet_reserve:self.reason['budget']+=1
        return yes
    def act(self,s):
        for k in ('first','capital'):
            if self.reason[k] is None and any(v['kind']in (SIGNAL if k=='first' else HEAVY)for v in s['enemy']):
                self.reason[k]=s['seconds']
        return super().act(s)

def design(seed):
    yield from read(RUN/'inlet/panel.json')['panel']
    r=random.Random(seed)
    missions=['screen','bombard_coast','carrier','island','combined','swarm','submerged','decoy','false_port','bluff']
    for i in range(60):
        m=missions[i%10]
        rival=dict(module='soundings8',params=dict(mission=m,release=r.randrange(168,345),
                   stance=r.randint(4,90),cover=r.randrange(3)))
        side=(i//10+i)%2
        f='seawall' if (i//10+i//2)%2 else 'gale'
        money=r.randint(*[(8500,16800),(16801,32200),(32201,50000)][(i//20+i)%3])
        yield dict(map='bay'if i//10 in (1,4) else 'strait',side=side,cash=money,f=f,ef=lab.opposite(f),
                   other=m,rival=rival)

def measurements(r,b):
    d=r['maneuvers']
    gain=VALUE[r['result']]-VALUE[b['result']]
    tally=Counter({'games':1,r['result']:1,'better':int(gain>0),'worse':int(gain<0),
        'alert':int(d['first']!=None),'identified':int(d['capital']!=None),'net':VALUE[r['result']],
        'active':int(bool(d['plans'])),'reserve':int(bool(d['budget'])),'different':int(b['checksum']!=r['checksum']),
        'bought':int(any(k=='Mariner'for t,k,c in r['training'])),
        'delivered':int(any(k=='Mariner'for t,k,i in r['commissioned']))})
    encounter=r['evidence'].get('capital_ship')
    if not encounter:return tally
    t=encounter['first']
    if any(encounter[k].get('Mariner')for k in ('owned','pending')):
        tally['ready']+=1
    elif r['seconds']-t>=90:
        tally['room']+=1
        bought=any(k=='Mariner'and t<=when<=t+90 for when,k,c in r['training'])
        live=any(k=='Mariner'and t<=when<=t+90 for when,k,c in r['commissioned'])
        tally['ninety_order']+=int(bought)
        tally['ninety_ready']+=int(bought and live)
        tally['already_t2']+=int(encounter['tech']>=2)
    return tally

def run(name,actor='exp8/hg.json:evade3,sentry1,sale2,site1,resist-off',seed=3861615):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    folder=develop8.freeze(name)
    root=folder/'films'
    board=list(design(int(seed)))
    assert len(board)==156
    pin={n:develop8.digest(lab.HERE/(n+'.py'))for n in ('lab','turning','panel8','soundings8','escortair8','brigade','maneuver','march8')}
    lock=dict(board=board,source=actor,drivers=pin)
    if (folder/'course.json').is_file():assert read(folder/'course.json')==lock
    else:dump(folder,'course.json',lock)
    options=panel8.variants(actor)['params']
    def job(i,k):
        return dict(root=str(root),tag=f'c{i:04}_{k}',label='Helm',bot=dict(module='escortair8',
           params=dict(options,fleet_cover=k)),record=True,metrics=True,archive=True,ticks=10,limit=536,**board[i])
    totals={k:[Counter() for _ in range(3)]for k in ('all','inlet','extra','decoy')}
    table=[]
    for start in range(0,len(board),18):
        idx=range(start,min(start+18,len(board)))
        base=lab.series([job(i,0)for i in idx],2,False)
        # A change is impossible until one of these types has been observed.
        next_jobs=[job(i,k)for i,q in zip(idx,base)for k,first in ((1,'capital'),(2,'first'))
                   if q['maneuvers'][first] is not None]
        extra=lab.series(next_jobs,2,False)if next_jobs else []
        by_tag={v['job']['tag']:v for v in extra}
        for i,q in zip(idx,base):
            assert q['job']['tag']==f'c{i:04}_0'
            keys=['all','inlet' if i<96 else 'extra']
            if board[i]['other']in ('decoy','false_port','bluff'):keys.append('decoy')
            siblings=[]
            for k in range(3):
                v=by_tag.get(f'c{i:04}_{k}',q)
                if v['checksum']!=q['checksum']:
                    t=v['maneuvers']['plans'][0][0]
                    assert len({turning.prefix_hash(root/s['replay'],round(t*20)) for s in (v,q)})==1
                m=measurements(v,q)
                for key in keys:totals[key][k].update(m)
                siblings.append(v['job']['tag'])
            table.append(siblings)
        dump(folder,'summary.json',totals)
        dump(folder,'groups.json',table)
        print(len(table),totals['all'],flush=True)

if __name__=='__main__':run(*sys.argv[1:])
