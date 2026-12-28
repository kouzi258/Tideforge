"""One legal, paid Barracks substitution. Pure inference has no lab imports."""
import json
from functools import lru_cache
from math import dist,fsum,tanh,isfinite
import Helm,credit10

ARMS=('keep','line','engineer')
FEATURES=credit10.FEATURES[:-1]+('wants_rocket','cash_free','rocket_n','rifle_n','visible_count','ever_seen','seen_scout',
   'seen_mcv','seen_factory','seen_hauler','seen_mine','seen_rocket','enemy_distance','enemy_in_home',
   'anti_foot','station_count','staging','engineer_affordable','early','last_contact','first_power')
BASIC=('Rifle','Rocket')

def observe(bot,k,free,legal):
    x=credit10.observe(bot)[:-1]
    seen={p[0] for p in bot.roster_seen.values() if 0<=bot.now-p[2]<=30}
    contact=bot.s['enemy']
    delta=min((dist(p['at'],bot.s['home']) for p in contact),default=160.)
    elapsed=bot.now-bot._contact_at if bot._contact_at is not None else 35.
    items=[k=='Rocket',free/1800,bot.n('Rocket')/5,bot.n('Rifle')/8,len(contact)/7,bot._contact_at is not None,
      *[name in seen for name in ('Scout','MCV','Factory','Hauler','Refinery','Rocket')],
      delta/160,delta<32,bot.response=='anti-infantry',bot.supply/2,
      bot.n('Refinery')/3,'engineer'in legal,bot.now<20,elapsed/35,bool(bot.n('Plant'))]
    x.extend(round(min(1.,max(0.,float(v))),7)for v in items)
    if len(x)!=len(FEATURES):raise RuntimeError('Production feature mismatch')
    return x

def estimate(head,x):
    x=[min(3,max(-3,(v-mu)/sd))for v,mu,sd in zip(x,head['mean'],head['scale'])]
    y=[]
    for net in head['nets']:
        h=[tanh(b+fsum(a*v for a,v in zip(w,x)))for w,b in zip(net['w'],net['b'])]
        y.append(net['c'][0]+fsum(a*v for a,v in zip(net['v'][0],h)))
    mu=fsum(y)/len(y)
    return mu,(fsum((z-mu)**2 for z in y)/len(y))**.5

@lru_cache(maxsize=2)
def load_model(path):
    with open(path,encoding='utf8')as f:m=json.load(f)
    if m['version']!=1 or tuple(m['features'])!=FEATURES or tuple(m['arms'])!=ARMS:
        raise ValueError('Incompatible order model')
    width=len(FEATURES)
    if not set(m.get('masked',())).issubset(FEATURES)or not all(isfinite(m[k])for k in ('risk','floor')):
        raise ValueError('Bad order policy')
    def vector(a,n):return len(a)==n and all(isfinite(v) for v in a)
    for a in ARMS[1:]:
        h=m['heads'][a]
        if not (h['nets'] and vector(h['mean'],width) and vector(h['scale'],width) and min(h['scale'])>0):
            raise ValueError('Bad order normalization')
        for net in h['nets']:
            n=len(net['w'])
            if not (n and vector(net['b'],n) and all(vector(row,width) for row in net['w']) and
                    len(net['v'])==1 and vector(net['v'][0],n)and vector(net['c'],1)):
                raise ValueError('Bad order network')
    return m

def select(m,legal,x):
    if m.get('masked'):
        x=[0. if name in m['masked']else v for name,v in zip(FEATURES,x)]
    values={'keep':m['floor']}
    for a in ARMS[1:]:
        if a in legal:
            center,sd=estimate(m['heads'][a],x)
            values[a]=center-sd*m['risk']
    return max(values,key=values.get)

