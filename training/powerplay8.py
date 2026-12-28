"""Paired assessment of power-plant focus. Offline labels never reach act()."""
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from math import dist
import random,os,sys,subprocess,json
import lab,Helm,panel8,gridstrike,develop8,turning
from elites import dump

RUN=lab.HERE/'runs'
VALUE=dict(win=1,loss=-1,draw=0)
MODES=(0,1,2)
class Bot(Helm.Bot):
    def __init__(self,**options):
        super().__init__(**options)
        self.reason=dict(first=None,starts=[],calls=[],throttle=-100.)
        self.peek=None
    def read_front(self):
        super().read_front()
        # The broad criterion is a superset. This separate observer also
        # runs in the control seat and never writes to the planner.
        broad=gridstrike.opportunity(self,1)
        if self.grid_focus:assert broad
        d=self.reason
        if broad and d['first'] is None:d['first']=self.now
        prev=self.peek
        self.peek=self.grid_focus if self.grid_policy else broad
        if self.peek and (not prev or self.peek[0]!=prev[0]):
            u=next(u for u in self.s['enemy'] if u['id']==self.peek[0])
            d['starts'].append([self.now,u['at'],*self.peek])
    def act(self,s):
        out=super().act(s)
        if self.peek:
            d=self.reason
            if s['seconds']-d['throttle']>=1:
                spot=d['starts'][-1][1]
                if any(c.get('target')==self.peek[0] or c.get('cmd') in ('use','ground') and
                           c.get('at') and dist(c['at'],spot)<1.1 for c in out):
                    d['calls'].append([s['seconds'],self.peek[0]])
                    d['throttle']=s['seconds']
        return out

def design(size,seed):
    r=random.Random(seed+1129)
    for i,p in enumerate(panel8.devset(size,seed)):
        if i%5 in (0,1):p['cash']=r.randint(10241,50000)
        if i%9==3:p['cash']=4000
        yield p

def offline(task):
    root,row=task
    d=row['maneuvers']
    info=dict(seconds=0,attempts=0,forecast=0,online=0,unknown=0,removed=0,
              intact_after=0,powerloss=0,already_off=0,hidden_miss=0)
    if d['first'] is None:return info
    path=root/row['replay']
    target=root.parent/'audit'
    target.mkdir(exist_ok=True)
    name=row['job']['tag']+'.json'
    if (target/name).exists():
        v=read(target/name)
        assert v['checksum']==row['checksum']
        return v['counts']
    side=1-row['job']['side']
    seen={}
    events=[]
    starts={round(x[0]*20):x for x in d['starts']}
    prev=None
    with subprocess.Popen([lab.EXE,'--replay-data',str(path),'world','10'],stdout=subprocess.PIPE)as proc:
        for line in proc.stdout:
            v=json.loads(line)
            if v.get('type')!='frame':continue
            tick=v['tick']
            if tick+10<round(d['first']*20):continue
            foe=v['sides'][side]
            eco=foe['economy']
            plants={u['id']:u for u in v['units']if u['kind']=='Plant' and u['side']==side and u['ready']}
            if prev is not None and not prev[0]:info['seconds']+=(tick-prev[1])/20
            if tick in starts:
                x=starts[tick]
                info['attempts']+=1
                candidates=[u for u in plants.values() if dist(u['at'],x[1])<.75]
                if not candidates:info['unknown']+=1
                else:
                    target_id=candidates[0]['id']
                    # Count one decision per distinct plant. A second glimpse
                    # is not a second successful outage.
                    if target_id not in seen:
                        boost='grid' in foe['protocols']['learned']
                        predicted=eco['power']-40-15*boost<eco['used']
                        hidden=max(0,len(plants)-1-x[-1])
                        info['online']+=int(eco['online'])
                        info['already_off']+=int(not eco['online'])
                        info['forecast']+=int(eco['online'] and predicted)
                        info['hidden_miss']+=int(eco['online'] and not predicted and hidden>0)
                        rec=dict(t=tick/20,at=x[1],active=eco['online'],vulnerable=predicted,
                                 uncounted=hidden,grid=boost,real_margin=eco['power']-eco['used'],
                                 forecast=x[4]-x[5],end=None)
                        events.append(rec)
                        seen[target_id]=rec
            for uid,record in seen.items():
                if uid in plants or record['end'] is not None:continue
                record['end']=tick/20
                record['out']=not eco['online']
                if record['end']-record['t']<=15 and record['active']:
                    info['removed']+=1
                    info['intact_after']+=int(eco['online'])
                    info['powerloss']+=int(not eco['online'])
            prev=eco['online'],tick
        assert proc.wait()==0
    assert info['attempts']==len(starts)
    dump(target,name,dict(counts=info,episodes=events,checksum=row['checksum']))
    return info

