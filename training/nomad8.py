"""Six-way matched intervention, once per simulated position.

A full opening may test a first movement before deploying. A later probe waits
for the first safe yard with free queues after its assigned observation time.
The bot can abort when it actually sees superior force on the route. These
episodes are independent of player matches and held-out test opponents.
"""
from pathlib import Path
from collections import Counter
import hashlib,json,os,random,sys,shutil
import lab,Helm,shore8
from navigation import ARMS,FEATURES,features
from elites import dump

class Bot(Helm.Bot):
    def __init__(self,branch,**opts):
        super().__init__(**opts)
        self.branch=branch
        self.reason=[]
    def propose_move(self,yard,plan):
        if self.reason:raise RuntimeError('repeated intervention')
        self.reason.append([self.now,'stay',features(self,yard,plan)])
        return self.branch

def draft(root,seed,size):
    r=random.Random(seed+471)
    for i,case in enumerate(shore8.matches(seed,size,root)):
        f=r.choice(['seawall','gale'])
        cash=r.choice([4000,4000,r.randint(4001,5300),r.randint(5300,7850),r.randint(7000,13000),
                    r.randint(13500,50000),50000,r.randint(4001,49999)])
        if i%15 in (11,12,13):
            rival=r.choice(['Roller','Nomad','Breaker','rush','Phoenix','impossible_full','impossible_attack'])
            case['rival']=case['other']=rival
            if rival in lab.TIERS:case['side']=0
        actor=r.choice(['off','off','p020.json','p032.json','p040.json'])
        stage=r.choice([0,0,0,16,21,26,31,37,49,55,76,93,120,150,180])
        params=dict(model=str(root/actor) if actor!='off' else actor,
                    escort_yard=0,frontier=2,watchpost=2,opening_plan=r.choice(['free','auto','picket','workshop']),
                    development=r.choice([0,0,1]),move_time=stage,stop_after=1)
        case.update(map=r.choice(['strait','bay']),cash=cash,f=f,ef=lab.opposite(f) if r.random()<.75 else f,
                    delay=r.choice([0,0,0,0,0,4,11,17]) if stage else 0,ticks=r.choice([10,10,20,20,20,20]),
                    record=(i%23==0 or i<18),label='Mobile',limit=570,
                    bot=dict(module='nomad8',params=params))
        yield case

def stage(name,seed,size,workers):
    root=lab.HERE/'runs'/name
    root.mkdir(exist_ok=True)
    for fn,src in [('captains.json','skippers/archive.json'),('brigades.json','rivermouth/archive.json')]:
        if not (root/fn).exists():shutil.copyfile(lab.HERE/'runs'/src,root/fn)
    for count in (20,32,40):
        fn='p%03d.json'%count
        if (root/fn).exists():continue
        record=json.loads((lab.HERE/'runs/helmsman'/('actor%03d.json'%count)).read_text('utf8'))
        record['expedition']=json.loads((lab.HERE/'runs/dockpilot/model.json').read_text('utf8'))
        record['industry']=json.loads((lab.HERE/'runs/dockmaster0/model.json').read_text('utf8'))
        dump(root,fn,record)
    board=list(draft(root,seed,size))
    spec=dict(seed=seed,board=board,features=list(FEATURES),arms=list(ARMS),
              engine=hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest())
    if (root/'course.json').exists():assert json.loads((root/'course.json').read_text('utf8'))==spec
    else:dump(root,'course.json',spec)
    def job(i,arm):
        base=board[i].copy()
        base['bot']=dict(module='nomad8',params=dict(**base['bot']['params'],branch=arm))
        return dict(**base,root=str(root/'films'),tag='n%04d_%d'%(i,ARMS.index(arm)))
    groups=[]
    for wave in range(0,size,32):
        panel=range(wave,min(size,wave+32))
        first=lab.series([job(i,'stay')for i in panel],workers,False)
        passed=[int(q['job']['tag'][1:5])for q in first if q['maneuvers']]
        remaining=lab.series([job(i,a)for i in sorted(passed) for a in ARMS[1:]],workers,False)
        rows={r['job']['tag']:r for r in first+remaining}
        pairs=[]
        for i in sorted(passed):
            names=[job(i,a)['tag']for a in ARMS]
            games=[rows[n]for n in names]
            assert all(games[0]['maneuvers']==g['maneuvers'] for g in games),names
            pairs.append(names)
        groups.extend(pairs)
        dump(root,'groups.json',groups)
        print('screened',wave+len(panel),'paired',len(groups),'informative',sum(len(set(rows[n]['result'] for n in g))>1 for g in pairs),
              Counter(e[1] for r in remaining for e in r['navigation']),flush=True)
    print('done',len(groups),flush=True)

if __name__=='__main__':stage(sys.argv[1],*map(int,sys.argv[2:]))
