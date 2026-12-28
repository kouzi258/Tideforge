"""Replay the observed failed commands against the same opponents and PPO draws.

This is a diagnostic set selected for failures, not an estimate of win rate.
"""
import os,sys,json,hashlib
from collections import Counter
from pathlib import Path
import lab,develop8,turning
from elites import dump

RUN=lab.HERE/'runs'
BASES=(63,575,1599)
SCORE={'loss':-1,'draw':0,'win':1}
def read(p):return json.loads(p.read_bytes())

def corpus():
    previous=sorted((RUN/'shorekit/films').glob('k063_*.json'))
    assert len(previous)==17
    for p in previous:
        r=read(p)
        yield 'shorekit/'+p.stem,r
    # Promotion rounds can expose bad footprints even when the associated
    # policy's training games did not. Reproduce those incidents as well.
    for phase in ('trialfront','trialleague'):
        files=sorted((RUN/phase/'films').glob('v*.json'))
        assert len(files)==384
        for p in files:
            r=read(p)
            if max(r['bad'].get(key,0)for key in ('place rejected','use rejected'))>=4:
                yield phase+'/'+p.stem,r
    for phase,total in [('fronts',1536),('matchplay',768)]:
        episodes=sorted((RUN/phase/'episodes').glob('*/*.json'))
        assert len(episodes)==total
        for p in episodes:
            r=read(p)
            if max(r['bad'].get(key,0)for key in ('place rejected','use rejected'))<4:continue
            yield phase+'/'+p.parent.name+'/'+p.stem,r

def measure(root,r):
    j=r['job']
    if j.get('turnover'):turning.verify_prefix(root,r)
    first=j.get('turnover') or 0
    counts=Counter()
    with (root/'films'/r['replay']).open(encoding='utf8')as fp:
        next(fp)
        prefix='enemy_'if j['side']else ''
        for line in fp:
            f=json.loads(line)
            if 'tick'not in f:break
            if f['tick']<20*first:continue
            for a,v in zip(f[prefix+'actions'],f[prefix+'results'],strict=True):
                if not v['ok']:counts['failed_'+a['cmd']]+=1
                if v['ok']and a['cmd']=='place'and a['kind']in ('Barracks','Factory','Airfield'):
                    counts['built']+=1
    return dict(outcome=r['result'],place=counts['failed_place'],use=counts['failed_use'],
         ready=bool(counts['built']),cancels=r['commands'].get('cancel',0),
         link=any(e[1]=='link-start'for e in r['strategy']),
         attempts=sum(v for k,v in counts.items()if k.startswith('failed')))

def scan(name='landfall'):
    if os.environ.get('TF_QUIET')!='1':raise ValueError('Use quiet8.py')
    if (RUN/'final8/lock.json').exists():raise ValueError('Frozen')
    d=develop8.freeze(name)
    code=os.environ['TF_TRAIN_FREEZE']
    old=RUN/'trialleague/code'
    ordered=list(corpus())
    lock=dict(sources=[key for key,q in ordered],
        baseline={p.name:develop8.digest(p) for p in sorted(old.glob('*.py'))},
        inputs={n:develop8.digest(lab.HERE/(n+'.py'))for n in ('lab','rollout','landfall8','turning')})
    assert lock['baseline']
    if (d/'course.json').exists():assert read(d/'course.json')==lock
    else:dump(d,'course.json',lock)
    all_rows=[]
    for branch,guard in enumerate(BASES):
        jobs=[]
        for i,(key,orig) in enumerate(ordered):
            j=orig['job']
            assert j['bot']['params']['safety']==63
            bot=dict(module='Helm',params=dict(j['bot']['params'],safety=guard))
            jobs.append(dict(j,tag=f'v{branch:02}_{i:04}',root=str(d/'films'),bot=bot,
                             archive=True,record=True,metrics=True))
        os.environ['TF_TRAIN_FREEZE']=code if branch else str(old)
        rows=lab.series(jobs,2,False)
        if branch==0:
            for i,(r,(key,orig)) in enumerate(zip(rows,ordered,strict=True)):
                assert r['checksum']==orig['checksum'],key
        record=[measure(d,r)for r in rows]
        all_rows.append(record)
        print(branch,len(record),Counter(q['outcome']for q in record),
              {k:sum(v[k] for v in record)for k in ('place','use','attempts','ready','link')},flush=True)
    report=[]
    for records in all_rows:
        tally=Counter(r['outcome']for r in records)
        gain=[SCORE[q['outcome']]-SCORE[b['outcome']] for q,b in zip(records,all_rows[0],strict=True)]
        report.append(dict(n=len(records),win=tally['win'],loss=tally['loss'],draw=tally['draw'],
            gain=sum(gain),better=sum(g>0 for g in gain),worse=sum(g<0 for g in gain),
            **{k:sum(v[k] for v in records)for k in ('place','use','attempts','ready','link')}))
    dump(d,'rows.json',all_rows)
    dump(d,'results.json',report)
    print('verified',report,flush=True)

if __name__=='__main__':scan(*sys.argv[1:])
