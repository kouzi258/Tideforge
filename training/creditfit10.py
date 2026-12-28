"""A supplementary purchase network. Matched game results are its only target."""
import json,os,random
from pathlib import Path
from collections import Counter
import numpy as np
import lab,credit10,acquire10 as labset,preference10 as learn,ppo8
from chronotest10 import read,digest,lock
P=labset.P
SEED=587123821
BATCH=24
FLOOR=.025
RISK=.5

def ensemble(rows,seed,count):
    a=np.asarray([r['x']for r in rows],dtype=float)
    y=np.asarray([[.5*(s['points']-r['replies'][0]['points'])for s in r['replies'][1:]]for r in rows],dtype=float)
    assert len(rows)>40 and np.isfinite(a).all()and (np.abs(y)<=1).all()
    mu=a.mean(0)
    sd=np.maximum(.2,a.std(0))
    x=np.clip((a-mu)/sd,-3,3)
    rng=np.random.default_rng(seed)
    nets=[learn.fit_net(x,y,rng.integers(0,len(a),len(a)),seed+991*j)for j in range(count)]
    model=dict(version=1,features=list(credit10.FEATURES),arms=list(credit10.ARMS),
        mean=mu.tolist(),scale=sd.tolist(),ensemble=nets,floor=FLOOR,risk=RISK)
    expected=np.array([ppo8.forward({k:np.asarray(v)for k,v in net.items()},x)[0]for net in nets])
    sample=range(0,len(a),max(1,len(a)//30))
    native=np.asarray([credit10.score(model,rows[j]['x'])for j in sample])
    assert np.allclose(expected.mean(0)[sample,:],native[:,:,0],rtol=0,atol=1e-11)
    assert np.allclose(expected.std(0)[sample,:],native[:,:,1],rtol=0,atol=1e-11)
    return model
def diagnostic(rows,cases):
    family=lambda q:cases[q['case']]['group']
    labels=sorted(set(map(family,rows)))
    selected={}
    for i,group in enumerate(labels):
        train=[q for q in rows if family(q)!=group]
        model=ensemble(train,SEED+(i+1)*3587,10)
        for q in rows:
            if family(q)!=group:continue
            scores=credit10.score(model,q['x'])
            arm=credit10.decide(scores,FLOOR,RISK)
            assert q['case']not in selected
            selected[q['case']]=dict(arm=arm,pred=scores)
    assert len(selected)==len(rows)
    result={}
    for phase in (28,62,'all'):
        data=Counter()
        for q in rows:
            if phase!='all'and phase!=cases[q['case']]['open_quote']:continue
            arm=selected[q['case']]['arm']
            a,b=q['replies'][0],q['replies'][credit10.ARMS.index(arm)]
            data['n']+=1
            data[arm]+=1
            data['changed']+=int(b['different'])
            data['orders']+=int(b['orders'])
            data['points']+=b['points']-a['points']
            data['wins']+=int(b['points']==1)-int(a['points']==1)
        result[str(phase)]=dict(data)
    return selected,result
def fit():
    assert os.getenv('TF_QUIET')=='1' and __debug__
    cases=read(P/'cases.json')
    samples=read(P/'samples.json')
    assert tuple(samples['features'])==credit10.FEATURES
    lock(P/'frozen.json',labset.setup())
    cfg=dict(source={k:digest(lab.HERE/f'{k}.py')for k in [*labset.SOURCE,'creditfit10','preference10','ppo8']},
             samples=digest(P/'samples.json'),cases=digest(P/'cases.json'),
             floor=FLOOR,risk=RISK,nets=BATCH,seed=SEED,numpy=np.__version__)
    lock(P/'fit.json',cfg)
    rows=samples['rows']
    predictions,summary=diagnostic(rows,cases)
    lock(P/'crossfit.json',predictions)
    model=ensemble(rows,SEED,BATCH)
    assert model==ensemble(rows,SEED,BATCH)
    path=P/'treasury.json'
    lock(path,model)
    assert credit10.load(str(path))==model
    lock(P/'model.json',dict(sha=digest(path),held_groups=summary))
    print('Purchase weights',digest(path),summary,flush=True)
if __name__=='__main__':fit()
