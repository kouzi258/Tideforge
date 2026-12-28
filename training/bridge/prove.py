"""Certify the opt-in trainer in separate processes with no influence on screening."""
from pathlib import Path
from collections import Counter
from statistics import median
from concurrent.futures import ProcessPoolExecutor
from time import perf_counter,process_time
from tempfile import TemporaryDirectory
import os,sys,json,ctypes as c
from ctypes import wintypes as w
from build import HOME,digest,fingerprint
sys.path.insert(1,str(HOME/'training'))
import lab, warm10, fast10, confirm8
from inprocess import native,LocalEnv,MANIFEST,BINDIR
from tideforge import Env,encode
from chronotest10 import ROOT,read
def child_time(p):
    k=c.WinDLL('kernel32',use_last_error=True)
    times=[c.c_ulonglong()for _ in range(4)]
    if not k.GetProcessTimes(w.HANDLE(int(p._handle)),*[c.byref(x)for x in times]):raise c.WinError(c.get_last_error())
    return (times[2].value+times[3].value)/1e7

class Tracked(Env):
    cpu=0
    def close(self):
        super().close()
        Tracked.cpu=child_time(self.process)
class Audit(Env):
    counts=Counter()
    lengths=0
    def __init__(self,**kw):
        self.other=LocalEnv(**kw)
        super().__init__(**kw)
    def _exchange(self,request):
        baseline=super()._exchange(request)
        result=self.other._exchange(request)
        def without_filename(a):
            return {t:without_filename(v)if t=='other' and type(v)is dict else v
                   for t,v in a.items()if t!='replay'}
        left=encode(without_filename(baseline))
        right=encode(without_filename(result))
        if left!=right:
            same=next((j for j,(x,y) in enumerate(zip(left,right))if x!=y),min(len(left),len(right)))
            raise AssertionError((request['op'],self.tick,same,left[max(0,same-35):same+50],right[max(0,same-35):same+50]))
        Audit.counts[request['op']]+=1
        Audit.lengths+=len(left)
        return result
    def close(self):
        self.other.close()
        super().close()
def run(spec):
    root,name,i,j=spec
    base=ROOT/root
    tag=f'v{i:02}_{j:04}'
    record=read(base/'films'/(tag+'.json'))
    job=record['job']
    fixed=base/'films'/record['replay']
    assert job['record']and job['ticks']==2
    expected=digest(fixed)
    assert expected==read(base/'verified.json')[tag]['sha256']
    native()
    assert fast10.use()
    def play(mode):
        Audit.counts=Counter()
        Audit.lengths=0
        Tracked.cpu=0
        with TemporaryDirectory(dir=BINDIR,prefix='compare-')as tmp:
            try:
                lab.tf.Env=mode
                start=perf_counter()
                cpu=process_time()
                got=warm10.game(dict(job,root=tmp))
                cpu=process_time()-cpu+Tracked.cpu
                duration=perf_counter()-start
            finally:lab.tf.Env=Env
            for key in ('result','seconds','checksum','commands','bad','training','commissioned'):
                assert got[key]==record[key],(spec,key)
            assert len(list(Path(tmp).glob('*.tfr')))==(2 if mode==Audit else 1)
            for film in Path(tmp).glob('*.tfr'):
                assert digest(film)==expected,(spec,film)
            return {'wall':duration,'cpu':cpu,'bytes':Audit.lengths,'count':dict(Audit.counts)}
    stats={}
    if name=='lockstep':
        stats['audit']=play(Audit)
    else:
        modes=[('release',Tracked),('local',LocalEnv)]
        if name=='local-first':modes.reverse()
        for key,m in modes:stats[key]=play(m)
    return dict(which=list(spec),hash=expected,decision_steps=record['decisions'],ticks=round(record['seconds']*20),
        map=job['map'],cash=job['cash'],side=job['side'],rival=job['other'],**stats)
