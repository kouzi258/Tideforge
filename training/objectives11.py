"""After the match, measure actual control on the map using the replay engine.
No feature from this module is imported by a controller or a training script.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor,as_completed
from collections import Counter
import os,sys,subprocess,json,time,statistics,hashlib,csv,io
import lab
from chronotest10 import ROOT,read,digest,lock
from chronoreport10 import FOLDER,save
P=ROOT/'objectives11'
STRIDE=40
TOWERS=('Turret','Sam','Bastion','Citadel')
PANELS=('chronicle10','blind10/transfer','ordercheck11')
def measures(path,meta,seat,start,limit,map_name):
    assert digest(path)==meta['sha256']
    board=read(lab.ARENA/'data'/(map_name+'.json'))
    assert board['mines'][6]['pad']==[0,12] and not board['mines'][6]['sea']
    log={}
    facilities={}
    initial={}
    targeting={}
    losses=[]
    idle=None
    last_t=None
    captures=[]
    events=[]
    orders=Counter()
    found_mine=False
    checked=0
    stop=start+limit
    def once(k,t):
        if t>=start and t<=stop:log.setdefault(k,t)
    final=None
    with subprocess.Popen([lab.EXE,'--replay-data',str(path),'world',str(STRIDE)],stdout=subprocess.PIPE)as p:
        for line in p.stdout:
            is_frame=line.startswith(b'{"type":"frame",')
            if not is_frame and b'"type":"end"'not in line and b'"type":"events"'not in line:continue
            if is_frame and last_t is not None and last_t>stop:continue
            row=json.loads(line)
            if row['type']=='end':
                final=row['record']['end']
                continue
            for e in row.get('events',[]):
                k,act,uid,t=e.get('kind'),e['event'],e.get('actor'),e['tick']/20
                if not start<=t<=stop:continue
                if e['side']!=seat:continue
                if act=='capture':
                    dest=facilities.get(e['target'],k)
                    captures.append([t,uid,dest,e['target']])
                    once('took_'+dest,t)
                    once('capture',t)
                    if k=='Station':once('service',t)
                    else:once('enemy_building',t)
                if act=='train':
                    orders[k]+=1
                    if k in ('Engineer','Rocket','Rifle','Gunship','Tank','Academy','Factory','Refinery','Lab','MCV'):
                        once('buy_'+k,t)
                if k=='Engineer' and act in ('spawn','destroy','train','cancel'):events.append([t,act,uid])
                if k=='Gunship' and act=='spawn':once('built_gunship',t)
                if k=='Tank'and act=='spawn':once('built_tank',t)
                if act=='destroy':
                    if uid in targeting and 0<=t-targeting[uid]<=3:
                        losses.append([t,k,uid,targeting[uid]])
                        once('loss_after_lock',t)
                    if k in ('Factory','Hauler','Refinery','Gunship'):once('lost_'+k,t)
            if not is_frame:continue
            t=row['seconds']
            last_t=t
            units=row['units']
            if not t:
                facilities={u['id']:u['service'] for u in units if u['kind']=='Station'}
                initial={u['id']:u['kind']for u in units if u['side']==seat}
            if not start<=t<=stop:continue
            checked+=1
            team=[u for u in units if u['side']==seat]
            other=[u for u in units if u['side']==1-seat]
            ids={u['id']:u for u in team}
            towers={u['id']for u in other if u['kind']in TOWERS and u['ready']}
            if towers:once('enemy_tower',t)
            for u in other:
                if u['id']in towers and u.get('engaged')in ids:
                    v=ids[u['engaged']]
                    if not v.get('keeps_in_play') and not v.get('aboard') and v['kind']not in ('Wall','House','Station','MCV'):
                        targeting[v['id']]=t
                        once('tower_lock',t)
            if any(u.get('engaged') in towers for u in team):once('engaged_tower',t)
            mines={u['mine']for u in team if u['kind']=='Refinery' and u.get('worker') and u['ready']}
            if mines:
                once('one',t)
                found_mine=True
                if idle is not None:once('resumed',t)
            elif found_mine and idle is None:
                idle=t
                once('outage',t)
            if len(mines)>=2:once('second',t)
            if 6 in mines:once('middle',t)
            if any(board['mines'][m]['sea']for m in mines if 0<=m<len(board['mines'])):once('water_ore',t)
            if any(u['kind']=='House' and not u.get('fort')and u.get('passengers') for u in team):once('house',t)
            if any(u['kind']=='Station' and u.get('service')=='supply'for u in team):once('hold_supply',t)
            if any(u['kind']=='Tank'and u['id']not in initial and u['ready'] for u in team):once('new_tank',t)
            if any(u['kind']=='MCV' and u.get('sea') for u in team):once('sea_mcv',t)
            if any(u['kind']=='Lander'and u.get('passengers') for u in team):once('loaded',t)
            if any(u['kind']=='Lander' and not u.get('passengers') and seat in u['visible_to'] for u in other):once('visible_empty_lander',t)
            if any(u['kind']=='Lander' and not u.get('passengers') and 1-seat in u['visible_to'] for u in team):once('sent_empty_lander',t)
            if row['sides'][seat]['technology']>=2:once('tech2',t)
            if any(u['kind']=='Factory' and u['ready'] for u in team):
                once('factory',t)
                if 'no_factory'in log:once('factory_again',t)
            elif 'factory'in log:once('no_factory',t)
    assert not p.returncode and final and final['tick']==meta['ticks'] and final['checksum']==meta['checksum'],path
    return dict(first=log,locked_losses=losses,captures=captures,engineers=events,orders=orders,
                frames=checked,end=final['tick']/20,start=start,clip=min(stop,final['tick']/20))

def replay(task):
    name,uid,j,k,tag,stamp,ref=task
    sample=ROOT/name/'films'/(tag+'.json')
    record=read(sample)
    job=record['job']
    assert job['label']==k and job['tag']==tag and record['checksum']==stamp['checksum']and not job.get('human')
    assert all(job[key]==v for key,v in ref.items())
    cache=P/'frames'/digest(Path(__file__))[:12]/uid/(tag+'.json')
    q=dict(study=name,number=j+1,arm=k,tag=tag,sha=stamp['sha256'],checksum=stamp['checksum'],
       status=record['result'],side=job['side'],map=job['map'],faction=job['f'],cash=job['cash'],group=job.get('group',''))
    if cache.is_file():
        saved=read(cache)
        assert all(saved[h]==v for h,v in q.items())
        return saved
    field=measures(sample.parent/record['replay'],stamp,job['side'],job.get('turnover',0),180,job['map'])
    q.update(field)
    lock(cache,q)
    return q

def agenda(name):
    assert name in PANELS
    if name.startswith('blind'):assert (ROOT/'blind10/decision.json').exists()
    folder=ROOT/name
    methods=read(folder/'methods.json')
    manifest=read(folder/'verified.json')
    cases=read(folder/'panel.json')['panel']
    proof=read(folder/'evidence.json')['schedule']
    assert len(manifest)==proof['checked_replays']==len(methods)*len(cases)
    assert digest(folder/'panel.json')==proof['panel_sha256'] and digest(folder/'methods.json')==proof['methods_sha256']
    exe=digest(Path(lab.EXE))
    assert proof['verification_engine']==exe
    chosen=list(range(len(cases)))
    if name=='ordercheck11':
        # Only cases where the real action changed. Counts are conditional
        # diagnostics, not an independent win-rate estimate.
        records=read(folder/'transactions.json')
        chosen=[q['case']for q in records if q['replies']['original'].get('kind')!=q['replies']['conditional'].get('kind')]
        selected=['original','conditional']
    elif name=='blind10/transfer':selected=['shipped','challenger']
    else:selected=methods
    tasks=[]
    for label in selected:
        i=methods.index(label)
        for j in chosen:
            tag=f'v{i:02}_{j:04}'
            v=manifest[tag]
            assert v['engine']==exe
            tasks.append((name,name.replace('/','-'),j,label,tag,v,cases[j]))
    return tasks,selected

def study(name,probe=False):
    tasks,labels=agenda(name)
    uid=name.replace('/','-')
    if probe:tasks=tasks[:3]+tasks[-3:]
    if not probe:lock(P/(uid+'-frozen.json'),dict(study=name,referee=digest(Path(lab.EXE)),script=digest(Path(__file__)),
                     labels=labels,cases=[[t[4],t[5]['sha256']]for t in tasks],interval=STRIDE))
    limit=min(6,int(os.getenv('TF_WORKERS',2)))
    out=[]
    start=time.monotonic()
    with ThreadPoolExecutor(max_workers=limit)as p:
        for i,q in enumerate(p.map(replay,tasks),1):
            out.append(q)
            if probe:print(q['tag'],q['frames'],q['first'],q['captures'][:2],flush=True)
            elif i%96==0 or i==len(tasks):print(name,i,len(tasks),round(time.monotonic()-start),flush=True)
    if not probe:
        lock(P/(uid+'.json'),dict(panel=name,order=labels,rows=out))
        for k in labels:
            group=[q for q in out if q['arm']==k]
            print(k,len(group),*[sum(field in q['first']for q in group)for field in
                ('house','service','second','middle','factory','tech2','tower_lock','outage','resumed')],flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and __debug__
    for key in sys.argv[1:]:
        if key!='--probe':study(key,'--probe'in sys.argv)
