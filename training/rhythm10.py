"""Are held-back second waves different on the map, rather than just in name?"""
from pathlib import Path
from collections import Counter
import os,random,statistics,tempfile
from concurrent.futures import ProcessPoolExecutor
import lab,circuit10 as c,credit10
from chronotest10 import ROOT,read,lock,digest
P=ROOT/'rhythm10'
SEED=51956411
PLANS=('screen','wing','armor','coast')
def control(spec):
    i,window=spec
    root=ROOT/'chronicle10/films'
    old=read(root/f'v07_{i:04}.json')
    with tempfile.TemporaryDirectory(prefix='control10-')as tmp:
        job=dict(old['job'],bot=c.controller('credit10',quote='normal',window=window),root=tmp)
        r=lab.game(job)
        assert r['checksum']==old['checksum'] and digest(Path(tmp)/r['replay'])==digest(root/old['replay'])
        return len(r['maneuvers'])
def test():
    assert os.getenv('TF_QUIET')=='1' and __debug__
    n=int(os.getenv('TF_WORKERS',2))
    with ProcessPoolExecutor(max_workers=n)as pool:
        verified=list(pool.map(control,[(i,(28,62)[j%2]) for j,i in enumerate((2,16,24,48,53,57,77,81))]))
    print('Exact purchase controls',len(verified),'triggers',sum(verified),flush=True)
    config=c.identity({'control':c.controller()},('rhythm10','credit10','reserve10'),SEED)
    lock(P/'setup.json',config)
    rng=random.Random(SEED)
    jobs=[]
    for j in range(32):
        label=PLANS[j//8]
        foe=c.generate(rng,'reserve-'+label)
        i=j%8
        for mode in range(2):
            subject=dict(module=foe['module'],params=dict(foe['params'],delay=bool(mode)))
            jobs.append(dict(bot=subject,root=str(P/'films'),tag=f'r{j:02}_{mode}',ticks=2,limit=900,archive=True,
                record=False,metrics=True,map=('bay','strait')[i%2],f=('seawall','gale')[i//2%2],side=i//4,
                cash=(4000,4204,8215,19332,4000,15816,50000,33309)[(i+j//8)%8],rival=c.controller(),
                label=label,other='shipped'))
    lock(P/'schedule.json',jobs)
    records=lab.series(jobs,n,False)
    data=[]
    for a,b in zip(records[: :2],records[1::2]):
        assert a['job']['tag'][:-1]==b['job']['tag'][:-1]
        def moment(row,signal):
            return next((q[0]for q in row['maneuvers']if q[1]==signal),None)
        x,y=moment(a,'crossing'),moment(b,'crossing')
        end=min(180,a['seconds'],b['seconds'])
        cut=lambda v:min(end, v if v is not None else end)
        data.append(dict(plan=a['job']['label'],control=x,held=y,detected=moment(b,'muster'),release=moment(b,'release'),
             previous=cut(x),later=cut(y),window=end,old_result=a['result'],result=b['result'],
             same=a['checksum']==b['checksum'],bad0=sum(a['bad'].values()),bad1=sum(b['bad'].values())))
    summary=dict(n=len(data),verified=sum(verified),held=sum(r['detected']is not None for r in data),
          shipped=Counter(r['old_result']for r in data),delayed=Counter(r['result']for r in data),
          changed=sum(not r['same']for r in data),later=sum(r['later']>r['previous']for r in data),
          earlier=sum(r['later']<r['previous']for r in data),
          rejected=[sum(r[k]for r in data)for k in ('bad0','bad1')],
          both_observed=sum(max(r['previous'],r['later'])<r['window']for r in data),
          restricted_means=[statistics.mean(r[k]for r in data)for k in ('previous','later')])
    print('Physical group crossing',summary,flush=True)
    lock(P/'verification.json',dict(summary=summary,records=data))
if __name__=='__main__':test()
