"""Start or resume either of the mixed on-policy training runs."""
import sys,os,subprocess,json
import lab,blend8
from pathlib import Path

def args(name,actor,transition='off',evasion=3,options='',course='fronts',relief='relief'):
    if course not in ('fronts','league'):raise ValueError(course)
    root=lab.HERE/'runs'
    work=root/name
    # Sampling learns the strategy, recon and shipping decisions. Other
    # advisors stay as supplied. A forced recovery would overwrite an action.
    blend8.create(work,'heads',actor=actor,industry=None,navigation=None,expedition=None,comeback='off')
    league=course=='league'
    prior=float(json.loads((root/actor).read_bytes()).get('prior',1.65))
    count='12' if league else '24'
    cmd=['training/learn8.py',name,'--init','training/runs/'+actor,'--deployment',name+'/heads.json',
         '--archive','crossing/archive.json','--probe','raider8','--batch','64','--iterations',count,
         '--workers','2','--captains','skippers/archive.json','--hard','--fronts',
         '--seed','83560131' if league else '81912703','--steering','6','--escort','0','--prior',str(prior),
         '--lr','.00115' if league else '.0015','--entropy','.018' if league else '.020',
         '--limit','633','--decay',count,'--evasion',str(evasion),'--transition',transition,
         '--options',options if options!='-' else '']
    if league:cmd.extend(['--league','regatta/archive.json'])
    return cmd

def run(name,actor,transition='off',evasion=3,options='',course='fronts',relief='relief'):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    cmd=args(name,actor,transition,evasion,options,course,relief)
    if os.getenv('TF_TRAIN_FREEZE'):raise RuntimeError('The mixed curriculum has an independent code snapshot')
    subprocess.run([sys.executable,'-u','-B',*cmd],cwd=lab.HERE.parent,check=True)
    for checkpoint in ((4,8,12) if course=='league' else (8,16,24)):
        blend8.create(lab.HERE/'runs'/name,'policy%d'%checkpoint,actor=name+'/actor%03d.json'%checkpoint,
                      industry=None,navigation=None,expedition=None,comeback=relief)
if __name__=='__main__':run(*sys.argv[1:])
