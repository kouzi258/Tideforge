"""Paired one-step option intervention, frozen before the match.
The commander proposes an expedition only after the same economic and sight checks
that govern normal play. The choice is changed in that instant and nowhere earlier.
"""
import math, json,sys,random,os,hashlib,shutil
from pathlib import Path
from collections import Counter
import lab,Helm,sea_value
from littoral import ROLES
from elites import dump
from panel8 import probe

class Bot(Helm.Bot):
    def __init__(self,branch='none',**kw):
        super().__init__(**kw)
        self.branch=branch
        self.reason=[]
    def choose_expedition(self,mode):
        if self.reason:return 'none'
        # Deliberately exclude the intervention label from the decision context.
        x=sea_value.encode(self)
        self.reason.append([self.now,mode,x])
        return self.branch

def matches(seed,size,root):
    r=random.Random(seed)
    samples=[]
    pool=json.loads((root/'captains.json').read_text('utf8'))
    other=json.loads((root/'brigades.json').read_text('utf8'))
    for i in range(size):
        cash=r.randint(*r.choice([(6750,14200),(8500,18400),(12000,29000),(16500,50000),(23870,50000)]))
        if i%14==13:cash=r.randint(4000,6900)
        game=r.choice(['strait','strait','strait','bay','bay'])
        f=r.choice(['gale','seawall'])
        ef=lab.opposite(f) if r.random()<.74 else f
        tier=i%13
        if tier<6:
            op=['impossible_full','impossible_attack','Phoenix','Breaker','Phoenix','impossible_full'][tier]
            name=op
        elif tier<9:
            opponent=r.choice(list(pool.values()))
            op=dict(module='lineup',params=opponent['gene'])
            name='Captain'+str(opponent['id'])
        elif tier<10:
            opponent=r.choice(list(other.values()))
            op=dict(module='challenger',params=opponent['gene'])
            name='Raider'+str(opponent['id'])
        elif tier==10:
            op=probe(route=r.choice([0,2,3,4,5]),aim=r.randrange(2),fleet=r.randrange(4),wing=r.randrange(3),
                     stance=r.randrange(4),sell=1,push=r.randrange(3),switch=r.randrange(63,133))
            name='Combined'
        else:
            op=dict(module='Helm',params=dict(model='off',transport=r.choice(ROLES),
                            fixed=r.choice([0,1,2,3,4,5,-1]),embark_at=r.choice([20,45])))
            name='Fleet'
        actor=r.choice(['off','off','actor005.json','actor012.json','actor020.json'])
        params=dict(embark_at=r.choice([21,26,35,40,40,52,65,82,98]),model=str(root/actor) if actor!='off' else actor)
        side=0 if isinstance(op,str) and op in lab.TIERS else r.randrange(2)
        samples.append(dict(map=game,f=f,ef=ef,side=side,cash=cash,rival=op,other=name,label='Experiment',
                       ticks=r.choice([10,20,20,20]),limit=504,record=i%31==0,
                       bot=dict(module='shore8',params=params)))
    return samples

def batch(name,seed,size,workers):
    root=lab.HERE/'runs'/name
    root.mkdir(exist_ok=True)
    for dst,src in [('captains.json','skippers/archive.json'),('brigades.json','rivermouth/archive.json')]+[
         ('actor%03d.json'%x,'admiral/actor%03d.json'%x) for x in (5,12,20)]:
        if not (root/dst).exists():shutil.copyfile(lab.HERE/'runs'/src,root/dst)
    board=matches(seed,size,root)
    spec=dict(seed=seed,board=board,features=list(sea_value.FEATURES),engine=hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest())
    if (root/'course.json').exists():assert json.loads((root/'course.json').read_text('utf8'))==spec
    else:dump(root,'course.json',spec)
    def job(i,arm):
        case=board[i].copy()
        case['bot']=dict(module='shore8',params=dict(**case['bot']['params'],branch=arm))
        return dict(**case,root=str(root/'films'),tag='p%04d_%d'%(i,ROLES.index(arm)))
    manifest=[]
    for stage in range(0,size,48):
        panel=list(range(stage,min(size,stage+48)))
        starts=lab.series([job(i,'none') for i in panel],workers,False)
        lookup={int(r['job']['tag'][1:5]):r for r in starts if r['maneuvers']}
        print('screened',stage+len(panel), 'eligible',len(lookup),flush=True)
        variants=[job(i,a) for i in sorted(lookup) for a in ROLES[1:]if a!='island' or board[i]['map']=='strait']
        cases=lab.series(variants,workers,False)
        groups={i:[row['job']['tag']] for i,row in lookup.items()}
        for r in cases:
            i=int(r['job']['tag'][1:5])
            assert r['maneuvers']==lookup[i]['maneuvers'],r['job']['tag']
            groups[i].append(r['job']['tag'])
        manifest.extend([sorted(groups[k])for k in sorted(lookup)])
        dump(root,'pairs.json',manifest)
        print('paired',len(manifest),sum(map(len,manifest)),Counter(y[1] for q in cases for y in q['transport']),flush=True)
    print('complete',size,'eligible',len(manifest),flush=True)
if __name__=='__main__':batch(sys.argv[1],*map(int,sys.argv[2:]))
