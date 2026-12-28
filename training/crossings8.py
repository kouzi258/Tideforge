"""Development-only paired capital, expansion and position trials.

screen includes named failures to catch regressions. review uses a separate
seed, budget, opening policy, facing and challengers. None of the opponents
has an API for the other seat's hidden state, orders, private logs or labels.
"""
import argparse,json,random,sys,os
from pathlib import Path
from collections import Counter
from statistics import median
from elites import dump
import lab,develop8,panel8,contest8,rampart8 as setup,fortfield8 as field

ROOT=setup.ROOT
SEEDS={'screen':11031989,'check':97092091,'review':54549077,'flank':27942269}
def read(p):return json.loads(p.read_bytes())
def key(q):
    x=q.copy()
    x.pop('other')
    if isinstance(x['rival'],str):x['rival']=dict(module=x['rival'],params={})
    return json.dumps(x,sort_keys=True)

def panel(mode,seed):
    # Avoid counting a deterministic repeat as another independent challenge.
    # The explicitly labelled regressions are the only deliberate repeats.
    seen={key(q)for q in field.slate()[0]}
    for phase in ('screen','check','flank','review'):
        rows,tags=build(phase,seed if phase==mode else SEEDS[phase])
        for i,q in enumerate(rows):
            if tags[i]=='regression':continue
            while key(q) in seen:
                q['cash']=q['cash']+(97+i*3) if q['cash']<49500 else q['cash']-555
            seen.add(key(q))
        if phase==mode:return rows,tags
    raise ValueError(mode)

