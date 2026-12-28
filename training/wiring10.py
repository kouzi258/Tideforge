"""Hold non-neural execution paths open. Shares the sealed blind sample only.

The additional columns have no place in training, selection or the original
acceptance test. They use only the controller from before continued training.
"""
from pathlib import Path
from collections import Counter,defaultdict
from contextlib import ExitStack
from unittest.mock import patch
import argparse,csv,io,os,json,zipfile,hashlib,sys,tempfile
import lab,proof10,confirm8,chronotest10 as chrono,circuit10 as c,chronoreport10 as hist
from chronotest10 import ROOT,read,digest,lock
import helm_net
BASE=ROOT/'blind10'
P=ROOT/'wiring10'
ORDER=['off','routeRules','nonNeural','shipped:no-ppo','shipped']
SUBSET=ORDER[1:-1]
FILES=('WIRING_10.md','wiring10.py','proof10.py','circuit10.py','blinddraw10.py','blind10.py')
PRIMARY=['nonNeural','shipped']
SECONDARY=[list(pair)for pair in zip(ORDER,ORDER[1:])]
FIELDS=['map','f','cash_band','group','other','side']
def variants():
    original=read(ROOT/'approved8/best.json')
    assert helm_net.read_model('shipped')==original
    assert set(original)==set('version features actions w b v c expedition industry navigation outlook prior'.split())
    # Do not allow even accidentally reachable copies of the PPO weights.
    default={k:original[k] for k in ('version','features','actions','prior')}
    default.update(w=[[0.]*helm_net.N_IN],b=[0.],v=[[0.]for _ in range(helm_net.WIDTH_OUT)],
                   c=[0.]*helm_net.WIDTH_OUT)
    groups=dict(routeRules={},nonNeural={'expedition':original['expedition']})
    models={}
    for name,flags in groups.items():
        path=P/(name+'.json')
        m=dict(**default,**flags,navigation=dict(original['navigation'],ensemble=[]))
        assert helm_net.validate(m)==m
        lock(path,m)
        assert helm_net.read_model(str(path))==m
        models[name]=c.controller(model=path,tactics=False)
    models['shipped:no-ppo']=c.controller(tactics=False)
    for name,spec in models.items():
        instance=lab.load_bot(spec)
        assert instance.tactics is False and instance.model==spec['params']['model']
    return models

def prepare():
    P.mkdir(parents=True,exist_ok=True)
    tests=variants()
    lock(P/'design.json',dict(arms=ORDER,variants=tests,primary=PRIMARY,secondary=SECONDARY,
         members=c.outputs(tests),n=1024,engine=digest(Path(lab.EXE)),bots=chrono.inventory(lab.ARENA/'bots'),
         source={k:digest(lab.HERE/k)for k in FILES}))
    print('Neural diagnostic registered',digest(P/'design.json'),flush=True)
    return tests

def prior():
    # Require the unmodified conclusion of the original test before collecting any data.
    decision=read(BASE/'decision.json')
    assert decision['sealed']==digest(BASE/'sealed.json')
    import blind10
    ref,tests=blind10.check()
    assert all(tests[k]==c.controller(model=k)for k in ('off','shipped'))
    assert len(read(BASE/'panel.json')['panel'])==1024
    return ref,tests

