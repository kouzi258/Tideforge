"""Counterfactual macro route trials using the validated, unchanged controls."""
from collections import Counter
from concurrent.futures import ProcessPoolExecutor,as_completed
from pathlib import Path
from math import dist,isfinite
import hashlib,json,time,os,sys
import lab,landcourse15 as bot,orderfarm11 as old,circuit10 as c,proof10
from chronotest10 import read,lock,digest,ROOT
from grounddata12 import file,tag,video
from paths12 import RUNS
DEV=RUNS/'landdev15'
TEST=RUNS/'landtest15'
DEV0=ROOT/'purchase11'
TEST0=RUNS/'reliefcheck12'
SEED=74132915
CODE=(*old.CORE,'paths12','grounddata12','groundfarm12','anchorage15','reading15',
      'landcourse15','coursefarm15','coursetrain15')
LABELS=('original','divert','adaptive')
PTS={'loss':0.,'draw':.5,'win':1.}

def origin(folder):return DEV0 if folder==DEV else TEST0
def methods():
    return {k:c.controller('landcourse15',route_choice=k,**({'course_model':str(DEV/'network.json')}if i==2 else {}))
            for i,k in enumerate(LABELS)}
def setup():
    m=dict(protocol=digest(lab.HERE/'COURSE_15.md'),source=c.identity(methods(),CODE,SEED),
           train=digest(DEV0/'cases.json'),solver=digest(lab.HERE/'preference10.py'),
           test_generator=digest(lab.HERE/'groundfarm12.py'))
    lock(DEV/'design.json',m)
    print('Route design',digest(DEV/'design.json'),flush=True)
    return m
def eligible(nav):
    return (len(nav)>=155 and nav[-1][0]<180)or any(
        18<=e[0]<180 and e[1]=='decision' and e[2] in bot.ACTIONS for e in nav)
def frozen_model():
    proof=read(DEV/'learned.json')
    assert set(proof)=={'network','samples','design','leaveout'}
    for key,h in proof.items():assert h==digest(DEV/(key+'.json')),key
    return digest(DEV/'learned.json')
def register(folder):
    import groundfarm12 as movement
    learned=frozen_model() if folder==TEST else None
    ds=setup()
    base=origin(folder)
    cases=read(base/'cases.json')
    assert len(cases)==(1152 if folder==DEV else 768)
    assert not any(q['other'].startswith('blind')for q in cases)
    assert len({c.repeat.key(q)for q in cases})==len(cases)
    prior=read(base/'verified.json')
    jobs=[]
    controllers=movement.seal() if folder==TEST else None
    for j,q in enumerate(cases):
        row=read(file(base,j))
        expected=old.job(j,q,0)if folder==DEV else movement.job(base,j,0,q,controllers)
        assert row['job']==expected
        assert row['checksum']==prior[tag(j)]['checksum']and prior[tag(j)]['engine']==ds['source']['engine']
        # Filter only on the original navigation events before the decision deadline.
        if eligible(row['navigation']):jobs.append(j)
    lock(folder/'cases.json',cases)
    record=dict(reference=base.name,schedule=digest(base/'cases.json'),receipts=digest(base/'verified.json'),
                design=digest(DEV/'design.json'),run=jobs)
    if folder==TEST:
        assert not ({c.repeat.key(q)for q in cases}&{c.repeat.key(q)for q in read(DEV/'cases.json')})
        record.update(learned=learned,model=digest(DEV/'network.json'),training=digest(DEV/'samples.json'))
    lock(folder/'entry.json',record)
    return cases,jobs
def job(folder,j,i,q):
    label=LABELS[i]
    return dict(tag=tag(j,i),bot=methods()[label],root=str(folder/'films'),label=label,archive=True,
                record=True,metrics=True,ticks=2,limit=900,**q)

def mark(result):
    events=result['maneuvers']
    if not events:return None,False
    assert len(events)==1
    tm,name,q,flag,transfer=events[0]
    dest=q['point']if flag else q['raid']
    assert transfer[:3]==[('extend' if flag else q['action']),q['uid'],[round(x)for x in dest]]
    assert name=='course-choice'and flag in (True,False)and 18<=tm<180 and round(tm*20)==q['tick']
    assert q['action']in bot.ACTIONS and q['active']>=1 and len(q['x'])==len(bot.FEATURES)
    assert all(isfinite(v)for v in q['x'])
    assert 6<=dist(q['pad'],q['point'])<=27
    return q,flag

