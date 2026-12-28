"""Prepare a reproducible set of development checkpoints, separate from the blind match list."""
import sys,os,hashlib,json,shutil,subprocess,time
from pathlib import Path
import lab,blend8
from elites import dump
RUN=lab.HERE/'runs/exp8'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def snapshot():
    code=RUN/'code'
    code.mkdir(parents=True,exist_ok=True)
    recorded=RUN/'methods-lock.json'
    if not recorded.exists():
        for f in (lab.ARENA/'bots').glob('*.py'):
            shutil.copyfile(f,code/f.name)
    manifest={'bots':{p.name:digest(p) for p in sorted(code.glob('*.py'))},'engine':digest(Path(lab.EXE)),
            'sdk':{p.name:digest(p)for p in sorted((lab.ARENA/'sdk').glob('*.py'))},
            'data':{p.name:digest(p)for p in sorted((lab.ARENA/'data').glob('*.json'))}}
    if recorded.exists():assert manifest==json.loads(recorded.read_bytes()),'development inputs changed'
    else:dump(RUN,recorded.name,manifest)
    os.environ['TF_TRAIN_FREEZE']=str(code)
    return manifest

def models(final=False):
    for dest,src in (('hp','harborlight/actor020.json'),('hp12','harborlight/actor012.json'),
                    ('hp40','compass/v40.json'),('hg','compass/guard.json')):
        blend8.create(RUN,dest+('q' if final else ''),actor=src,industry=None,expedition=None,navigation=None,
                outlook='forecast',comeback='relief',procurement='trade' if final else None)

def run(name,*args):
    output=RUN/(name+'.log')
    with output.open('a',encoding='utf8') as log:
        print(time.strftime('%Y-%m-%d %H:%M:%S'),*args,flush=True)
        cmd=[sys.executable,'-B','-u',str(lab.HERE/args[0])+'.py',*map(str,args[1:])]
        v=subprocess.call(cmd,cwd=str(lab.HERE.parent),stdout=log,stderr=subprocess.STDOUT)
    tail=output.read_text('utf8',errors='replace').splitlines()
    print('\n'.join(tail[-12 if v else -2:])[-1200:],flush=True)
    if v:raise SystemExit(v)

def main(steps):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    print('freeze',snapshot()['engine'],flush=True)
    base=':front2,watch2,open-auto,steer6,portfolio1,safety7,escort0,'
    for phase in steps:
        if phase=='checkpoints':models()
        elif phase=='crossing':run(phase,'ambush8','crossing','exp8/hp.json',891154,5,20,2)
        elif phase=='current':run(phase,'budget8','current','exp8/hp.json',5937207,288,2)
        elif phase=='trade':
            run(phase,'budget_fit8','trade','current')
            models(True)
        elif phase=='barrier':
            run(phase,'breakwater8','barrier',736225,64,2,10,425,
                    *['exp8/hp.json'+base+'evade3,fence'+str(v)for v in (0,1,2,3)])
        elif phase=='resolve':
            run(phase,'matchfire8','resolve','blitz',2,500,*['off:evade'+str(v)for v in (0,1,3,7)])
        elif phase=='sortie':
            run(phase,'matchfire8','sortie','field',2,730,
                    *['exp8/hpq.json'+base+'fence2,evade'+str(v)for v in (0,1,3,7)])
        else:raise ValueError(phase)
if __name__=='__main__':main(sys.argv[1:])
