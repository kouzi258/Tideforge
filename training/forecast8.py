"""Predict the next seat-local evidence window from historical PPO observations.
The model never takes a rival id, a world state or features from later turns.
"""
import sys,json,hashlib,os
from pathlib import Path
from collections import Counter
import numpy as np
import lab,outlook
from elites import dump
ROOT=lab.HERE/'runs'
SOURCES=('lookout','admiral','helmsman')
DEV=('harborlight',)
def read(p):
    return json.loads(p.read_bytes())

def samples(q):
    seq=q['trajectory']
    width=len(outlook.FEATURES)
    flags=[outlook.signals(a['x'][:width]) for a in seq]
    for i,row in enumerate(seq):
        t=row['t']
        # Skip censored windows. Do not let impending match termination
        # supply negative labels for an unobserved future.
        if t+60>q['seconds'] or t<12:continue
        after=[]
        for j in range(i+1,len(seq)):
            dt=seq[j]['t']-t
            if dt>60:break
            if dt>=8:after.append(flags[j])
        if not after:continue
        yield row['x'][:width],[max(column) for column in zip(*after)],flags[i]

def data(names):
    result=[]
    counts=Counter()
    h=hashlib.sha256()
    for name in names:
        p=ROOT/name
        assert tuple(read(p/'actor001.json')['features'][:len(outlook.FEATURES)])==outlook.FEATURES
        history=read(p/'history.json')
        if name=='harborlight':assert len(history)==20
        for i,stat in enumerate(history):
            for j in range(stat['matches']):
                f=p/'episodes'/('%03d'%i)/('e%03d.json'%j)
                buf=f.read_bytes()
                h.update(hashlib.sha256(buf).digest())
                q=json.loads(buf)
                counts[name]+=1
                result.extend(samples(q))
        print(name,counts[name],len(result),flush=True)
    arrays=tuple(np.asarray(m,dtype=np.float64) for m in zip(*result))
    return arrays,dict(counts=counts,rows=len(result),sha256=h.hexdigest())

def neural(x,y):
    rng=np.random.default_rng(391637)
    center=x.mean(0)
    scale=np.maximum(.12,x.std(0))
    x=(x-center)/scale
    n,d=x.shape
    width=32
    rate=y.mean(0).clip(.002,.998)
    params=[rng.normal(0,.13,(d,width)),np.zeros(width),
            rng.normal(0,.1,(width,y.shape[1])),np.log(rate/(1-rate))]
    first=[np.zeros_like(u)for u in params]
    second=[np.zeros_like(u)for u in params]
    w,b,v,c=params
    step=0
    for epoch in range(19):
        ids=rng.permutation(n)
        loss=0.
        for j in range(0,n,512):
            idx=ids[j:j+512]
            xx=x[idx]
            target=y[idx]
            h=np.tanh(xx@w+b)
            p=1/(1+np.exp(-np.clip(h@v+c,-30,30)))
            loss+=np.sum((p-target)**2)
            g=(p-target)/len(idx)
            u=(g@v.T)*(1-h*h)
            step+=1
            gradients=(xx.T@u+.00022*w,u.sum(0),h.T@g+.00022*v,g.sum(0))
            for a,m,s,grad in zip(params,first,second,gradients):
                m[:]=.9*m+.1*grad
                s[:]=.999*s+.001*grad**2
                a-=.004*(1-epoch/25)*(m/(1-.9**step))/(np.sqrt(s/(1-.999**step))+1e-8)
        print('epoch',epoch+1,'brier',round(loss/y.size,6),flush=True)
    w=w/scale[:,None]
    return dict(features=list(outlook.FEATURES),channels=list(outlook.CHANNELS),
                w=w.T.tolist(),b=(b-center@w).tolist(),v=v.T.tolist(),c=c.tolist())

def validate(train,dev,q):
    x,y,now=dev
    tx,ty,seen=train
    w,b,v,c=map(lambda k:np.asarray(q[k]),'wbvc')
    prob=1/(1+np.exp(-np.clip(np.tanh(x@w.T+b)@v.T+c,-30,30)))
    np.testing.assert_allclose([list(outlook.predict(q,z).values()) for z in x[:64]],prob[:64],rtol=1e-10,atol=1e-10)
    # Even the reference is calibrated on the two current-evidence bins.
    prior=np.where(now,(ty*seen).sum(0)/np.maximum(1,seen.sum(0)),
                        (ty*(1-seen)).sum(0)/np.maximum(1,(1-seen).sum(0)))
    result={}
    for j,k in enumerate(outlook.CHANNELS):
        no=now[:,j]==0
        def brier(p,sel):
            return round(float(np.mean((y[sel,j]-p[sel,j])**2)),7)
        result[k]=dict(rate=round(float(y[:,j].mean()),5),model=brier(prob,slice(None)),
                        previous=brier(prior,slice(None)),no_signal=int(sum(no)),
                        new_model=brier(prob,no),new_previous=brier(prior,no))
        print(k,result[k],flush=True)
    return result

def main(name):
    p=ROOT/name
    p.mkdir(exist_ok=True)
    train,census=data(SOURCES)
    q=neural(*train[:2])
    dump(p,'model.json',q)
    dev,extra=data(DEV)
    result=validate(train,dev,q)
    dump(p,'fit.json',dict(train=census,development=extra,scores=result))
if __name__=='__main__':main(sys.argv[1])
