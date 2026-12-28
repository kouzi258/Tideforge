"""How often did training change the deterministic action on an unchanged input?
This is a diagnostic of learning, not a winner estimate or a selection rule.
"""
from pathlib import Path
import os,json,gzip
from collections import Counter
import numpy as np
import lab,helm_net as net,ppo8,traceppo8
from chronotest10 import ROOT,read,digest,lock
P=ROOT/'cadence10'
def observe():
    proof=read(P/'proof.json')
    assert digest(P/'trace.jsonl.gz')==proof['file']
    rows=[]
    stage=[]
    with gzip.open(P/'trace.jsonl.gz','rt',encoding='utf8')as fp:
        meta=json.loads(next(fp))
        for line in fp:
            group=json.loads(line)
            for ep in group['episodes']:
                for j,r in enumerate(ep['path']):
                    stage.append('start' if r['t']==0 else 'inherited' if not j else 'early' if r['t']<90 else 'middle'if r['t']<240 else 'late')
                    rows.append(r)
    assert len(rows)==proof['steps']
    x=np.array([r['x']for r in rows],dtype=np.float64)
    offset=np.array([net.with_prior([0.]*net.N_OUT,*r['prior'])for r in rows])
    stage=np.array(stage)
    m,r,s=len(net.MACRO),len(net.RECON),len(net.SEA)
    def arg(z):
        return np.stack([z//(r*s),z//s%r,z%s],axis=1)
    def subset(new,macro,sel):
        changes=old[sel]!=new[sel]
        p=macro[sel]
        return dict(n=int(sel.sum()),switches=changes.sum(axis=0).tolist(),
          changed=int(changes.any(1).sum()),
          choices={a:int(np.sum(new[sel,0]==j))for j,a in enumerate(net.MACRO)},
          pressure=float(np.median(p[:,0])),entropy=float((-p*np.log(np.maximum(1.e-200,p))).sum(1).mean()))
    metrics=[]
    indices=[0,6,12,18,24]
    for it in indices:
        path=P/f'actor{it:03}.json'
        policy=read(path)
        assert traceppo8.actor_hash(policy)==proof['matrices'][it]
        w=ppo8.load_actor(path)
        score=ppo8.forward(w,x)[0]+offset
        for k in range(0,len(rows),max(1,len(rows)//140)):
            expected=net.with_prior(net.forward(policy,rows[k]['x']),*rows[k]['prior'])
            assert np.allclose(expected,score[k],rtol=0,atol=1e-11)
            assert max(range(net.N_OUT),key=expected.__getitem__)==np.argmax(score[k])
        actions=arg(np.argmax(score,axis=1))
        if not it:old=actions.copy()
        scaled=score-score.max(axis=1,keepdims=True)
        post=np.exp(scaled)
        marginal=post.reshape(-1,m,r,s).sum((2,3))/post.sum(1,keepdims=True)
        groups={k:subset(actions,marginal,stage==k)for k in sorted(set(stage))}
        metrics.append(dict(index=it,overall=subset(actions,marginal,np.ones(len(stage),bool)),groups=groups,
                            digest=digest(path)))
        print('Decisions',it,metrics[-1]['overall']['switches'],'initial',groups.get('start'),flush=True)
    lock(P/'motion.json',dict(source=digest(Path(__file__)),trace=proof['file'],policies=metrics))
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__
    observe()