def play(spec):
    result=lab.game(spec)
    q,flag=mark(result)
    if not q:return 'none'
    if spec['label']=='divert':assert flag
    return 'yes' if flag else 'no'
def execute(jobs,n):
    assert lab.tf.Env.__name__=='Env'
    if not jobs:return
    start=time.monotonic();counts=Counter()
    jobs.sort(key=lambda q:(q['group']in('helm','own','navy','reserve'),q['cash']),reverse=True)
    with ProcessPoolExecutor(max_workers=n)as p:
        tasks=[p.submit(play,q)for q in jobs]
        for i,f in enumerate(as_completed(tasks),1):
            counts[f.result()]+=1
            if i%80==0 or i==len(jobs):print('MCV',i,len(jobs),dict(counts),'wall',round(time.monotonic()-start,1),flush=True)

def readout(data,path,q,want,proof):
    def sha(b):return hashlib.sha256(b).hexdigest()
    raw=path.read_bytes()
    actual=sha(raw)
    spec=data['job'];side=spec['side']
    key='enemy_'if side else ''
    other=''if side else 'enemy_'
    assert proof['sha256']==actual and proof['ticks']==round(data['seconds']*20)
    assert proof['checksum']==data['checksum']
    header=proof10.replay_summary(raw,spec,spec['tag'],data)
    core=raw.split(b'\n',1)[1].rstrip().rsplit(b'\n',1)[0]
    line=dict(label=spec['label'],tag=spec['tag'],sha=actual,body=sha(core),header=header,checksum=data['checksum'],
        seconds=data['seconds'],result=data['result'],points=PTS[data['result']],chosen=want,
        prefix=None,use=None,move=None,dock=None,placement=None,first_factory=None,first_armor=None,
        no_transfer_record=False,nav_limited=False)
    if not q:return line
    tm=q['tick']/20;uid=q['uid']
    action='extend' if want else q['action']
    pt=q['point'] if want else q['raid']
    logs=data['navigation']
    starts=[e for e in logs if e[:4]==[tm,'transfer',action,uid]]
    if not starts and len(logs)>=155 and logs[-1][0]<=tm:
        starts=[e for e in data['strategy'] if e[:4]==[tm,'mcv-transfer',action,uid]]
        if not starts:
            assert len(data['strategy'])>=260 and data['strategy'][-1][0]<=tm
            line['no_transfer_record']=True
    if not line['no_transfer_record']:
        assert len(starts)==1 and starts[0][4]==[round(x)for x in pt],(spec['tag'],q,starts)
    line['nav_limited']=len(logs)>=155 and logs[-1][0]<data['seconds']
    line['dock']=next((e[0]for e in logs if e[1]=='dock'and e[3]==uid and e[0]>=tm and dist(e[4],q['pad'])<=27),None)
    line['first_factory']=next((t for t,k,_ in data['training']if k=='Factory'and t>=tm),None)
    line['first_armor']=next((t for t,k,_ in data['training']if k in ('Tank','Siege')and t>=tm),None)
    # Compare every controller action and state up to (but not including)
    # the decision, plus the other seat's commands in that exact tick.
    chunks=core.splitlines(keepends=True)
    idx=q['tick']//2
    first=json.loads(chunks[idx])
    assert first['tick']==q['tick']
    before=hashlib.sha256(b''.join(chunks[:idx]))
    before.update(proof10.token(first.get(other+'actions')).encode())
    line['prefix']=before.hexdigest()
    for block in chunks[idx:]:
        if b'"Refinery"'not in block and (line['move']is not None or b'"move"'not in block)and b'"use"'not in block:continue
        step=json.loads(block)
        t=step['tick']/20
        for a,r in zip(step[key+'actions']or[],step[key+'results']or[],strict=True):
            if not r.get('ok'):continue
            if uid in (a.get('units')or[])or a.get('actor')==uid:
                if a['cmd']=='use'and line['use']is None and t<=tm+3:line['use']=t
                if a['cmd']=='move' and line['move']is None and t<=tm+30:
                    line['move']=[t,a['at']]
            if a['cmd']=='place'and a.get('kind')=='Refinery'and dist(a['at'],q['pad'])<.71 and line['placement']is None:
                line['placement']=t
    if line['no_transfer_record']:assert line['use']==tm
    return line
