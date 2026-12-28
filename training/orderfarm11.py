"""Matched responses on the first affordable production choice."""
from pathlib import Path
import os,sys,json,time,hashlib
from collections import Counter
from concurrent.futures import ProcessPoolExecutor,as_completed,ThreadPoolExecutor
import lab,circuit10 as c,fast10,proof10,confirm8,order11,acquire10
from chronotest10 import ROOT,read,lock,digest

DEV=ROOT/'purchase11'
TEST=ROOT/'ordercheck11'
SEED=772051263
REPEAT=751404927
ARMS=order11.ARMS
FOES=acquire10.FOES
CORE=('order11','orderfarm11','credit10','reserve10','rhythm10','acquire10','orderfit11','preference10','ppo8','frozen11')
def file(folder,j,i=0):
    return folder/'films'/f'v{i:02}_{j:04}.json'

def folders():
    # Exclude descriptors only. Never instantiate a sealed opponent here.
    assert (ROOT/'blind10/sealed.json').exists()
    known=c.used((c.GATE,c.SHIELD,'selection10','blind10'))
    reuse=read(ROOT/'acquire10/cases.json')
    known.update(c.repeat.key(q)for q in read(ROOT/'branches10/cases.json'))
    assert len(reuse)==384 and all(c.repeat.key(q)not in known for q in reuse)
    known.update(c.repeat.key(q)for q in reuse)
    before=len(known)
    dev=reuse+c.sample(SEED,FOES,32,known)
    fresh=c.sample(REPEAT,FOES,32,known)
    assert len(known)==before+1536 and len(fresh)==768 and len(dev)==1152
    for rows in (dev,fresh):
        assert all(not q['other'].startswith('blind') for q in rows)
        assert len(rows)==len({c.repeat.key(q)for q in rows})
    lock(DEV/'cases.json',dev)
    lock(TEST/'cases.json',fresh)
    return dev,fresh

def certification():
    d=lab.HERE.parent/'build/bridge'
    check=read(d/'certified.json')
    assert check['manifest']==digest(d/'compiled.json')
    assert check['probe']==digest(lab.HERE/'bridge/prove.py')
    assert check['pairs']==16 and check['observed_steps']==71608 and len(check['jobs'])==28
    return digest(d/'certified.json')

def freeze():
    config=dict(source=c.identity({'base':c.controller()},CORE,SEED),bridge=certification(),
        design=digest(lab.HERE/'ORDER_11.md'),sample=digest(DEV/'cases.json'),test=digest(TEST/'cases.json'),
        seed=REPEAT,predecessor=digest(ROOT/'blind10/sealed.json'),controls=digest(acquire10.P/'samples.json'))
    lock(DEV/'frozen.json',config)

def local():
    sys.path.insert(0,str(lab.HERE/'bridge'))
    from inprocess import LocalEnv
    certification()
    lab.tf.Env=LocalEnv
    assert fast10.use()

def job(j,row,idx):
    arm=ARMS[idx]
    return dict(tag=file(DEV,j,idx).stem,bot=c.controller('order11',preference=arm),root=str(DEV/'films'),
           archive=True,record=True,metrics=True,ticks=2,limit=900,label='normal'if not idx else arm,**row)

def decision(data):
    used=[x for x in data['maneuvers'] if x[1]=='paid-choice']
    assert len(used)<=1
    if not used:return None
    t,_,arm,producer,menu,free,cash,x=used[0]
    assert 13<=t<55 and arm in menu and menu['keep'] in order11.BASIC and len(menu)>=2
    assert len(menu)==len(set(menu.values())) and len(x)==len(order11.FEATURES)
    assert any(when<t and which=='Rocket'and value>0 for when,which,value in data['training'])
    kind=menu[arm]
    price=lab.tf.roster(data['job']['f'])[kind]['cost']
    assert cash>=free>=price and [t,kind,price]in data['training'],(data['job']['tag'],used,data['training'][:20])
    return dict(t=t,arm=arm,producer=producer,menu=menu,free=free,cash=cash,x=x,kind=kind,price=price)

def prefix(path,tag,result,event):
    side=result['job']['side']
    raw=path.read_bytes()
    header=proof10.replay_summary(raw,result['job'],tag,result)
    full=hashlib.sha256(raw).hexdigest()
    if not event:return dict(header=header,sha=full)
    t=round(event['t']*20)
    history=hashlib.sha256()
    now=0
    for line in raw.split(b'\n')[1:]:
        step=json.loads(line)
        assert step['tick']==now
        if now==t:
            # The other side acts from the same pre-step state. Results and
            # our subsequent same-batch commands may respond to altered funds.
            history.update(proof10.token(step['actions' if side else 'enemy_actions']).encode('ascii'))
            key='enemy_' if side else ''
            actions=step[key+'actions']
            replies=step[key+'results']
            rows=[(a,r)for a,r in zip(actions,replies,strict=True)
                if a.get('cmd')=='train'and a.get('actor')==event['producer']]
            assert len(rows)==1,(tag,rows)
            command,reply=rows[0]
            assert (command['kind']==event['kind']and reply.get('ok')and reply['actor']==event['producer']
               and reply.get('accepted',1)==1),(tag,command,reply,event)
            return dict(header=header,sha=full,prefix=history.hexdigest(),actor=reply['actor'],kind=command['kind'])
        assert now<t and 0<step['ticks']<=2 and len(step['states'])==16*step['ticks']
        history.update(line+b'\n')
        now+=step['ticks']
    raise RuntimeError(f'Offer missing from replay {tag}')