def paired_ops():
    # Exercise non-combat queries, both sides, bad commands, errors and closed sessions.
    with TemporaryDirectory(dir=BINDIR,prefix='小型试验-')as tmp:
        Audit.counts=Counter()
        for world,player,foe in [('bay','seawall','gale'),('strait','gale','seawall')]:
            with Audit(exe=lab.EXE,replay_dir=tmp,ticks=2)as session:
                for k in range(3):
                    first=session.reset(faction=player,enemy_faction=foe,map=world,
                        opponent='external',blitz=k==1,starting_cash=None if k==1 else (4000,4000,50000)[k])
                    assert first['tick']==0 and session.match=='g'+str(k+1)
                    a=session.observe(0)
                    b=session.observe(1)
                    assert a['side']==0 and b['side']==1
                    assert a['home']==b['enemy_home'] and b['home']==a['enemy_home'] and a['home']!=b['home']
                    assert a['faction']==player and b['faction']==foe and a['tick']==b['tick']==0
                    for side in (0,1):
                        obs=session.observe(side)
                        session.units(side=side)
                        session.units(side=side,team='enemy',limit=3,offset=0)
                        session.terrain(radius=3,side=side,center=obs['home'])
                        session.inspect(obs['own'][0]['id'],side=side)
                        session.sites('Barracks',near=obs['home'],side=side,limit=7)
                    session.step([],enemy_actions=[])
                    out=session._exchange(dict(op='step',args=dict(match=session.match,tick=0,ticks=2,actions=[],enemy_actions=[])))
                    assert out['ok']==False and out['error']=='stale_tick'
                    assert session._exchange(dict(op='close',args=dict(match=session.match)))['ok']
            assert len(list(Path(tmp).glob('*.tfr')))==0
        for arg in [None,1,object()]:
            try:native().request(arg,b'{}')
            except (TypeError,ValueError):pass
            else:raise AssertionError('accepted a non-session')
        print('Aligned SDK calls',Audit.counts,flush=True)
        return dict(Audit.counts)
def bench():
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    assert fingerprint()==read(MANIFEST)
    calls=paired_ops()
    chosen=[('chronicle10/behind',3,7),('chronicle10/lead',2,5)]
    chosen.extend(('recheck10',i%3,j)for i,j in enumerate([0,63,69,141,230,283,343,409,447,503]))
    tasks=[(root,'lockstep',arm,case)for root,arm,case in chosen]
    tasks+=[('recheck10','release-first'if i%2==0 else 'local-first',i%3,j)for i,j in enumerate(
        [2,43,86,103,137,176,205,241,263,317,333,378,401,437,460,510])]
    n=min(int(os.getenv('TF_WORKERS','2')),6)
    data=[]
    with ProcessPoolExecutor(max_workers=n)as p:
        for k,r in enumerate(p.map(run,tasks),1):
            data.append(r)
            if k%4==0:print('Local equivalence',k,'/',len(tasks),flush=True)
    pairs=[q for q in data if 'local'in q]
    checks=[q for q in data if 'audit'in q]
    ratio={}
    for box in ('wall','cpu'):
        before,after=[sum(r[key][box]for r in pairs)for key in ('release','local')]
        ratio[box]=dict(release=before,local=after,overall=before/after,
                  median=median(r['release'][box]/r['local'][box]for r in pairs),
                  faster=sum(r['release'][box]>r['local'][box]for r in pairs))
    totals=Counter()
    for r in checks:totals.update(r['audit']['count'])
    assert {'step','new','observe','sites'}<=set(totals)and all(v>0 for v in totals.values())
    report=dict(jobs=data,threads=n,python=sys.version.split()[0],manifest=digest(MANIFEST),probe=digest(__file__),
             calls=calls,checked=dict(totals),bytes=sum(r['audit']['bytes']for r in checks),ticks=sum(r['ticks']for r in data),
             pairs=len(pairs),observed_steps=sum(totals.values()),bench=ratio)
    assert {r['side']for r in checks}=={0,1} and {r['map']for r in checks}=={'bay','strait'}
    path=BINDIR/'certified.json'
    confirm8.write(path,report)
    print('Full matches',len(data),'signed frames',report['ticks'],'exact requests',sum(totals.values()),flush=True)
    print('Speed ratios',ratio,flush=True)
if __name__=='__main__':bench()
