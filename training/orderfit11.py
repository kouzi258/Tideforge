"""Build conditional and constant policies with the same feasible menu."""
from pathlib import Path
from collections import Counter
import os,sys,hashlib,json
import numpy as np
import lab,order11,orderfarm11 as farm,preference10 as learn,ppo8,circuit10 as c,proof10
from chronotest10 import ROOT,read,lock,digest
from holdout8 import encode

DEV,TEST=farm.DEV,farm.TEST
SEED=504801233
BAGS=24
FLOOR=.02
RISK=.40
MASKED=('trade','disadvantage','opponent_budget','seen_spend','intel_age','armor','foot','anti_air','holdings',
        'air','sea','danger','scouting','visible_count','ever_seen','seen_scout','seen_mcv','seen_factory',
        'seen_hauler','seen_mine','seen_rocket','enemy_distance','enemy_in_home','anti_foot','last_contact')

def head(rows,arm,seed,count,mask):
    subset=[z for z in rows if arm in z['replies']]
    assert len(subset)>=30,(arm,len(subset))
    a=np.array([q['offer']['x']for q in subset],dtype=float)
    y=np.array([[.5*(q['replies'][arm]['points']-q['replies']['keep']['points'])]for q in subset],dtype=float)
    assert np.isfinite(a).all()and (abs(y)<=1).all()and a.shape[1]==len(order11.FEATURES)
    for name in mask:a[:,order11.FEATURES.index(name)]=0
    mean=a.mean(0)
    scale=np.maximum(.2,a.std(0))
    x=np.clip((a-mean)/scale,-3,3)
    rng=np.random.default_rng(seed)
    nets=[learn.fit_net(x,y,rng.integers(0,len(x),len(x)),seed+659*j)for j in range(count)]
    model=dict(n=len(x),mean=mean.tolist(),scale=scale.tolist(),nets=nets)
    sample=range(0,len(a),max(1,len(a)//43))
    expected=np.array([ppo8.forward({k:np.array(v)for k,v in net.items()},x)[0][:,0] for net in nets])
    native=np.array([order11.estimate(model,a[j])for j in sample])
    assert np.allclose(expected.mean(0)[sample],native[:,0],atol=1e-11,rtol=0)
    assert np.allclose(expected.std(0)[sample],native[:,1],atol=1e-11,rtol=0)
    return model

def fit_model(rows,seed,count,mask=()):
    # A choice that is missing from a menu falls back to the original, and
    # does not generate a fabricated zero label for the neural network.
    scores={arm:sum(r.get(arm,r['keep'])['points']-r['keep']['points']
                    for q in rows for r in [q['replies']]) for arm in order11.ARMS}
    pref=max(scores,key=scores.get)
    return dict(version=1,features=list(order11.FEATURES),arms=list(order11.ARMS),
                fixed=pref,fixed_development_delta=scores,seed=seed,floor=FLOOR,risk=RISK,
                masked=list(mask),heads={arm:head(rows,arm,seed+34033*i,count,mask)for i,arm in enumerate(order11.ARMS[1:])})

def choose(model,label,q):
    offer=q['offer']
    if not offer or label=='original':return 'keep'
    if label=='fixed':
        return model['fixed']if model['fixed']in offer['menu']else 'keep'
    assert label=='conditional'
    return order11.select(model,offer['menu'],offer['x'])

def diagnostic(rows,cases):
    family=lambda row:cases[row['case']]['group']
    groups=sorted(set(map(family,rows)))
    answers=[]
    for i,name in enumerate(groups):
        fit=[q for q in rows if family(q)!=name]
        m=fit_model(fit,SEED+9617*(i+1),10)
        assert all(family(q)!=name for q in fit)
        for row in rows:
            if family(row)!=name:continue
            arms={k:choose(m,k,row)for k in ('original','fixed','conditional')}
            answers.append(dict(case=row['case'],group=name,arms=arms,
              results={k:row['replies'][a]for k,a in arms.items()}))
    answers.sort(key=lambda z:z['case'])
    assert [a['case']for a in answers]==list(range(len(cases)))
    comparisons={}
    for a,b in [('original','fixed'),('original','conditional'),('fixed','conditional')]:
        comparisons[b+'_'+a]=proof10.paired([z['results'][a]for z in answers],[z['results'][b]for z in answers],range(len(answers)),False)
    return dict(rows=[{k:v for k,v in r.items()if k!='results'}for r in answers],
                groups=groups,changes=Counter(q['arms']['conditional']for q in answers),comparisons=comparisons)

def train():
    farm.freeze()
    import frozen11
    frozen11.matched(DEV,order11.ARMS,order11.FEATURES)
    record=read(DEV/'samples.json')
    assert record['verified']==digest(DEV/'verified.json')and record['schedule']==digest(DEV/'cases.json')
    assert record['frozen']==digest(DEV/'frozen.json')
    n=record['n']
    assert n==1152
    cases=read(DEV/'cases.json')
    data=record['rows']
    minimum={}
    for arm in order11.ARMS[1:]:
        coverage=Counter(cases[q['case']]['group']for q in data if arm in q['replies'])
        minimum[arm]=sum(coverage.values())-max(coverage.values(),default=0)
    print('Least support across whole-family exclusions',minimum,flush=True)
    if min(minimum.values())<30:raise RuntimeError('Too few offers to fit without an entire rival family')
    diagnostics=diagnostic(data,cases)
    lock(DEV/'leaveout.json',diagnostics)
    print('Leave family out',diagnostics['changes'],flush=True)
    for name,z in diagnostics['comparisons'].items():
        print(name,z['win_up'],z['win_down'],z['delta_win_pp'],flush=True)
    model=fit_model(data,SEED,BAGS)
    lock(DEV/'network.json',model)
    lock(DEV/'masked.json',fit_model(data,SEED,BAGS,MASKED))
    # Recompute the ensemble with identical seeds. Every weight must agree.
    replay()
    proof=dict(samples=digest(DEV/'samples.json'),weights=digest(DEV/'network.json'),groups=digest(DEV/'leaveout.json'),
             control=model['fixed'],masked=digest(DEV/'masked.json'),number=record['games'],head_count=BAGS*4,heads=record['slots'])
    lock(DEV/'learned.json',proof)
    print('Fitted',model['fixed'],model['fixed_development_delta'],proof['weights'],flush=True)

def replay():
    model=fit_model(read(DEV/'samples.json')['rows'],SEED,BAGS)
    sha=hashlib.sha256(encode(model).encode('utf8')).hexdigest()
    assert sha==digest(DEV/'network.json')
    masked=fit_model(read(DEV/'samples.json')['rows'],SEED,BAGS,MASKED)
    other=hashlib.sha256(encode(masked).encode('utf8')).hexdigest()
    assert other==digest(DEV/'masked.json')
    print('Replayed training',sha,other,flush=True)

def sealed():
    farm.freeze()
    proof=read(DEV/'learned.json')
    assert digest(DEV/'network.json')==proof['weights']and digest(DEV/'samples.json')==proof['samples']
    assert proof['control']==read(DEV/'network.json')['fixed']
    methods={'original':c.controller('order11',preference='keep')}
    if proof['control']!='keep':methods['fixed']=c.controller('order11',preference=proof['control'])
    assert proof['masked']==digest(DEV/'masked.json')
    methods['masked']=c.controller('order11',preference='learned',order_model=str(DEV/'masked.json'))
    methods['conditional']=c.controller('order11',preference='learned',order_model=str(DEV/'network.json'))
    lock(TEST/'sealed.json',dict(methods=methods,proof=digest(DEV/'learned.json'),model=proof['weights'],masked=proof['masked'],
          fixed=proof['control'],source=digest(DEV/'frozen.json'),test=digest(TEST/'cases.json'),
          identity=c.identity(methods,farm.CORE,farm.REPEAT)))
    return methods

def test():
    methods=sealed()
    assert lab.tf.Env.__name__=='Env'
    c.panel(TEST,read(TEST/'cases.json'),methods,farm.REPEAT,extra=farm.CORE,archive=True)
    assert sealed()==methods

def main():
    assert __debug__ and os.getenv('TF_QUIET')=='1'and not os.getenv('TF_TRAIN_FREEZE')
    for op in sys.argv[1:]:
        {'train':train,'seal':sealed,'replay':replay,'test':test}[op]()
if __name__=='__main__':main()
