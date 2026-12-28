"""Dev panel. No held-out seeds. Compare identical seats and show all outcomes."""
import argparse, os, random, sys,json,hashlib
from statistics import mean,median
from collections import Counter,defaultdict
from pathlib import Path
import lab
from elites import dump
from march8 import score

def helm(actor='off',**kw):
    if actor not in ('off','shipped'):actor=str(lab.HERE/'runs'/actor)
    return dict(module='Helm',params=dict(model=actor,**kw))

def variants(s):
    if s in ('Phoenix','Breaker','Roller','Nomad','Drifter'):return s
    mode,_,flags=s.partition(':')
    opts={}
    for item in flags.split(','):
        if item=='eyes-off':opts['proactive']=False
        elif item=='no-boat':opts['transport']='none'
        elif item=='no-guard':opts['watchpost']=False
        elif item.startswith('portfolio'):opts['portfolio']=int(item[9:])
        elif item.startswith('evade'):opts['evasion']=int(item[5:])
        elif item.startswith('sentry'):opts['sentry']=int(item[6:])
        elif item.startswith('sale'):opts['sale_policy']=int(item[4:])
        elif item.startswith('invest-'):opts['investment_mode']=item[7:]
        elif item.startswith('rescout'):opts['rescout']=int(item[7:])
        elif item.startswith('fleet'):opts['fleet_cover']=int(item[5:])
        elif item.startswith('site'):opts['siting']=int(item[4:])
        elif item.startswith('grid'):opts['grid_policy']=int(item[4:])
        elif item.startswith('fence'):opts['fencing']=int(item[5:])
        elif item.startswith('safety'):opts['safety']=int(item[6:])
        elif item.startswith('shift-'):opts['transition']=item[6:]
        elif item.startswith('buy-'):opts['purchase']=item[4:]
        elif item=='no-forecast':opts['forecast']=False
        elif item.startswith('grow'):opts['development']=int(item[4:])
        elif item.startswith('ride-'):opts['roaming']=item[5:]
        elif item.startswith('resist-'):opts['comeback']=item[7:]
        elif item.startswith('after'):opts['move_time']=int(item[5:])
        elif item.startswith('trips'):opts['stop_after']=int(item[5:])
        elif item.startswith('steer'):opts['steering']=int(item[5:])
        elif item.startswith('supply'):opts['operations']=int(item[6:])
        elif item.startswith('endgame'):opts['sweep_method']=int(item[7:])
        elif item=='no-ppo':opts['tactics']=False
        elif item.startswith('cap'):opts['capital']=int(item[3:])
        elif item.startswith('wave'):opts['formation']=int(item[4:])
        elif item.startswith('watch'):opts['watchpost']=int(item[5:])
        elif item=='no-recovery':opts['rescue']=False
        elif item.startswith('open-'):opts['opening_plan']=item[5:]
        elif item=='adapt-off':opts['adapt']=False
        elif item=='salvos-off':opts['salvos']=False
        elif item.startswith('front'):opts['frontier']=int(item[5:])
        elif item.startswith('guide'):opts['guide']=float(item[5:])
        elif item.startswith('escort'):opts['escort_yard']=int(item[6:])
        elif item.startswith('m'):opts['fixed']=int(item[1:])
        elif item.startswith('r'):opts['focus']=int(item[1:])
        elif item:raise ValueError(item)
    return helm(mode,**opts)

def probe(**kw):
    d=dict(push=1,stance=1)
    d.update(kw)
    return dict(module='challenger',params=d)

