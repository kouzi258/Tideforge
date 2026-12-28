"""Paired development experiments. Run using quiet8 on Windows.

For each cohort, keep one private copy of the players, and pin the engine
and the training programs separately. This permits unrelated follow-up
work without changing the bots half way through a comparison.
"""
from pathlib import Path
import os,sys,hashlib,json,subprocess,shutil,time
import lab
from elites import dump

DATA=lab.HERE/'runs'
ACTORS=['exp8/'+m+'.json' for m in ('hp','hp12','hp40','hg','hpq')]+['off']

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def freeze(name):
    directory=DATA/name
    code=directory/'code'
    code.mkdir(parents=True,exist_ok=True)
    record=directory/'snapshot.json'
    if not record.exists():
        for f in (lab.ARENA/'bots').glob('*.py'):
            shutil.copyfile(f,code/f.name)
    def files(folder,pattern):
        return {p.name:digest(p)for p in sorted(folder.glob(pattern))}
    manifest=dict(engine=digest(Path(lab.EXE)),bots=files(code,'*.py'),
                  sdk=files(lab.ARENA/'sdk','*.py'),data=files(lab.ARENA/'data','*.json'),
                  weights={p:digest(DATA/p) for p in ACTORS if p!='off'})
    if record.exists():
        if manifest!=json.loads(record.read_bytes()):
            raise RuntimeError('The development cohort inputs changed')
    else:dump(directory,record.name,manifest)
    os.environ['TF_TRAIN_FREEZE']=str(code)
    return directory

def run(dir,name,entry,*args):
    logs=dir/(name+'.log')
    locked=dir/(name+'-spec.json')
    deps={'lab','panel8','turning','brigade','maneuver','challenger','raider8',
          'elites','march8','lineup','openings','rally8',entry}
    if entry=='escort8':deps.update(['breakwater8','soundings8'])
    request=dict(cmd=[entry,*list(map(str,args))],
                 files={s:digest(lab.HERE/(s+'.py')) for s in sorted(deps)})
    if locked.exists():
        if json.loads(locked.read_bytes())!=request:
            raise RuntimeError('A pre-existing experiment has different settings')
    else:dump(dir,locked.name,request)
    if shutil.disk_usage(dir).free < 3*(1<<30):raise RuntimeError('Less than 3 GiB left')
    cmd=[sys.executable,'-u','-B',str(lab.HERE/(entry+'.py')),*map(str,args)]
    print(time.strftime('%Y-%m-%d %H:%M:%S'),*cmd[3:],flush=True)
    with logs.open('a',encoding='utf8') as f:
        rc=subprocess.call(cmd,cwd=str(lab.HERE.parent),stdout=f,stderr=subprocess.STDOUT)
    print(time.strftime('%Y-%m-%d %H:%M:%S'),name,rc,logs.read_text('utf8',errors='replace')[-1200 if rc else -280:],flush=True)
    if rc:raise SystemExit(rc)

def develop(phases):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    aligned=[x+':evade3' for x in ACTORS]
    for p in phases:
        root=freeze('protect8' if p=='shelter' else 'course8')
        if p=='shelter':run(root,p,'escort8',p,719261,96,2,10,470,ACTORS[0])
        elif p=='gallery':run(root,p,'films8','--selection','training/selected8.json','--workers',2)
        elif p=='retool':run(root,p,'switch8',p,8918376,240,2)
        elif p=='shortlist':run(root,p,'panel8',p,*aligned,'--set','dev','--size',72,'--workers',2,'--ticks',10,'--limit',750,'--seed',447329)
        elif p=='undertest':run(root,p,'recall8',p,145,2,800,aligned[0]+',resist-off',aligned[0])
        elif p=='inlet':
            run(root,p,'soundings8',p,45794029,96,2,10,536,aligned[0],aligned[0]+',buy-counter',aligned[0]+',shift-adapt')
        elif p=='upper':
            run(root,p,'pressure8',p,44,912342,2,10,730,*[aligned[0]+',steer%d,portfolio%d,safety7'%v
                                             for v in [(6,1),(6,3),(6,7),(4,1)]])
        else:raise ValueError(p)
if __name__=='__main__':develop(sys.argv[1:])
