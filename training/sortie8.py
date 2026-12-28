"""Read a finished TFR through the official, checked post-match event stream.

Counts are deliberately conservative. Solo = from spawn to destruction no other
friendly Gunship lived concurrently, even on the other side of the map. This
does not mean that artillery, scouts or ground units were absent. No access to
this information is provided to the controller.
"""
from pathlib import Path
from itertools import combinations
from concurrent.futures import ThreadPoolExecutor,as_completed
import argparse,os,math,json,hashlib,subprocess
import lab

ROOT=lab.HERE/'runs'
DIST=28
WINDOW=240
SIZE=3
def load(p):return json.loads(p.read_bytes())
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def save(p,data):
    tmp=p.with_suffix('.part')
    tmp.write_text(json.dumps(data,ensure_ascii=False,sort_keys=True,allow_nan=False)+'\n',encoding='utf8')
    tmp.replace(p)

def flights(events,seat):
    live={}
    rows=[]
    peak=0
    for e in events:
        if e.get('kind')!='Gunship' or e['side']!=seat:continue
        what=e['event']
        if what not in ('spawn','destroy','remove'):continue
        time=e['tick']/20
        uid=e['actor']
        if what=='spawn':
            assert uid not in live
            for flight in live.values():flight['solo']=False
            flight=dict(id=uid,born=time,solo=not live,outcome='survived')
            live[uid]=flight
            rows.append(flight)
            peak=max(peak,len(live))
        else:
            flight=live.pop(uid)
            flight.update(end=time,at=e['at'],outcome=what)
    dead=sorted([v for v in rows if v['outcome']=='destroy'],key=lambda v:v['end'])
    cycles=[]
    run=0
    for i in range(len(dead)):
        streak=dead[i:i+SIZE]
        if len(streak)<SIZE:break
        repeated=(all(v['solo']for v in streak) and streak[-1]['end']-streak[0]['end']<=WINDOW and
                  all(math.dist(v['at'],w['at'])<=DIST for v,w in combinations(streak,2)))
        if repeated:
            ids=[q['id']for q in streak]
            if run:cycles[-1].append(ids[-1])
            else:cycles.append(ids)
            run+=1
        else:run=0
    return dict(aircraft=len(rows),peak=peak,dead=len(dead),solo=sum(q['solo']for q in dead),
                repeated=int(bool(cycles)),longest=max([0]+list(map(len,cycles))),cycles=cycles,flights=rows)

def observe(path,seat,expected=None):
    records=[]
    final=None
    # Stride only thins world snapshots. Events still cover every 50ms tick.
    with subprocess.Popen([lab.EXE,'--replay-data',str(path),'world','200'],stdout=subprocess.PIPE) as p:
        for line in p.stdout:
            obj=json.loads(line)
            if obj.get('type') in ('events','frame'):
                records.extend(e for e in obj['events'] if e.get('kind')=='Gunship')
            if obj.get('type')=='end':final=obj['record']['end']
        if p.wait()!=0 or not final:raise ValueError('Could not verify '+path.name)
    if expected is not None:assert final['checksum']==expected
    return dict(checksum=final['checksum'],tick=final['tick'],seat=seat,**flights(records,seat))

def audit(path,out,version):
    q=load(path)
    seat=q['job']['side']
    filepath=path.parent/q['replay']
    key=path.stem
    source=digest(filepath)
    assert not q['job'].get('blitz') and not q['job'].get('turnover')
    tag=dict(code=version,archive=source)
    saved=out/(key+'.json')
    if saved.is_file():
        cached=load(saved)
        if all(cached[k]==v for k,v in tag.items()):
            assert cached['checksum']==q['checksum'] and cached['seat']==seat
            return cached
    # Standard starts do not include helicopters. Analyse every purchase,
    # independently of the number of subsequent deliveries or deaths.
    active=any(k=='Gunship' for t,k,cost in q['training'])
    if active:
        data=observe(filepath,seat,q['checksum'])
        assert data['tick']==round(20*q['seconds'])
    else:
        assert not any(k=='Gunship' for _,k,_ in q['commissioned'])
        data=dict(checksum=q['checksum'],seat=seat,tick=round(20*q['seconds']),**flights([],seat))
    sample=dict(**tag,sampled=active,**data)
    save(saved,sample)
    return sample

def basket(samples):
    totals={k:sum(v[k] for v in samples) for k in ('aircraft','dead','solo','sampled','repeated')}
    return dict(n=len(samples),longest=max(v['longest'] for v in samples),formed=sum(v['peak']>=3 for v in samples),**totals)
def series(root):
    assert os.getenv('TF_QUIET')=='1'
    methods=load(root/'methods.json')
    n=len(load(root/'panel.json')['panel'])
    index=load(root/'analysis.json')['groups'] if (root/'analysis.json').is_file()else dict(all=list(range(n)))
    out=root/'wings'
    out.mkdir(exist_ok=True)
    code=digest(Path(__file__))
    data={}
    with ThreadPoolExecutor(max_workers=2)as pool:
        jobs={pool.submit(audit,root/'films'/(key+'.json'),out,code):key for key in (
            f'v{j:02}_{i:04}'for i in range(n) for j in range(len(methods)))}
        for future in as_completed(jobs):
            data[jobs[future]]=future.result()
            if len(data)%48==0:print('wing audit',len(data),len(jobs),flush=True)
    summary={tag:[basket([data[f'v{j:02}_{i:04}']for i in group])for j in range(len(methods))]
             for tag,group in index.items() if group}
    for tag in ('all','fresh','rehearsal','common_lead'):
        if tag in summary:print(tag,[(x['aircraft'],x['dead'],x['solo'],x['repeated']) for x in summary[tag]],flush=True)
    save(root/'sorties.json',dict(groups=summary,games=data,methods=methods,
               size=SIZE,window=WINDOW,distance=DIST,code=code,engine=digest(Path(lab.EXE))))
    return summary

def test():
    def out(id,t,p):return dict(tick=t*20,event='destroy',kind='Gunship',actor=id,at=[p,0],side=1)
    def create(id,t):return dict(tick=t*20,event='spawn',kind='Gunship',actor=id,side=1)
    solo=[create(1,1),out(1,22,4),create(2,45),out(2,50,14),create(3,114),out(3,183,32)]
    assert flights(solo,0)['dead']==0
    a=flights(solo,1)
    assert a['cycles']==[[1,2,3]] and a['longest']==3 and a['solo']==3 and a['peak']==1
    assert not flights(solo[:-1]+[out(3,262.05,0)],1)['repeated']
    assert not flights(solo[:-1]+[out(3,127,32.1)],1)['repeated']
    together=flights([solo[0],solo[2],solo[1]]+solo[3:],1)
    assert together['dead']==3 and together['solo']==1 and not together['repeated']
    longer=flights(solo+[create(7,192),out(7,230,16),create(8,280)],1)
    assert longer['cycles']==[[1,2,3,7]] and longer['peak']==1 and longer['dead']==4
    print('flight checks passed',flush=True)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('folder',nargs='?')
    parser.add_argument('--file',type=Path)
    parser.add_argument('--seat',type=int,choices=(0,1),default=0)
    args=parser.parse_args()
    test()
    if args.file:print(json.dumps(observe(args.file,args.seat),ensure_ascii=False,indent=2))
    if args.folder:series(ROOT/args.folder)
