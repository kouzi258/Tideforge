"""Counterfactual, match-level supervision for three decision times.

For each decision, a control and its four alternatives start from the same
observed state (checked before fitting). The label is the change in points
(win=1, timeout=.5, loss=0). No script label or hidden feature enters the net.
"""
from pathlib import Path
import os,json,math,hashlib,random,argparse
import numpy as np
from collections import Counter
import lab,pilot10 as pilot,branches10 as br,ppo8,confirm8
from chronotest10 import read,digest,lock
P=br.P
SEED=293017538
BAGS=18
STEPS=115
FEATURES={'start':list(range(9)),'contact':list(range(len(pilot.COMMON))),'middle':list(range(len(pilot.COMMON)))}
COST=0.022
MARGIN=.42

def fit_net(x,y,idx,seed):
    # The output estimates the change from the starting policy. Initialize
    # close to zero so that a novel state defaults to the existing controller.
    rng=np.random.default_rng(seed)
    x=x[idx]
    y=y[idx]
    n,d=x.shape
    h=10
    net=dict(w=rng.normal(size=(h,d))*.55/math.sqrt(d),b=np.zeros(h),
             v=rng.normal(size=(y.shape[1],h))*.03,c=np.zeros(y.shape[1]))
    opt={}
    for i in range(STEPS):
        outputs,hidden=ppo8.forward(net,x)
        delta=(outputs-y)/(n*y.shape[1])
        gradients=ppo8.back(net,x,hidden,delta)
        for name in ('v','w'):
            gradients[name]+=net[name]*.0026
        ppo8.adam(net,gradients,opt,.011*(1-.72*i/STEPS))
    return {name:t.tolist()for name,t in net.items()}

def inputs(stage,rows):
    which=FEATURES[stage]
    x=np.array([[z['x'][k]for k in which]for z in rows],dtype=float)
    y=np.array([[(o['points']-r['responses'][0]['points'])*.5 for o in r['responses'][1:]] for r in rows],dtype=float)
    assert np.all(np.isfinite(x)) and np.all(abs(y)<=1.)
    return which,x,y
def ensemble(stage,rows,seed,count):
    assert len(rows)>=10 and all(q['stage']==stage for q in rows)
    which,x,y=inputs(stage,rows)
    mean=x.mean(0)
    scale=np.maximum(.2,x.std(0))
    x=np.clip((x-mean)/scale,-3.,3.)
    rng=np.random.default_rng(seed)
    nets=[]
    for i in range(count):
        indices=rng.integers(0,len(rows),len(rows))
        nets.append(fit_net(x,y,indices,seed+707*i))
    model=dict(which=which,mean=mean.tolist(),scale=scale.tolist(),nets=nets)
    # Portability test with the same data in the standard-library game client.
    pred=np.array([ppo8.forward({k:np.array(v) for k,v in n.items()},x)[0] for n in nets])
    single=np.array([pilot.estimate(model,r['x']) for r in rows])
    assert np.allclose(pred.mean(0),single[:,:,0],rtol=0,atol=1.e-11)
    assert np.allclose(pred.std(0),single[:,:,1],rtol=0,atol=1.e-11)
    return model
def evaluate(rows,archive):
    applied=Counter();wins=0;lost=0;delta=0;changes=0;seen=0
    for row in rows:
        if row['case'] not in archive:continue
        q=archive[row['case']]
        scores=[COST]+[mu-MARGIN*sd for mu,sd in q]
        k=max(range(len(scores)),key=scores.__getitem__)
        applied[pilot.OPTIONS[k]]+=1
        seen+=1
        a,b=row['responses'][0],row['responses'][k]
        delta+=.5*(b['points']-a['points'])
        wins+=a['points']<1 and b['points']==1
        lost+=a['points']==1 and b['points']<1
        changes+=a['checksum']!=b['checksum']
    return dict(n=seen,applied=dict(applied),different=changes,score_change=delta,new_wins=wins,lost_wins=lost)
def fit():
    assert os.environ.get('TF_QUIET')=='1' and __debug__
    lock(P/'lock.json',br.manifest())
    cases=read(P/'cases.json')
    samples=read(P/'samples.json')
    assert tuple(samples['arms'])==pilot.OPTIONS and tuple(samples['columns'])==pilot.COMMON
    cfg=dict(samples=digest(P/'samples.json'),cases=digest(P/'cases.json'),
             trainer=digest(Path(__file__)),net=digest(Path(pilot.__file__)),optimizer=digest(Path(ppo8.__file__)),
             numpy=np.__version__,seed=SEED,bags=BAGS,steps=STEPS,cost=COST,risk=MARGIN)
    lock(P/'fit.json',cfg)
    model=dict(revision=1,features=pilot.COMMON,options=pilot.OPTIONS,threshold=COST,risk=MARGIN,stages={})
    oof={}
    summary={}
    for index,stage in enumerate(pilot.BANDS):
        rows=[r for r in samples['records'] if r['stage']==stage]
        if len(rows)<20:continue
        # Each diagnostic prediction excludes the whole opponent family.
        # These are training diagnostics. Assessment still requires new games.
        families=sorted(set(cases[row['case']]['group']for row in rows))
        seed=SEED+791321*index
        for it,g in enumerate(families):
            subset=[r for r in rows if cases[r['case']]['group']!=g]
            if len(subset)<10:continue
            partial=ensemble(stage,subset,seed+3001*(it+1),9)
            for r in rows:
                j=r['case']
                if cases[j]['group']==g:
                    assert j not in oof
                    oof[j]=pilot.estimate(partial,r['x'])
        summary[stage]=evaluate(rows,oof)
        model['stages'][stage]=ensemble(stage,rows,seed,BAGS)
    assert 'start' in model['stages']
    path=P/'learned.json'
    lock(path,model)
    package=dict(sha=digest(path),validation=summary,omitted=len(samples['records'])-len(oof),numpy=np.__version__)
    lock(P/'model.json',package)
    lock(P/'crossfit.json',oof)
    print('Reproducible secondary weights',package,flush=True)
    return package
if __name__=='__main__':
    first=fit()
    assert first==fit()