def gauntlet():
    cases=[
        ('sea-mine',probe(route=2,aim=0,delay=0,push=0,sell=1,bold=38)),
        ('gate',probe(route=1,aim=1,escort=1,push=2,bold=35)),
        ('harass',probe(route=1,aim=0,escort=0,push=0,bold=40,delay=21)),
        ('offshore',probe(route=3,fleet=3,stance=3,wing=0,push=0,paint=1)),
        ('rebase',probe(route=5,fleet=1,switch=110,stance=2,wing=1,sell=1)),
        ('air-pivot',probe(route=0,fleet=2,lure=1,switch=115,wing=1)),
        ('navy',probe(route=0,fleet=3,lure=0,push=0,wing=0)),
        ('air',probe(route=0,wing=1,push=2,stance=2)),
        ('garrison',probe(route=4,stance=3,paint=1,push=0,wing=2)),
        ('occupation',probe(route=0,stance=3,paint=1,sell=1,wing=0)),
        ('counter-mcv','Roller'),('nomad','Nomad'),('rush','rush'),('artillery','harbor'),
        ('strong','Phoenix'),('swarm','Breaker'),('AI','impossible_full'),('all-in','impossible_attack')]
    funds=(4000,4628,7940,14980,27811,50000)
    for i,(typ,rival) in enumerate(cases):
        for j,(m,f) in enumerate((('bay','gale'),('strait','seawall'),('bay','seawall'),('strait','gale'))):
            cash=funds[(i+j*2)%len(funds)]
            if typ in ('sea-mine','gate','harass','occupation'):cash=[4000,4000,6180,4320][j]
            if typ in ('navy','offshore','air-pivot','air','rebase'):cash=[11350,18830,50000,4400][j]
            native=isinstance(rival,str) and rival in lab.TIERS
            yield dict(map=m,f=f,cash=cash,rival=rival,side=0 if native else (i+j//2)%2,
                       other=typ,delay=0)

def devset(size=72,seed=468007,delayed=False):
    r=random.Random(seed)
    cells=list(json.loads((lab.HERE/'runs/rivermouth/archive.json').read_text('utf8')).values())
    elites=sorted(cells,key=lambda v:-v['quality'])
    values=(4000,4000,4319,6207,9989,21206,37383,50000)
    for i in range(size):
        kind,seat=i//4%9,i%4
        m=['bay','strait'][seat%2]
        f=['seawall','gale'][seat//2]
        side=(r.randrange(2) if kind not in (0,1) else 0)
        cash=values[(seat+kind+3*(i//36))%len(values)] if i<72 else r.randint(4001,49999)
        if r.random()<.27:cash=r.randint(4000,49999)
        foe=lab.opposite(f) if r.random()<.81 else f
        delay=r.choice([7,15,28]) if delayed or kind==8 else 0
        if kind in (0,1,2,3,4):
            opponent=['impossible_full','impossible_attack','Phoenix','Breaker','Roller'][kind]
            name=opponent
        elif kind in (5,6):
            rival=r.choice(elites[:9] if kind==5 else elites)
            opponent=dict(module='challenger',params=rival['gene'])
            name='Elite%d'%rival['id']
        elif kind==7:
            opponent=probe(route=r.randrange(6),fleet=r.randrange(4),wing=r.randrange(3),push=r.randrange(3),
                   aim=r.randrange(2),lure=r.randrange(2),escort=r.randrange(2),switch=r.randrange(65,192),
                   delay=r.choice([0,20,38]),stance=r.randrange(4),paint=r.choice([0,1]),sell=1)
            name='Composed'
        else:opponent=r.choice(['Breaker','Phoenix','Nomad','rush']);name='Behind'
        yield dict(map=m,f=f,ef=foe,rival=opponent,side=side,other=name,cash=cash,delay=delay)

def metric(q):
    if not q:return {}
    n=len(q)
    return dict(n=n,**{k:sum(r['result']==k for r in q) for k in ['win','draw','loss']},
         quality=round(mean(score(v) for v in q),4),errors=sum(sum(v['bad'].values()) for v in q),
         earn=round(mean((v['earned'][0]-v['earned'][1]) for v in q)),
         intel=round(mean(v['intel'].get('valuable_intel',0)*60/v['seconds'] for v in q),2),
         sight=round(mean(min(1,v['intel'].get('vision_time',0)/v['seconds']) for v in q),3),
         industry_dark=round(mean(v['intel'].get('industry_dark',0)/max(1,v['seconds']-35) for v in q),3),
         changes=sum(v['intel'].get('improvements',0) for v in q),sales=sum(len(v['sales']) for v in q),
         behind=Counter(v['result'] for v in q if any(t is not None for t in v['deficit'])))
def report(root):
    root=Path(root)
    labels=json.loads((root/'methods.json').read_text('utf8'))
    result={}
    for idx,method in enumerate(labels):
        a=sorted((root/'films').glob('v%02d_*.json'%idx))
        tests=[json.loads(x.read_text('utf8')) for x in a]
        m=metric(tests)
        print(idx,method,m,flush=True)
        result[method]={'all':m,'per_type':{k:metric([q for q in tests if q['job']['other']==k])
                        for k in sorted(set(r['job']['other'] for r in tests))}}
    dump(root,'scores.json',result)
    return result

def play(name,methods,panel,workers,ticks,limit,record=True):
    root=lab.HERE/'runs'/name
    root.mkdir(parents=True,exist_ok=True)
    descriptors=dict(ticks=ticks,limit=limit,panel=panel)
    for fn,stuff in [('methods.json',methods),('panel.json',descriptors)]:
        if (root/fn).is_file():assert json.loads((root/fn).read_text('utf8'))==stuff
        else:dump(root,fn,stuff)
    jobs=[]
    for i,x in enumerate(panel):
        for idx,spec in enumerate(methods):
            label='Helm' if '/' in spec else spec.split(':')[0]
            jobs.append(dict(root=str(root/'films'),tag='v%02d_%04d'%(idx,i),
                 bot=variants(spec),label=label,record=record,archive=True,metrics=True,
                 ticks=ticks,limit=limit,**x))
    # Keep tags and conditions fixed while dispatching long cases first so
    # that a slow stalemate does not block all workers at the end.
    def priority(j):
        adversary=j['rival']
        cost=3 if isinstance(adversary,str) and adversary in ('impossible_attack','impossible_full','Phoenix','Breaker') else 1
        return (cost+(j['map']=='strait'),j['cash'])
    lab.series(sorted(jobs,key=priority,reverse=True),workers,False)
    return report(root)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('name')
    p.add_argument('methods',nargs='*')
    p.add_argument('--set',choices=['dev','challenge','recovery','public'],default='dev')
    p.add_argument('--limit',type=int,default=750)
    p.add_argument('--ticks',type=int,default=10)
    p.add_argument('--size',type=int,default=72)
    p.add_argument('--workers',type=int,default=5)
    p.add_argument('--seed',type=int,default=468007)
    p.add_argument('--skip-films',action='store_true')
    args=p.parse_args()
    if args.methods:
        panel=list(gauntlet()) if args.set=='challenge' else list(devset(args.size,args.seed,args.set=='recovery'))
        if args.set=='public':
            import openings
            panel=[]
            for i in range(min(96,args.size)):
                case=openings.panel(i)
                panel.append(dict(**case,other=case['rival']))
        play(args.name,args.methods,panel[:args.size],args.workers,args.ticks,args.limit,not args.skip_films)
    else:report(lab.HERE/'runs'/args.name)
