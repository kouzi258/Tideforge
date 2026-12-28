"""Same first-seat pressure against the five actual menu opponents.
This diagnostic runs after approval. Nothing from it is fed to a policy.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from collections import Counter
import os,sys,csv,io,json,hashlib
import lab,confirm8,holdout8

ROOT=lab.HERE/'runs'
WEB=lab.ARENA/'helm'
SEATS=('practice','standard','hard','impossible','Helm')
NAMES=('简单','中等','困难','不可能','终极 Bot · 领航')
PRESSURE=('rush','Nomad','Breaker','harbor','student','Roller','Drifter','Phoenix')
def load(p):return json.loads(p.read_bytes())

def deck():
    out=[]
    for i,p in enumerate(PRESSURE+('Breaker','Phoenix')):
        for j in range(4):
            # Each script sees each combination of faction and map once.
            # Rotate the amount so that budget isn't determined by the map.
            f='gale' if j//2 else 'seawall'
            cfg=dict(map='bay' if j%2==0 else 'strait',f=f,ef=lab.opposite(f),bot=p,
                     label=p,side=0,record=True,blitz=i>=8,ticks=2,limit=420 if i>=8 else 900)
            if i<8:cfg['cash']=(4000,6600,16100,50000)[(i+j)%4]
            out.append(cfg)
    assert len(out)==40
    return out

def job(root,a,i,k):
    tier=SEATS[k]
    return dict(a,tag=f'case{i+1:02}-{tier}',root=str(root),rival=tier,other=tier)

def write(folder,records):
    target=folder/'table.json'
    confirm8.write(target,records)
    g=io.StringIO(newline='')
    f=csv.DictWriter(g,list(records[0]))
    f.writeheader()
    f.writerows(records)
    data=g.getvalue().encode('utf-8-sig')
    (WEB/'levels.csv').write_bytes(data)
    bymode={}
    for mode in ('standard','blitz'):
        scores=[]
        for i,tier in enumerate(SEATS):
            group=[q for q in records if q['mode']==mode and q['rival']==tier]
            assert len(group)==(8 if mode=='blitz' else 32)
            z=Counter(q['status'] for q in group)
            scores.append(dict(rival=tier,win=z['win'],loss=z['loss'],draw=z['draw']))
            print(mode,NAMES[i],z,flush=True)
        bymode[mode]=scores
    report=dict(levels=SEATS,names=NAMES,cases=records,scores=bymode,
                ticks=sum(q['ticks']for q in records),engine=confirm8.digest(Path(lab.EXE)))
    confirm8.write(folder/'scores.json',bymode)
    (WEB/'levels.js').write_text('window.LEVELS='+json.dumps(report,ensure_ascii=False,separators=(',',':'))+';\n','utf8')
    print('Verified',len(records),'games',report['ticks'],'ticks',flush=True)

def play():
    if os.getenv('TF_QUIET')!='1' or os.getenv('TF_TRAIN_FREEZE'):raise RuntimeError('Use quiet8.py')
    sealed=load(ROOT/'final8/lock.json')
    assert sealed==holdout8.fingerprint(sealed['seed'],sealed['methods'])
    folder=ROOT/'levels8'
    movies=folder/'films'
    plan=deck()
    holdout8.lock(folder/'manifest.json',dict(tiers=SEATS,tests=plan,code=sealed['code'],engine=sealed['engine'],
        student=confirm8.digest(lab.ARENA/'training/student.json'),runner=confirm8.digest(Path(__file__))))
    idx={(i,k):job(movies,a,i,k)for i,a in enumerate(plan)for k in range(len(SEATS))}
    assert all(s in lab.TIERS for s in SEATS[:-1]) and SEATS[-1] not in lab.TIERS
    lab.series(list(idx.values()),2)
    cache=folder/'checks.json'
    old=load(cache)if cache.exists() else {}
    checks={}
    def verify(j):
        name=j['tag']
        return name,confirm8.check(movies/(name+'.json'),sealed['engine'],old.get(name))
    with ThreadPoolExecutor(max_workers=2)as p:
        for tag,q in p.map(verify,idx.values()):
            checks[tag]=q
            if len(checks)%10==0:confirm8.write(cache,{**old,**checks})
    confirm8.write(cache,checks)
    records=[]
    for (i,k),j in idx.items():
        tag=j['tag']
        r=load(movies/(tag+'.json'))
        assert r['job']==j and r['job']['side']==0
        status={'win':'loss','loss':'win','draw':'draw'}[r['result']]
        records.append(dict(case=i+1,rival=j['rival'],rival_seat=1,mode='blitz'if j['blitz']else'standard',
             pressure=j['bot'],map=j['map'],faction=j['ef'],pressure_faction=j['f'],cash=j.get('cash',''),
             status=status,seconds=r['seconds'],ticks=checks[tag]['ticks'],checksum=r['checksum'],
             replay='levels/'+tag+'.tfr',original=r['replay'],sha256=checks[tag]['sha256']))
    assert sealed==holdout8.fingerprint(sealed['seed'],sealed['methods'])
    write(folder,records)
if __name__=='__main__':play()
