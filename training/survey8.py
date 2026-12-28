"""What does an extra scout buy after a quiet stretch?

Every candidate has the same sight and the same economy. Trigger data is
recorded by a seat-local wrapper and never provided to the PPO policy.
Do not count a terminal frame or elapsed time as a new sighting.
"""
import sys,os,json,random
from pathlib import Path
from statistics import mean,median
from collections import Counter
import lab,Helm,panel8,turning,recon,develop8
from elites import dump
RUN=lab.HERE/'runs'
ARMS=(0,1,2)
VALUE=dict(win=1,loss=-1,draw=0)

class Bot(Helm.Bot):
    def __init__(self,**kw):
        super().__init__(**kw)
        self.reason=dict(first=None,unseen=0.,examined=0.,fixed=None,reports=[],attempts=0)
        self.survey_t=0.
    def read_front(self):
        super().read_front()
        d=self.reason
        now=self.now
        if d['first'] is None and recon.blind(self):
            d['first']=[now,round(self.estimate['bank']),round(self.estimate['stale']),self.n('Scout'),self.cash]
        if d['first'] is not None and d['fixed'] is None and self.estimate['stale']<.01:
            d['fixed']=now
        if now>=55:
            dt=max(0.,now-max(55.,self.survey_t))
            d['examined']+=dt
            if self.estimate['stale']>=45:d['unseen']+=dt
        self.survey_t=now
    def intel_log(self,event,*args):
        if event in ('inspect','inspect-end'):
            self.reason['reports'].append([self.now,event,*args])
            if event=='inspect':self.reason['attempts']+=1
        super().intel_log(event,*args)

def design(size,seed):
    r=random.Random(seed+41015)
    for i,g in enumerate(panel8.devset(size,seed)):
        if i%3==0:g['cash']=4000 if i%2==0 else r.randint(4001,6510)
        yield g

def describe(row,base):
    d=row['maneuvers']
    diff=VALUE[row['result']]-VALUE[base['result']]
    try_at=d['first'][0]if d['first'] else None
    fix=d['fixed']
    elapsed=None if fix is None else round(fix-try_at,2)
    window=try_at is not None and row['seconds']>=try_at+60
    return dict(game=row['job']['tag'],result=row['result'],net=VALUE[row['result']],
        better=int(diff>0),worse=int(diff<0),changed=int(row['checksum']!=base['checksum']),
        triggered=int(try_at is not None),at=try_at,elapsed=elapsed,
        sent=int(d['attempts']>0),tries=d['attempts'],seen=int(fix is not None),
        fixed60=int(elapsed is not None and elapsed<=60),available=int(window),
        end_early=int(try_at is not None and not window and (elapsed is None or elapsed>60)),
        interval=round(d['unseen']/max(.001,d['examined']),4),
        unseen=round(d['unseen'],2),checks=row['intel']['valuable_intel'],
        bad=sum(row['bad'].values()),seconds=row['seconds'],map=row['job']['map'])

def summarize(samples):
    r=Counter(x['result'] for x in samples)
    r['games']=len(samples)
    for k in ('net','better','worse','changed','triggered','sent','tries','seen','fixed60','available','end_early','bad'):
        r[k]=sum(x[k]for x in samples)
    active=[x for x in samples if x['at'] is not None]
    if active:
        r['dark_pct']=round(100*mean(x['interval'] for x in active),2)
        r['dark_seconds']=round(mean(x['unseen']for x in active),2)
        r['avg_reports']=round(mean(x['checks']for x in active),2)
    return dict(r)
def read(p):return json.loads(p.read_bytes())
def run(name,actor='exp8/hp.json:evade3',size=144,ticks=10,seed=5131644):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    target=develop8.freeze(name)
    roster=list(design(int(size),int(seed)))
    root=target/'films'
    inputs={k:develop8.digest(lab.HERE/(k+'.py')) for k in ['lab','turning','panel8','survey8','challenger','brigade','march8','maneuver','elites']}
    model=actor.split(':')[0]
    if model not in ('shipped','off'):inputs['model']=develop8.digest(RUN/model)
    lock=dict(inputs=inputs,panel=roster,actor=actor,ticks=int(ticks),limit=716,modes=list(ARMS))
    if (target/'panel.json').exists():assert read(target/'panel.json')==lock
    else:dump(target,'panel.json',lock)
    samples={mode:[] for mode in ARMS}
    def job(i,mode):
        opts=panel8.variants(actor)['params']
        return dict(root=str(root),tag=f'w{mode:02}_{i:04}',bot=dict(module='survey8',params=dict(opts,rescout=mode)),
                   label='Survey',ticks=int(ticks),limit=lock['limit'],record=True,metrics=True,archive=True,**roster[i])
    for offset in range(0,len(roster),36):
        indices=list(range(offset,min(len(roster),offset+36)))
        base=lab.series([job(i,0)for i in indices],2,False)
        others=[job(i,m) for i,q in zip(indices,base)if q['maneuvers']['first']for m in ARMS[1:]]
        matches={q['job']['tag']:q for q in lab.series(others,2,False)} if others else {}
        for i,first in zip(indices,base):
            d=first['maneuvers']
            for k in ARMS:
                row=matches[f'w{k:02}_{i:04}'] if k and d['first'] else first
                assert d['first']==row['maneuvers']['first']
                if k and d['first']:
                    u=row['maneuvers']
                    if not u['attempts']:assert first['checksum']==row['checksum']
                    else:
                        t=u['reports'][0][0]
                        assert len({turning.prefix_hash(root/r['replay'],round(t*20))for r in (first,row)})==1
                samples[k].append(describe(row,first))
        sums={m:summarize(data) for m,data in samples.items()}
        dump(target,'details.json',samples)
        dump(target,'summary.json',sums)
        print(offset+len(indices),sums,flush=True)
if __name__=='__main__':run(*sys.argv[1:])