def probe(k,j):
    """Trace real calls against native opponents, plus an exact replay comparison."""
    import options8,sea_value,outlook,navigation
    d=BASE if k in ('off','shipped')else P
    tag=f'v{read(d/"methods.json").index(k):02}_{j:04}'
    movie=read(d/'films'/(tag+'.json'))
    req=movie['job']
    assert req['rival']in lab.TIERS
    calls=Counter()
    def wrapper(old,key):
        def capture(*args,**kwargs):
            label=key
            if key=='scores':
                if tuple(args[0]['arms'])==navigation.ARMS:
                    label='navigation' if args[0]['ensemble']else 'ruleReview'
                else:
                    assert tuple(args[0]['arms'])==options8.ARMS
                    label='industry'
            calls[label]+=1
            out=old(*args,**kwargs)
            if label=='ruleReview':assert out==[0.]*len(navigation.ARMS)
            return out
        return capture
    with tempfile.TemporaryDirectory(prefix='net-isolation-')as local,ExitStack()as stack:
        for mod,key in [(options8,'scores'),(helm_net,'forward'),(outlook,'predict'),(sea_value,'evaluate')]:
            stack.enter_context(patch.object(mod,key,wrapper(getattr(mod,key),key)))
        result=lab.game(dict(req,root=local))
        sha=digest(Path(local)/result['replay'])
        assert sha==digest(d/'films'/movie['replay'])
    allowed={'off':set(),'routeRules':{'ruleReview'},'nonNeural':{'ruleReview','evaluate'},
             'shipped:no-ppo':{'navigation','industry','predict','evaluate'},
             'shipped':{'navigation','industry','predict','evaluate','forward'}}
    assert set(calls)<=allowed[k],(k,calls)
    return dict(number=j+1,arm=k,calls=dict(calls),sha256=sha)
def sample_probes(rows):
    pick=[]
    for name in ('impossible_full','impossible_attack'):
        indexes=[j for j,x in enumerate(rows)if x['other']==name]
        pick.extend([min(indexes,key=lambda j:rows[j]['cash']),max(indexes,key=lambda j:rows[j]['cash'])])
    checks=[probe(k,j)for j in pick for k in ORDER]
    cover={'off':set(),'routeRules':{'ruleReview'},'nonNeural':{'ruleReview','evaluate'},
           'shipped:no-ppo':{'navigation','industry','predict','evaluate'},
           'shipped':{'navigation','industry','predict','evaluate','forward'}}
    merged,missing={},{}
    for k in ORDER:
        counts=sum((Counter(x['calls'])for x in checks if x['arm']==k),Counter())
        # Diagnose reachability without choosing by winner. Try up to eight
        # further native setups in panel order, and explicitly list any gap.
        tested=0
        for idx,q in enumerate(rows):
            if set(counts)==cover[k] or tested>=8:break
            if idx in pick or q['rival']not in ('impossible_full','impossible_attack'):continue
            hit=probe(k,idx)
            hit['extra']=True
            checks.append(hit)
            counts.update(hit['calls'])
            tested+=1
        merged[k]=counts
        missing[k]=sorted(cover[k]-set(counts))
    assert merged['shipped']['forward'] and not any(merged[k]['forward']for k in ORDER[:-1])
    assert merged['shipped:no-ppo']['predict'] and merged['nonNeural']['ruleReview']
    print('Expected paths not observed',missing,flush=True)
    print('Verified neural calls',merged,flush=True)
    lock(P/'probes.json',dict(cases=checks,total=merged,not_observed=missing))

def play():
    ref,_=prior()
    tests=prepare()
    rows=read(BASE/'panel.json')['panel']
    assert ref['panels']['panel.json']==digest(BASE/'panel.json')
    c.panel(P,rows,tests,ref['seed'],('wiring10','visitor10'),archive=True,progress=128)
    assert digest(P/'panel.json')==digest(BASE/'panel.json')
    prior()
    sample_probes(rows)
    prepare()

def pair(table,a,b):
    return next(i for i in table['contrasts']if (i['reference'],i['candidate'])==(a,b))

