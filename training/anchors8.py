"""Repeat the historical development cases with their exact players.
The current planner corrects a scouting-risk variable, so its ordinary
strategy is a separate baseline for the six controlled alternatives.
"""
from pathlib import Path
import os,sys,json,subprocess,hashlib
import lab,turning,develop8
from elites import dump
ROOT=lab.HERE/'runs'
DIR=ROOT/'anchors8'

def read(p):return json.loads(p.read_bytes())

def old(i):return read(ROOT/'sortie/films'/f'v02_{i:04}.json')
def historical(i):return read(DIR/'films'/f'v02_{i:04}.json')

def run():
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    DIR.mkdir(exist_ok=True)
    code=ROOT/'exp8/code'
    lock=read(ROOT/'exp8/methods-lock.json')
    digest=develop8.digest
    if not os.getenv('TF_TRAIN_FREEZE'):
        assert {p.name:digest(p)for p in code.glob('*.py')}==lock['bots']
        assert digest(Path(lab.EXE))==lock['engine']
        for section,suffix in [('data','json'),('sdk','py')]:
            assert {p.name:digest(p)for p in (lab.ARENA/section).glob('*.'+suffix)}==lock[section]
        os.environ['TF_TRAIN_FREEZE']=str(code)
        subprocess.run([sys.executable,'-B','-u',str(Path(__file__))],check=True)
        return
    import Helm
    assert Path(Helm.__file__).parent.resolve()==code.resolve()
    source=[old(i)for i in range(24)]
    jobs=[dict(x['job'],root=str(DIR/'films'))for x in source]
    config=dict(snapshot=digest(ROOT/'exp8/methods-lock.json'),lab=digest(lab.HERE/'lab.py'),
          actor=digest(ROOT/'exp8/hpq.json'),code=digest(Path(__file__)),jobs=jobs)
    if (DIR/'study.json').exists():assert read(DIR/'study.json')==config
    else:dump(DIR,'study.json',config)
    trial=lab.series(jobs,2,False)
    checks={}
    for i,(orig,new) in enumerate(zip(source,trial)):
        assert new['job']==jobs[i]
        for k in ('checksum','result','seconds','training','navigation','bad'):
            assert orig[k]==new[k],(i,k)
        a=ROOT/'sortie/films'/orig['replay']
        b=DIR/'films'/new['replay']
        ticks=round(new['seconds']*20)
        assert turning.prefix_hash(a,ticks)==turning.prefix_hash(b,ticks)
        checks[i]=dict(checksum=new['checksum'],ticks=ticks)
    dump(DIR,'verified.json',checks)
    print('Exact historical controls',len(checks),sum(q['ticks'] for q in checks.values()),flush=True)

def audit(folder,i,current):
    ref=historical(i)
    oldrow=old(i)
    assert ref['checksum']==oldrow['checksum']==read(DIR/'verified.json')[str(i)]['checksum']
    def fields(r):return {k:v for k,v in r['job'].items()if k not in ('tag','root','bot','label')}
    assert fields(current)==fields(ref)
    if ref['checksum']==current['checksum']:return dict(same=True,ticks=round(ref['seconds']*20))
    a=DIR/'films'/ref['replay']
    b=folder/current['replay']
    with a.open(encoding='utf8')as f,b.open(encoding='utf8')as g:
        assert json.loads(next(f))['initial']==json.loads(next(g))['initial']
        side='enemy_actions' if ref['job']['side']else 'actions'
        for x,y in zip(map(json.loads,f),map(json.loads,g)):
            assert x.get('tick')==y.get('tick')
            if x.get(side)!=y.get(side):
                t=x['tick']
                assert turning.prefix_hash(a,t)==turning.prefix_hash(b,t)
                return dict(same=False,ticks=t,before=[m for m in x[side] if m not in y[side]],
                             after=[m for m in y[side] if m not in x[side]])
            assert x.get('states')==y.get('states')
    raise AssertionError('State changed before the first different order')

if __name__=='__main__':run()
