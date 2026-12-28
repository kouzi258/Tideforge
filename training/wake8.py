"""One-factor extension to the two finished mobility studies.

Except for evasion.py, every player script is restored from the original
development snapshot. Each changed game must have an actual new order.
"""
from collections import Counter
from pathlib import Path
import json,os,shutil,sys,hashlib,subprocess
import lab,turning,Helm
from elites import dump
from develop8 import digest
BASE=lab.HERE/'runs'

class Bot(Helm.Bot):
    def act(self,s):
        commands=super().act(s)
        self.reason=[self.extra_spreads,self.first_spread]
        return commands

def read(p):return json.loads(p.read_bytes())
def stage(root):
    code=root/'code'
    code.mkdir(parents=True,exist_ok=True)
    lock=read(BASE/'exp8/methods-lock.json')
    if not (root/'inputs.json').exists():
        for name,key in lock['bots'].items():
            src=BASE/'exp8/code'/name
            assert digest(src)==key
            if name=='evasion.py':src=lab.ARENA/'bots'/name
            shutil.copyfile(src,code/name)
    config=dict(bots={p.name:digest(p) for p in sorted(code.glob('*.py'))},
                engine=digest(Path(lab.EXE)),driver=digest(Path(__file__)),lab=digest(Path(lab.__file__)))
    assert config['engine']==lock['engine']
    for section,suffix in [('data','json'),('sdk','py')]:
        assert {p.name:digest(p) for p in (lab.ARENA/section).glob('*.'+suffix)}==lock[section]
    if (root/'inputs.json').exists():assert config==read(root/'inputs.json')
    else:dump(root,'inputs.json',config)
    os.environ['TF_TRAIN_FREEZE']=str(code)
    subprocess.run([sys.executable,'-B','-u',str(Path(__file__)),'compare',str(root)],check=True)

def compare(root):
    assert Path(Helm.__file__).parent.resolve()==(root/'code').resolve()
    for section,n,k,new in [('resolve',20,3,15),('sortie',72,2,11)]:
        folder=BASE/section/'films'
        baseline=[read(folder/f'v{k:02}_{i:04}.json')for i in range(n)]
        dest=root/section
        dest.mkdir(exist_ok=True)
        jobs=[]
        for i,original in enumerate(baseline):
            spec=original['job']['bot']
            assert spec['module']=='Helm' and spec['params']['evasion']==new-8
            bot=dict(module='wake8',params=dict(spec['params'],evasion=new))
            j=dict(original['job'],bot=bot,root=str(dest/'films'),tag='v00_%04d'%i)
            jobs.append(j)
        results=lab.series(jobs,2,False)
        counts=Counter()
        changed=[]
        for a,b in zip(results,baseline):
            assert a['job']['tag'][4:]==b['job']['tag'][4:]
            moves,t=a['maneuvers']
            if not moves:assert a['checksum']==b['checksum'],a['job']['tag']
            else:
                start=round(t*20)
                assert turning.prefix_hash(dest/'films'/a['replay'],start)==turning.prefix_hash(folder/b['replay'],start)
            counts['matched']+=1
            counts['moves']+=moves
            counts['activated']+=int(bool(moves))
            counts['base_'+b['result']]+=1
            counts[a['result']]+=1
            delta=['loss','draw','win'].index(a['result'])-['loss','draw','win'].index(b['result'])
            counts['better']+=int(delta>0)
            counts['worse']+=int(delta<0)
            if moves:changed.append([a['job']['tag'],t,moves,b['result'],a['result']])
        print(section,counts,flush=True)
        dump(dest,'comparison.json',dict(counts=dict(counts),changes=changed))
if __name__=='__main__':
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    if sys.argv[1]=='compare':compare(Path(sys.argv[2]))
    else:stage(BASE/sys.argv[1])
