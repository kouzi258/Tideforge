"""Matched procurement trials with independent rival behaviour after intervention."""
import sys,random,hashlib,json,shutil
from pathlib import Path
from collections import Counter
import lab,Helm,shore8,panel8
from procurement import ARMS,FEATURES
from elites import dump

class Bot(Helm.Bot):
    def __init__(self,branch,start,**opts):
        super().__init__(**opts)
        self.branch=branch
        self.start=start
        self.reason=[]
    def select_budget(self,x):
        if self.reason or self.now<self.start:return 'normal'
        # Trigger only where a decision can still be made. The branch name
        # is never part of the recorded observations or the shared prefix.
        if self.now>=self.start+77 or not self.income:return 'normal'
        if not self.bases and not self.n('Airfield') and not self.n('Factory'):return 'normal'
        self.reason.append([self.now,'normal',x])
        return self.branch

def draft(root,seed,size):
    g=random.Random(seed+342)
    pool=list(json.loads((root/'ambushers.json').read_bytes()).values())
    cash_cases=[(4000,4000),(4001,5599),(5600,8100),(8101,12900),
                (12901,22000),(22001,50000),(4000,5800),(7100,19500)]
    for i,old in enumerate(shore8.matches(seed,size,root)):
        m=g.choice(('bay','strait','strait'))
        f=g.choice(('seawall','gale','seawall'))
        role=i%16
        cash=g.randint(*cash_cases[(i//16+5*role)%len(cash_cases)])
        t=g.choice([26,43,57,71,86,116,138,177])
        if role<4:
            opponent=('Phoenix','Breaker','impossible_full','impossible_attack')[role]
            label=opponent
        elif role<8:
            # Force a mix of static, sea, air and last-yard rotations. These
            # are generated from the ordinary public training adversary.
            fleet,wing,route=((3,0,3),(1,1,5),(0,2,0),(0,1,2))[role-4]
            opponent=panel8.probe(route=route,fleet=fleet,wing=wing,aim=g.randrange(2),
                 stance=g.randrange(4),switch=g.randint(75,170),delay=g.choice([0,0,25]),
                 push=g.randrange(3),flank=g.choice([-1,1]),escort=g.randrange(2),
                 sell=1,lure=g.randrange(2),paint=g.randrange(2))
            label='turn'+str(role-4)
            if role<7 and g.random()<.70:cash=g.randint(8500,32000)
        elif role in (8,9,14):
            challenger=g.choice(pool)
            opponent=dict(module='raider8',params=challenger['gene'])
            label='Ambush%03d'%challenger['id']
        else:opponent,label=old['rival'],old['other']
        player=dict(model=str(root/'actor.json'),frontier=2,watchpost=2,opening_plan='auto',
                  escort_yard=g.choice([0,0,2]),portfolio=g.choice([0,1,1,3,7]),
                  steering=g.choice([4,6]),safety=7,evasion=3,fencing=g.choice([1,1,2,2,3]),start=t,purchase='auto')
        native=isinstance(opponent,str) and opponent in lab.TIERS
        ticks=g.choice([10,20,20,20,20])
        horizon=g.choice([175,203,247,275,340])
        yield dict(map=m,f=f,ef=f if g.random()<.23 else lab.opposite(f),
              side=0 if native else g.randrange(2),cash=cash,rival=opponent,
              label='Procurement',other=label,ticks=ticks,limit=t+horizon,
              record=(i%31==0),metrics=True,archive=True,
              bot=dict(module='budget8',params=player))
def stage(name,actor,seed,size,workers):
    root=lab.HERE/'runs'/name
    root.mkdir(exist_ok=True)
    for a,b in [('ambushers.json','crossing/archive.json'),('actor.json',actor),('captains.json','skippers/archive.json'),('brigades.json','rivermouth/archive.json')]:
        out=root/a
        src=lab.HERE/'runs'/b
        if out.exists():assert out.read_bytes()==src.read_bytes()
        else:shutil.copyfile(src,out)
    board=list(draft(root,seed,size))
    spec=dict(seed=seed,board=board,features=list(FEATURES),arms=list(ARMS),
              engine=hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest(),
              model=hashlib.sha256((root/'actor.json').read_bytes()).hexdigest())
    if (root/'course.json').exists():assert json.loads((root/'course.json').read_text('utf8'))==spec
    else:dump(root,'course.json',spec)
    def job(i,arm):
        cue=board[i].copy()
        cue['bot']=dict(module='budget8',params=dict(**cue['bot']['params'],branch=arm))
        return dict(**cue,root=str(root/'films'),tag='p%04d_%d'%(i,ARMS.index(arm)))
    groups=[]
    stats=Counter()
    for start in range(0,size,24):
        batch=range(start,min(size,start+24))
        base=lab.series([job(i,ARMS[0])for i in batch],workers,False)
        eligible={int(q['job']['tag'][1:5]):q for q in base if q['maneuvers']}
        other=lab.series([job(i,arm)for i in sorted(eligible) for arm in ARMS[1:]],workers,False) if eligible else []
        tests={q['job']['tag']:q for q in base+other}
        for i,first in sorted(eligible.items()):
            tags=[job(i,arm)['tag'] for arm in ARMS]
            rows=[tests[k]for k in tags]
            assert all(q['maneuvers']==first['maneuvers'] for q in rows)
            # Check the prefix against the referee's frame digests on the
            # subset which keeps complete films, including decoy scenarios.
            if first['replay']:
                from turning import prefix_hash
                frame=round(first['maneuvers'][0][0]*20)
                assert len({prefix_hash(root/'films'/q['replay'],frame)for q in rows})==1
                stats['hash_checked']+=1
            stats['different_world']+=int(len({q['checksum']for q in rows})>1)
            stats['different_outcome']+=int(len({q['result']for q in rows})>1)
            for arm,q in zip(ARMS,rows):
                stats[arm+'_win']+=int(q['result']=='win')
                stats[arm+'_paid']+=sum(1 for v in q['strategy'] if v[1]=='budget-pay')
            groups.append(tags)
        dump(root,'groups.json',groups)
        dump(root,'metrics.json',dict(stats))
        print('cases',start+len(batch),'eligible',len(groups),'turns',start+len(batch)+len(groups)*(len(ARMS)-1),
              'different',stats['different_world'],stats['different_outcome'],
              'paid',[stats[a+'_paid'] for a in ARMS],'wins',[stats[a+'_win']for a in ARMS],flush=True)
if __name__=='__main__':stage(sys.argv[1],sys.argv[2],*map(int,sys.argv[3:]))