def check_artifacts():
    """Local paths may move. Resolve the three artifacts by their roles."""
    design=read(P/'design.json')
    frozen=read(P/'frozen.json')
    assert design['variants']==frozen['tests']
    assert design['members']==frozen['weight_hash']
    assert design['bots']==frozen['bots']==chrono.inventory(lab.ARENA/'bots')
    for name,h in design['source'].items():assert digest(lab.HERE/name)==h,name
    for name,h in frozen['source'].items():assert digest(lab.HERE/(name+'.py'))==h,name
    for arm in SUBSET:
        path=ROOT/'approved8/best.json'if arm=='shipped:no-ppo'else P/(arm+'.json')
        assert digest(path)==design['members'][arm],arm
    assert design['engine']==frozen['engine']==digest(Path(lab.EXE))
    assert digest(P/'panel.json')==digest(BASE/'panel.json')
    assert design['primary']==PRIMARY and design['secondary']==SECONDARY
    assert read(P/'probes.json')['total']['off']=={}
    assert read(P/'contrasts.json')['design']==digest(P/'design.json') if (P/'contrasts.json').exists()else True

def combine(verify=True):
    """Also runs in the extracted research kit without any TFRs or local paths."""
    check_artifacts()
    cfg=read(P/'design.json')
    tables={p:read(p/'evidence.json')for p in (BASE,P)}
    records={p:read(p/'verified.json')for p in tables}
    variants={p:read(p/'methods.json')for p in tables}
    assert variants[P]==SUBSET and cfg['arms']==ORDER and cfg['primary']==PRIMARY and cfg['secondary']==SECONDARY
    panel=read(P/'panel.json')
    assert panel==read(BASE/'panel.json')
    cases=panel['panel']
    assert len(cases)==cfg['n']==1024
    matrix={k:[]for k in ORDER}
    engines=set()
    for f,data in tables.items():
        assert data['schedule']['verification_engine']==cfg['engine']==digest(Path(lab.EXE))
        assert data['schedule']['panel_sha256']==digest(f/'panel.json')
        assert data['schedule']['methods_sha256']==digest(f/'methods.json')
        assert data['schedule']['checked_replays']==len(records[f])==len(cases)*len(variants[f])
    for j,row in enumerate(cases):
        same=[]
        for key in ORDER:
            root=P if key in SUBSET else BASE
            tag=f'v{variants[root].index(key):02}_{j:04}'
            item=read(root/'films'/(tag+'.json'))
            job=item['job']
            assert job['label']==key and job['tag']==tag and all(job[k]==v for k,v in row.items())
            assert job['bot']==(cfg['variants'][key] if root==P else c.controller(model=key))
            assert proof10.token(job['bot'])==tables[root]['schedule']['bot_spec_sha256'][key]
            assert job['ticks']==2 and job['limit']==900 and job['record']and not job.get('rollout')
            assert item['checksum']==records[root][tag]['checksum']
            if verify:same.append(proof10.check_entry(root,tag,item,records[root],engines,True))
            matrix[key].append(dict(result=item['result'],checksum=item['checksum'],seconds=item['seconds'],
                     bad=sum(item['bad'].values()),rival_bad=sum(item['rival_bad'].values())))
        if verify:assert len(set(same))==1
    if verify:assert engines=={cfg['engine']}
    results=proof10.table(matrix,ORDER,range(len(cases)),True)
    for name,r in results['methods'].items():
        assert r==tables[P if name in SUBSET else BASE]['overall']['methods'][name]
    groups={}
    for field in FIELDS:
        parts=defaultdict(list)
        for i,q in enumerate(cases):parts[proof10.category(q,field)].append(i)
        groups[field]={k:proof10.table(matrix,ORDER,j)for k,j in parts.items()}
    def concise(row):
        return {k:v for k,v in row.items()if k not in ('transition','improved_cases','regressed_cases','p_win_holm')}
    main=concise(pair(results,*PRIMARY))
    effects=[concise(pair(results,*p))for p in SECONDARY]
    current=0.
    for i,t in enumerate(sorted(effects,key=lambda v:v['p_win'])):
        current=max(current,min(1.,t['p_win']*(len(effects)-i)))
        t['adjusted']=current
    for t in [main,*effects]:
        t['passed']=bool(t.get('adjusted',t['p_win'])<.05 and t['win_ci95_pp'][0]>0)
    print('Isolated neural system',main,'steps',effects,flush=True)
    source={p.name:digest(p/'verified.json')for p in tables}
    report=dict(design=digest(P/'design.json'),checks=digest(P/'probes.json'),receipts=source,
             primary=main,steps=effects,overall=results,groups=groups,
             extra_tick_count=sum(v['ticks']for v in records[P].values()),extra=len(records[P]))
    if verify:lock(P/'contrasts.json',report)
    else:assert report==read(P/'contrasts.json')
    return report

