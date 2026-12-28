"""Ship the study controls as isolated, opt-in human opponents.

The test client only chooses an installed, allow-listed directory. No launch
parameter or saved data can supply an import path or a model file. All
non-default weights are instantiated from the verified local study.
"""
from pathlib import Path
import sys,os,hashlib,json,tempfile,subprocess,importlib.util,argparse
import lab
ROOT=lab.HERE/'runs'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads(p.read_bytes())
def save(p,raw):
    p.parent.mkdir(exist_ok=True,parents=True)
    t=p.with_suffix('.part')
    t.write_bytes(raw)
    t.replace(p)
HOME=lab.HERE.parent
STUDY=lab.ARENA/'study'
GFX=Path(lab.EXE).parent/'Tideforge.exe'
TRIAL=ROOT/'blind10'
WORK=HOME/'build/studies10'
KEYS=('full','off','ppo','aux','linear','trial')
LABELS=('续训前完整策略','关闭全部模型','仅主策略 PPO','保留辅助模型','保留路线和线性评分','复赛入选版')
SCRIPT=('mainonly10','pilot10','credit10','bastion10','eco10','combine10')
WORKER="""# Same trusted SDK and protocol as the installed game.
from pathlib import Path
from runpy import run_path
run_path(str(Path(__file__).resolve().parents[2]/'reference/sdk/worker.py'),run_name='__main__')
"""
BOOT="""# Installed comparison profile. Initialized in its own Python worker.
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(root/'shared'),str(root/'reference'/'bots')]
from fixed_study import controller
Bot=controller(%r)
"""
RUNTIME="""from pathlib import Path
from functools import lru_cache
import json
import Helm,mainonly10,pilot10,credit10,bastion10,eco10,combine10
from configured import PROFILES,STAMPS
TYPES={'Helm':Helm.Bot,'mainonly10':mainonly10.Bot,'pilot10':pilot10.Bot,
       'credit10':credit10.Bot,'bastion10':bastion10.Bot,'eco10':eco10.Bot,'combine10':combine10.Bot}
HERE=Path(__file__).resolve().parent
@lru_cache(maxsize=6)
def controller(key):
    selection=PROFILES[key]
    base=TYPES[selection['module']]
    args=selection['params'].copy()
    constants=[]
    for part,field in [('model','model'),('treasury','_policy'),('pilot','_guide')]:
        if part not in args or args[part]in ('shipped','off'):continue
        filename=args[part]
        if Path(filename).name!=filename or not filename.endswith('.json'):raise ValueError('Invalid local profile')
        args[part]=str(HERE/filename)
        constants.append(field)
    class Bot(base):
        def __init__(self):
            super().__init__(**args)
            # Desktop checkpoints require an exact key set. Reject a save
            # copied from another variant, including full vs no-PPO, even
            # when both share the same fixed model string.
            setattr(self,'_study_'+key+'_'+STAMPS[key],True)
            # Keep fixed model tables out of saves. They are shared by the
            # active and blank instances, and only this installed profile
            # can reconstruct them after loading on a different computer.
            for attr in constants:
                fixed=self.__dict__.pop(attr)
                if attr in vars(type(self)):
                    if getattr(type(self),attr)!=fixed:raise RuntimeError('Study asset changed')
                else:setattr(type(self),attr,fixed)
    return Bot
"""
def tasks(end):
    return list(KEYS if end else KEYS[:-1])
def where(k,complete):
    if k=='trial':return 'blind10','challenger'
    if k=='ppo':return 'factor10','mainOnly'
    if k=='linear':return 'wiring10','nonNeural'
    if k=='aux':return 'recheck10','shipped:no-ppo'
    return 'recheck10',('shipped'if k=='full'else'off')
def spec(k):
    if k=='linear':
        return read(ROOT/'wiring10/design.json')['variants']['nonNeural']
    if k=='trial':
        seal=read(TRIAL/'sealed.json')
        assert read(TRIAL/'decision.json')['sealed']==digest(TRIAL/'sealed.json')
        assert seal['artifact']['spec']==seal['verification']['tests']['challenger']
        return seal['artifact']['spec']
    name,arm=where(k,False)
    p=ROOT/name
    col=read(p/'methods.json').index(arm)
    first=read(p/'films'/f'v{col:02}_0000.json')
    assert first['job']['label']==arm
    return first['job']['bot']
def reference():
    original=read(ROOT/'round10/frozen.json')
    assert original['engine']==digest(Path(lab.EXE))
    for folder in ('bots','sdk','data'):
        for filename,expected in sorted(original[folder].items()):
            assert Path(filename).name==filename
            yield folder+'/'+filename,expected

