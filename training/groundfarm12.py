"""Use only the sealed cases. Share a test simulation only for actually identical actions."""
from collections import Counter
from concurrent.futures import ProcessPoolExecutor,as_completed
from pathlib import Path
import os,sys,time
import lab,orderfarm11 as farm,circuit10 as c,proof10,confirm8,relief12 as bot
from chronotest10 import ROOT,read,digest,lock
from grounddata12 import DEV,TEST,ARMS,BRANCHES,marks,file,tag,video,audit,choose,deviations,utility

SEED=400623717
DRAW=715703559
CODE=(*farm.CORE,'paths12','groundfarm12','grounddata12','groundfit12','relief12','screen12','tangent12',
      'groundstats12','groundreport12')
def prepare():
    other=read(farm.TEST/'cases.json')
    source=read(farm.DEV/'cases.json')
    assert len(other)==768 and len(source)==1152
    old=c.used((c.GATE,c.SHIELD,'selection10','blind10'))
    for panel in (read(ROOT/'branches10/cases.json'),source,other):
        for q in panel:old.add(c.repeat.key(q))
    before=len(old)
    fresh=c.sample(DRAW,farm.FOES,32,old)
    assert len(old)==before+768 and len(fresh)==768
    assert all(not q['other'].startswith('blind')for q in source+fresh)
    assert len({c.repeat.key(q)for q in source+fresh+other})==len(source+fresh+other)
    lock(DEV/'cases.json',source)
    lock(TEST/'cases.json',fresh)
    return source,fresh

def cast(k):
    return c.controller('relief12',relief=k,**({'relief_net':str(DEV/'network.json')}if k=='conditional'else{}))
def freeze():
    config=dict(study=digest(lab.HERE/'RELIEF_12.md'),sample=digest(DEV/'cases.json'),test=digest(TEST/'cases.json'),
        identity=c.identity({a:cast(a)for a in ARMS},CODE,SEED),bridge=farm.certification(),seed=DRAW,
        prev=digest(farm.DEV/'samples.json'),checked=digest(farm.DEV/'verified.json'),other=digest(farm.TEST/'cases.json'))
    lock(DEV/'frozen.json',config)
    return config

def job(folder,j,i,row,methods=None):
    if folder==DEV:label,controller=('normal'if not i else ARMS[i]),cast(ARMS[i])
    else:
        label=BRANCHES[i]
        controller=methods[label]
    return dict(tag=tag(j,i),bot=controller,root=str(folder/'films'),label=label,archive=True,record=True,
                metrics=True,ticks=2,limit=900,**row)
def game(args):
    folder,i,spec=args
    result=lab.game(spec)
    offer,choice,steps=marks(result)
    assert spec==result['job']
    if folder==DEV:
        assert choice==ARMS[i]
        if i==0:
            j=int(spec['tag'].split('_')[1])
            old=read(file(farm.DEV,j))
            assert old['checksum']==result['checksum']
            assert digest(video(folder,result))==digest(video(farm.DEV,old)),spec['tag']
    return ('skip'if offer is None else choice)

def work(jobs,n,local=False):
    if not jobs:return
    timer=time.monotonic()
    tally=Counter()
    jobs.sort(key=lambda z:(z[2]['group']in ('helm','own','navy','reserve'),z[2]['cash']),reverse=True)
    if not local:assert lab.tf.Env.__name__=='Env'
    with ProcessPoolExecutor(max_workers=n,initializer=farm.local if local else None)as p:
        fs=[p.submit(game,x)for x in jobs]
        for i,f in enumerate(as_completed(fs),1):
            tally[f.result()]+=1
            if i%96==0 or i==len(fs):print('Completed',i,len(fs),dict(tally),'elapsed',round(time.monotonic()-timer),flush=True)

def develop(rows,which,n):
    freeze()
    print('Recovery study controls',len(which),flush=True)
    work([(DEV,0,job(DEV,j,0,rows[j]))for j in which],n,True)
    jobs=[]
    tally=Counter()
    for j in which:
        offer,choice,_=marks(read(file(DEV,j)))
        if not offer:continue
        for k in offer['menu']:
            tally[k]+=1
            i=ARMS.index(k)
            if i:jobs.append((DEV,i,job(DEV,j,i,rows[j])))
    print('Valid routes',tally,'jobs',len(jobs),flush=True)
    work(jobs,n,True)
    freeze()

