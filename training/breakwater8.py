"""Paired defence tests, distinct from isolated wall mechanics, funding symmetric.
The wall opponent does not get training labels. The full game still decides.
"""
from collections import Counter
from pathlib import Path
from statistics import mean
import random,sys,json
import lab,panel8
from elites import dump

def challenge(seed,limit=64):
    r=random.Random(seed)
    entries=('ram','flank','break','rebase','sea','screen','scout','siege','feint','long',
             'mixed','delay','nomad','drift','production','native')
    for i in range(limit):
        k=i%len(entries)
        b=i//len(entries)
        mapname=('bay','strait')[b%2]
        f=('seawall','gale')[(b//2+k)%2]
        seat=(b//2+k//3)%2
        typ=entries[k]
        cash=4000 if i<32 or k in (0,4,6) else r.choice((r.randint(4001,6590),r.randint(7050,14250),50000))
        opts=dict(delay=0,route=1,flank=0,stance=r.randrange(3),sell=1,bold=r.choice([23,31,42]))
        if typ in ('sea','long','mixed','delay'):
            opts.update(route=2 if typ in ('sea','long') else 1,flank=r.choice([-1,1]),
                delay=20 if typ=='delay' else 0,paint=1,escort=int(typ in ('mixed','long')),
                push=2 if typ=='mixed' else 1)
            play={'sea':'rebase','long':'flank','mixed':'break','delay':'screen'}[typ]
            rival=dict(module='raider8',params=dict(**opts,play=play))
        elif typ=='nomad':rival='Nomad'
        elif typ=='drift':rival='Roller'
        elif typ=='production':rival='Phoenix'
        elif typ=='native':
            rival=('impossible_full','impossible_attack')[b//2%2]
            seat=0
        else:
            if typ=='scout':opts['route']=0
            rival=dict(module='raider8',params=dict(**opts,play=typ))
        yield dict(map=mapname,cash=cash,f=f,ef=lab.opposite(f) if b<2 or k%3 else f,side=seat,rival=rival,other=typ)

def report(root):
    methods=json.loads((root/'methods.json').read_bytes())
    games=sorted((root/'films').glob('v00_*.json'))
    rows=[[json.loads((f.parent/f.name.replace('v00_',f'v{k:02}_')).read_bytes())for f in games]for k in range(len(methods))]
    def summary(data,base):
        totals=Counter(q['result']for q in data)
        def net(q):
            return q['milestones'].get('60s_earned',q['earned'][0])-q['metrics'].get('walls_before_60',0)*50
        both=[(q,r) for q,r in zip(data,base)if min(q['seconds'],r['seconds'])>=60]
        ended=[(q,r)for q,r in zip(data,base)if q['result']!=r['result']]
        return dict(n=len(data),win=totals['win'],loss=totals['loss'],undecided=totals['draw'],
            spent=sum(q['metrics'].get('walls_placed',0)*50 for q in data),
            built=sum(bool(q['metrics'].get('opening_walls'))for q in data),
            marked=sum('sealed' in {v[1]for v in q['strategy']} for q in data),
            breach=sum('breach' in {v[1]for v in q['strategy']} for q in data),
            early_losses=sum(q['milestones'].get('worker_loss',1e5)<=110 for q in data),
            produced=sum('first_worker'in q['milestones'] for q in data),
            changed=len(ended),early_compared=len(both),delta_60=round(mean(net(q)-net(r)for q,r in both),1)if both else None,
            errors=sum(sum(q['bad'].values())for q in data),foe_errors=sum(sum(q['rival_bad'].values())for q in data))
    report={}
    for k,method in enumerate(methods):
        full=rows[k]
        stats={'all':summary(full,rows[0])}
        for name,rule in [('bluffs',lambda q:q['job']['other'] in ('feint','production','native','nomad','scout')),
                  ('strait',lambda q:q['job']['map']=='strait'),('bay',lambda q:q['job']['map']=='bay')]:
            stats[name]=summary([q for q in full if rule(q)],[q for q in rows[0] if rule(q)])
        report[method]=stats
        print(method,stats['all'],flush=True)
    dump(root,'breakdown.json',report)

if __name__=='__main__':
    name=sys.argv[1]
    if len(sys.argv)>2:
        seed,n,j,ticks,limit=map(int,sys.argv[2:7])
        panel8.play(name,sys.argv[7:],list(challenge(seed,n)),j,ticks,limit)
    report(lab.HERE/'runs'/name)
