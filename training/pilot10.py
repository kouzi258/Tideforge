"""Small optional decision head. Its only inputs are observable before the order.

An experiment can replace a single macro choice. During play the weights and all
thresholds are frozen. There are no episode IDs, rival names or training files in
the policy. The baseline may replan on the very next alert.
"""
from math import tanh,log1p,fsum
from functools import lru_cache
import json
import helm_net as net
from Helm import Bot as Helm
OPTIONS=('current','screen','prospect','industry','recon')
BANDS=('start','contact','middle')
COMMON=('funds','reserve','bank','money_log','low','left','faction','opponent','span',
        'progress','trade','force','threat','static','mine','home','supply','alarm',
        'has_air','has_factory','shield','edge','notice','detection','charted','pressure',
        'air','transport','scouting','tech','industry','debt','repair','confidence')
def clamp(x):return max(-1.,min(1.,float(x)))

def encode(b):
    # Clip immediately spendable funds more softly than the older policy.
    s=b.s
    cash=s.get('starting_cash',4000)
    own=b.wealth
    enemy=b.estimate
    count=b.count
    money=b.cash
    diff=own['kills']-own['losses']
    risk=enemy['planes']+enemy['ships']
    power=sum(b.ops.stats[u['kind']]['cost']*u['hp']/max(u['max_hp'],1)
              for u in b.army if u['kind'] in b.ops.stats)
    observed=enemy['ground']+risk
    v=[(cash-4000)/46000,money/50000,enemy['bank']/50000,
       log1p(max(0,money)/1400)/3.61,float(money<5200),1. if s['home'][0]<0 else -1.,
       1. if b.gale else -1.,1. if s['enemy_faction']=='gale' else -1.,1. if b.big else -1.,
       b.now/170,diff/13,power/14000,observed/13000,enemy['fort']/2800,
       b.income/3,b.local_force/3700,b.supply/2,float(b.scare or b.down),
       count['Airfield']/2,count['Factory']/2,b.mine_risk,(power-observed)/(power+observed+2400),
       enemy['stale']/80,b.sight,len(b.ops.sites)/6,float(b.posture==0),b.air_risk,b.fleet_risk,
       float(b.intent==1),s['technology']/3,float(b.posture==5),b.shock/3400,b.wound/1500,b.readiness]
    assert len(v)==len(COMMON)
    return [clamp(x)for x in v]

@lru_cache(maxsize=8)
def load_table(path):
    with open(path,encoding='utf8')as f:policy=json.load(f)
    if (policy['revision']!=1 or tuple(policy['features'])!=COMMON or tuple(policy['options'])!=OPTIONS):
        raise ValueError('Invalid secondary policy')
    return policy
def estimate(model,values):
    x=[max(-3.,min(3.,(values[k]-m)/d))for k,m,d in zip(model['which'],model['mean'],model['scale'])]
    scores=[[] for _ in OPTIONS[1:]]
    for netw in model['nets']:
        def layer(inputs,weights,bias):
            return [b+fsum(a*v for a,v in zip(row,inputs))for b,row in zip(bias,weights)]
        h=[tanh(z)for z in layer(x,netw['w'],netw['b'])]
        for k,z in enumerate(layer(h,netw['v'],netw['c'])):scores[k].append(z)
    result=[]
    for items in scores:
        mu=fsum(items)/len(items)
        sd=(fsum((z-mu)**2 for z in items)/len(items))**.5
        result.append([mu,sd])
    return result
def resolve(policy,stage,values,threshold=None,risk=None):
    model=policy['stages'].get(stage)
    if not model:return 'current',[]
    scores=estimate(model,values)
    floor=policy['threshold']if threshold is None else threshold
    caution=policy['risk']if risk is None else risk
    # Require the learned option to clear both an effect and uncertainty cost.
    z=[floor]+[mean-caution*dev for mean,dev in scores]
    return OPTIONS[max(range(len(z)),key=z.__getitem__)],scores

class PilotMixin:
    def __init__(self,*args,trial=None,when=None,pilot=None,threshold=None,caution=None,
                 enabled=BANDS,diagnostic=False,**kwargs):
        if trial is not None and (trial not in OPTIONS or when not in BANDS or pilot is not None):
            raise ValueError('Invalid trial choice')
        super().__init__(*args,**kwargs)
        self._controlled=trial
        self._when=when
        self._guide=load_table(pilot) if pilot else None
        self._threshold=threshold
        self._risk=caution
        self._enabled=tuple(enabled)
        self._flag=diagnostic
        self._offered=set()

    def _stage(self):
        if self.now==0:return 'start'
        if self.now>=112:return 'middle'
        if self.now>=36 and (self.now>=68 or self.ops.sites or self.estimate['spent']>0):return 'contact'

    def pick_plan(self):
        previous,since=self.posture,self.stance_since
        i=len(self.reasons)
        super().pick_plan()
        if self.s.get('blitz') or not (self._controlled or self._guide):return
        stage=self._stage()
        if stage not in self._enabled or stage in self._offered:return
        if self._controlled and stage!=self._when:return
        self._offered.add(stage)
        x=encode(self)
        if self._controlled:
            choice=self._controlled
            scores=[]
        else:choice,scores=resolve(self._guide,stage,x,self._threshold,self._risk)
        original=(self.posture,self.intent,self.sail_order)
        if choice=='recon':
            self.intent=net.RECON.index('production') if self.intent!=0 else net.RECON.index('economy')
        elif choice!='current':
            self.posture=net.MACRO.index(choice)
            self.stance_since=since if self.posture==previous else self.now
        # A full ordinary log must not censor a selected intervention. Extra
        # rows here are experiment-only. They are appended after the action.
        if self._flag and len(self.reasons)==i:
            self.reasons.append([self.now,'decision',None,self.cash,int(self.estimate['spent']),
               int(self.estimate['bank']),round(self.estimate['stale']),round(self.estimate['dark'],2),round(self.local_force)])
        if len(self.reasons)>i and self.reasons[i][1]=='decision':
            rec=self.reasons[i]
            rec[2]=net.MACRO[self.posture]+'+'+net.RECON[self.intent]+'+'+self.sail_order
            if self._flag:
                rec.append(dict(pilot=stage,source=list(original),choice=choice,x=x,scores=scores))

class Bot(PilotMixin,Helm):
    pass
