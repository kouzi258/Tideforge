"""Grouped route-policy training. Labels come from matched actions only."""
import numpy as np
import hashlib,os,sys
from collections import Counter
import lab,order11,relief12 as bot,preference10 as learn,ppo8,groundfarm12 as farm,proof10
from chronotest10 import read,lock,digest
from holdout8 import encode
from grounddata12 import DEV,ARMS,choose,utility

SEED=11904017
BAGS=24

def ensemble(rows,arm,seed,n):
    sample=[row for row in rows if arm in row['replies']]
    if len(sample)<30:raise ValueError(('Insufficient route coverage',arm,len(sample)))
    raw=np.array([q['offer']['x']for q in sample],dtype=float)
    y=np.array([[q['values'][arm]]for q in sample],dtype=float)
    assert raw.shape[1]==len(bot.FEATURES)and np.isfinite(raw).all()and (abs(y)<=1.001).all()
    mean=raw.mean(0)
    scale=np.maximum(.2,raw.std(0))
    x=np.clip((raw-mean)/scale,-3,3)
    rng=np.random.default_rng(seed)
    nets=[learn.fit_net(x,y,rng.integers(0,len(y),len(y)),seed+1123*k)for k in range(n)]
    result=dict(n=len(sample),scale=scale.tolist(),mean=mean.tolist(),nets=nets)
    check=range(0,len(x),max(1,len(x)//36))
    native=np.array([order11.estimate(result,raw[i])for i in check])
    sample=np.array([ppo8.forward({k:np.array(v)for k,v in net.items()},x)[0][:,0]for net in nets])
    assert np.allclose(native[:,0],sample.mean(0)[check],atol=1e-11,rtol=0)
    assert np.allclose(native[:,1],sample.std(0)[check],atol=1e-11,rtol=0)
    return result

def model(data,seed,nets):
    score={a:round(sum(q['values'].get(a,0)for q in data),8)for a in ARMS}
    heads={k:ensemble(data,k,seed+14593*i,nets)for i,k in enumerate(ARMS[1:])}
    return dict(version=12,seed=seed,features=list(bot.FEATURES),arms=list(ARMS),
              fixed=max(score,key=score.get),rewards=score,heads=heads,risk=.35,floor=.01)

def leaveout(rows,cases):
    names=sorted(set(r['group']for r in cases))
    arms=['original','fixed','conditional']
    coverage={}
    answers=[]
    for idx,k in enumerate(names):
        data=[r for r in rows if cases[r['case']]['group']!=k]
        hidden=[r for r in rows if cases[r['case']]['group']==k]
        assert len(data)+len(hidden)==len(rows)and hidden
        fit=model(data,SEED+1891*(idx+1),BAGS)
        coverage[k]={a:h['n']for a,h in fit['heads'].items()}
        for row in hidden:
            decision={a:choose(fit,a,row['offer'])for a in arms}
            answers.append(dict(case=row['case'],group=k,decision=decision))
    answers.sort(key=lambda x:x['case'])
    assert [a['case']for a in answers]==list(range(len(rows)))
    scores={k:[rows[z['case']]['replies'][z['decision'][k]]for z in answers]for k in arms}
    checks={k:proof10.paired(scores['original'],scores[k],range(len(rows)),False)for k in arms[1:]}
    return dict(predictions=answers,support=coverage,pairs=checks,choices=Counter(a['decision']['conditional']for a in answers))

def verify_inputs(record):
    assert record['n']==len(record['rows'])==1152
    assert record['schedule']==digest(DEV/'cases.json')and record['frozen']==digest(DEV/'frozen.json')
    assert record['verified']==digest(DEV/'verified.json')
    for q in record['rows']:assert utility(q['replies'])==q['values']

def reproduce(check_groups=True):
    rec=read(DEV/'samples.json')
    verify_inputs(rec)
    fit=model(rec['rows'],SEED,BAGS)
    assert hashlib.sha256(encode(fit).encode('utf8')).hexdigest()==digest(DEV/'network.json')
    if check_groups:
        assert leaveout(rec['rows'],read(DEV/'cases.json'))==read(DEV/'leaveout.json')
    print('Recreated model',digest(DEV/'network.json'),'leaveouts',check_groups,flush=True)

def train():
    farm.freeze()
    rec=read(DEV/'samples.json')
    verify_inputs(rec)
    import frozen11
    frozen11.matched(DEV,ARMS,bot.FEATURES,True)
    cases=read(DEV/'cases.json')
    rows=rec['rows']
    minimum={}
    nonzero={}
    for a in ARMS[1:]:
        z=Counter(cases[r['case']]['group']for r in rows if a in r['replies'])
        minimum[a]=sum(z.values())-max(z.values(),default=0)
        nonzero[a]=sum(r['replies'][a]['result']!=r['replies']['keep']['result'] for r in rows if a in r['replies'])
    print('Least support',minimum,'different terminal result',nonzero,flush=True)
    if min(minimum.values())<30:raise ValueError('Not enough independent openings')
    groups=leaveout(rows,cases)
    lock(DEV/'leaveout.json',groups)
    fit=model(rows,SEED,BAGS)
    lock(DEV/'network.json',fit)
    reproduce(False)
    meta=dict(samples=digest(DEV/'samples.json'),model=digest(DEV/'network.json'),fixed=fit['fixed'],
          number=rec['games'],slots=rec['slots'],minimum=minimum,nonzero=nonzero,nets=BAGS*(len(ARMS)-1),
          diagnostics=digest(DEV/'leaveout.json'))
    lock(DEV/'learned.json',meta)
    print('Crossfit',groups['choices'],flush=True)
    for k,v in groups['pairs'].items():print(k,v['win_up'],v['win_down'],flush=True)
    print('Reference',fit['fixed'],'score',fit['rewards'],flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and __debug__
    for arg in sys.argv[1:]:{'train':train,'replay':reproduce}[arg]()
