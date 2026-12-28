"""Fork decision trials from matching simulated games, using the original weights.
The learner sees the same seat's information, never the counterfactual result.
"""
import argparse,os,time,json,random
from pathlib import Path
from collections import Counter
from concurrent.futures import ProcessPoolExecutor,as_completed
import lab,circuit10 as circuit,pilot10,turning,proof10,confirm8
from chronotest10 import ROOT,read,digest,lock
P=ROOT/'branches10'
SEED=140540814
ARMS=pilot10.OPTIONS

def sample():
    exclusion=circuit.used((circuit.GATE,circuit.SHIELD))
    cases=circuit.sample(SEED,circuit.ROOTSET,16,exclusion)
    rng=random.Random(SEED+24)
    for j in range(0,len(cases),16):
        stages=['start']*8+['contact']*5+['middle']*3
        rng.shuffle(stages)
        for i,k in enumerate(stages):cases[j+i]['when']=k
    assert len(cases)==320
    return cases

def option(r):
    notes=[z for z in r['strategy'] if len(z)>3 and z[1]=='decision'and isinstance(z[-1],dict)and 'pilot'in z[-1]]
    assert len(notes)<=1
    if not notes:
        stage=r['job']['when']
        # Some matches finish between the phase boundary and the next
        # macro choice. That is a censored case, not a zero-effect row.
        assert r['seconds']<={'start':0,'contact':96,'middle':155}[stage],(stage,r['job']['tag'],r['seconds'])
        return None
    row=notes[0]
    return dict(t=row[0],accepted=row[2],**row[-1])
def manifest():
    return dict(base=circuit.identity({'control':circuit.controller()},('pilot10','branches10','turning'),SEED),
                 arms=ARMS,ticks=2,limit=900,base_hash=digest(ROOT/'approved8/best.json'))
def make(i,j,row):
    arm=ARMS[i]
    return dict(tag=f'v{i:02}_{j:04}',bot=circuit.controller('pilot10',trial=arm,when=row['when'],diagnostic=True),
          root=str(P/'films'),archive=True,record=True,metrics=True,ticks=2,limit=900,label=arm,**row)
def run(rows,n):
    lock(P/'lock.json',manifest())
    lock(P/'cases.json',rows)
    start=time.monotonic()
    for arms in ([0],range(1,len(ARMS))):
        tasks=[]
        for j,q in enumerate(rows):
            # A trial that ended before the assigned decision cannot supply
            # a supervised row. Keep it in coverage, not in the fitted set.
            if arms[0] and not option(read(P/'films'/f'v00_{j:04}.json')):continue
            for i in arms:tasks.append(make(i,j,q))
        tasks.sort(key=lambda q:(q['group'] in ('helm','own','navy'),q['cash'],q['map']),reverse=True)
        print('trials',len(tasks),flush=True)
        with ProcessPoolExecutor(max_workers=n)as pool:
            pending=[pool.submit(lab.game,t)for t in tasks]
            for k,entry in enumerate(as_completed(pending),1):
                result=entry.result()
                choice=option(result)
                if arms[0]:assert choice and choice['choice']==result['job']['label']
                if k%80==0 or k==len(tasks):print('finished',k,len(tasks),'wall',round(time.monotonic()-start),flush=True)
        lock(P/'lock.json',manifest())
def collect(rows):
    lock(P/'lock.json',manifest())
    out=[]
    missing=[]
    used=0
    for j,q in enumerate(rows):
        def load(i):
            info=read(P/'films'/f'v{i:02}_{j:04}.json')
            assert info['job']==make(i,j,q)
            return info
        control=load(0)
        c=option(control)
        if not c:
            missing.append(dict(case=j,stage=q['when'],duration=control['seconds'],result=control['result'],checksum=control['checksum']))
            continue
        rated=[]
        phase=q['when']
        tick=round(c['t']*20)
        prior=None
        for i,arm in enumerate(ARMS):
            game=load(i) if i else control
            entry=option(game)
            assert all(entry[k]==c[k] for k in ('t','x','pilot','source')) and entry['choice']==arm and entry['pilot']==phase
            path=P/'films'/game['replay']
            prefix=turning.prefix_hash(path,tick)
            with path.open('rb')as fh:initial=json.loads(fh.readline())['initial']
            if i==0:prior=prefix,initial
            assert prior==(prefix,initial)
            if c['accepted']==entry['accepted']:assert game['checksum']==control['checksum']
            rated.append(dict(arm=arm,decision=entry['accepted'],outcome=game['result'],end=game['seconds'],checksum=game['checksum'],
                              points={'win':1,'draw':0,'loss':-1}[game['result']],movie=digest(path)))
        used+=len(rated)
        out.append(dict(case=j,cash=q['cash'],stage=phase,f=q['f'],map=q['map'],t=c['t'],x=c['x'],
                   source=c['source'],common=prior,responses=rated))
    counts=Counter(r['stage']for r in out)
    oriented={}
    for k in pilot10.BANDS:
        selected=[r for r in out if r['stage']==k]
        summary={}
        for i,a in enumerate(ARMS):
            u=Counter()
            for row in selected:
                first,other=row['responses'][0],row['responses'][i]
                u[other['outcome']]+=1
                if first['checksum']!=other['checksum']:u['different']+=1
                direction=other['points']-first['points']
                u['better' if direction>0 else 'worse'if direction<0 else 'tied']+=1
            summary[a]=dict(u)
        oriented[k]=summary
    data=dict(seed=SEED,columns=list(pilot10.COMMON),arms=ARMS,groups=counts,early_ends=missing,episodes=used+len(missing),
            checks=used,results=oriented,records=out)
    confirm8.write(P/'samples.json',data)
    print('eligible',counts,'earlier games',len(missing),'trials',data['episodes'],flush=True)
    for k,v in oriented.items():print(k,{a:(d.get('better',0),d.get('worse',0))for a,d in v.items()},flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__
    p=argparse.ArgumentParser()
    p.add_argument('--report',action='store_true')
    fields=sample()
    if not p.parse_args().report:run(fields,int(os.getenv('TF_WORKERS','2')))
    collect(fields)
