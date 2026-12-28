"""Exploratory 2x2 comparison. The original three samples remain frozen."""
from pathlib import Path
import os,sys,json,tempfile,zipfile,csv,io
from collections import defaultdict,Counter
import lab,recheck10 as rep,chronotest10 as chrono,chronoreport10 as hist,proof10,confirm8,helm_net
from chronotest10 import ROOT,read,digest,lock
from concurrent.futures import ProcessPoolExecutor,as_completed
P=ROOT/'factor10'
LABEL='mainOnly'
ORIGINAL=rep.ROOT
SPEC=dict(module='mainonly10',params={})
ORDER=['off',LABEL,'shipped:no-ppo','shipped']
def prepare():
    rows=rep.seal()
    assert read(ORIGINAL/'evidence.json')['schedule']['checked_replays']==1536
    inputs=('FACTOR_10.md','factor10.py','mainonly10.py')
    lock(P/'frozen.json',dict(original=digest(ORIGINAL/'lock.json'),panel=digest(ORIGINAL/'panel.json'),
         old=digest(ORIGINAL/'evidence.json'),spec=SPEC,source={k:digest(lab.HERE/k)for k in inputs}))
    return chrono.describe(P,rows,[LABEL])
def task(i,x):
    return dict(tag=f'v00_{i:04}',root=str(P/'films'),bot=SPEC,label=LABEL,record=True,archive=True,metrics=True,
                ticks=2,limit=900,**x)
def run(rows,n):
    jobs=[task(i,x)for i,x in enumerate(rows)]
    jobs.sort(key=lambda j:(j['other']in('field','patrol','flotilla','pivot','coast'),j['cash']),reverse=True)
    with ProcessPoolExecutor(max_workers=n)as pool:
        work=[pool.submit(lab.game,j)for j in jobs]
        for c,z in enumerate(as_completed(work),1):
            assert z.result()['checksum']
            if c%64==0:print('main only',c,'of',len(rows),flush=True)
    assert prepare()==rows
    chrono.confirm(P,n)

def probe(rows,native=0):
    source=read(P/'films'/f'v00_{native:04}.json')
    cmd=source['job']
    assert cmd['rival']in lab.TIERS
    read_model,forward=helm_net.read_model,helm_net.forward
    calls=Counter()
    def get(k):
        calls[sys._getframe(1).f_code.co_name]+=1
        assert k=='shipped' and sys._getframe(1).f_code.co_name=='pick_plan'
        return read_model(k)
    def act(*args):
        calls['forward']+=1
        return forward(*args)
    try:
        helm_net.read_model=get
        helm_net.forward=act
        with tempfile.TemporaryDirectory(prefix='main-only-')as home:
            result=lab.game(dict(cmd,root=home))
            assert digest(Path(home)/result['replay'])==digest(P/'films'/source['replay'])
    finally:
        helm_net.read_model=read_model
        helm_net.forward=forward
    assert set(calls)=={'forward','pick_plan'} and calls['forward']==calls['pick_plan']>0
    return dict(orders=digest(P/'films'/source['replay']),counts=dict(calls),index=native)

def report(rows,probed):
    numbers={ORIGINAL:read(ORIGINAL/'methods.json'),P:[LABEL]}
    verified={r:read(r/'verified.json')for r in numbers}
    data={k:[]for k in ORDER}
    engines=set()
    for j,q in enumerate(rows):
        same=[]
        for name in ORDER:
            root=P if name==LABEL else ORIGINAL
            tag=f'v{numbers[root].index(name):02}_{j:04}'
            item=read(root/'films'/(tag+'.json'))
            job=item['job']
            assert job['tag']==tag and job['label']==name and all(job[k]==v for k,v in q.items())
            assert job['bot']==(SPEC if name==LABEL else chrono.controller(name))
            assert not job.get('rollout')and job['record']and job['ticks']==2 and job['limit']==900
            same.append(proof10.check_entry(root,tag,item,verified[root],engines,True))
            data[name].append(dict(result=item['result'],checksum=item['checksum'],seconds=item['seconds'],
                  bad=sum(item['bad'].values()),rival_bad=sum(item['rival_bad'].values())))
        assert len(set(same))==1
    assert engines=={digest(Path(lab.EXE))}
    overall=proof10.table(data,ORDER,range(len(rows)),True)
    groups={}
    for field in ('cash_band','f','map','other','side'):
        parts=defaultdict(list)
        for i,q in enumerate(rows):parts[proof10.category(q,field)].append(i)
        groups[field]={k:proof10.table(data,ORDER,j)for k,j in parts.items()}
    old=read(ORIGINAL/'evidence.json')
    assert all(v==overall['methods'][k]for k,v in old['overall']['methods'].items())
    effects=[q.copy()for q in overall['contrasts']if LABEL in (q['reference'],q['candidate'])and 'shipped:no-ppo'not in(q['reference'],q['candidate'])]
    assert len(effects)==2
    adj=0.
    for i,t in enumerate(sorted(effects,key=lambda x:x['p_win'])):
        adj=max(adj,min(1.,(2-i)*t['p_win']))
        t['adjusted_aux']=adj
        print('Exploratory',rep.contrast(t),flush=True)
    evidence=dict(schedule=dict(cases=len(rows),checked_replays=len(rows),order=ORDER,
             verification_engine=next(iter(engines)),panel_sha256=digest(P/'panel.json'),methods_sha256=digest(P/'methods.json'),
             reference=digest(ORIGINAL/'verified.json'),extra=digest(P/'verified.json'),repeated_descriptors=[]),
             overall=overall,groups=groups,additional=effects,probe=probed)
    lock(P/'evidence.json',evidence)
    print('Added main only',overall['methods'][LABEL],probed,flush=True)

def export():
    path=hist.FOLDER/'仅主策略补充录像.zip'
    part=path.with_suffix('.zip.part')
    check=read(P/'verified.json')
    out=io.StringIO(newline='')
    w=csv.writer(out)
    w.writerow(['case','cash','map','faction','other','side','outcome','seconds','sha256','file'])
    with zipfile.ZipFile(part,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3)as z:
        for idx,q in enumerate(read(P/'panel.json')['panel']):
            tag=f'v00_{idx:04}'
            row=read(P/'films'/(tag+'.json'))
            replay=P/'films'/row['replay']
            target=f'recheck/{idx+1:03}/v03.tfr'
            assert digest(replay)==check[tag]['sha256']
            z.write(replay,target)
            w.writerow([idx+1,*[q[k]for k in ('cash','map','f','other','side')],row['result'],row['seconds'],check[tag]['sha256'],target])
        z.writestr('factor.csv',out.getvalue().encode('utf-8-sig'))
        for f in ('frozen','verified','panel','evidence'):z.write(P/(f+'.json'),'factor/'+f+'.json')
        for f in ('factor10.py','mainonly10.py','FACTOR_10.md'):z.write(lab.HERE/f,'factor/'+f)
        z.writestr('先读我.txt','用同一个编号对照网络复测录像包。这里的 v03 只开主策略。v00 全关，v01 仅辅助，v02 完整，这三列保留在网络复测包中。原始程序内部单列保存 v03，使用索引 v00。'.encode('utf8'))
    with zipfile.ZipFile(part)as z:assert z.testzip()is None
    part.replace(path)
    hist.save(hist.FOLDER/'仅主策略配对.json',(P/'evidence.json').read_bytes())

if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and not os.getenv('TF_TRAIN_FREEZE')and __debug__
    rows=prepare()
    run(rows,int(os.getenv('TF_WORKERS',2)))
    report(rows,[probe(rows,j)for j in (0,8,37)])
    export()