def export():
    prior()
    prepare()
    refs=read(P/'verified.json')
    root=hist.FOLDER
    info=read(P/'contrasts.json')
    plan=read(P/'panel.json')['panel']
    buf=io.StringIO(newline='')
    writer=csv.writer(buf)
    writer.writerow(['number','arm','cash','map','faction','enemy','other','group','side','result','seconds',
                    'ticks','sha256','file','zip'])
    out=root/'神经网络隔离验证录像.zip'
    tmp=out.with_suffix('.part')
    existing=read(BASE/'verified.json')
    origin=read(BASE/'methods.json')
    with zipfile.ZipFile(tmp,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3)as z:
        for j,q in enumerate(plan):
            for k in ORDER:
                own=k in SUBSET
                h=P if own else BASE
                v=(SUBSET if own else origin).index(k)
                tag=f'v{v:02}_{j:04}'
                row=read(h/'films'/(tag+'.json'))
                proof=(refs if own else existing)[tag]
                target=('wiring'if own else 'blind')+f'/{j+1:04}/v{v:02}.tfr'
                if own:
                    blob=(P/'films'/row['replay']).read_bytes()
                    assert proof['sha256']==hashlib.sha256(blob).hexdigest()
                    assert b'"human":true'not in blob.partition(b'\n')[0]
                    z.writestr(target,blob)
                writer.writerow([j+1,k,*[q[r]for r in ('cash','map','f','ef','other','group','side')],
                          row['result'],row['seconds'],proof['ticks'],proof['sha256'],target,
                          out.name if own else '最终盲测与接手录像.zip'])
            if j%128==127:print('Archived',j+1,'rows',flush=True)
        for k in ('verified','panel','methods','frozen','design','probes','contrasts','evidence'):
            z.write(P/(k+'.json'),k+'.json')
        for k in ('WIRING_10.md','wiring10.py'):z.write(lab.HERE/k,k)
        content=buf.getvalue().encode('utf-8-sig')
        z.writestr('columns.csv',content)
        z.writestr('先读我.md',f"""# 铸潮 · 网络与路线判断

共用 1,024 组开局。新录 {info['extra']:,} 局，逐帧核对 {info['extra_tick_count']:,} 帧。解压并用游戏的对局回放功能打开 .tfr。columns.csv 列出 5 个分支的文件名和所属压缩包。同一编号开局一致，side 为 0 时看西侧，为 1 时看东侧。
 
本卷 v00 为开启基地车路线复核的无模型版，v01 同时开启线性远征估分，v02 另启用辅助神经网络。完整策略和全关对照复用《最终盲测与接手录像.zip》的 blind 目录。请先看 WIRING_10.md 中的切换顺序和判据。各组对比共享开局，录像次数不等于独立样本量。
""".encode('utf8'))
    with zipfile.ZipFile(tmp)as z:
        assert len([k for k in z.namelist()if k.endswith('.tfr')])==info['extra']==3072 and z.testzip()is None
    tmp.replace(out)
    hist.save(root/'网络组件同局明细.csv',content)
    hist.save(root/'神经网络隔离结果.json',(P/'contrasts.json').read_bytes())
    print('Saved neural isolation films',digest(out),out.stat().st_size,flush=True)
if __name__=='__main__':
    assert os.environ.get('TF_QUIET')=='1' and __debug__ and not os.environ.get('TF_TRAIN_FREEZE')
    p=argparse.ArgumentParser()
    p.add_argument('phases',nargs='+',choices=('prepare','play','combine','export'))
    for act in p.parse_args().phases:globals()[act]()
