"""Clipped on-policy PPO with a tanh MLP actor, independent critic and GAE.
Only the actor (plain JSON or a Python literal) is needed to play.
"""
from pathlib import Path
import json, math, hashlib
import lab
import helm_net as net
import numpy as np

def model(rng,out,width,scale):
    def orth(rows,cols):
        a=rng.standard_normal((max(rows,cols),min(rows,cols)))
        q,r=np.linalg.qr(a)
        q=q*np.sign(np.diag(r))
        return (q if rows>cols else q.T).copy()
    return {'w':orth(width,net.N_IN)*math.sqrt(2),'b':np.zeros(width),
            'v':orth(out,width)*scale,'c':np.zeros(out)}

def forward(m,x):
    h=np.tanh(x@m['w'].T+m['b'])
    z=h@m['v'].T+m['c']
    if z.shape[1]==net.WIDTH_OUT:
        # Three categorical heads share a representation. Joint probability
        # equals the product of their softmax probabilities.
        n=len(net.MACRO)
        m=n+len(net.RECON)
        z=(z[:,:n,None,None]+z[:,None,n:m,None]+z[:,None,None,m:]).reshape(-1,net.N_OUT)
    return z,h

def back(m,x,h,dz):
    if dz.shape[1]==net.N_OUT:
        joint=dz.reshape(-1,len(net.MACRO),len(net.RECON),len(net.SEA))
        dz=np.concatenate((joint.sum((2,3)),joint.sum((1,3)),joint.sum((1,2))),axis=1)
    dh=(dz@m['v'])*(1.-h*h)
    return dict(v=dz.T@h,c=dz.sum(0),w=dh.T@x,b=dh.sum(0))

def norm(grads):
    return math.sqrt(sum((g*g).sum() for g in grads.values()))

def policy_loss(m,x,a,log_old,adv,epsilon=.18,entropy=.02,offset=None):
    z,h=forward(m,x)
    if offset is not None:z=z+offset
    diff=z-z.max(1,keepdims=True)
    log=diff-np.log(np.exp(diff).sum(1,keepdims=True))
    prob=np.exp(log)
    n=len(a)
    at=(np.arange(n),a)
    delta=log[at]-log_old
    ratio=np.exp(delta)
    minus_entropy=(prob*log).sum(1,keepdims=True)
    outside=(ratio>1+epsilon)&(adv>0)|(ratio<1-epsilon)&(adv<0)
    clipped=np.clip(ratio,1-epsilon,1+epsilon)
    loss=-np.minimum(ratio*adv,clipped*adv).mean()+entropy*minus_entropy.mean()
    dz=-prob.copy()
    dz[at]+=1.
    dz*=(-adv*ratio*~outside)[:,None]
    dz+=entropy*prob*(log-minus_entropy)
    stats=dict(kl=(ratio-1-delta).mean(),clipfrac=(abs(ratio-1)>epsilon).mean(),
               entropy=-minus_entropy.mean(),pi_loss=loss)
    return loss,back(m,x,h,dz/n),stats

def v_loss(m,x,target):
    z,h=forward(m,x)
    err=z[:,0]-target
    return (err*err).mean()/2, back(m,x,h,err[:,None]/len(x))

def adam(m,grads,s,lr,clip=.65):
    size=norm(grads)
    scale=min(1,clip/max(1e-10,size))
    s['iteration']=s.get('iteration',0)+1
    t=s['iteration']
    for key,w in m.items():
        g=grads[key]*scale
        u,v=s.setdefault(key,(np.zeros_like(w),np.zeros_like(w)))
        u*=.9
        u+=.1*g
        v*=.999
        v+=.001*g*g
        w-=lr*(u/(1-.9**t))/(np.sqrt(v/(1-.999**t))+1e-6)
    return size

def gae(rows,values,tau=.935):
    residual=0
    adv=np.zeros(len(rows))
    for i in reversed(range(len(rows))):
        g=rows[i]['g']
        delta=rows[i]['r']-values[i]
        if g:delta+=g*values[i+1]
        residual=delta+tau*g*residual
        adv[i]=residual
    return adv,adv+values

def rmsdiff(m,before):
    return math.sqrt(sum(((m[k]-v)**2).sum() for k,v in before.items()))

def model_dict(m):
    return dict(version=net.VERSION,features=net.FEATURES,actions=net.ACTIONS,
                **{k:a.tolist() for k,a in m.items()})

