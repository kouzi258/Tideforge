"""Compare emergency plans after replaying an identical, real losing prefix.
Only a normal in-game alert fires the branch. Test genomes are never loaded.
"""
import sys,json,hashlib,shutil
from collections import Counter
from pathlib import Path
import lab,turning,Helm
from elites import dump
from riposte import ARMS,FEATURES

class Bot(Helm.Bot):
    def __init__(self,branch,**kw):
        super().__init__(**kw)
        self.branch=branch
        self.reason=[]
    def select_response(self,x):
        if not self.reason:
            self.reason.append([self.now,'assess',x])
            return self.branch
        return 'assess'

def split():
    rows=json.loads((lab.HERE/'runs/turning/train.json').read_text('utf8'))
    # Hold back entire families from this matched fit. This development
    # sample may still have appeared in PPO. The sealed set remains unseen.
    train=[]
    tune=[]
    for row in rows:
        key=row['source'].split('_')[0].encode('ascii')
        group=int(hashlib.sha256(key).hexdigest()[:10],16)
        (tune if group%5==0 else train).append(row)
    return train,tune

def stage(name,count,workers):
    root=lab.HERE/'runs'/name
    root.mkdir(exist_ok=True)
    train,tune=split()
    cases=train[:count]
    course=dict(cases=cases,tune=tune,features=list(FEATURES),arms=list(ARMS),
                engine=hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest())
    if (root/'course.json').exists():assert json.loads((root/'course.json').read_text('utf8'))==course
    else:dump(root,'course.json',course)
    for n in (20,32,40):
        src='actor%03d.json'%n
        if not (root/src).exists():
            model=json.loads((lab.HERE/'runs/helmsman'/src).read_text('utf8'))
            model['expedition']=json.loads((lab.HERE/'runs/dockpilot/model.json').read_text('utf8'))
            dump(root,src,model)
    def job(i,arm):
        policy=(0,32,20,40,0,40)[i%6]
        params=dict(branch=arm,model='off' if not policy else str(root/('actor%03d.json'%policy)),
                    frontier=2,watchpost=2,escort_yard=(2 if i%3 else 0),opening_plan='free')
        return dict(**cases[i],bot=dict(module='rally8',params=params),label='Relief',
                     root=str(root/'films'),tag='k%04d_%d'%(i,ARMS.index(arm)),
                     archive=True,record=True,metrics=True,limit=800,ticks=20)
    groups=[];proof={};total=Counter()
    print('resumes',len(cases),'development',len(tune),flush=True)
    for wave in range(0,len(cases),28):
        panel=range(wave,min(len(cases),wave+28))
        records=lab.series([job(i,ARMS[0])for i in panel],workers,False)
        chosen=sorted(int(q['job']['tag'][1:5]) for q in records if q['maneuvers'])
        if chosen:records+=lab.series([job(i,a)for i in chosen for a in ARMS[1:]],workers,False)
        rows={q['job']['tag']:q for q in records}
        for tag,r in rows.items():
            assert turning.verify_prefix(root,r)
            proof[tag]=r['checksum']
        changed=0
        for i in chosen:
            keys=[job(i,a)['tag']for a in ARMS]
            games=[rows[n] for n in keys]
            first=games[0]
            for arm,r in zip(ARMS,games):
                assert r['maneuvers']==first['maneuvers'],keys
                total[(arm,r['result'])]+=1
            changed+=len(set(r['result'] for r in games))>1
            groups.append(keys)
        dump(root,'prefixes.json',proof)
        dump(root,'groups.json',groups)
        print('cases',wave+len(panel),'fired',len(groups),'games',len(proof),'changed',changed,
              'wins',[total[(a,'win')] for a in ARMS],flush=True)
    print('done',len(proof),flush=True)
if __name__=='__main__': stage(sys.argv[1],*map(int,sys.argv[2:]))
