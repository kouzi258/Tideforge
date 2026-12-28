"""Neural contextual bandit with full counterfactual returns.

All alternatives for a world go to the same validation fold. This evaluates
a one-time decision and never uses test matches, player inputs or opponent labels.
Only observations available before the branch go into the model. Ensemble members
are small in order to deploy the fitted nets without numerical libraries.
"""
import os
os.environ['OPENBLAS_NUM_THREADS']='1'
from pathlib import Path
from collections import Counter
import sys,random,json
import numpy as np
import lab
from ferry_fit8 import reward,partition
from options8 import ARMS,FEATURES,select,scores
from elites import dump

def read(root):
    cache=root/'table'
    cache.mkdir(exist_ok=True)
    for siblings in json.loads((root/'groups.json').read_text('utf8')):
        fn=cache/(siblings[0]+'.json')
        if fn.exists():
            yield json.loads(fn.read_text('utf8'))
            continue
        q=[json.loads((root/'films'/(tag+'.json')).read_text('utf8'))for tag in siblings]
        j=q[0]['job']
        t,action,x=q[0]['maneuvers'][0]
        for arm,r in zip(ARMS,q):
            assert arm==r['job']['bot']['params']['branch'] and r['maneuvers']==q[0]['maneuvers']
        assert len(x)==len(FEATURES)
        record=dict(tag=siblings[0],source=root.name,t=t,x=x,
                    opponent=j['other'],map=j['map'],f=j['f'],cash=j['cash'],baseline=action,
                    value=[reward(v) for v in q],result=[v['result']for v in q])
        dump(cache,fn.name,record)
        yield record

def synth(x,y,seed,epochs,width,decay):
    # Fit differences from a common rollout baseline. An arm that has
    # no effect in a world gets no arbitrary categorical target.
    r=np.random.default_rng(seed)
    n,d=x.shape
    indices=r.choice(n,size=max(1,int(.89*n)),replace=False)
    x,y=x[indices],y[indices]
    avg=x.mean(axis=0)
    scale=x.std(axis=0).clip(min=.23)
    z=((x-avg)/scale)
    y=y-y.mean(axis=1,keepdims=True)
    w=r.normal(0,.85/np.sqrt(d),size=(width,d))
    b=np.zeros(width)
    v=r.normal(0,.11/np.sqrt(width),size=(len(ARMS),width))
    c=np.zeros(len(ARMS))
    params=[w,b,v,c]
    first=[np.zeros_like(a)for a in params]
    second=[np.zeros_like(a)for a in params]
    # Small, full batches with L2 regularization. Center the prediction
    # across arms, just like the observed paired advantage.
    for step in range(1,epochs+1):
        h=np.tanh(z@w.T+b)
        diff=h@v.T+c-y
        diff=(diff-diff.mean(axis=1,keepdims=True))/len(z)
        dh=(diff@v)*(1-h*h)
        grads=[dh.T@z+decay*w,dh.sum(0),diff.T@h+decay*v,diff.sum(0)]
        for i,(a,g) in enumerate(zip(params,grads)):
            first[i]*=.9
            first[i]+=.1*g
            second[i]*=.999
            second[i]+=.001*g*g
            a-=.009*first[i]/(1-.9**step)/(np.sqrt(second[i]/(1-.999**step))+1.e-8)
    w=w/scale
    b=b-w@avg
    return dict(w=w.tolist(),b=b.tolist(),v=v.tolist(),c=c.tolist())

def train(rows,settings,committee=5):
    x=np.array([r['x']for r in rows],dtype=float)
    y=np.array([r['value']for r in rows],dtype=float)
    m=dict(arms=ARMS,features=FEATURES,ensemble=[synth(x,y,428912+57173*i,**settings) for i in range(committee)])
    # Numerical parity for the actual portable inference code.
    pred=predict(m,x[:8])
    runtime=np.array([scores(m,row) for row in x[:8].tolist()])
    np.testing.assert_allclose(runtime,pred,rtol=1e-10,atol=2e-12)
    return m

def predict(m,x):
    out=np.zeros((len(x),len(ARMS)))
    for a in m['ensemble']:
        hidden=np.tanh(x@np.asarray(a['w']).T+a['b'])
        out+=(hidden@np.asarray(a['v']).T+a['c'])/len(m['ensemble'])
    return out

def eval_choices(rows,indices):
    out=Counter()
    utility=0.
    pivot=0
    steps=Counter()
    for row,choice in zip(rows,indices):
        result=row['result'][choice]
        out[result]+=1
        baseline=ARMS.index(row['baseline'])
        utility+=row['value'][choice]-row['value'][baseline]
        order={'loss':-1,'draw':0,'win':1}
        gap=order[result]-order[row['result'][baseline]]
        pivot+=gap
        out['improved']+=int(gap>0)
        out['worse']+=int(gap<0)
        steps[ARMS[choice]]+=1
    return {**out,'n':len(rows),'lift':pivot,'gain':round(utility,5),'choices':dict(steps)}

def evaluate(groups):
    zeros=[ARMS.index(r['baseline']) for r in groups]
    constant={a:eval_choices(groups,[i]*len(groups))for i,a in enumerate(ARMS)}
    control=eval_choices(groups,zeros)
    print('n',len(groups),'control',control,flush=True)
    for a,k in constant.items():print(a,k.get('win',0),k.get('draw',0),k.get('loss',0),k['gain'])
    folds=partition(groups)
    inputs=np.array([r['x'] for r in groups],dtype=float)
    grid=[]
    best=None
    for epochs,width,decay in [(12,12,.002),(25,14,.001),(55,20,.005),(90,18,.002),(125,24,.0014),
                                 (180,20,.002),(150,24,.006)]:
        settings=dict(epochs=epochs,width=width,decay=decay)
        values=np.zeros((len(groups),len(ARMS)))
        for f,test in enumerate(folds):
            other=[groups[j] for i,ids in enumerate(folds) if i!=f for j in ids]
            policy=train(other,settings)
            values[test]=predict(policy,inputs[test])
        for margin in (0.,.015,.035,.06,.10):
            z=values.copy()
            z[:,0]+=margin
            chosen=z.argmax(1).tolist()
            result=eval_choices(groups,chosen)
            score=result['gain']+.5*result['lift']-.12*result['worse']
            entry=dict(fit=settings,margin=margin,stats=result,score=round(score,4))
            grid.append(entry)
            if not best or score>best['score']:best=entry
    print('development',best,flush=True)
    return dict(control=control,constant=constant,chosen=best,sweeps=grid)

def main(name,sources):
    folder=lab.HERE/'runs'/name
    folder.mkdir(exist_ok=True)
    groups=[q for alias in sources for q in read(lab.HERE/'runs'/alias)]
    results=evaluate(groups)
    best=results['chosen']
    plan=train(groups,best['fit'])
    plan['margin']=best['margin']
    dump(folder,'fit.json',dict(sources=sources,**results))
    dump(folder,'model.json',plan)
if __name__=='__main__':main(sys.argv[1],sys.argv[2:])
