"""Only the first eligible assault route can change. Inputs come from this seat."""
from functools import lru_cache
from math import isfinite,dist
import json
import Helm,reading15,anchorage15
from order11 import estimate
FEATURES=tuple(reading15.FEATURES)
ACTIONS=('gate','coast')
@lru_cache(maxsize=3)
def load_model(path):
    with open(path,encoding='utf8')as f:q=json.load(f)
    if q['version']!=15 or tuple(q['features'])!=FEATURES or len(q['head']['nets'])!=24:raise ValueError('Invalid relocation policy')
    return q
def take(model,offer):
    if not offer:return False
    avg,sd=estimate(model['head'],offer['x'])
    assert isfinite(avg)and isfinite(sd)
    return avg-model['risk']*sd>model['floor']
class Bot(Helm.Bot):
    def __init__(self,route_choice='original',course_model=None,**kw):
        super().__init__(**kw)
        assert route_choice in ('original','divert','adaptive')
        assert (route_choice=='adaptive')==bool(course_model)
        self._route_choice=route_choice
        self._course_network=load_model(course_model)if course_model else None
        self.reason=[]
    def motion_log(self,verb,*args):
        super().motion_log(verb,*args)
        if verb=='transfer'and self.reason and self.now==self.reason[0][0]:
            assert len(self.reason[0])==4
            self.reason[0].append(list(args))
    def propose_move(self,yard,plan):
        target=super().propose_move(yard,plan)
        if (self.reason or target not in ACTIONS or not 18<=self.now<180 or
               self.s.get('blitz') or yard['kind']!='Base'or not self.income or not self.refs):
            return target
        option=anchorage15.offer(self,yard,plan,target)
        if not option:return target
        mine=self.mines[option['mine']]
        assert not mine['sea']and not any(r['mine']==option['mine']for r in self.refs)
        point=list(option['point'])
        assert 6<=dist(point,mine['pad'])<=27 and dist(yard['at'],point)>6
        x=reading15.features(self,yard,plan,target,option)
        assert len(x)==len(FEATURES)and all(isfinite(v)for v in x)
        info=dict(tick=round(self.now*20),uid=yard['id'],funds=int(self.cash),active=int(self.income),
          origin=list(yard['at']),action=target,raid=list(plan['raid']),pad=list(mine['pad']),
          mine=option['mine'],point=point,x=list(x),prospect=option)
        yes=self._route_choice=='divert' or (self._route_choice=='adaptive'and take(self._course_network,info))
        self.reason.append([self.now,'course-choice',info,yes])
        if not yes:return target
        plan.update(farm=info['mine'],expansion=point)
        return 'extend'
