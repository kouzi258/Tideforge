"""Change at most one real, unqueued waypoint. Everything later is ordinary Helm."""
from math import dist,isfinite
from functools import lru_cache
from pathlib import Path
import json
import Helm, strongpoint, evasion,screen12,tangent12
from order11 import estimate
from Phoenix import hp

ARMS=('keep','flank','screen')
FEATURES=('time','gale','enemy_gale','scout','tank','foot','rockets','speed','hp','range',
    'income','tech','under_attack','local_support','foes','fires','battery','house','age','clearance',
    'nearest_mine','original_distance','advance_original','original_margin','direct_line',
    'flank','flank_margin','flank_progress','flank_distance','flank_shift',
    'screen','screen_margin','screen_progress','screen_distance','screen_shift')
STOP=20*180
SPAN=20*12

@lru_cache(maxsize=1)
def load_model(path):
    m=json.loads(Path(path).read_text('utf8'))
    if (m['version']!=12 or tuple(m['features'])!=FEATURES or tuple(m['arms'])!=ARMS
        or set(m['heads'])!=set(ARMS[1:])):raise ValueError('Wrong maneuver model')
    for h in m['heads'].values():
        if len(h['mean'])!=len(h['scale']) or len(h['mean'])!=len(FEATURES) or not min(h['scale'])>0:
            raise ValueError('Wrong scale')
    return m

def select(m,offer):
    if not offer:return 'keep'
    scores={'keep':m['floor']}
    for a in ARMS[1:]:
        if a not in offer['menu']:continue
        mu,sd=estimate(m['heads'][a],offer['x'])
        scores[a]=mu-m['risk']*sd
    return max(scores,key=scores.get)

def features(b,s,u,key,goal,menu,forts,blocks):
    k=u['kind']
    spec=b.ops.stats[k]
    fort,center,time=forts[key]
    arcs=[(q,strongpoint.fixed_arc(b.ops.enemies,a)) for a,q,t in forts.values()]
    p=u['at']
    def near(q):return min(dist(q,pos)-r for pos,r in arcs)
    def progress(q):return (dist(p,goal)-dist(q,goal))/8
    def nearby(v):return v['ready']and not v.get('aboard')and dist(v['at'],p)<16
    own=sum(v['kind']in strongpoint.MOBILE and nearby(v)for v in s['own'])-1
    enemy=sum(nearby(v)and v['kind']not in strongpoint.WORKS for v in s['enemy'])
    q=menu['keep']
    x=[s['seconds']/180,s['faction']=='gale',s['enemy_faction']=='gale',k=='Scout',k=='Tank',
       spec['infantry'],k=='Rocket',(u.get('travel_speed')or 0)/11,hp(u),(u.get('range')or 0)/20,
       b.income/3,s['technology']/3,bool(u.get('engaged')),own/6,enemy/6,
       sum(dist(p,z)<r+5 for z,r in arcs)/3,fort in ('Citadel','Bastion'),fort=='House',
       (s['seconds']-time)/30,near(p)/6,
       min((dist(p,v['at'])for v in s['enemy']if v['kind']in ('Hauler','Refinery')),default=50)/50,
       dist(p,q)/20,progress(q),near(q)/8,evasion.route_open(b.ops,spec,p,q,blocks)]
    for name in ARMS[1:]:
        item=menu.get(name)
        x+=([1,near(item)/8,progress(item),dist(p,item)/10,dist(q,item)/16]if item else [0]*5)
    if len(x)!=len(FEATURES) or not all(isfinite(v)for v in x):raise ValueError('Feature width or value')
    return [round(min(1.,max(-1.,float(v))),7)for v in x]

def safe(b,s,u,pt,key,forts,blocks,impacts):
    if pt is None:return False
    spec=b.ops.stats[u['kind']]
    p=u['at']
    if not (2<=dist(p,pt)<=12 and b.ops.accessible(u,pt)and evasion.route_open(b.ops,spec,p,pt,blocks)):
        return False
    for kind,anchor,time in forts.values():
        r=strongpoint.fixed_arc(b.ops.enemies,kind)+.6
        before=dist(p,anchor)
        if b.segment_gap(p,pt,anchor)+.000001<min(r,before):return False
        if before<r and dist(pt,anchor)<before+.35:return False
    spec_r=evasion.body_radius(u,spec)
    return not impacts or not any(evasion.exposure(p,pt,u.get('travel_speed')or 0,spec_r,impacts,t)
                                  for t in (0.,.25,.65))

def mentions(a,uid):
    return a.get('actor')==uid or uid in a.get('units',())

