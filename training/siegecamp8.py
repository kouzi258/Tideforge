"""Standard economy heavy siege. A long-arc alarm matters only when the
opponent can actually produce, protect and fire an expensive gun.
"""
import os,sys,random,json
from collections import Counter
from math import dist
import lab,panel8,turning,turncoat8,develop8
from elites import dump

ROOT=lab.HERE/'runs'
def read(p):return json.loads(p.read_bytes())

class Bot(turncoat8.Bot):
    def __init__(self,**opts):
        super().__init__(**opts)
        self.seen_battery=set()
    def act(self,s):
        commands=super().act(s)
        guns=[u for u in s['own'] if u['kind']=='Bombard' and u.get('ready')]
        if not guns:return commands
        def record(tag):
            if tag in self.seen_battery:return
            self.reason.append([s['seconds'],tag])
            self.seen_battery.add(tag)
        record('first-gun')
        for gun in guns:
            if gun.get('fired_ago',100)<.11:record('direct-fire')
            if gun['order']=='salvo':record('salvo')
            cover={u['kind']for u in s['own'] if u['ready'] and dist(u['at'],gun['at'])<26}
            if 'Sentinel'in cover and cover&{'Tank','Flak'}:record('protected')
        return commands

def roster(seed):
    r=random.Random(seed)
    for i in range(32):
        f=('seawall','gale')[i//2%2]
        p=dict(lead=('screen','patrol','garrison','artillery')[(i//4+i)%4],follow='heavy',
               trigger='timeout',start=r.choice((32,45,59)),policy=0,cover=r.choice((1,2)),
               depart=0,route='stay',landing='land',pressure=r.choice((0,2)),launch=20)
        yield dict(map='bay'if i%2 else 'strait',f=f,ef=f if i//8==1 else lab.opposite(f),
                  side=i//4%2,cash=r.randint(17300,50000),other='Heavy',rival=dict(module='siegecamp8',params=p),
                  ticks=2 if (i//4+i)%3==0 else 5,limit=600)

def run(name='siegecamp',seed=518912):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    folder=develop8.freeze(name)
    actor='exp8/hg.json:resist-off'
    board=list(roster(int(seed)))
    scripts={s:develop8.digest(lab.HERE/(s+'.py')) for s in
        ('lab','panel8','turning','turncoat8','soundings8','wake8','siegecamp8')}
    lock=dict(board=board,actor=actor,scripts=scripts)
    if (folder/'course.json').exists():assert read(folder/'course.json')==lock
    else:dump(folder,'course.json',lock)
    data=folder/'films'
    opts=panel8.variants(actor)['params']
    tasks=[dict(j,tag=f'g{i:03}_{k}',label='Helm',archive=True,record=True,metrics=True,root=str(data),
            bot=dict(module='wake8',params=dict(opts,evasion=k)))for i,j in enumerate(board)for k in (3,27)]
    pairs={v['job']['tag']:v for v in lab.series(tasks,2,False)}
    summary=[Counter(),Counter()]
    changes=[]
    for i,j in enumerate(board):
        a,b=(pairs[f'g{i:03}_{k}']for k in (3,27))
        for row,count in zip([a,b],summary):
            activity={v[1] for v in row['opposing_maneuvers']}
            count.update({'n':1,row['result']:1,'ordered':int('Bombard'in activity),'ready':int('first-gun'in activity),
               'fired':int(bool({'direct-fire','salvo'}&activity)),'protected':int('protected' in activity),
               'alerted':int(bool(row['maneuvers'][0])),'rejected':sum(row['bad'].values())})
        n,t=b['maneuvers']
        if n:
            tick=round(t*20)
            assert len({turning.prefix_hash(data/q['replay'],tick)for q in (a,b)})==1
            changes.append([i,t,n,a['result'],b['result']])
        else:assert a['checksum']==b['checksum'],i
    dump(folder,'summary.json',dict(counts=summary,changes=changes))
    print(summary,changes,flush=True)
if __name__=='__main__':run(*sys.argv[1:])