def dev_data(n):
    freeze()
    verified=farm.verify(DEV,n)
    prior=read(farm.DEV/'verified.json')
    cases=read(DEV/'cases.json')
    rows=[]
    seen=set()
    tally=Counter()
    for j,case in enumerate(cases):
        src=read(file(DEV,j))
        base=marks(src)[0]
        replies={}
        for name in (base['menu']if base else ['keep']):
            i=ARMS.index(name)
            raw=read(file(DEV,j,i))
            assert raw['job']==job(DEV,j,i,case)
            offer,r=audit(DEV,raw)
            assert offer==base and r['chosen']==name and r['sha']==verified[r['tag']]['sha256']
            if not i:assert r['sha']==prior[tag(j)]['sha256']
            seen.add(r['tag'])
            if offer:tally[name]+=1
            replies[name]=r
        for v in replies.values():deviations(replies['keep'],v)
        rows.append(dict(case=j,offer=base,replies=replies,values=utility(replies)))
    assert seen==set(verified)
    record=dict(n=len(cases),slots=tally,games=len(seen),features=bot.FEATURES,arms=ARMS,rows=rows,
        schedule=digest(DEV/'cases.json'),verified=digest(DEV/'verified.json'),frozen=digest(DEV/'frozen.json'))
    lock(DEV/'samples.json',record)
    print('Verified',record['games'],'coverage',tally,flush=True)

def seal():
    freeze()
    meta=read(DEV/'learned.json')
    assert meta['model']==digest(DEV/'network.json')and meta['samples']==digest(DEV/'samples.json')
    assert meta['diagnostics']==digest(DEV/'leaveout.json')and meta['fixed']==read(DEV/'network.json')['fixed']
    methods={'original':cast('keep')}
    if meta['fixed']!='keep':methods['fixed']=cast(meta['fixed'])
    methods['conditional']=cast('conditional')
    lock(TEST/'sealed.json',dict(methods=methods,order=list(methods),model=meta['model'],fixed=meta['fixed'],
         samples=meta['samples'],source=digest(DEV/'frozen.json'),learned=digest(DEV/'learned.json'),
         test=digest(TEST/'cases.json'),identity=c.identity(methods,CODE,DRAW)))
    return methods

def allocations(methods,offers,model):
    extra=Counter()
    plan=[]
    for j,q in enumerate(offers):
        slots={}
        first={}
        for arm in methods:
            choice=choose(model,arm,q)
            i=BRANCHES.index(arm)
            assign=first.setdefault(choice,i)
            repeat=assign!=i and extra[arm]<24
            if repeat:extra[arm]+=1
            slots[arm]=dict(arm=choice,index=assign,extra=repeat)
        plan.append(slots)
    return plan

def test(n):
    methods=seal()
    data=read(TEST/'cases.json')
    print('Independent openings',len(data),'branches',list(methods),flush=True)
    work([(TEST,0,job(TEST,j,0,v,methods))for j,v in enumerate(data)],n)
    # No terminal fields go into the scheduler or the decisions.
    offers=[marks(read(file(TEST,j)))[0]for j in range(len(data))]
    plan=allocations(methods,offers,bot.load_model(DEV/'network.json'))
    lock(TEST/'allocation.json',plan)
    jobs=[]
    for j,row in enumerate(plan):
        for k,a in row.items():
            i=BRANCHES.index(k)
            if i and (a['index']==i or a['extra']):
                jobs.append((TEST,i,job(TEST,j,i,data[j],methods)))
    print('Additional runs',len(jobs),'inclusive of repeat checks',flush=True)
    work(jobs,n)
    assert methods==seal()
    farm.verify(TEST,n)

if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'and not os.getenv('TF_TRAIN_FREEZE')
    n=min(8,int(os.environ['TF_WORKERS']))
    source,_=prepare()
    for op in sys.argv[1:]:
        if op=='probe':develop(source,[16*i+j for i in range(24)for j in (0,3)],min(6,n))
        elif op=='play':develop(source,range(len(source)),n)
        elif op=='verify':dev_data(n)
        elif op=='seal':seal()
        elif op=='test':test(n)
        else:raise ValueError(op)
