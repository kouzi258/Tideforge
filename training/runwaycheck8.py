"""Confirm potentially fragile production openings at the desktop interval.

Independent development sample, not the sealed evaluation. Only already
measured, unmodified candidates from departure can be approved. Never
change the network or opponent parameters using a result in this panel.
"""
from airreview8 import stats,decide,compare
from pathlib import Path
import random,json,os
import lab,develop8,contest8,panel8,departure8,sortie8
from elites import dump

RUN=lab.HERE/'runs'
EARLIER=RUN/'departure'
OUT=RUN/'runwaycheck'
SEED=7539227
OPTIONS=(0,2,4)
BANDS=((6420,6729),(6730,7039),(7040,7579),(7580,8200),
       (8201,14000),(14001,22000),(22001,36000),(36001,50000))
def read(f):return json.loads(f.read_bytes())
def slate():
    rng=random.Random(SEED+41)
    original=contest8.SEED['playoff']
    try:
        contest8.SEED['playoff']=SEED
        rows=list(contest8.cases('playoff'))
    finally:
        contest8.SEED['playoff']=original
    before=[read(RUN/batch/'panel.json')['panel']for batch in
            ('landreview','departure','dockfinal8','trialfront','trialleague')]
    prior={v['cash']for collection in before for v in collection}
    seen={contest8.identity(v)for collection in before for v in collection}
    for k in range(12):
        bands=list(BANDS);rng.shuffle(bands)
        for j,(lo,hi) in enumerate(bands):
            q=rows[k*8+j]
            q['delay']=0
            if k==3:
                q.update(rival='Roller',other='Roller')
            if k in (4,5):
                # One low-cash sanity group. The extra production branch
                # should leave the original orders untouched here.
                race=0 if k==4 else rng.randint(1,6)
                opts=dict(race=race,escort=rng.randrange(3),decoy=rng.randrange(3),
                          guard=4+rng.randrange(4),delay=rng.choice([0,1,3,7,11]),
                          reserve=1+j%2,march=rng.randint(15,42),eco=rng.randint(78,128))
                q.update(rival=dict(module='citadel9',params=opts),other='Ambush' if k==4 else 'Citadel',
                         side=j//4)
            if k==6:
                q.update(rival=dict(module='harriers8',params=dict(strength=rng.randint(1,3),
                          angle=rng.randrange(-1,2),power=j%2)),other='Harrier')
            if k==4:q['cash']=4000
            else:
                q['cash']=rng.randint(lo,hi)
                while q['cash'] in prior:q['cash']=rng.randint(lo,hi)
                prior.add(q['cash'])
            key=contest8.identity(q)
            assert key not in seen
            seen.add(key)
    assert len(rows)==96 and sum(r['cash']==4000 for r in rows)==8
    assert len({r['cash']for r in rows})==89
    return rows

def record(folder,methods):
    n=len(read(folder/'panel.json')['panel'])
    audit=read(folder/'sorties.json')
    assert n==96 and audit['methods']==read(folder/'methods.json')
    assert audit['code']==develop8.digest(lab.HERE/'sortie8.py')
    assert audit['engine']==develop8.digest(Path(lab.EXE))
    details=[]
    for method in methods:
        i=audit['methods'].index(method)
        results=[]
        for j in range(n):
            label=f'v{i:02}_{j:04}'
            game=read(folder/'films'/(label+'.json'))
            flight=audit['games'][label]
            assert game['checksum']==flight['checksum']
            purchases=game['training']
            def first(units):
                return next((t for t,k,c in purchases if c and k in units),None)
            results.append(dict(case=j+1,method=i,opponent=game['job']['other'],faction=game['job']['f'],
                 map=game['job']['map'],cash=game['job']['cash'],result=game['result'],duration=game['seconds'],
                 seat=game['job']['side'],enemy_faction=game['job']['ef'],
                 buy_air=first(('Airfield',)),buy_factory=first(('Factory',)),
                 new_mobile=next((t for t,k,uid in game['commissioned']if k in ('Tank','Gunship')),None),
                 miner_loss=game['milestones'].get('worker_loss'),flights=flight['aircraft'],
                 lost=flight['dead'],alone=flight['solo'],repeated=flight['repeated'],
                 checksum=game['checksum']))
        details.append(results)
    return details

def report(methods):
    first=record(EARLIER,methods)
    second=record(OUT,methods)
    groups=compare(first,second)
    selected=decide(groups['combined'],groups['desktop'])
    picked=OPTIONS[selected]
    hashes={folder.name:{key:develop8.digest(folder/key)for key in
              ('methods.json','paired.json','snapshot.json','panel.json','sorties.json')}
              for folder in (EARLIER,OUT)}
    dump(OUT,'detail.json',dict(initial=first,desktop=second))
    summary=dict(options=list(OPTIONS),selected=selected,approved_index=picked,
                 controller=methods[selected],groups=groups,hashes=hashes)
    hashes[OUT.name]['detail.json']=develop8.digest(OUT/'detail.json')
    dump(OUT,'ruling.json',summary)
    for k,v in groups.items():
        print(k,[(s['win'],s['loss'],s['draw'],s['worker'],s['repeated'])for s in v],flush=True)
    print('Selected departure',picked,flush=True)
    return summary

def play():
    if os.getenv('TF_QUIET')!='1' or (RUN/'final8/lock.json').exists():
        raise RuntimeError('Use quiet8.py before final publication')
    folder=develop8.freeze('runwaycheck')
    assert folder==OUT
    assert read(OUT/'snapshot.json')==read(EARLIER/'snapshot.json')
    controllers=read(EARLIER/'methods.json')
    methods=[controllers[i]for i in OPTIONS]
    inputs=('runwaycheck8','airreview8','sortie8','contest8','panel8','lab','departure8','citadel9',
            'citadel8','harriers8','lineup','league8','turncoat8','soundings8','maneuver','march8')
    manifest=dict(seed=SEED,ticks=2,limit=720,options=list(OPTIONS),
                  code={k:develop8.digest(lab.HERE/(k+'.py'))for k in inputs},
                  prior=develop8.digest(EARLIER/'paired.json'))
    if (OUT/'manifest.json').is_file():assert read(OUT/'manifest.json')==manifest
    else:dump(OUT,'manifest.json',manifest)
    panel8.play('runwaycheck',methods,slate(),2,2,720)
    departure8.analyse(OUT)
    sortie8.series(OUT)
    report(methods)

if __name__=='__main__':play()
