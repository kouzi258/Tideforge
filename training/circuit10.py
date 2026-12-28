"""Reusable, fresh validation sets. No data from the reserved matches is read."""
import time,os,json,random,sys,argparse,hashlib
from collections import Counter
from pathlib import Path
import lab,proof10,confirm8,chronotest10 as chrono,recheck10 as repeat
import fast10
fast10.use()
from chronotest10 import ROOT,read,lock,digest,inventory
TRAIN=ROOT/'cadence10'
GATE='round10'
SHIELD='landing10'
ROOTSET=(('native','impossible_full'),('native','impossible_attack'),('old','Phoenix'),
         ('old','Breaker'),('old','Nomad'),('helm','field'),('helm','patrol'),('helm','flotilla'),
         ('danger','town'),('danger','raider'),('navy','pivot'),('navy','coast'),
         ('opening','opening'),('own','rival'),('own','builder'),('tech','maneuver'),
         ('foe','battery'),('foe','ambush'),('foe','blackout'),('foe','rotate'))
PROGRAMS=('chronicle10','chronotest10','recheck10','warm10','turning','turncoat8','soundings8','fast10','route10','lab','gambit','citadel9','citadel8',
          'harriers8','foe10','challenger','maneuver','brigade','proof10','panel8','circuit10','confirm8')
def controller(module='Helm',model='shipped',**kw):
    return dict(module=module,params=dict(model=str(model),**kw))
def generate(r,name):
    ri=r.randint
    if name in ('Nomad','Roller'):return name
    if name=='rival':
        return controller(model=r.choice(['off','shipped']),fixed=r.randrange(-1,6),sentry=ri(0,2),
               roaming=r.choice(('stay','auto','gate','forward','extend')),evasion=r.choice((3,7,27)))
    if name=='builder':
        return controller(model=r.choice(['off','shipped']),opening_plan=r.choice(('workshop','air','picket','twin','fleet')),
                          steering=r.choice([5,6,8]),portfolio=r.choice((1,3,7)),safety=r.choice([32319,4193855]))
    if name=='maneuver':
        return dict(module='challenger',params=dict(route=ri(0,5),fleet=ri(0,3),wing=ri(0,2),
                    push=ri(0,2),aim=ri(0,1),lure=ri(0,1),escort=ri(0,1),switch=ri(53,190),
                    delay=r.choice((0,0,12,23)),stance=ri(0,3),paint=ri(0,1),sell=1))
    if name.startswith('reserve-'):
        return dict(module='reserve10',params=dict(plan=name.split('-')[1],min_time=ri(56,96),
                    limit=ri(122,201),value=ri(2700,6100),flank=r.choice((-1,1)),style=r.choice(('off','shipped'))))
    if name.startswith('blind'):
        return dict(module='visitor10',params=dict(style=int(name[-1]),seed=r.randrange(2**31)))
    return repeat.deck(r,name)
def used(source=()):
    excluded=set()
    def add(row):
        excluded.add(repeat.key(row))
    for name in ('chronicle10','recheck10',*source):
        for q in read(ROOT/name/'panel.json')['panel']:add(q)
    for batch in read(TRAIN/'schedule.json'):
        for q in batch:add(q)
    for z in read(ROOT/'pool10/prefixes.json'):add(z)
    return excluded