def read(p):return json.loads(p.read_bytes())
def describe(row,base,labels):
    d=row['maneuvers']
    diff=VALUE[row['result']]-VALUE[base['result']]
    return dict(tag=row['job']['tag'],result=row['result'],net=VALUE[row['result']],
          up=int(diff>0),down=int(diff<0),changed=int(row['checksum']!=base['checksum']),
          broad=int(d['first'] is not None),triggered=int(bool(d['starts'])),ordered=int(bool(d['calls'])),
          bad=sum(row['bad'].values()),**labels)
def summary(records):
    c=Counter(row['result']for row in records)
    for r in records:
        for k,x in r.items():
            if k not in ('tag','result'):c[k]+=x
    c['games']=len(records)
    return {k:round(v,1)for k,v in c.items()}

def run(name='blackout',actor='exp8/hg.json:evade3',seed=28210192,size=144):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    target=develop8.freeze(name)
    root=target/'films'
    roster=list(design(int(size),int(seed)))
    inputs={k:develop8.digest(lab.HERE/(k+'.py'))for k in ['lab','panel8','turning','powerplay8','challenger','elites','march8']}
    lock=dict(inputs=inputs,actor=actor,panel=roster,limit=690,ticks=10,modes=list(MODES))
    if (target/'panel.json').exists():assert read(target/'panel.json')==lock
    else:dump(target,'panel.json',lock)
    def job(i,k):
        params=dict(panel8.variants(actor)['params'],grid_policy=k)
        return dict(root=str(root),tag=f'g{k}_{i:04}',bot=dict(module='powerplay8',params=params),label='Helm',
                    limit=lock['limit'],ticks=lock['ticks'],record=True,metrics=True,archive=True,**roster[i])
    results={k:[]for k in MODES}
    for a in range(0,len(roster),24):
        section=range(a,min(len(roster),a+24))
        base=lab.series([job(i,0)for i in section],2,False)
        jobs=[job(i,k)for i,r in zip(section,base)if r['maneuvers']['first']is not None for k in (1,2)]
        variants=lab.series(jobs,2,False)if jobs else []
        lookup={r['job']['tag']:r for r in variants}
        with ProcessPoolExecutor(max_workers=2)as pool:
            tasks=[(root,row)for row in base+variants]
            labels={r['job']['tag']:v for (_,r),v in zip(tasks,pool.map(offline,tasks))}
        for i,u in zip(section,base):
            first=u['maneuvers']['first']
            for k in MODES:
                r=lookup[f'g{k}_{i:04}']if k and first is not None else u
                assert first==r['maneuvers']['first']
                if k and first is not None:
                    if not r['maneuvers']['starts']:assert u['checksum']==r['checksum']
                    else:assert len({turning.prefix_hash(root/v['replay'],round(first*20)) for v in (u,r)})==1
                results[k].append(describe(r,u,labels[r['job']['tag']]))
        totals={k:summary(v)for k,v in results.items()}
        dump(target,'summary.json',totals)
        dump(target,'details.json',results)
        print(a+len(section),totals,flush=True)
if __name__=='__main__':run(*sys.argv[1:])