def dump_actor(m,p,prior=0.,heads=None):
    obj=model_dict(m)
    if heads:
        for key in ('expedition','industry','navigation','comeback','outlook','procurement','investment'):
            if key in heads:obj[key]=heads[key]
    if prior:obj['prior']=prior
    data=json.dumps(obj,allow_nan=False,separators=(',',':'))
    if p.exists() and p.read_text('utf8')!=data:raise ValueError(f"immutable policy already exists: {p}")
    if not p.exists():p.write_text(data,encoding='utf8')
    return hashlib.sha256(data.encode()).hexdigest()

def load_actor(p):
    obj=net.validate(net.expand(json.loads(Path(p).read_text('utf8'))))
    return {k:np.asarray(obj[k],dtype=np.float64) for k in 'wbvc'}

class PPO:
    def __init__(self,seed=408625,width=40):
        self.rng=np.random.default_rng(seed)
        self.actor=model(self.rng,net.WIDTH_OUT,width,.062)
        self.critic=model(self.rng,1,width,1.)
        self.a_opt={}
        self.c_opt={}
    def save(self,path):
        a={}
        for name,m,opt in [('pi',self.actor,self.a_opt),('vf',self.critic,self.c_opt)]:
            a[name+'t']=opt.get('iteration',0)
            for key,w in m.items():
                a[name+key]=w
                u,v=opt.get(key,(np.zeros_like(w),np.zeros_like(w)))
                a[name+key+'1']=u
                a[name+key+'2']=v
        a['rng']=json.dumps(self.rng.bit_generator.state)
        tmp=path.with_suffix('.tmp.npz')
        np.savez(tmp,**a)
        tmp.replace(path)
    def load(self,path):
        with np.load(path,allow_pickle=False) as state:
            for name,m,opt in [('pi',self.actor,self.a_opt),('vf',self.critic,self.c_opt)]:
                opt['iteration']=int(state[name+'t'])
                for key in m:
                    m[key]=state[name+key]
                    opt[key]=[state[name+key+'1'],state[name+key+'2']]
            self.rng.bit_generator.state=json.loads(str(state['rng']))
    def update(self,episodes,lr=.0027,entropy=.034,epochs=5,batch=192,tau=.935):
        before={k:x.copy() for k,x in self.actor.items()}
        rows=[r for episode in episodes for r in episode]
        assert rows and all(ep[-1]['g']==0 for ep in episodes)
        x=np.array([r['x'] for r in rows])
        a=np.array([r['a'] for r in rows])
        old=np.array([r['logp'] for r in rows])
        offset=None
        if any('prior' in r for r in rows):
            zeros=[0.]*net.N_OUT
            offset=np.array([net.with_prior(zeros,*r.get('prior',(0,0,0.)))for r in rows])
        values=forward(self.critic,x)[0][:,0]
        adv,returns=gae(rows,values,tau)
        stats={'steps':len(rows),'return':float(returns.mean()),'value_bias':float((values-returns).mean())}
        # Equalize total update mass per match. Otherwise a 20-minute stalemate
        # could outweigh ten short defeats.
        lengths=np.array([len(ep) for ep in episodes for _ in ep])
        weight=(len(rows)/len(episodes)/lengths)**.65
        weight/=weight.mean()
        base=np.average(adv,weights=weight)
        adv=weight*(adv-base)/(np.sqrt(np.average((adv-base)**2,weights=weight))+1e-7)
        _,_,start=policy_loss(self.actor,x,a,old,adv,entropy=entropy,offset=offset)
        if abs(start['kl'])>1.e-10:raise ValueError(('sampled from a stale policy',start))
        stop=False
        for epoch in range(epochs):
            perm=self.rng.permutation(len(rows))
            for start_idx in range(0,len(rows),batch):
                idx=perm[start_idx:start_idx+batch]
                if len(idx)<16 and start_idx>0:continue
                if not stop:
                    _,g,_=policy_loss(self.actor,x[idx],a[idx],old[idx],adv[idx],entropy=entropy,offset=offset[idx] if offset is not None else None)
                    adam(self.actor,g,self.a_opt,lr)
                _,g=v_loss(self.critic,x[idx],returns[idx])
                adam(self.critic,g,self.c_opt,min(.004,lr*1.8),1.)
            _,_,d=policy_loss(self.actor,x,a,old,adv,entropy=entropy,offset=offset)
            if d['kl']>.028:stop=True
        stats.update({k:float(v) for k,v in d.items()})
        stats.update(value_loss=float(v_loss(self.critic,x,returns)[0]),movement=rmsdiff(self.actor,before))
        assert np.isfinite(list(stats.values())).all() and stats["movement"]>0
        return stats
