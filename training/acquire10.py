"""Paired intervention at one actual funding decision, with standard prices,
placement checks, emergency overrides and the same fog-of-war as a player.
"""
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor,as_completed
from collections import Counter
import json,random,sys,time,os
import lab,circuit10 as c,credit10,turning,branches10 as macro,proof10,confirm8,rhythm10
from chronotest10 import ROOT,read,lock,digest
P=ROOT/'acquire10'
SEED=669185194
FOES=c.ROOTSET+tuple(('reserve','reserve-'+p)for p in rhythm10.PLANS)
ARMS=credit10.ARMS
SOURCE=('acquire10','credit10','reserve10','rhythm10')
def samples():
    seen=c.used((c.GATE,c.SHIELD))
    for q in read(macro.P/'cases.json'):seen.add(c.repeat.key(q))
    rows=c.sample(SEED,FOES,16,seen)
    rng=random.Random(SEED+84)
    for j in range(0,len(rows),16):
        dates=[28,62]*8
        rng.shuffle(dates)
        for q,start in zip(rows[j:j+16],dates):q.update(open_quote=start)
    assert len(rows)==384
    return rows
def setup():
    return dict(snapshot=c.identity({'control':c.controller()},SOURCE,SEED),
                held=digest(rhythm10.P/'verification.json'),prior=digest(macro.P/'cases.json'),arms=ARMS,ticks=2,limit=900)
def make(k,j,row):
    name=ARMS[k]
    return dict(tag=f'v{k:02}_{j:04}',bot=c.controller('credit10',quote=name,window=row['open_quote']),
        root=str(P/'films'),archive=True,record=True,metrics=True,ticks=2,limit=900,label=name,**row)
def action(match):
    chosen=[r for r in match['maneuvers'] if r[1]=='finance']
    assert len(chosen)<=1
    if chosen:
        t,_,which,obs=chosen[0]
        start=match['job']['open_quote']
        assert start<=t<(62 if start==28 else 145) and which==match['job']['label'] and len(obs)==len(credit10.FEATURES)
        return [t,which,obs]
def run(rows):
    lock(P/'frozen.json',setup())
    lock(P/'cases.json',rows)
    start=time.monotonic()
    n=int(os.getenv('TF_WORKERS',2))
    for modes in [[0],list(range(1,len(ARMS)))]:
        jobs=[]
        for j,row in enumerate(rows):
            if modes[0] and not action(read(P/'films'/f'v00_{j:04}.json')):continue
            for k in modes:jobs.append(make(k,j,row))
        jobs.sort(key=lambda v:(v['group'] in ('own','helm','reserve','navy'),v['cash']),reverse=True)
        print('Funding windows',len(jobs),flush=True)
        with ProcessPoolExecutor(max_workers=n)as pool:
            pending=[pool.submit(lab.game,job)for job in jobs]
            for i,f in enumerate(as_completed(pending),1):
                result=f.result()
                choice=action(result)
                if modes[0]:assert choice
                if i%100==0 or i==len(jobs):
                    print('finished',i,len(jobs),'wall',round(time.monotonic()-start),flush=True)
        lock(P/'frozen.json',setup())
def collect():
    lock(P/'frozen.json',setup())
    rows=read(P/'cases.json')
    out=[]
    missed=[]
    scores={arm:Counter()for arm in ARMS}
    for j,q in enumerate(rows):
        def load(k):
            a=read(P/'films'/f'v{k:02}_{j:04}.json')
            assert a['job']==make(k,j,q)
            return a
        base=load(0)
        trigger=action(base)
        if trigger is None:
            missed.append([j,base['checksum'],base['seconds'],base['result']])
            continue
        t,_,x=trigger
        outcomes=[]
        for k,arm in enumerate(ARMS):
            other=load(k)if k else base
            timepoint,chosen,v=action(other)
            assert timepoint==t and chosen==arm and x==v
            path=P/'films'/other['replay']
            with path.open('rb')as stream:initial=json.loads(stream.readline())['initial']
            digest0=turning.prefix_hash(path,round(t*20))
            if not k:earlier=[initial,digest0]
            assert earlier==[initial,digest0]
            end=min(t+34,base['seconds'],other['seconds'])
            def paid(r):return Counter(tuple(u)for u in r['training'] if t<=u[0]<end)
            a,b=proof10.POINTS[base['result']],proof10.POINTS[other['result']]
            changed=other['checksum']!=base['checksum']
            actual=paid(base)!=paid(other)
            scores[arm][other['result']]+=1
            scores[arm]['better'if b>a else 'worse' if b<a else 'same']+=1
            scores[arm]['changed']+=int(changed)
            scores[arm]['orders']+=int(actual)
            outcomes.append(dict(arm=arm,points=b,result=other['result'],t=other['seconds'],sha=digest(path),
                       checksum=other['checksum'],different=changed,orders=actual))
        out.append(dict(case=j,t=t,x=x,common=earlier,replies=outcomes))
    data=dict(arms=ARMS,features=credit10.FEATURES,n=len(out),trials=len(out)*len(ARMS)+len(missed),
           scores=scores,before=missed,rows=out)
    lock(P/'samples.json',data)
    print('Funding positions',len(out),'missed',len(missed),'games',data['trials'],flush=True)
    for a,r in scores.items():print(a,dict(r),flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__
    if '--report'not in sys.argv:run(samples())
    collect()
