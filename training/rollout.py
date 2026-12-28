"""Seat-local sampler. Reward construction runs only once the game has ended."""
import math, random
import helm_net as net

class Sample:
    def __init__(self,seed):
        self.rng=random.Random(seed)
        self.rows=[]
    def __call__(self,x,logits,s,prior=None):
        prob=net.probabilities(logits)
        action=self.rng.choices(range(net.N_OUT),weights=prob)[0]
        e=s['economy']
        self.rows.append(dict(t=s['seconds'],x=x,a=action,logp=math.log(prob[action]),
                              k=e['kills'],l=e['losses'],online=e['online']))
        if prior:self.rows[-1]['prior']=prior
        return action

def frame_potential(a,b):
    # Only for post-game evaluation and targets. No access from either policy.
    def vs(v,w,base):return (v-w)/(base+v+w)
    return (.18*vs(a[1],b[1],2100)+.17*vs(a[4],b[4],3400)+.12*vs(a[0],b[0],3500)
           +.09*vs(a[2],b[2],1)+.065*vs(a[3],b[3],1)+.029*(a[6]-b[6]))

def trajectories(samples,report):
    rows=samples.rows
    curve=report['curve']
    def feature(row,k):return row['x'][net.FEATURES.index(k)]
    def potential(row):
        t=row['t']
        trad=.105*math.tanh((row['k']-row['l'])/7)
        future=0
        if curve:
            frame=min(curve,key=lambda c:abs(c[0]-t))
            future=frame_potential(frame[1],frame[2])
        return (future+trad+.066*feature(row,'income')+.057*feature(row,'army')+
                .033*feature(row,'tech')-.03*(not row['online'])-.032*feature(row,'scout_stale')
                +.068*feature(row,'intel_balance')+.022*feature(row,'detection')
                -.04*feature(row,'production_age')-.021*feature(row,'economy_age'))
    end=report['seconds']
    p=[potential(row) for row in rows]
    winner={'win':1.,'loss':-1.,'draw':0.}[report['result']]
    final=.5*frame_potential(*curve[-1][1:]) if curve else 0.
    if winner==0:
        a,b=report['earned']
        k,l=report['kills']
        score=-.16+final+.13*(a-b)/(a+b+2400)+.065*math.tanh((k-l)/12)
    else:score=winner*(1.08-.11*min(1,end/report['job']['limit']))
    for i,row in enumerate(rows):
        terminal=(i==len(rows)-1)
        dt=(end if terminal else rows[i+1]['t'])-row['t']
        gamma=.972**(max(1,dt)/24)
        # Potential is terminal-zero to avoid rewarding deliberate stalling.
        r=(score if terminal else gamma*p[i+1])-p[i]
        row.update(dt=dt,r=r,g=0. if terminal else gamma)
    return rows
