"""Recheck the whole movement archive, or replay any strategy from the beginning."""
from pathlib import Path
import os,sys,json,argparse,tempfile,hashlib,subprocess
BASE=Path(__file__).resolve().parents[1]
os.environ['TIDEFORGE_MCP']=str(BASE/'stage/TideforgeMCP.exe')
for k in ('TF_TRAIN_FREEZE','HELM_SNAPSHOT'):os.environ.pop(k,None)
import replicate10 as boot
import lab,proof10,groundfarm12 as farm,groundstats12,relief12 as bot
from chronotest10 import digest,read
from grounddata12 import DEV,TEST,BRANCHES,file,audit,marks,choose,tag,deviations

def verify():
    assert __debug__ and os.environ.get('TF_QUIET')=='1'
    book=read(BASE/'relief12.json')
    assert book['engine']==digest(Path(lab.EXE))
    for f,h in book['data'].items():
        p=BASE/f
        assert not Path(f).is_absolute()and p.resolve().is_relative_to(BASE)and digest(p)==h,f
    plan=read(TEST/'sealed.json')
    base=read(DEV/'frozen.json')
    assert plan['source']==digest(DEV/'frozen.json') and plan['test']==base['test']==digest(TEST/'cases.json')
    assert plan['samples']==digest(DEV/'samples.json')and base['sample']==digest(DEV/'cases.json')
    assert plan['learned']==digest(DEV/'learned.json')
    learning=read(DEV/'learned.json')
    assert plan['model']==digest(DEV/'network.json')==learning['model']
    assert plan['fixed']==learning['fixed']==read(DEV/'network.json')['fixed']
    assert learning['samples']==plan['samples']and learning['diagnostics']==digest(DEV/'leaveout.json')
    assert base['study']==digest(lab.HERE/'RELIEF_12.md')
    import frozen11
    assert plan['methods']==plan['identity']['tests']
    frozen11.runtime(plan['identity'])
    frozen11.matched(DEV,bot.ARMS,bot.FEATURES,True)
    for design in (plan['identity'],base['identity']):
        assert design['engine']==book['engine']
        for k,h in design['source'].items():assert digest(lab.HERE/(k+'.py'))==h,k
        for key in ('data','bots','sdk'):
            for f,h in design[key].items():assert digest(lab.ARENA/key/f)==h,f
    print('Checked movement archive and dependencies',len(book['data']),flush=True)
    return plan

def scores(plan,verify_films=False):
    cases=read(TEST/'cases.json')
    rows=read(TEST/'routes.json')
    decision=read(TEST/'decision.json')
    real=read(TEST/'verified.json')
    assert all(digest(TEST/(k+'.json'))==v for k,v in decision['source'].items())
    policy=bot.load_model(DEV/'network.json')
    order=plan['order']
    methods={k:plan['methods'][k]for k in order}
    assert len(cases)==len(rows)==len({farm.c.repeat.key(q)for q in cases})==768
    assert not ({farm.c.repeat.key(q)for q in cases}&{farm.c.repeat.key(q)for q in read(DEV/'cases.json')})
    alloc=farm.allocations(methods,[r['offer']for r in rows],policy)
    assert alloc==read(TEST/'allocation.json')
    executed=set()
    for j,(entry,case,slots)in enumerate(zip(rows,cases,alloc,strict=True)):
        assert entry['case']==j and set(entry['replies'])==set(order)
        for label in order:
            idx=BRANCHES.index(label)
            expected=slots[label]
            ref=entry['replies'][label]
            assert ref['tag']==tag(j,expected['index'])
            assert ref['chosen']==expected['arm']==choose(policy,label,entry['offer'])
            if idx!=expected['index']:
                assert ref==entry['replies'][BRANCHES[expected['index']]]
                if not expected['extra']:continue
            record=read(file(TEST,j,idx))
            job=record['job']
            assert job['label']==label and job['tag']==tag(j,idx)
            assert job['bot']==methods[label] and all(job[k]==v for k,v in case.items())
            assert job['limit']==900 and job['ticks']==2 and not job.get('rollout')
            movie=BASE/'movies'/(job['tag']+'.tfr')
            event,response=audit(TEST,record,movie=movie)
            assert event==entry['offer']and response['chosen']==ref['chosen']
            assert response['sha']==real[job['tag']]['sha256']and response['checksum']==real[job['tag']]['checksum']
            if idx==expected['index']:assert response==ref
            else:deviations(response,ref)
            deviations(entry['replies']['original'],response)
            executed.add(job['tag'])
            if verify_films:
                check=json.loads(subprocess.check_output([lab.EXE,'--verify-replay',str(movie)]))
                assert check['ok']and check['checksum']==record['checksum'] and check['verified_ticks']==real[job['tag']]['ticks']
    assert executed==set(real)
    stats=groundstats12.calculate(rows,cases,order,alloc)
    assert stats=={k:v for k,v in decision.items()if k!='source'}
    print('Recomputed trajectories, receipts and complete paired results',len(cases),stats['results'],flush=True)

def match(plan,number,arm):
    cases=read(TEST/'cases.json')
    if arm not in plan['order']or not 1<=number<=len(cases):raise ValueError((arm,number))
    j=number-1
    row=read(TEST/'routes.json')[j]
    expected=row['replies'][arm]
    with tempfile.TemporaryDirectory(prefix='GroundCheck_')as tmp:
        job=boot.remap(farm.job(TEST,j,BRANCHES.index(arm),cases[j],plan['methods']))
        other=job['rival']
        if isinstance(other,dict)and other.get('params',{}).get('folder'):
            peer=Path(other['params']['folder']).resolve()
            assert peer.is_dir()and peer.is_relative_to(BASE)
        job['root']=tmp
        result=lab.game(job)
        offer,record=audit(TEST,result,movie=Path(tmp)/result['replay'])
        assert offer==row['offer']and record['chosen']==expected['chosen']
        deviations(record,expected)
        if expected['tag']==record['tag']:assert record==expected
        print('Identical controller replay',number,arm,record['chosen'],record['checksum'],flush=True)
if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('mode',choices=['scores','models','match','verify'])
    cli.add_argument('--number',type=int,default=1)
    cli.add_argument('--arm',default='conditional')
    args=cli.parse_args()
    schedule=verify()
    if args.mode=='match':match(schedule,args.number,args.arm)
    elif args.mode=='models':
        import groundfit12
        groundfit12.reproduce()
    else:scores(schedule,args.mode=='verify')
