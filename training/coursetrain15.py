"""Estimate the paired change in terminal match value of converting a raid."""
from collections import Counter
import hashlib,os,sys
import numpy as np
import lab,proof10,preference10,ppo8
from holdout8 import encode
import coursefarm15 as farm,landcourse15 as bot
from coursefarm15 import DEV,read,digest,lock,SEED,PTS
from order11 import estimate
BAGS=24
def model(rows,seed):
    selected=[r for r in rows if r['offer']]
    x=np.array([r['offer']['x']for r in selected],dtype=float)
    y=np.array([[PTS[r['alt']['result']]-PTS[r['old']['result']]]for r in selected])
    n=len(y)
    assert n>=30 and x.shape==(n,len(bot.FEATURES))and np.isfinite(x).all()
    mean=x.mean(0);scale=np.maximum(x.std(0),.2)
    terms=np.clip((x-mean)/scale,-3,3)
    rng=np.random.default_rng(seed)
    nets=[preference10.fit_net(terms,y,rng.integers(0,n,n),seed+517*i)for i in range(BAGS)]
    head=dict(n=n,nets=nets,scale=scale.tolist(),mean=mean.tolist())
    check=range(0,n,max(1,n//29))
    native=np.array([estimate(head,x[i]) for i in check])
    allnets=np.array([ppo8.forward({k:np.array(v)for k,v in net.items()},terms)[0][:,0]for net in nets])
    assert np.allclose(native[:,0],allnets.mean(0)[check],rtol=0,atol=1e-11)
    assert np.allclose(native[:,1],allnets.std(0)[check],rtol=0,atol=1e-11)
    return dict(version=15,features=list(bot.FEATURES),seed=seed,risk=.35,floor=.02,head=head)
def value_check(rows):
    for i,r in enumerate(rows):
        assert r['case']==i
        a,b=r['old'],r['alt']
        assert r['ran']or not r['offer']
        assert a['header']==b['header'] and a['prefix']==b['prefix']
        assert bool(r['offer'])==b['chosen']
        assert r['offer']or a['body']==b['body']
        for v in (a,b):assert PTS[v['result']]==v['points']
def leaveout(rows,cases):
    names=sorted({z['group']for z in cases})
    estimates={}
    for i,k in enumerate(names):
        train=[r for r in rows if cases[r['case']]['group']!=k]
        test=[r for r in rows if cases[r['case']]['group']==k]
        assert len(train)+len(test)==len(cases)
        learner=model(train,SEED+41923*(i+1))
        for r in test:estimates[r['case']]=bot.take(learner,r['offer'])
    assert sorted(estimates)==list(range(len(cases)))
    val=[estimates[i]for i in range(len(rows))]
    base=[r['old']for r in rows]
    alt=[r['alt']for r in rows]
    adaptive=[a if z else b for b,a,z in zip(base,alt,val)]
    compare=lambda a,b:proof10.paired(a,b,range(len(rows)),False)
    return dict(adaptive=compare(base,adaptive),divert=compare(base,alt),relative=compare(alt,adaptive),choices=val)
def train(check=False):
    cases=read(DEV/'cases.json')
    data=read(DEV/'samples.json')
    assert data['entry']==digest(DEV/'entry.json')and data['verified']==digest(DEV/'verified.json')
    rows=data['rows']
    assert len(rows)==len(cases)==1152
    value_check(rows)
    freq=Counter(cases[r['case']]['group']for r in rows if r['offer'])
    support=sum(freq.values())-max(freq.values(),default=0)
    if support<30:raise RuntimeError('Too few matched expansion offers to fit '+str(freq))
    fitted=model(rows,SEED)
    split=leaveout(rows,cases)
    for name,data in [('network',fitted),('leaveout',split)]:
        dest=DEV/(name+'.json')
        if not check:lock(dest,data)
        assert digest(dest)==hashlib.sha256(encode(data).encode('utf8')).hexdigest()
    print('Relocation fit',len(fitted['head']['nets']),'input',len(bot.FEATURES),'opportunities',sum(freq.values()),
          'least support',support,'changed',sum(split['choices']),'macro SHA',digest(DEV/'network.json'),flush=True)
    for k in ('divert','adaptive','relative'):
        p=split[k];print('Held out family',k,p['win_up'],p['win_down'],p['delta_win_pp'],flush=True)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    home=read(DEV/'samples.json')
    if 'reproduce'in sys.argv:train(True)
    else:
        farm.register(DEV)
        train()
        train(True)
        lock(DEV/'learned.json',{name:digest(DEV/(name+'.json'))for name in ('samples','network','leaveout','design')})
