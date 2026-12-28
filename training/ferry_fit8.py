"""Conditional action values from paired expeditions.

Sign of the target is the gain over the non-shipping branch of the very same
decision. Group folds never split siblings. The simulator outcome takes precedence
over economy. This is a fitted one-step policy improvement on top of PPO.
"""
import os
os.environ['OPENBLAS_NUM_THREADS']='1'
from pathlib import Path
from collections import Counter
import json,math,sys,random
import lab
import numpy as np
from elites import dump
from sea_value import ACTIONS,FEATURES,evaluate,decision

def reward(r):
    outcome={'win':1.,'draw':0.,'loss':-1.}[r['result']]
    t=r['seconds']/r['job']['limit']
    econ,enemy=r['earned']
    kills,lost=r['kills']
    lead=(econ-enemy)/(econ+enemy+2500.)
    trade=(kills-lost)/(kills+lost+8)
    advantage=0.
    if r['curve']:
        a,b=r['curve'][-1][1:]
        advantage=.26*(a[4]-b[4])/(a[4]+b[4]+4500)+.09*(a[1]-b[1])/(a[1]+b[1]+2800)
    return outcome*(1.-.12*t)+(.08 if outcome else .90)*(advantage+.26*lead+.18*trade)

def load(root):
    groups=json.loads((root/'pairs.json').read_text('utf8'))
    cache=root/'rows'
    cache.mkdir(exist_ok=True)
    for tags in groups:
        dst=cache/(tags[0]+'.json')
        if dst.exists():
            yield json.loads(dst.read_text('utf8'))
            continue
        rows=[json.loads((root/'films'/(t+'.json')).read_text('utf8'))for t in tags]
        q=rows[0]
        for i,row in enumerate(rows):
            assert row['maneuvers']==q['maneuvers']
            assert row['job']['bot']['params']['branch']==ACTIONS[i]
        j=q['job']
        t,proposal,x=q['maneuvers'][0]
        assert len(x)==len(FEATURES)
        arms=[dict(u=reward(r),v={'win':1,'loss':-1,'draw':0}[r['result']],
                   landed=any(a[1]=='landed'for a in r['transport']),
                   launch=any(a[1]=='sail'for a in r['transport']))for r in rows]
        out=dict(source=root.name,tag=tags[0],foe=j['other'],f=j['f'],large=j['map']=='strait',
                 cash=j['cash'],t=t,proposal=proposal,x=x,arms=arms)
        dump(cache,dst.name,out)
        yield out

def fit(rows,penalty,cols):
    line=[]
    for i in range(1,5):
        use=[q for q in rows if len(q['arms'])>i]
        x=np.array([q['x'] for q in use])
        y=np.array([q['arms'][i]['u']-q['arms'][0]['u'] for q in use])
        center=x.mean(axis=0)
        spread=np.maximum(x.std(axis=0),.21)
        # Exclude redundant predictors in reduced fits. The serialized
        # coefficients absorb both normalization and the intercept.
        z=((x-center)/spread)[:,cols]
        solution=np.linalg.solve(z.T @ z+penalty*np.eye(len(cols)),z.T @ (y-y.mean()))
        beta=np.zeros_like(center)
        beta[cols]=solution
        beta/=spread
        bias=y.mean()-center @ beta
        line.append([float(bias),*map(float,beta)])
    return line

MAIN=('wide','attack_faction','funds','balances','cash','mines','forces','infantry',
      'losses','harbor','airfield','shore_crew','formation','economy_stale','fleet','fort',
      'mobile_threat','foreign','danger','above','enemy_front','shore_guard','supported')
def train(rows,reg,variant,seed=35194):
    cols=list(range(len(FEATURES))) if variant=='full' else [FEATURES.index(c) for c in MAIN]
    if variant=='control':cols=[]
    crew=[fit(rows,reg,cols)]
    if variant=='bag':
        r=random.Random(seed)
        for _ in range(11):
            sub=r.sample(range(len(FEATURES)),21)
            crew.append(fit(r.sample(rows,round(.83*len(rows))),reg,sub))
    return dict(ensemble=crew,features=FEATURES)

def summarize(rows,indices):
    cnt=Counter()
    for row,i in zip(rows,indices):
        base=row['arms'][0]
        a=row['arms'][i]
        cnt['wins']+=int(a['v']==1)
        cnt['losses']+=int(a['v']==-1)
        cnt['ties']+=int(a['v']==0)
        cnt['improved']+=int(a['v']>base['v'])
        cnt['worsened']+=int(a['v']<base['v'])
        cnt['lift']+=a['v']-base['v']
        cnt['reward']+=a['u']-base['u']
        cnt['launches']+=int(a['launch'])
        cnt['landings']+=int(a['landed'])
        cnt[ACTIONS[i]]+=1
    cnt['reward']=round(cnt['reward'],4)
    return dict(cnt)

def partition(rows,n=6):
    rng=random.Random(106413)
    order=list(range(len(rows)))
    rng.shuffle(order)
    return [order[i::n] for i in range(n)]

def estimate(rows,which,reg):
    # Every decision is scored out of fold. This is still development data.
    folds=partition(rows)
    values=[None]*len(rows)
    for i,test in enumerate(folds):
        cases=[rows[j]for k,grp in enumerate(folds)if k!=i for j in grp]
        m=train(cases,reg,which)
        for j in test:values[j]=evaluate(m,rows[j]['x'])
    return values

def main(name,sources):
    out=lab.HERE/'runs'/name
    out.mkdir(exist_ok=True)
    rows=[]
    for group in sources:
        rows.extend(load(lab.HERE/'runs'/group))
    print('paired cases',len(rows),flush=True)
    inputs={}
    for i,act in enumerate(ACTIONS):
        ix=[i if i<len(row['arms']) else 0 for row in rows]
        inputs[act]=summarize(rows,ix)
        print(act,inputs[act],flush=True)
    scores={}
    best=None
    for mode in ['control','reduced','full','bag']:
        for reg in ([1]if mode=='control'else [64,240,720]):
            preds=estimate(rows,mode,reg)
            for margin in (0.,.025,.06,.095):
                for trust in (0.,.03):
                    choices=[ACTIONS.index(decision(y,r['large'],r['proposal'],margin,trust))for r,y in zip(rows,preds)]
                    cnt=summarize(rows,choices)
                    args=dict(mode=mode,reg=reg,margin=margin,trust=trust)
                    scores[str(args)]=cnt
                    value=cnt['reward']+.45*cnt['lift']-.11*cnt['worsened']
                    if best is None or value>best[0]:best=(value,args,cnt)
    _,args,cnt=best
    m=train(rows,args['reg'],args['mode'])
    m.update(margin=args['margin'],trust=args['trust'])
    dump(out,'model.json',m)
    dump(out,'fit.json',dict(sources=sources,n=len(rows),chosen=args,fixed=inputs,cross=cnt,sweeps=scores))
    print('development cross-fit',args,cnt,flush=True)
if __name__=='__main__':main(sys.argv[1],sys.argv[2:])