def package(end):
    assets={}
    for suffix,expected in reference():
        target='reference/'+suffix
        stored=STUDY/target
        if not stored.is_file():stored=lab.ARENA/suffix
        assert digest(stored)==expected,suffix
        assets[target]=stored.read_bytes()
    config={}
    data={}
    if end:
        assert read(ROOT/'wiring10/contrasts.json')['design']==digest(ROOT/'wiring10/design.json')
        frozen=read(TRIAL/'sealed.json')['verification']
    for module in SCRIPT:
        src=lab.HERE/(module+'.py')
        if end and module!='mainonly10':assert digest(src)==frozen['source'][module]
        if module=='mainonly10':assert digest(src)==read(ROOT/'factor10/frozen.json')['source']['mainonly10.py']
        assets['shared/'+src.name]=src.read_bytes()
    for k in tasks(end):
        cfg=spec(k)
        assert cfg['module']in (*SCRIPT,'Helm')
        params=cfg['params'].copy()
        for part in ('model','pilot','treasury'):
            token=params.get(part)
            if token is None or token in ('shipped','off'):continue
            p=Path(token)
            assert p.is_file() and p.resolve().is_relative_to(ROOT) and p.suffix=='.json'
            if k=='linear':
                assert digest(p)==read(ROOT/'wiring10/design.json')['members']['nonNeural']
            else:
                assert k=='trial'
                suffix={'model':'','treasury':'-finance','pilot':'-secondary'}[part]
                assert digest(p)==frozen['weight_hash']['challenger'+suffix]
            name=k+'_'+part+'.json'
            data[name]=digest(p)
            assets['shared/'+name]=p.read_bytes()
            params[part]=name
        config[k]=dict(module=cfg['module'],params=params)
        assets[k+'/sdk/worker.py']=WORKER.encode('utf8')
        assets[k+'/bots/Helm.py']=(BOOT%k).encode('utf8')
    stamps={}
    for k,settings in config.items():
        resource={x:v for x,v in data.items()if x.startswith(k+'_')}
        fingerprint=json.dumps([k,settings,resource,hashlib.sha256(assets['reference/bots/helm_weights.py']).hexdigest()],sort_keys=True)
        stamps[k]=hashlib.sha256(fingerprint.encode()).hexdigest()[:24]
    assets['shared/configured.py']=('# Fixed variants generated from the registered study.\nPROFILES = '+repr(config)+'\nSTAMPS = '+repr(stamps)+'\n').encode('utf8')
    assets['shared/fixed_study.py']=RUNTIME.encode('utf8')
    summary=dict(keys=list(config),variants=config,models=data,
             files={rel:hashlib.sha256(body).hexdigest()for rel,body in assets.items()},
             referee=digest(Path(lab.EXE)),accepted=read(TRIAL/'decision.json')['decision']if end else None)
    for rel,blob in assets.items():save(STUDY/rel,blob)
    save(STUDY/'profiles.json',(json.dumps(summary,ensure_ascii=False,indent=2)+'\n').encode('utf8'))
    assert all(digest(STUDY/p)==h for p,h in summary['files'].items())
    print('Packaged separate launch modes',list(config),len(assets),flush=True)

def verify_tree(arena,keys):
    folder=arena/'study'
    config=read(folder/'profiles.json')
    assert all(k in config['keys'] for k in keys)
    assert config['referee']==digest(Path(lab.EXE))
    for suffix,expected in reference():assert config['files']['reference/'+suffix]==expected,suffix
    for f,h in config['files'].items():assert digest(folder/f)==h,f
    return config

def installed(arena,k):
    target=arena/'study'/k/'bots/Helm.py'
    obj=importlib.util.spec_from_file_location('competitor',target)
    module=importlib.util.module_from_spec(obj)
    obj.loader.exec_module(module)
    return module.Bot