def sample(seed,lines,blocks,excluded):
    """32 or 8+ games per family. Faction, map and seating are balanced by construction."""
    assert blocks>0 and blocks%8==0
    r=random.Random(seed)
    rows=[]
    risk=[(4001,5770),(5771,7200),(7201,11100),(11101,22000),(22001,33000),(33001,49999)]
    paid=set()
    for g,(family,op)in enumerate(lines):
        fixed=family in ('native','old','helm')
        parts=[]
        for k in range(blocks//8):
            funds=[(4000,4000),(4000,4000),(50000,50000)]+[v for i,v in enumerate(risk)if i!=(g+k)%len(risk)]
            if fixed:funds=risk+[(4001,5300),(18500,35400)]
            r.shuffle(funds)
            template=[(f,m,j)for f in ('seawall','gale')for m in ('bay','strait')for j in (0,1)]
            r.shuffle(template)
            mirror={r.randrange(4),4+r.randrange(4)}
            for j,(lo,hi) in enumerate(funds):
                f,m,side=template[j]
                foe=f if j in mirror else lab.opposite(f)
                if family=='native':side=0
                for _ in range(160):
                    money=r.randint(lo,hi)
                    if hi>lo and money in paid:continue
                    rival=generate(r,op)
                    item=dict(map=m,f=f,ef=foe,cash=money,side=side,other=op,rival=rival,group=family)
                    tag=repeat.key(item)
                    if tag not in excluded:break
                else:raise ValueError(('sampling exhausted',op,lo,hi,f,m,side))
                excluded.add(tag)
                paid.add(money)
                parts.append(item)
        rows+=parts
    assert len(rows)==len(lines)*blocks
    return rows
def network_file(index):return TRAIN/f'actor{index:03}.json'
def outputs(tests):
    weights={}
    for tag,spec in tests.items():
        m=spec['params']['model']
        pilot=spec['params'].get('pilot')
        if pilot:
            weights[tag+'-secondary']=digest(Path(pilot))
        if spec['params'].get('treasury'):
            weights[tag+'-finance']=digest(Path(spec['params']['treasury']))
        if m=='off':continue
        f=ROOT/'approved8/best.json' if m=='shipped' else Path(m)
        if f.parent==TRAIN:
            assert digest(f)==read(TRAIN/'history.json')[int(f.stem[-3:])-1]['after']
        weights[tag]=digest(f)
    return weights

def identity(tests,more=(),seed=None):
    return dict(seed=seed,engine=digest(Path(lab.EXE)),patrol=fast10.runtime(),tests=tests,weight_hash=outputs(tests),
        source={s:digest(lab.HERE/(s+'.py')) for s in (*PROGRAMS,*more)},
        legacy={t:inventory(chrono.STORE/t)for t in ('field','patrol','flotilla')},
        sdk=inventory(lab.ARENA/'sdk'),bots=inventory(lab.ARENA/'bots'),data=inventory(lab.ARENA/'data','*.json'))
def panel(folder,rows,tests,seed,extra=(),archive=False,progress=96):
    assert os.environ.get('TF_QUIET')=='1' and not os.getenv('TF_TRAIN_FREEZE')and __debug__
    workers=int(os.environ.get('TF_WORKERS',2))
    methods=list(tests)
    assert len(tests)>=2 and len({proof10.token(t) for t in tests.values()})==len(tests)
    lock(folder/'frozen.json',identity(tests,extra,seed))
    chrono.describe(folder,rows,methods)
    for spec in tests.values():lab.load_bot(spec)
    for row in rows:
        rival=row['rival']
        if isinstance(rival,dict)or rival not in lab.TIERS:lab.load_bot(rival)
    jobs=[]
    for i,m in enumerate(methods):
        for j,q in enumerate(rows):
            jobs.append(dict(tag=f'v{i:02}_{j:04}',root=str(folder/'films'),bot=tests[m],label=m,
                       record=archive,archive=True,metrics=True,ticks=2,limit=900,**q))
    # Mix the experimental arms inside each worker pool to avoid idle cores
    # at the tail of each arm. Save and compare only matching case numbers.
    jobs.sort(key=lambda j:(j['group'] in ('helm','own','navy','blind'),j['cash'],j['map']),reverse=True)
    start=time.monotonic()
    print(folder.name,len(rows),len(tests),workers,'record',archive,flush=True)
    from concurrent.futures import ProcessPoolExecutor,as_completed
    import warm10
    with ProcessPoolExecutor(max_workers=workers)as pool:
        futures=[pool.submit(warm10.game if 'overture' in j else lab.game,j)for j in jobs]
        for n,fut in enumerate(as_completed(futures),1):
            result=fut.result()
            assert result['checksum']
            if n%progress==0 or n==len(jobs):
                print('checked',n,len(jobs),'elapsed',round(time.monotonic()-start,2),flush=True)
    lock(folder/'frozen.json',identity(tests,extra,seed))
    if archive:chrono.confirm(folder,workers)
    audit=proof10.read_panel(folder,methods,['map','f','cash_band','group','other','side'],
                            folder/'verified.json' if archive else None,archive)
    assert not audit['schedule']['repeated_descriptors']
    for k,spec in tests.items():
        assert audit['schedule']['bot_spec_sha256'][k]==proof10.token(spec)
    confirm8.write(folder/'evidence.json',audit)
    for k,v in audit['overall']['methods'].items():
        print(k,v['win'],v['loss'],v['draw'],'errors',v['rejected'],flush=True)
    return audit

def shortlist():
    assert (TRAIN/'proof.json').exists()
    tests={'shipped':controller(),'off':controller(model='off')}
    for index in [6,12,18,24]:tests[f'epoch{index}']=controller(model=network_file(index))
    seed=982670291
    return panel(ROOT/GATE,sample(seed,ROOTSET,8,used()),tests,seed)
def protection():
    tests={'shipped':controller()}
    for drop,house in [(1,0),(0,1),(1,1)]:
        tests[f'guard{drop}{house}']=controller('bastion10',drop_guard=drop,house_guard=house)
    tests['supply']=controller('eco10',bridge=True)
    seed=95350676
    return panel(ROOT/SHIELD,sample(seed,ROOTSET,8,used((GATE,))),tests,seed,('bastion10','eco10'))
if __name__=='__main__':
    if sys.argv[1]=='gate':shortlist()
    elif sys.argv[1]=='defence':protection()
    else:raise SystemExit('Use gate or defence')