def sample(s,offer):
    dt=s['tick']-offer['tick']
    u=next((v for v in s['own']if v['id']==offer['uid']),None)
    if not u:return [dt,0.,None,None,None]
    p=u['at']
    start=offer['from']
    g=offer['goal']
    return [dt,round(hp(u),7),round(dist(start,p),6),round(dist(start,g)-dist(p,g),6),
            round(dist(p,offer['anchor'])-offer['range'],6)]

class Bot(Helm.Bot):
    def __init__(self,*,relief='keep',relief_net=None,**kw):
        super().__init__(**kw)
        if relief not in (*ARMS,'conditional')or bool(relief_net)!=(relief=='conditional'):
            raise ValueError('Unknown bypass mode')
        self._fork=relief
        self._network=load_model(relief_net)if relief_net else None
        self._bypasses=None
        self.reason=[]

    def route_around(self,s,commands,c):
        if (not self.reason and s['tick']<STOP and self.s['tick']==s['tick']
            and not (self.down or self.crisis or self.scare or self.guard_alarm)):
            self._bypasses={}
            self._before=commands
        return super().route_around(s,commands,c)

    def bypass_point(self,u,post,radius,key,goal,delay,c):
        at=super().bypass_point(u,post,radius,key,goal,delay,c)
        if self._bypasses is not None and at is not None:
            self._bypasses[u['id']]=(u,key,goal,at)
        return at

    def _menu(self,s,out):
        c=self.offsite['land']
        forts=c['forts']
        blocks=None
        for i,a in enumerate(out):
            if set(a)!={'cmd','at','units'}or a['cmd']!='move'or len(a['units'])!=1:continue
            uid=a['units'][0]
            if uid not in self._bypasses:continue
            u,key,goal,original=self._bypasses[uid]
            if a['at']is not original or u['kind']not in strongpoint.MOBILE:continue
            if (uid in self.flank_locks or self.spacing_until.get(uid,0)>s['seconds']or
                self.locks.get(uid,0)>s['tick']or uid in self.post_active or uid==c.get('picket')or
                s['seconds']-c['guard'].get(uid,-999)<=3 or not u.get('ready')or
                (uid in c['garrison']and s['seconds']<=max(55 if self.big else 20,c.get('denied',-999)+12))or
                u.get('order')in strongpoint.BUSY or any(u.get(k)for k in
                ('aboard','emp','rooted','queued_orders'))):continue
            if sum(mentions(v,uid)for v in out)!=1:continue
            earlier=[v for v in self._before if mentions(v,uid)]
            if len(earlier)>1:continue
            if earlier:
                prior=earlier[0]
                if (prior['cmd']not in ('move','advance','attack')or 'actor'in prior or prior.get('queue')or
                    prior.get('units',[]).count(uid)!=1):continue
                action=prior['cmd']
            else:
                # An attack-move may span several planning ticks without issuing a
                # fresh order. Only accept the unit's explicitly reported objective.
                action=u.get('order')
                if action not in ('move','advance','attack')or uid in self.used:continue
                if action=='attack':
                    target=next((e for e in s['enemy']if e['id']==u.get('target')and e.get('in_vision',True)),None)
                    if not target or dist(target['at'],goal)>.01:continue
                elif not u.get('dest')or dist(u['dest'],goal)>.01 or dist(u['at'],goal)<1:continue
            if blocks is None:
                blocks=evasion.structures(s,self.ops)
                shots=evasion.dangers(s)
            menu={'keep':list(original)}
            for arm,mod in [('flank',tangent12),('screen',screen12)]:
                p=mod.choose(self,s,u,key,goal,original,blocks)
                if not safe(self,s,u,p,key,forts,blocks,shots)or any(dist(p,q)<2 for q in menu.values()):continue
                menu[arm]=list(p)
            if len(menu)==1:continue
            fort,anchor,_=forts[key]
            return dict(tick=s['tick'],uid=uid,kind=u['kind'],index=i,work=fort,fort=key,prior=action,continued=not bool(earlier),
                        anchor=list(anchor),goal=list(goal),range=strongpoint.fixed_arc(self.ops.enemies,fort),
                        menu=menu,x=features(self,s,u,key,goal,menu,forts,blocks),**{'from':list(u['at'])})

    def act(self,s):
        self._bypasses=None
        out=super().act(s)
        if self.reason:
            _,_,q,_,post=self.reason[0]
            dt=s['tick']-q['tick']
            if dt<=SPAN and (dt==2 or dt%10==0):
                post.append(sample(s,q))
            return out
        if not self._bypasses:return out
        q=self._menu(s,out)
        self._before=None
        self._bypasses=None
        if q is None:return out
        name=select(self._network,q)if self._network else self._fork
        if name not in q['menu']:name='keep'
        self.reason.append([s['seconds'],'ground-choice',q,name,[sample(s,q)]])
        if name!='keep':
            out=list(out)
            i=q['index']
            out[i]=dict(out[i],at=q['menu'][name])
        return out
