"""First-generation doctrine search, with matched opponents and no player inputs."""
import lab
from openings import PAIRS
import random,sys,json,statistics
from collections import Counter

def params(seed):
    if not seed:return {}
    r=random.Random(seed+764333)
    pick=r.choice
    return dict(march=pick([8,14,22,35,44]),engineer=pick([1,2,3]),guard=pick([3,5,7]),
        raid=pick([0,1,2]),rearguard=pick([0,3,6]),counter=pick([0,1,2]),
        escort_yard=pick([0,1,2]),patience=pick([0,1]),armor=pick([0,1,2]),tower=pick([0,1,2]),
        works=pick([0,1,2]),lookout=pick([1,2,3]),cover_seconds=pick([25,45,60,85]),
        pressure=pick([0,1,2]),policy=pick([0,1,2]),sentries=pick([0,1,2]),reserve=pick([0,250,500]),
        opening=pick([1,2]),quarters=pick([0,1,2]),memory=pick([7,12,24]),jump=pick([0,0,7,14]),
        offset=pick([-4,0,5]),flank=pick([0,1,2]),eco=pick([55,85,125]),surge=pick([0,1,2]))

def panel(i):
    m,f=PAIRS[i%4]
    j=i//4
    opp=['Breaker','Breaker','Phoenix','impossible_attack','rush','Nomad'][j]
    cash=[4000,4600,6500,4000,5250,8500][j]
    return dict(map=m,f=f,side=0 if j==3 else (i+j)%2,cash=cash,rival=opp)
def score(v):
    win={'win':1,'loss':-1,'draw':0}[v['result']]
    inc,opp=v['earned']
    weight=.13*(inc-opp)/(max(inc,opp,1000))
    adv=0
    if v['curve']:
        a,b=v['curve'][-1][1:]
        diff=lambda x,y:(x-y)/max(x,y,1)
        adv=.09*diff(a[1],b[1])+.09*diff(a[4],b[4])
    return win*(1.07-.1*v['seconds']/v['job']['limit'])+weight+adv-.04*min(3,sum(v['bad'].values()))

def report(dest):
    rs=[json.loads(p.read_text("utf8")) for p in sorted(dest.glob("*.json"))]
    for group in ["all"]+[a+b for a,b in PAIRS]:
        q=[x for x in rs if group=='all'or x['job']['map']+x['job']['f']==group]
        by={}
        for r in q: by.setdefault(int(r['job']['tag'][1:3]),[]).append(r)
        lines=[]
        for g,z in by.items():
            cnt=Counter(x['result']for x in z)
            lines.append((round(statistics.mean(map(score,z)),3),g,cnt['win'],cnt['draw'],cnt['loss']))
        print(group,sorted(lines,reverse=True))
if __name__=='__main__':
    dest=lab.HERE/'runs'/'gene0'
    if 'run' in sys.argv:
        jobs=[dict(root=str(dest),tag='g%02d_%02d'%(g,i),bot=dict(module='Phoenix',params=params(g)),limit=460,ticks=10,metrics=True,**panel(i))for g in range(12)for i in range(24)]
        lab.series(jobs,6)
    report(dest)
