"""Matched intervention with a protected runway for the first non-infantry production line.
No rival label or opponent-only state is offered to the player.
"""
import math,json,sys,random,hashlib
from pathlib import Path
from collections import Counter
import lab,Helm,panel8,turning
from elites import dump
from conversion import PLANS
RUN=lab.HERE/'runs'

class Bot(Helm.Bot):
    def __init__(self,branch,**opts):
        super().__init__(transition='probe',**opts)
        self.reason=[]
        self.branch=branch
    def select_line(self):
        if self.reason:return 'stay'
        self.reason.append([self.now,self.recommend_line(),self.local_cause()])
        return self.reason[-1][1] if self.branch=='adapt' else self.branch

def draft(seed,size,model):
    # Exact early amounts, awkward numbers, genuine technical builds, pressure
    # with a modest budget, and a smaller number of high-cash controls.
    rand=random.Random(seed)
    pool={}
    for source in ('skippers','crossing','rivermouth'):
        pool[source]=list(json.loads((RUN/source/'archive.json').read_bytes()).values())
    for i in range(size):
        shape=i%12
        scenario=(i//12+3*shape)%8
        cash=rand.randint(*[(4000,4000),(4001,4910),(4911,5700),(5701,6730),(6731,8100),
                             (4000,4000),(8101,11900),(11901,50000)][scenario])
        f=rand.choice(['gale','seawall'])
        ef=f if rand.random()<.29 else lab.opposite(f)
        m=rand.choice(['bay','strait'])
        if shape<6:
            rival=label=('Phoenix','Breaker','impossible_full','impossible_attack','Phoenix','Roller')[shape]
        elif shape<9:
            archive,mod=(('skippers','lineup'),('crossing','raider8'),('rivermouth','challenger'))[shape-6]
            a=rand.choice(pool[archive]);rival=dict(module=mod,params=a['gene'])
            label=archive+str(a['id'])
        elif shape==9:
            rival=panel8.probe(route=rand.choice([0,1,2,3,4,5]),fleet=rand.randrange(4),wing=rand.randrange(3),
                             push=rand.randrange(3),escort=rand.randrange(2),aim=rand.randrange(3),
                             bold=rand.choice([20,32,52]),switch=rand.randint(40,157),paint=rand.randrange(2),sell=1)
            label='SeaLand'
        elif shape==10:
            rival=dict(module='Helm',params=dict(model='off',opening_plan=rand.choice(['workshop','air','picket','free'])))
            label='Mirror'
        else:
            rival=dict(module='raider8',params=dict(play=rand.choice(['feint','screen','break','siege','flank','scout']),
                         switch=rand.randint(46,140),wing=rand.randrange(3),route=rand.randrange(3),fleet=rand.randrange(4)))
            label='Breach'
        side=0 if isinstance(rival,str) and rival in lab.TIERS else rand.randrange(2)
        yield dict(map=m,f=f,ef=ef,side=side,cash=cash,rival=rival,other=label,
                  limit=rand.choice([420,490,580]),ticks=rand.choice([10,20,20]),
                  label='Retool',metrics=True,archive=True,record=True,model=model)

def run(name,seed,size,workers):
    root=RUN/name
    root.mkdir(exist_ok=True)
    model=str(RUN/'exp8/hp.json')
    board=list(draft(seed,size,model))
    info=dict(seed=seed,panel=board,model=hashlib.sha256(Path(model).read_bytes()).hexdigest(),
              engine=hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest(),plans=list(PLANS),evasion=3)
    course=root/'course.json'
    if course.exists():assert info==json.loads(course.read_bytes())
    else:dump(root,course.name,info)
    def job(i,plan):
        spec=board[i].copy()
        bot=dict(module='switch8',params=dict(branch=plan,model=spec.pop('model'),evasion=3))
        return dict(**spec,root=str(root/'films'),tag=f't{i:04}_{PLANS.index(plan)}',bot=bot)
    groups=[]
    results={k:Counter() for k in PLANS}
    count=0
    for start in range(0,size,24):
        base=lab.series([job(i,'stay') for i in range(start,min(size,start+24))],workers,False)
        eligible=[v for v in base if v['maneuvers']]
        others=[job(int(v['job']['tag'][1:5]),k)for v in eligible for k in PLANS[1:]]
        rows=lab.series(others,workers,False) if others else []
        games={v['job']['tag']:v for v in base+rows}
        count+=len(games)
        for v in eligible:
            q=v['job']['tag']
            group=[q[:-1]+str(j) for j in range(len(PLANS))]
            frames=round(v['maneuvers'][0][0]*20)
            assert all(games[t]['maneuvers']==v['maneuvers'] for t in group)
            assert len({turning.prefix_hash(root/'films'/games[t]['replay'],frames)for t in group})==1
            # The adaptive branch must match its chosen intervention exactly,
            # even if the enemy changes orders later. Keep it as a consistency check.
            recommended=v['maneuvers'][0][1]
            a1=games[group[PLANS.index(recommended)]]
            a2=games[group[PLANS.index('adapt')]]
            if (a1['result'],a1['seconds'],a1['shifts'])!=(a2['result'],a2['seconds'],a2['shifts']):
                raise RuntimeError('divergent retool intervention '+q)
            scale={'loss':-1,'draw':0,'win':1}
            for t,k in zip(group,PLANS):
                r=games[t]
                v0=results[k]
                z=scale[r['result']]-scale[v['result']]
                v0['lift']+=z
                v0['better']+=int(z>0)
                v0['worse']+=int(z<0)
                v0[r['result']]+=1
                v0['used']+=int(any(p[1]=='ready' for p in r['shifts']))
                v0['refusals']+=sum(r['bad'].values())
                paid=Counter()
                for _,kind,cost in r['training']:paid[kind]+=cost
                v0['basic']+=paid['Rifle']+paid['Rocket']
                v0['air']+=int(paid['Gunship']>0)
                v0['vehicle']+=int(paid['Tank']+paid['Scout']>0)
            groups.append(group)
        dump(root,'groups.json',groups)
        dump(root,'summary.json',results)
        print(start+len(base),len(groups),count,'wins',[v['win'] for v in results.values()],
              'lift',[v['lift']for v in results.values()],'used',[v['used']for v in results.values()],flush=True)
if __name__=='__main__':run(sys.argv[1],*map(int,sys.argv[2:]))