class Bot(Helm.Bot):
    def __init__(self,*,preference='keep',order_model=None,**kw):
        super().__init__(**kw)
        if preference not in (*ARMS,'learned') or (preference=='learned')!=bool(order_model):
            raise ValueError('Unknown production choice')
        self._pref=preference
        self._head=load_model(order_model)if order_model else None
        self._considered=False
        self.reason=[]
        self._rocket_paid=False
        self._rocket_pending=[]
        self._contact_at=None

    def act(self,s):
        if not self._considered and s['seconds']<55:
            if s.get('enemy'):self._contact_at=s['seconds']
            receipts=s.get('results',())
            for idx,actor in self._rocket_pending:
                if idx<len(receipts):
                    r=receipts[idx]
                    if r.get('ok')and r.get('actor')==actor and r.get('accepted',1)==1:
                        self._rocket_paid=True
        actions=super().act(s)
        if not self._rocket_paid and s['seconds']<55:
            self._rocket_pending=[(i,a['actor'])for i,a in enumerate(actions)
                                  if a.get('cmd')=='train'and a['kind']=='Rocket']
        return actions

    def window(self,b,first,hold):
        if (self.s.get('blitz') or self.crisis or self.scare or self.down or self.guard_alarm or
             self.mine_risk>.30 or self.air_risk>.38 or self.fleet_reserve or self.anti_ship or
             self.response in ('anti-air','anti-armor','anti-ship') or self.lifeline or not self._rocket_paid or
             b.get('queue') or b.get('emp') or b['id']in self.sold or not self.n('Refinery') or not self.any_yard or
             any(a.get('actor')==b['id'] and a.get('cmd')=='train'for a in self.orders)):
            return
        if self.uncovered and len(self.army)<4 and self.cash<2200:return
        if first=='Rocket' and (self.seen['Tank']+self.seen['MCV']>=2 or self.enemy_armor>1200):return
        if self.operations in (2,3,4,5) and self.standoff and self.cash<1800 and sum(
                self.n(k)for k in ('Rifle','Rocket','Marksman','Mortar'))>=9:return
        # A quote must fit after protecting the original earmarks. Ordinary
        # purchases still go through the complete unmodified Helm.buy chain.
        stats=self.ops.stats
        reserves=[hold,0]
        if not self.n('Plant'):reserves.append(stats['Plant']['cost'])
        if self.commitment:reserves.append(self.commitment.get('reserve')or 0)
        if self.shift_plan:reserves.append(self.shift_cost or 0)
        f=self.offsite.get('follow',{})
        for plan in (self.payment,self.heavy_target,self.siege_purse,f.get('bill')if f.get('secure')else None):
            if plan and not self.pending[plan]:reserves.append(stats[plan]['cost'])
        free=self.cash-max(reserves)
        def legal(kind):
            return (kind in self.s['trainable'] and stats[kind]['factory']==b['kind'] and
                    stats[kind]['cost']<=free and not self.defer_basic(kind))
        if not legal(first):return
        picks={'keep':first}
        alternate='Rifle' if first=='Rocket'else 'Rocket'
        if legal(alternate):picks['line']=alternate
        if not self.n('Engineer') and self.recruited['Engineer']==0 and self.supply<2 and legal('Engineer'):
            picks['engineer']='Engineer'
        if len(picks)>1:return picks,free

    def industry_choice(self,b,options,keep):
        keep=super().industry_choice(b,options,keep)
        if (self._considered or not 13<=self.now<55 or b['kind']!='Barracks'
                or not options or options[0]not in BASIC):return keep
        offer=self.window(b,options[0],keep)
        if not offer:return keep
        self._considered=True
        picks,free=offer
        x=observe(self,options[0],free,picks)
        arm=(select(self._head,picks,x) if self._head else
             self._pref if self._pref in picks else 'keep')
        self.reason.append([self.now,'paid-choice',arm,b['id'],picks,free,self.cash,x])
        if arm!='keep':options[:]=[picks[arm]]+[v for v in options if v!=picks[arm]]
        return keep
