"""Give the rear ranks an alert for estimated wide artillery arcs only.
Runs before the SDK update, with the same player code and fields as wake8.
"""
import os,sys,json,shutil,subprocess
from concurrent.futures import ProcessPoolExecutor
from collections import Counter
from pathlib import Path
import lab,wake8,turning,column8,confirm8
from develop8 import digest
from elites import dump

BASE=lab.HERE/'runs'
SINK=BASE/'longarc'
def read(p):return json.loads(p.read_bytes())
def prepare():
    target=SINK/'code'
    target.mkdir(parents=True,exist_ok=True)
    old=read(BASE/'wake/inputs.json')
    if not (SINK/'inputs.json').exists():
        for name,h in old['bots'].items():
            src=BASE/'wake/code'/name
            assert digest(src)==h
            if name=='evasion.py':src=lab.ARENA/'bots'/name
            shutil.copyfile(src,target/name)
    control=read(BASE/'exp8/methods-lock.json')
    for section,suffix in [('data','json'),('sdk','py')]:
        assert {p.name:digest(p)for p in (lab.ARENA/section).glob('*.'+suffix)}==control[section]
    files={p.name:digest(p)for p in target.glob('*.py')}
    drivers={d:digest(lab.HERE/(d+'.py'))for d in ('longarc8','wake8','column8','lab','battery8','turning')}
    assert drivers['wake8']==old['driver'] and drivers['lab']==old['lab'] and digest(Path(lab.EXE))==old['engine']
    lock=dict(drivers=drivers,players=files,engine=old['engine'])
    if (SINK/'inputs.json').exists():assert lock==read(SINK/'inputs.json')
    else:dump(SINK,'inputs.json',lock)
    os.environ['TF_TRAIN_FREEZE']=str(target)
    subprocess.run([sys.executable,'-u','-B',str(Path(__file__)),'run'],check=True)

def run():
    import evasion
    assert Path(evasion.__file__).parent.resolve()==(SINK/'code').resolve()
    engine=read(SINK/'inputs.json')['engine']
    source=BASE/'column'
    dest=SINK/'column'
    groups=read(source/'pairs.json')
    board=[]
    for a,b,c in groups:
        ref=read(source/'films'/(b+'.json'))
        cfg=ref['job']
        board.append((dest,ref['gun'],cfg['side'],cfg['arm'],cfg['aim'],27))
    with ProcessPoolExecutor(max_workers=2)as pool:
        trials=list(pool.map(column8.measure,board))
    checks={}
    totals=Counter()
    for q,(_,b,c) in zip(trials,groups):
        f=dest/'films'
        baseline=read(source/'films'/(b+'.json'))
        assert q['initial']==baseline['initial'] and not q['errors']
        first=q['first_warned']
        if first is None:assert baseline['checksum']==q['checksum']
        else:
            t=round(20*first)
            assert turning.prefix_hash(f/q['replay'],t)==turning.prefix_hash(source/'films'/baseline['replay'],t)
        for k in ('died','lost','survived','completed','arrivals','warned','evasions','spacing'):totals[k]+=q[k]
        totals['clean']+=int(q['lost']==0)
        totals['cases']+=1
        checks[q['id']]=confirm8.check(f/(q['id']+'.json'),engine,None)
    dump(dest,'score.json',totals)
    dump(dest,'verified.json',checks)
    print('column',totals,flush=True)
    for section,n,k,variant in (('resolve',20,3,31),('sortie',72,2,27)):
        source=BASE/section/'films'
        dest=SINK/section
        baseline=[read(source/f'v{k:02}_{i:04}.json')for i in range(n)]
        jobs=[]
        for i,r in enumerate(baseline):
            spec=r['job']['bot']
            assert spec['module']=='Helm' and spec['params']['evasion']==variant-24
            bot=dict(module='wake8',params=dict(spec['params'],evasion=variant))
            jobs.append(dict(r['job'],bot=bot,root=str(dest/'films'),tag=f'v00_{i:04}'))
        rows=lab.series(jobs,2,False)
        totals=Counter()
        changed=[]
        for a,b in zip(rows,baseline):
            tag=a['job']['tag']
            assert tag[4:]==b['job']['tag'][4:]
            moves,t=a['maneuvers']
            if t is None:assert not moves and a['checksum']==b['checksum']
            else:
                tick=round(t*20)
                assert turning.prefix_hash(dest/'films'/a['replay'],tick)==turning.prefix_hash(source/b['replay'],tick)
                changed.append([tag,t,moves,b['result'],a['result']])
            delta=['loss','draw','win'].index(a['result'])-['loss','draw','win'].index(b['result'])
            totals.update({'matched':1,'moves':moves,'activated':int(bool(moves)),'base_'+b['result']:1,
                     a['result']:1,'better':int(delta>0),'worse':int(delta<0)})
        dump(dest,'comparison.json',dict(counts=totals,changes=changed))
        print(section,totals,flush=True)
if __name__=='__main__':
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    if sys.argv[1:]==['run']:run()
    else:prepare()
