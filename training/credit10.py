"""A short-lived purchase decision, only through the regular Helm budget API."""
from functools import lru_cache
from math import fsum,tanh,log1p
import json
import Helm,procurement

ARMS=tuple(procurement.ARMS)
assert ARMS==('normal','counter','column','wing','recon','expand')
FEATURES=('time','starting','on_hand','cash_4700','income','faction','adversary','coast','trade','army','disadvantage',
          'opponent_budget','seen_spend','intel_age','armor','foot','anti_air','holdings','air','sea','danger',
          'tanks','has_factory','has_airfield','infantry_cost','ore','power','technology','scouting','second')
def observe(b):
    e=b.estimate
    total=sum(b.ops.stats[u['kind']]['cost']*u['hp']/max(1,u['max_hp'])for u in b.army)
    other=e['ground']+e['planes']+e['ships']
    # No access to the rival script, true enemy cash or global unit lists.
    log=lambda x:log1p(max(0,x)/1200)/3.8
    items=[b.now/145,(b.s.get('starting_cash',4000)-4000)/46000,log(b.cash),min(1,b.cash/4700),b.income/3,
           1 if b.gale else -1,1 if b.s['enemy_faction']=='gale'else -1,int(b.remote or b.maritime),
           (b.wealth['kills']-b.wealth['losses'])/9,total/9800,(other-total)/(total+other+1800),log(e['bank']),
           log(e['spent']),e['stale']/54,b.enemy_armor/2400,b.enemy_foot/1800,b.aa_value/2100,e['fort']/2400,
           b.air_risk,b.fleet_risk,b.local_force/4200,b.n('Tank')/4,float(bool(b.n('Factory'))),
           float(bool(b.n('Airfield'))),b.line_value/2700,float(bool(b.mine_hint)),b.spare_power/25,
           (b.s['technology']-1)/2,b.sight,float(b.now>=62)]
    assert len(items)==len(FEATURES)
    return [round(min(1.,max(-1.,v)),7)for v in items]
@lru_cache(maxsize=4)
def load(filename):
    with open(filename,encoding='utf8')as file:m=json.load(file)
    if tuple(m['features'])!=FEATURES or tuple(m['arms'])!=ARMS or m['version']!=1:
        raise ValueError('Wrong purchase network')
    return m
def score(m,values):
    x=[min(3,max(-3,(v-mu)/s))for v,mu,s in zip(values,m['mean'],m['scale'])]
    results=[[]for _ in ARMS[1:]]
    for net in m['ensemble']:
        h=[tanh(b+fsum(a*v for a,v in zip(row,x)))for b,row in zip(net['b'],net['w'])]
        for items,b,row in zip(results,net['c'],net['v']):
            items.append(b+fsum(a*v for a,v in zip(row,h)))
    out=[]
    for items in results:
        mu=fsum(items)/len(items)
        out.append((mu,(fsum((v-mu)**2 for v in items)/len(items))**.5))
    return out
def decide(scores,floor,risk):
    z=[floor]+[a-cost*risk for a,cost in scores]
    return ARMS[max(range(len(z)),key=z.__getitem__)]

class Bot(Helm.Bot):
    def __init__(self,*,quote=None,window=None,treasury=None,second_quote=False,wait_for_contact=False,**opts):
        super().__init__(**opts)
        if quote is not None:
            assert quote in ARMS and window in (28,62) and not treasury
        self._forced_quote=quote
        self._date=window if quote else (62 if wait_for_contact else 28)
        self._policy=load(treasury) if treasury else None
        self._new_quote=bool(second_quote)
        self._offered_quotes=set()
        self.reason=[]

    def select_budget(self,x):
        normal=super().select_budget(x)
        if self._forced_quote is None and self._policy is None:return normal
        if self.s.get('blitz') or normal!='normal' or not self._date<=self.now<145:return normal
        slot=int(self.now>=62)
        if self._date==28 and slot and not self._new_quote:return normal
        if self._offered_quotes and (not self._new_quote or slot in self._offered_quotes):return normal
        self._offered_quotes.add(slot)
        values=observe(self)
        if self._forced_quote is not None:
            which=self._forced_quote
        else:
            policy=self._policy
            scores=score(policy,values)
            which=decide(scores,policy['floor'],policy['risk'])
        self.reason.append([self.now,'finance',which,values])
        return which
