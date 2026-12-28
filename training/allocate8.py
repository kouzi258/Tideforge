"""Contextual allocation as a seven-arm matched experiment.

There is one monetary intervention per sibling game. The information and game
clock at that instant must match for all alternatives. A separate neural net
learns relative game value from returns. No engine state is provided to the net.
"""
from pathlib import Path
from collections import Counter
import hashlib,json,os,random,sys,shutil
import lab,Helm,shore8
from options8 import ARMS,FEATURES,context,reference
from elites import dump

class Bot(Helm.Bot):
    def __init__(self,branch,**opts):
        super().__init__(**opts)
        self.branch=branch
        self.reason=[]
    def propose(self):
        if self.reason:raise RuntimeError('economic opening repeated')
        self.reason.append([self.now,reference(self),context(self)])
        return self.branch

def draft(root,seed,size):
    rng=random.Random(seed+9119)
    for i,case in enumerate(shore8.matches(seed,size,root)):
        f=rng.choice(['seawall','seawall','seawall','gale','gale'])
        key=rng.randrange(10)
        cash=(rng.randint(4000,4999)if key==0 else rng.randint(5050,7150)if key==1 else
             rng.randint(7151,10800)if key<=3 else rng.randint(10801,19000)if key<=5 else
             rng.randint(19001,50000)if key<=8 else rng.choice([4000,50000]))
        if i%7==0:
            case['rival']=rng.choice(['Roller','Nomad','harbor','rush','Phoenix','Breaker'])
            case['other']=case['rival']
        actor=rng.choice(['off','off','off','p012.json','p020.json','q020.json'])
        params=dict(model=str(root/actor) if actor!='off' else actor,
                    escort_yard=2,frontier=2,watchpost=2,capital=rng.choice([0,1,2,2]))
        case.update(map=rng.choice(['strait','bay']),cash=cash,f=f,ef=lab.opposite(f) if rng.random()<.75 else f,
                    delay=rng.choice([0,0,0,0,0,5,9,13]),ticks=rng.choice([10,20,20,20]),
                    record=i%73==0,label='Industry',limit=650,
                    bot=dict(module='allocate8',params=params))
        yield case

def stage(name,seed,size,workers):
    root=lab.HERE/'runs'/name
    root.mkdir(exist_ok=True)
    for fn,src in [('captains.json','skippers/archive.json'),('brigades.json','rivermouth/archive.json')]:
        if not (root/fn).exists():shutil.copyfile(lab.HERE/'runs'/src,root/fn)
    for actor,source in [('p012','helmsman/actor012'),('p020','helmsman/actor020'),('q020','admiral/actor020')]:
        if (root/(actor+'.json')).exists():continue
        record=json.loads((lab.HERE/'runs'/(source+'.json')).read_text('utf8'))
        record['expedition']=json.loads((lab.HERE/'runs/dockpilot/model.json').read_text('utf8'))
        if actor.startswith('q'):record['prior']=1.8
        dump(root,actor+'.json',record)
    board=list(draft(root,seed,size))
    spec=dict(seed=seed,board=board,features=list(FEATURES),arms=list(ARMS),
              engine=hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest())
    if (root/'course.json').exists():assert json.loads((root/'course.json').read_text('utf8'))==spec
    else:dump(root,'course.json',spec)
    def job(i,arm):
        base=board[i].copy()
        base['bot']=dict(module='allocate8',params=dict(**base['bot']['params'],branch=arm))
        return dict(**base,root=str(root/'films'),tag='c%04d_%d'%(i,ARMS.index(arm)))
    groups=[]
    for wave in range(0,size,32):
        panel=range(wave,min(size,wave+32))
        q=lab.series([job(i,a)for i in panel for a in ARMS],workers,False)
        rows={r['job']['tag']:r for r in q}
        pairs=[]
        for i in panel:
            names=[job(i,a)['tag']for a in ARMS]
            games=[rows[n]for n in names]
            if not games[0]['maneuvers']:
                assert len(set(g['checksum'] for g in games))==1
                continue
            assert all(games[0]['maneuvers']==g['maneuvers'] for g in games),names
            pairs.append(names)
        groups.extend(pairs)
        dump(root,'groups.json',groups)
        print('cases',len(groups),'games',len(q),'informative',sum(len(set(rows[n]['result'] for n in g))>1 for g in pairs),
              'distinct',sum(len(set(rows[n]['checksum'] for n in g))for g in pairs),flush=True)
    print('done',len(groups),flush=True)

if __name__=='__main__':stage(sys.argv[1],*map(int,sys.argv[2:]))