def build(mode,seed):
    r=random.Random(seed)
    deck=[];families=[]
    count={'screen':4,'check':6,'review':12,'flank':4}[mode]
    def add(row,fam):
        deck.append(row);families.append(fam)
    if mode=='screen':
        # Paired mining failures, a lost flank, a near mirror, and
        # two independent 4k bots that had badly punished roaming tanks.
        original,_=field.slate()
        for i in (16,22,26,27,35,40,41,42):add(original[i],'regression')
    archive=read(ROOT/setup.BANK/'archive.json')
    genes=sorted(archive.values(),key=lambda k:-k['quality'])
    fathers=read(ROOT/'trialleague/methods.json')
    for i in range(count-int(mode=='screen')):
        tag=(
           ('garrison','mix','phoenix')[i] if mode=='screen' else
           ('garrison','phoenix','mix','garrison','classic','scout')[i] if mode=='check' else
           ('garrison','mix','scout','phoenix')[i] if mode=='flank' else
           ('garrison','island','classic','phoenix','mix','scout','garrison',
             'partner','classic','replies','land','mix')[i])
        cash=[4000,4000,4000,r.randint(4001,6029),r.randint(6030,8990),r.randint(8991,14320),
              r.randint(14321,27300),r.randint(27301,50000)]
        if mode=='flank' or mode=='screen' and tag=='phoenix':
            cash=[4000,4000,r.randint(4001,4300),r.randint(4301,5200),4000,r.randint(5210,7010),
                  r.randint(7120,8550),4000]
        r.shuffle(cash)
        for j in range(8):
            side=j%2
            f='seawall' if j//2%2 else 'gale'
            ef='seawall' if j//4 else 'gale'
            terrain='strait'
            if tag in ('classic','mix','phoenix','partner') and (i+3*j)%8<2:terrain='bay'
            if tag=='garrison':
                rival=dict(module='citadel8',params=dict(race=r.choice((1,2,3,4,5,6)),escort=r.randrange(3),
                         delay=r.choice((0,0,2,4,7.5,12)),decoy=r.randrange(3),reserve=1+j%2,
                         tower=1+r.randrange(3),eco=r.randint(75,135),guard=r.randrange(3,9),
                         flank=int(j%3==0),march=r.randint(16,47)))
                name='Citadel'
            if tag=='scout':
                rival=dict(module='citadel8',params=dict(race=j%2,escort=0,delay=r.choice((0,5,9,23,33)),
                         decoy=r.randrange(3),reserve=1,flank=j%2,opening=j%3,
                         cover_seconds=r.randint(40,120),guard=r.randrange(4,8)))
                name='Ambush'
            if tag=='classic':
                name=rival=('Nomad','Breaker','Roller','impossible_full','hard','impossible_attack','Phoenix','Phoenix')[(i+j)%8]
            if tag=='phoenix':
                opts={} if j in (0,2,7) else dict(guard=r.randrange(3,9),flank=j%2,works=j%2,escort_yard=j%3,
                        eco=r.randint(65,145),tower=1+j%3,raid=1,cover_seconds=r.randint(30,130))
                name='Phoenix';rival=dict(module=name,params=opts)
            if tag in ('partner','mix','replies'):
                rival=panel8.variants(setup.method())
                if tag=='partner':
                    rival=panel8.variants(r.choice(fathers))
                    rival['params'].update(fixed=1+j%4,portfolio=7)
                if tag!='mix' or j%2:
                    flags=r.choice((0,17,19,29,31,61,63,95,127,351,511))
                    rival['params']['safety']=setup.BASE|(flags<<15)
                name='Helm' if tag=='mix' else 'Counter'
            if tag=='land':
                elite=genes[r.randrange(len(genes))]
                gene=elite['gene'].copy()
                gene.update(size=r.randint(1,6),move_at=r.choice((0,30,54,82)))
                name='Outpost';rival=dict(module='redoubt8',params=gene)
            if tag=='island':
                if j%2:
                    rival=dict(module='harriers8',params=dict(strength=r.randrange(1,4),angle=r.choice((-1,0,1)),power=j%2,paint=1))
                    name='Harrier'
                else:
                    rival=dict(module='archipelago8',params=dict(exit_at=r.choice((0,29,62)),shore=r.randrange(12),
                                    doctrine=r.randrange(3),watch=r.choice((1,2)),paint=j//4,push=r.randrange(3)))
                    name='Across'
            if isinstance(rival,str) and rival in lab.TIERS:side=0
            add(dict(map=terrain,side=side,f=f,ef=ef,cash=cash[j],rival=rival,other=name,delay=0),tag)
    assert len(deck)==count*8
    return deck,families

def metrics(q):
    curve=q['curve']
    seen=False;stopped=0;many=second=0
    last=0
    for t,x,y in curve:
        if seen and not x[2] and t>=65 and x[5]<650:stopped+=max(0,t-last)
        last=t
        seen|=x[2]>0
        second|=x[2]>1 and t<=300
        many|=x[2]>=3 and t<=440
    names=Counter(a[1] for a in q['intelligence'] if len(a)>1)
    basic=sum(cost for t,k,cost in q['training'] if k in ('Rifle','Rocket'))
    return dict(stuck=int(stopped>=42),dry=int(stopped),double=second,triple=many,
                guard=int(bool(names['last-drill'])),rescued=int(bool(names['restart-drill'])),
                stalls=names['outside-arc'],foot_spent=basic,
                invalid=sum(q['bad'].values()))

def summary(root):
    design=read(root/'design.json')
    labels=design['steps']
    jobs=design['families']
    out={}
    for i,flags in enumerate(labels):
        films=[read(root/'films'/f'v{i:02}_{j:04}.json')for j in range(len(jobs))]
        indicators=Counter()
        for x in films:indicators.update(metrics(x))
        out[str(flags)]=dict(indicators)
        print(flags,dict(indicators),flush=True)
    dump(root,'income.json',out)
    return field.analyze(root)

def play(name,mode,flags,ticks,limit):
    path=setup.lock(name,'crossroads',('harriers8','citadel8','crossings8','fortfield8'))
    seed=SEEDS[mode]
    deck,jobs=panel(mode,seed)
    members=[setup.method(setup.BASE|(i<<15))for i in flags]
    design=dict(families=jobs,steps=list(flags),seed=seed,base=setup.BASE,
                bank=develop8.digest(ROOT/setup.BANK/'archive.json'),mode=mode)
    if (path/'design.json').exists():assert read(path/'design.json')==design
    else:dump(path,'design.json',design)
    panel8.play(name,members,deck,2,ticks,limit)
    return summary(path)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('name')
    p.add_argument('mode',choices=SEEDS.keys())
    p.add_argument('steps',type=int,nargs='+')
    p.add_argument('--ticks',type=int,default=10,choices=(2,5,10))
    p.add_argument('--limit',type=int,default=660)
    args=p.parse_args()
    assert args.steps[0]==0 and len(set(args.steps))==len(args.steps)
    play(args.name,args.mode,args.steps,args.ticks,args.limit)