def validate_match(folder,j,k,result):
    event=decision(result)
    target=folder/'films'/result['replay']
    log=prefix(target,file(folder,j,k).stem,result,event)
    if folder==DEV:
        assert not k or event and event['arm']==ARMS[k]
        if k==0 and j<384:
            old=read(file(acquire10.P,j))
            assert old['checksum']==result['checksum']and old['training']==result['training']
            assert log['sha']==digest(acquire10.P/'films'/old['replay']),(j,log)
    return event,log

def play(args):
    j,k,spec=args
    match=lab.game(spec)
    d,_=validate_match(DEV,j,k,match)
    return 'skip'if not d else d['kind']

def work(jobs,n):
    start=time.monotonic()
    tally=Counter()
    jobs.sort(key=lambda z:(z[2]['group']in ('helm','own','navy','reserve'),z[2]['cash']),reverse=True)
    with ProcessPoolExecutor(max_workers=n,initializer=local)as p:
        futures=[p.submit(play,x)for x in jobs]
        for i,f in enumerate(as_completed(futures),1):
            tally[f.result()]+=1
            if i%120==0 or i==len(jobs):print('Matched',i,len(jobs),dict(tally),'wall',round(time.monotonic()-start,1),flush=True)

def build(rows,which,n):
    freeze()
    jobs=[(i,0,job(i,rows[i],0))for i in which]
    print('Production positions',len(jobs),flush=True)
    work(jobs,n)
    jobs=[]
    report=Counter()
    for i in which:
        e=decision(read(file(DEV,i)))
        if not e:continue
        report.update(list(e['menu']))
        for a in e['menu']:
            k=ARMS.index(a)
            if k:jobs.append((i,k,job(i,rows[i],k)))
    print('Feasible',dict(report),'alternatives',len(jobs),flush=True)
    assert jobs
    work(jobs,n)
    freeze()

def verify(folder,n):
    files=sorted((folder/'films').glob('v*.json'))
    referee=digest(Path(lab.EXE))
    cache=folder/'verified.json'
    done=read(cache)if cache.exists()else {}
    def check(f):
        return f.stem,confirm8.check(f,referee,done.get(f.stem))
    results={}
    with ThreadPoolExecutor(max_workers=n)as p:
        for i,(key,v)in enumerate(p.map(check,files),1):
            results[key]=v
            if i%128==0:
                confirm8.write(cache,{**done,**results})
                print('Checked',i,len(files),flush=True)
    confirm8.write(cache,results)
    print('Certified',len(results),'ticks',sum(q['ticks'] for q in results.values()),flush=True)
    return results

def common(e):
    if not e:return None
    return {k:v for k,v in e.items() if k not in ('arm','price','kind')}

def paired(folder,j,k,verified,label):
    source=file(folder,j,k)
    game=read(source)
    event,log=validate_match(folder,j,k,game)
    assert verified[source.stem]['sha256']==log['sha']
    info=dict(label=label,points=proof10.POINTS[game['result']],result=game['result'],seconds=game['seconds'],
            checksum=game['checksum'],**log)
    if event:
        # This is only an arrival of the same class. A later replacement or
        # another order of that type can produce it. Never use as a win label.
        completion=next((t for t,name,uid in game['commissioned'] if name==event['kind']and
                         event['t']<t<=event['t']+14),None)
        info.update(chosen=event['arm'],price=event['price'],arrival=completion)
    return game['job'],common(event),info

def collect(n):
    freeze()
    cases=read(DEV/'cases.json')
    verified=verify(DEV,n)
    rows=[]
    total=0
    tally=Counter()
    for j,row in enumerate(cases):
        spec,decision0,baseline=paired(DEV,j,0,verified,'keep')
        assert spec==job(j,row,0)
        total+=1
        replies={'keep':baseline}
        if decision0:
            for a in decision0['menu']:
                tally[a]+=1
                if a=='keep':continue
                k=ARMS.index(a)
                candidate,offer,reply=paired(DEV,j,k,verified,a)
                assert candidate==job(j,row,k)
                assert offer==decision0 and reply['chosen']==a
                assert (reply['header'],reply['prefix'])==(baseline['header'],baseline['prefix'])
                assert reply['kind']!=baseline['kind']and reply['sha']!=baseline['sha']
                replies[a]=reply
                total+=1
        rows.append(dict(case=j,offer=decision0,replies=replies))
    assert total==len(verified)
    data=dict(n=len(rows),slots=tally,games=total,features=order11.FEATURES,arms=ARMS,rows=rows,
        schedule=digest(DEV/'cases.json'),verified=digest(DEV/'verified.json'),frozen=digest(DEV/'frozen.json'))
    lock(DEV/'samples.json',data)
    print('Offers',dict(tally),'games',total,'original controls',384,flush=True)

def main():
    assert __debug__ and os.getenv('TF_QUIET')=='1'and not os.getenv('TF_TRAIN_FREEZE')
    n=min(8,int(os.getenv('TF_WORKERS','2')))
    rows,fresh=folders()
    if 'probe'in sys.argv:
        build(rows,[16*k+i for k in range(24) for i in [0,3]],min(6,n))
    if 'play'in sys.argv:build(rows,range(len(rows)),n)
    if 'verify'in sys.argv:collect(n)
if __name__=='__main__':main()
