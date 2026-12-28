"""Balanced on-policy batches after mine protection and ranged fire control.
Use the training archives only. Vary timing and money independently of the enemy.
The scheduled identity and cash options never become features of the player.
"""
import hashlib,random,json
from pathlib import Path

def read(p):return json.loads(p.read_bytes())
def family(row):return int(hashlib.sha256(row['source'].split('_')[0].encode('ascii')).hexdigest()[:10],16)
def bands(rng):
    groups=[(4000,4000,14),(4001,6550,11),(6551,9800,9),(9801,17100,11),
            (17101,31300,8),(31301,49999,6),(50000,50000,5)]
    values=[rng.randint(lo,hi) for lo,hi,n in groups for i in range(n)]
    rng.shuffle(values)
    return values

def tuning(p):
    settings=dict(steering=p.steering,evasion=p.evasion,transition=p.transition,
                  escort_yard=p.escort,sweep_method=p.endgame)
    if getattr(p,'options',''):
        import panel8
        extra=panel8.variants('off:'+p.options)['params']
        extra.pop('model')
        if any(k in extra for k in ('comeback','fixed','focus','tactics','guide')):
            raise ValueError('Options cannot override sampled actions')
        settings.update(extra)
    return settings

def schedule(root,p,it,pool):
    if getattr(p,'league',''):
        import league8
        return league8.schedule(root,p,it,pool)
    import lab,soundings8
    if p.batch!=64 or not p.deployment or not p.hard:raise ValueError('Expected a deployed policy and batches of 64')
    r=random.Random(p.seed+524911*it)
    money=bands(r)
    sea=list(soundings8.TASKS)
    r.shuffle(sea)
    captains=list(read(root/'captains.json').values())
    import prefixes8
    branches=prefixes8.sample(root,p.seed+5362)
    def network(actor,**args):
        return dict(module='Helm',params=dict(model=str(actor),**args))
    tasks=[]
    for i in range(64):
        bot=network(root/f'actor{it:03}.json',**tuning(p))
        # Episodes with a delayed handover are genuine games up to the
        # designated turn. Neither opening is reset at the intervention.
        if i<8:
            start=branches[(it*8+i)%len(branches)]
            tasks.append(dict(**start,bot=bot,ticks=20,limit=max(750,p.limit,int(start['turnover'])+345)))
            continue
        if i<20:
            op=dict(module='soundings8',params=dict(mission=sea[i-8],stance=r.randint(6,85),
                    release=r.randint(155,310),cover=r.randrange(3)))
            label='Coast-'+sea[i-8]
        elif i<30:
            opponent=r.choice(pool)
            op=dict(module=p.probe,params=opponent['gene'])
            label='Crossing%03d'%opponent['id']
        elif i<36:
            actor=r.choice(captains)
            op=dict(module='lineup',params=actor['gene'])
            label='Captain%03d'%actor['id']
        elif i<42:op=label='Phoenix'
        elif i<46:op=label='Breaker'
        elif i<52:op=label='impossible_full'
        elif i<56:op=label='impossible_attack'
        elif i<60:
            pick=r.choice([it,it,max(0,it-3),r.randrange(it+1)])
            op=network(root/f'actor{pick:03}.json',evasion=r.choice([1,3,7]),transition=r.choice(['off','adapt']))
            label='Mirror%02d'%pick
        else:
            op=network('off',opening_plan=r.choice(['workshop','fleet','air','free','twin','picket','auto']),
                         steering=r.choice([4,6]),evasion=r.choice([1,3,7]),fixed=r.choice([-1,0,2,4,5]))
            label='Rules'
        seat=0 if isinstance(op,str) and op in lab.TIERS else r.randrange(2)
        f=r.choice(['seawall','gale'])
        ef=lab.opposite(f) if r.random()<.70 else f
        m=r.choice(['bay','strait'])
        ticks=r.choices([2,5,10,20],weights=[1,3,8,12])[0]
        tasks.append(dict(map=m,f=f,ef=ef,side=seat,rival=op,other=label,
                          bot=bot,ticks=ticks,limit=p.limit,delay=r.choice([0,0,0,0,0,0,6,14,28]),cash=money[i]))
    r.shuffle(tasks)
    for j,q in enumerate(tasks):
        q.update(tag=f'e{j:03}',root=str(root/'episodes'/f'{it:03}'),label='Helm',
                 rollout=r.randrange(2**31),record=j<4)
    return tasks
