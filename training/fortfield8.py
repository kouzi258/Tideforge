"""Development tests with paired maps and seats, ahead of final selection."""
from collections import Counter
from pathlib import Path
import sys,random,json,argparse
import rampart8 as setup
import lab,contest8,panel8,develop8
from elites import dump

def read(p):return json.loads(p.read_bytes())
BASE=setup.BASE
ROOT=setup.ROOT
SEED=49661881
# Flags above 14 control bypass, outpost, industry, guard, maintenance, patrol.
STEPS=(0,17,29,31,61,63)

def slate(seed=SEED,copies=1):
    r=random.Random(seed)
    families=[];trials=[]
    archive=read(ROOT/setup.BANK/'archive.json')
    elite=sorted(archive.values(),key=lambda k:-k['quality'])
    source=read(ROOT/'trialleague/methods.json')
    for i in range(6*copies):
        for j in range(8):
            n=i%6
            side=j%2
            f='seawall' if j//2%2 else 'gale'
            ef='seawall' if j//4 else 'gale'
            money=[4000,4000,4000,r.randint(4001,5490),r.randint(5491,8590),
                   r.randint(8591,14470),r.randint(14471,30920),r.randint(30921,49999)][(j+i)%8]
            terrain='bay' if (i+3*j)%6==4 and n!=0 else 'strait'
            rival=None;label=''
            if n==0:
                k=elite[(i+j)%len(elite)]
                gene=k['gene'].copy()
                if j>=4:gene.update(size=r.randint(2,6),quarter=j%2,move_at=r.choice((0,26,84)))
                rival=dict(module='redoubt8',params=gene)
                label='Post-'+str(k['id']);tag='outpost'
            if n==1:
                if j%2:
                    rival=dict(module='harriers8',params=dict(strength=1+j%3,angle=r.choice((-1,0,1)),power=1,paint=1))
                    label='Harrier'
                else:
                    rival=dict(module='archipelago8',params=dict(exit_at=r.choice((0,35,78)),shore=r.randrange(12),
                                doctrine=r.randrange(3),watch=r.choice((1,2)),paint=int(j==0),push=r.randrange(3)))
                    label='Across'
                tag='mobile'
            if n==2:
                rival=label=('Phoenix','Breaker','Roller','impossible_full','hard','impossible_attack','Phoenix','Nomad')[j]
                tag='classic'
            if n==3:
                rival=panel8.variants(setup.method())
                label='Helm';tag='mirror'
            if n==4:
                rival=panel8.variants(r.choice(source))
                rival['params'].update(fixed=(1,2,3,4)[j%4],safety=BASE|(19<<15),portfolio=7)
                label='Outrider';tag='defense'
            if n==5:
                rival=panel8.variants(setup.method(BASE|(63<<15)))
                label='Vanguard';tag='adaptive'
            if isinstance(rival,str) and rival in lab.TIERS:side=0
            trials.append(dict(map=terrain,side=side,f=f,ef=ef,delay=0,cash=money,rival=rival,other=label))
            families.append(tag)
    return trials,families

def stats(q):
    marks=Counter(x[1]for x in q['intelligence'] if isinstance(x,list) and len(x)>1)
    n=Counter(k for t,k,c in q['training'])
    seen=q['descriptors']
    return dict(refs=any(a[2]>=2 for t,a,b in q['curve']),tech=any(a[6]>=2 for t,a,b in q['curve']),
             garrison=seen.get('garrison_seconds',0)>0,held=bool(marks['crossing-held']),
             orders=bool(marks['crossing-patrol']),around=bool(marks['go-around']),
             plant=int(n['Factory']>0),tank=int(n['Tank']>0),intercept=bool(marks['wing-relief']),
             net_income=q['earned'][0]-q['earned'][1],income=q['earned'][0],
             factory_by_210=any(k=='Factory' and t<=210 for t,k,c in q['training']),
             infantry=n['Rifle']+n['Rocket'],guns=n['Gun']+n['Barrage']+n['Mortar'],
             worker=bool(marks['inner-worker']),patrol=bool(marks['flank-survey']))

def analyze(root):
    data=read(root/'design.json')
    tags=data['families']
    records=[[read(root/'films'/f'v{j:02}_{i:04}.json')for i in range(len(tags))]for j in range(len(data['steps']))]
    which={'all':list(range(len(tags))),'poor':[i for i,q in enumerate(records[0])if q['job']['cash']<5500]}
    for k in dict.fromkeys(tags):which[k]=[i for i,t in enumerate(tags) if t==k]
    summary={}
    for family,group in which.items():
        outcomes=[]
        samples=[[games[i] for i in group]for games in records]
        for rows in samples:
            tally=Counter()
            for q in rows:tally.update(stats(q))
            outcomes.append(dict(contest8.evaluate(rows,samples[0]),**tally))
        summary[family]=outcomes
        print(family,[(q['win'],q['loss'],q['draw'],q['invalid'],q['refs'],q['tank']) for q in outcomes],flush=True)
    dump(root,'paired.json',summary)
    return summary

def play(name,steps,seed,copies=1,ticks=10,limit=620):
    directory=setup.lock(name,'land',('fortfield8','harriers8'))
    cases,families=slate(seed,copies)
    methods=[setup.method(BASE|(flag<<15)) for flag in steps]
    design=dict(families=families,steps=list(steps),seed=seed,base=BASE,
                bank=develop8.digest(ROOT/setup.BANK/'archive.json'))
    if (directory/'design.json').exists():assert read(directory/'design.json')==design
    else:dump(directory,'design.json',design)
    panel8.play(name,methods,cases,2,ticks,limit)
    return analyze(directory)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('name')
    p.add_argument('steps',nargs='*',type=int,default=STEPS)
    p.add_argument('--seed',type=int,default=SEED)
    p.add_argument('--copies',type=int,default=1)
    p.add_argument('--ticks',type=int,default=10)
    p.add_argument('--limit',type=int,default=620)
    args=p.parse_args()
    play(args.name,args.steps,args.seed,args.copies,args.ticks,args.limit)