def same(a,b):
    for key in ['header','prefix','body','result','seconds','checksum','use','move','dock','placement','first_factory','first_armor']:
        assert a[key]==b[key],(a['tag'],b['tag'],key)
def check_pair(base,alt):
    assert base['header']==alt['header']and base['prefix']==alt['prefix']
    if not alt['chosen']:same(base,alt)

def classify(folder,j,q,active,model,stamps,oldset,redo):
    home=origin(folder); new=read(file(folder,j,1))if active else None
    mark0,diversion=mark(new)if new else (None,False)
    assert diversion==bool(mark0)
    baseline=read(file(home,j))
    a=readout(baseline,video(home,baseline),mark0,False,oldset[tag(j)])
    if new:
        assert new['job']==job(folder,j,1,q)
        b=readout(new,video(folder,new),mark0,diversion,stamps[tag(j,1)])
        check_pair(a,b)
    else:b=a
    chosen=bot.take(model,mark0) if model is not None else False
    if redo:
        u=read(file(folder,j,2))
        assert u['job']==job(folder,j,2,q) and mark(u)==(mark0,chosen)
        r=readout(u,video(folder,u),mark0,chosen,stamps[tag(j,2)])
        same((b if chosen else a),r)
    return dict(case=j,ran=active,offer=mark0,old=a,alt=b,chosen=chosen,repeat=redo)
def collect(folder,n):
    cases,todo=register(folder)
    model=bot.load_model(DEV/'network.json')if folder==TEST else None
    if model:assert frozen_model()==read(TEST/'entry.json')['learned']
    rerun=set()
    if model:
        seen=Counter()
        for j in range(len(cases)):
            offer=mark(read(file(folder,j,1)))[0]if j in todo else None
            branch='skip' if not offer else 'change' if bot.take(model,offer)else 'decline'
            if seen[branch]<(12 if branch=='skip'else 24):rerun.add(j)
            seen[branch]+=1
        print('Conditional allocation',seen,'duplicates',len(rerun),flush=True)
        execute([job(folder,j,2,cases[j])for j in sorted(rerun)],n)
    stamps=old.verify(folder,n)
    assert set(stamps)=={tag(j,1)for j in todo}|{tag(j,2)for j in rerun}
    prev=read(origin(folder)/'verified.json')
    tasks=set(todo)
    rows=[classify(folder,j,r,j in tasks,model,stamps,prev,j in rerun)for j,r in enumerate(cases)]
    record=dict(rows=rows,entry=digest(folder/'entry.json'),verified=digest(folder/'verified.json'))
    lock(folder/'samples.json',record)
    print('Verified',len(rows),'groups',len(stamps),'new games',sum(z['ticks']for z in stamps.values()),
       'ticks',sum(bool(z['offer'])for z in rows),'opportunities',flush=True)

def pilot_check(folder,j,active):
    prior=read(file(origin(folder),j));new=read(file(folder,j,1))
    q,flag=mark(new)
    def simple(r,base):
        return dict(checksum=r['checksum'],ticks=round(r['seconds']*20),sha256=digest(video(base,r)))
    a=readout(prior,video(origin(folder),prior),q,False,simple(prior,origin(folder)))
    b=readout(new,video(folder,new),q,flag,simple(new,folder))
    check_pair(a,b)
    return flag
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'and not os.getenv('TF_TRAIN_FREEZE')
    n=min(8,int(os.environ['TF_WORKERS']))
    if 'design'in sys.argv:setup()
    for mode in sys.argv[1:]:
        if mode=='design':continue
        assert mode in ('probe','develop','test')
        dest=TEST if mode=='test'else DEV
        cases,todo=register(dest)
        if mode=='probe':todo=todo[:48]
        print(mode,len(cases),'eligible for replay',len(todo),flush=True)
        execute([job(dest,j,1,cases[j])for j in todo],n)
        if mode=='probe':print('Route matches',Counter(pilot_check(dest,j,True)for j in todo),flush=True)
        else:collect(dest,n)