def exact(k,arena,complete):
    assert not any(i in sys.modules for i in ('Helm','helm_weights','operations','pilot10','mainonly10'))
    verify_tree(arena,[k])
    name,arm=where(k,complete)
    # The neural-free control is assessed only after its own games have been saved.
    if k=='linear' and not complete:
        cls=installed(arena,k)
        a,b=cls(),cls()
        assert not a.tactics and a.model==b.model and Path(a.model).is_relative_to(arena)
        print('Checked original fixed control',k,flush=True)
        return
    base=ROOT/name
    index=read(base/'methods.json').index(arm)
    rows=read(base/'panel.json')['panel']
    seen=read(base/'verified.json')
    # Native seats cannot load a second script and cannot be changed by the
    # desktop wrapper's import path. Cover both maps at different budgets.
    choices=[]
    for world in ('bay','strait'):
        seats=[j for j,u in enumerate(rows)if u['map']==world and u['rival']in ('impossible_full','impossible_attack')]
        assert seats
        choices.append((min if world=='bay' else max)(seats,key=lambda j:rows[j]['cash']))
    installed(arena,k)
    import Helm,referee,botkit
    assert Path(Helm.__file__).resolve()==(arena/'study/reference/bots/Helm.py').resolve()
    referee.ARENA=arena/'study'/k
    class SeatLocal:
        def __getattr__(self,key):
            def query(*,side,**opts):
                assert side==0
                return botkit._query(key,opts)
            return query
    class Runner(referee.Player):
        def act(self,s):
            assert s['side']==0
            return self.decide(s,SeatLocal())
    for j in choices:
        key=f'v{index:02}_{j:04}'
        original=read(base/'films'/(key+'.json'))
        job=original['job']
        assert job['rival']in lab.TIERS and job['bot']==spec(k) and job['label']==arm
        with tempfile.TemporaryDirectory(prefix='compare-bot-')as temporary, Runner(referee.ARENA/'bots/Helm.py',30)as participant:
            prior=lab.load_bot
            def spawn(which):
                assert which==job['bot']
                return participant
            try:
                lab.load_bot=spawn
                result=lab.game(dict(job,root=temporary))
            finally:lab.load_bot=prior
            assert result['result']==original['result'] and result['checksum']==original['checksum']
            assert result['training']==original['training']and result['bad']==original['bad']
            assert digest(Path(temporary)/result['replay'])==seen[key]['sha256']
            print('Desktop policy regenerated exact commands',k,name,j+1,arm,seen[key]['ticks'],flush=True)

def cross_load(arena,keys):
    from desktop_state import fields,assign
    variants={k:installed(arena,k)for k in keys}
    saved={k:fields(build(),build())for k,build in variants.items()}
    count=0
    for k,build in variants.items():
        for source,values in saved.items():
            try:assign(build(),build(),values)
            except ValueError:
                if k==source:raise
                count+=1
            else:assert k==source,(k,source)
    assert count==len(keys)*(len(keys)-1)
    print('Rejected incompatible policy saves',count,flush=True)

def tests(complete,installed_at,only=None):
    keys=[only]if only else tasks(complete)
    exe=installed_at/'Tideforge.exe'if installed_at else GFX
    arena=(installed_at/'arena') if installed_at else lab.ARENA
    verify_tree(arena,keys)
    cross_load(arena,keys)
    env=os.environ.copy()
    env.pop('TIDEFORGE_TEST_PYTHON',None)
    env.pop('TIDEFORGE_TEST_ARENA',None)
    if not installed_at:env['TIDEFORGE_TEST_ARENA']=str(arena)
    if installed_at:
        assert digest(installed_at/'TideforgeMCP.exe')==digest(Path(lab.EXE))
        assert digest(exe)==digest(GFX)
    wd=WORK/('installed' if installed_at else 'build')
    wd.mkdir(exist_ok=True,parents=True)
    conflicts=[order for x in ('--impossible','--phoenix','--full-ai','--rush','--harbor','--breaker')
               for order in ([x,'--helm-study','full'],['--helm-study','full',x])]
    for wrong in (['--helm-study'],['--helm-study','unlisted'],['--helm-study','full','--helm-study','off'],*conflicts):
        checked=subprocess.run([str(exe),'--check',*wrong],env=env,cwd=wd,timeout=15)
        assert checked.returncode==2
    for k in keys:
        print('QA',k,flush=True)
        directory=wd/k
        directory.mkdir(exist_ok=True)
        command=[exe,'--check','--human','--helm-study',k,'--cash','12000']
        test=subprocess.run(command,env=env,cwd=directory,timeout=240)
        if test.returncode:
            log=directory/'native-error.log'
            raise RuntimeError((k,test.returncode,log.read_text('utf8')[:236]if log.exists()else 'no log'))
        args=[sys.executable,'-B','-u','-X','utf8',Path(__file__),'exact','--key',k,'--arena',arena]
        if complete:args.append('--final')
        subprocess.run(args,env=env,cwd=HOME,check=True,timeout=300)
    print('Passed live saving, loading and replay',keys,flush=True)

if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__ and not os.getenv('TF_TRAIN_FREEZE')
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=('stage','test','exact'))
    p.add_argument('--final',action='store_true')
    p.add_argument('--install',type=Path)
    p.add_argument('--key',choices=KEYS)
    p.add_argument('--arena',type=Path)
    a=p.parse_args()
    if a.mode=='stage':package(a.final)
    elif a.mode=='exact':exact(a.key,a.arena.resolve(),a.final)
    else:tests(a.final,a.install.resolve()if a.install else None,a.key)
