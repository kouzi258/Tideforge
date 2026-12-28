"""Additional MAP-Elites opponent family. A genome maps circumstances to options,
not to a recorded sequence of actions. All opponents play by the same observation rules."""
import Helm
from helm_net import MACRO, RECON
from math import dist
from Phoenix import heading
DOM=dict(opening_move=range(6),pivot=range(6),fallback=range(6),finish_move=range(6),
         scout=range(4),second=range(4),reserve_level=(550,1300,2500,4700),
         haste=(3,9,16,27,38),react=(0,1),positioning=range(4),wing_watch=range(4),
         shelter=(0,1,2),force_size=(2,3,5,7),pioneer=(1,2,3),expansion=(44,66,88,127))
PANEL=[('bay','gale',4000,'Phoenix',1),('strait','seawall',4000,'Breaker',0),
       ('strait','gale',6147,'Phoenix',1),('bay','seawall',13152,'impossible_full',0),
       ('strait','seawall',21246,'impossible_attack',0),('bay','gale',50000,'Breaker',0)]
def random_genome(r):
    return {k:r.choice(d) for k,d in DOM.items()}

class Bot(Helm.Bot):
    def __init__(self,**g):
        super().__init__(model='off')
        self.genes=g
        self.moved_out=False
        self.goal_open=None
        self.reason=[]

    def pick_plan(self):
        g=self.genes
        adversary=self.estimate
        if self.down or (self.local_force>=1500 and self.local_force>len(self.cover)*310):
            i=g['fallback']
        elif self.now<80 and (self.cash<g['reserve_level'] or self.now<34):i=g['opening_move']
        elif self.now>245 or self.ops.visited and not self.hold and self.forward>4:i=g['finish_move']
        else:i=g['pivot']
        if g['react'] and (self.anti_ship if hasattr(self,'anti_ship') else self.fleet_risk>.5):i=4
        self.posture=i
        self.intent=g['scout'] if adversary['stale']>44 or self.now<60 else g['second']
        self.last_choice=self.now
        self.next_choice=self.now+20
        self.explain('decision',MACRO[i]+'+'+RECON[self.intent])

    def map_orders(self):
        super().map_orders()
        g=self.genes
        self.cfg.update(march=g['haste'], guard=g['force_size'], quarters=g['shelter'],
                        engineer=g['pioneer'],eco=g['expansion'],escort_yard=g['wing_watch'])
        if self.now>=g['haste'] and not self.push:
            self.push=True
            self.march_time=self.now
        self.do_expand=self.income<3 and (self.now>g['expansion'] or self.cash>6500) and not self.scare

    def deploy(self):
        if self.now>40 or not self.genes['positioning'] or self.count['Base'] or self.moved_out:
            return super().deploy()
        if self.goal_open is None:
            style=self.genes['positioning']
            home=self.s['home']
            goals=sorted(self.s['mines'],key=lambda m:dist(m['pad'],home))
            if style==1:
                p=min(self.ops.book['towns'],key=lambda z:dist(home,z))
                self.goal_open=heading(p,home,10)
            else:
                m=next(m for m in goals if m['sea']) if style==2 else goals[1]
                self.goal_open=heading(m['pad'],home,11)
        mcv=next((v for v in self.live if v['kind']=='MCV'),None)
        if not mcv or dist(mcv['at'],self.goal_open)<4:
            self.moved_out=True
            return super().deploy()
        self.read_front()
        self.move(mcv,self.goal_open,'move',.7)
