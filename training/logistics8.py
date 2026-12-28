"""Matched full-map voyages. Never choose an opening based on the outcome.

Include every low-budget case of the procurement development draw, in the
same seat and faction pairing. A second set uses a different generator.
Compare the independent effects of moving reserves and stopping early.
"""
import sys,os,json,hashlib,random
from collections import Counter
from statistics import mean,median
from pathlib import Path
import lab,panel8,turning,develop8,purchases8
from elites import dump
DATA=lab.HERE/'runs'
ARMS=('off','enroute','landing','relay')
NET={'win':1,'draw':0,'loss':-1}

def read(p):return json.loads(p.read_bytes())
def board(name,seed):
    def keep(d):
        return {k:d[k] for k in ('map','side','f','ef','cash','rival','other','delay') if k in d}
    if name=='current':
        return [keep(d) for d in read(DATA/name/'course.json')['board'] if d['cash']<=8200]
    if name=='fresh':
        r=random.Random(seed)
        cases=list(panel8.devset(108,seed))
        for i,game in enumerate(cases):
            game['cash']=r.choice([4000,r.randint(4001,4850),r.randint(4851,6850),r.randint(6851,9600)])
        return cases
    raise ValueError(name)

def profile(row,roster):
    nav=row['navigation']
    end=row['seconds']
    a=next((t for t,k,*_ in nav if k=='transfer'),end)
    end_trip=next((x for x in nav if x[1] in ('dock','lost','abandon')),None)
    b=end_trip[0] if end_trip else end
    # Native opponents don't publish an opponent curve. Record the Bot's
    # own balance on the dock decision itself, before spending that tick.
    bank=end_trip[6] if end_trip and end_trip[1]=='dock' else None
    first_loss=row['milestones'].get('worker_loss')
    gross=purchases8.breakdown(row,roster)
    bought=[k for _,k,c in row['training']]
    delivered=[(t,k)for t,k,uid in row['commissioned'] if k in ('Tank','Scout','Siege','Gun','Bombard','Flak','Barrage','Interceptor','Gunship','Mariner','Seeker','Bomber','Cruiser','Carrier','Frigate','Sub','Cutter')]
    arrived=next((t for t,k in delivered),None)
    receipt=next((t for t,k,_ in row['training'] if k in ('Airfield','Factory','Shipyard')),None)
    return dict(game=row['job']['tag'],duration=end,net=NET[row['result']],result=row['result'],
        diverted=int(any(x[1]=='land' for x in row['shifts'])),
        reserved=int(any(x[1]=='travel' for x in row['shifts'])),
        ready=int(any(x[1]=='ready' for x in row['shifts'])),
        production=int(receipt is not None),
        by180=int(receipt is not None and receipt<=180),
        fielded=int(bool(delivered)),fielded180=int(arrived is not None and arrived<=180),
        active=arrived,first_kind=delivered[0][1]if delivered else None,
        branch=int(bool(set(bought)&{'Gunship','Mariner','Seeker','Tank','Scout','Flak','Frigate','Sub','Cutter','Interceptor'})),
        in_motion=round(b-a,2),bank=bank,docked=int(bank is not None),broke=int(bank is not None and bank<500),
        worker_lost_by_180=int(first_loss is not None and first_loss<=180),
        second=int(bought.count('Refinery')>1),errors=sum(row['bad'].values()),
        basic=gross['basic'],gross=gross['total'],long=int(gross['total']>=3000),
        line=int(gross['total']>=3000 and gross['basic_share']>.7),
        sales=len(row['sales']),lost=int(any(k=='lost' for _,k,*_ in nav)))

def summarize(rows):
    if not rows:return {}
    label=Counter(q['result'] for q in rows)
    for k in ('net','diverted','reserved','ready','production','by180','fielded','fielded180','branch','second','errors',
                'worker_lost_by_180','docked','broke','basic','gross','long','line','sales','lost','better','worse','changed'):
        label[k]=sum(q[k] for q in rows)
    banks=[q['bank']for q in rows if q['bank'] is not None]
    label['n']=len(rows)
    label['ratio']=round(label['basic']/max(1,label['gross']),4)
    label['mean_motion']=round(mean(q['in_motion']for q in rows),2)
    label['median_cash']=median(banks) if banks else None
    return dict(label)
def compare(root):
    roster=purchases8.kinds()
    panel=read(root/'panel.json')['panel']
    variants=read(root/'methods.json')
    samples={k:[]for k in variants}
    for i,g in enumerate(panel):
        results=[read(root/'films'/f'v{j:02}_{i:04}.json') for j in range(len(variants))]
        base=results[0]
        for method,row in zip(variants,results):
            t=min([x[0]for x in row['shifts']if x[1] in ('travel','land')],default=None)
            if t is None:assert row['checksum']==base['checksum'],(i,method)
            else:
                assert len({turning.prefix_hash(root/'films'/v['replay'],round(t*20)) for v in (base,row)})==1,(i,method,t)
            delta=NET[row['result']]-NET[base['result']]
            block=profile(row,roster)
            block.update(cash=g['cash'],map=g['map'],faction=g['f'],at=t,
                         changed=int(base['checksum']!=row['checksum']),better=int(delta>0),worse=int(delta<0))
            samples[method].append(block)
    out={}
    for method,rows in samples.items():
        out[method]=dict(all=summarize(rows),low=summarize([r for r in rows if r['cash']<=4600]),
            maps={m:summarize([r for r in rows if r['map']==m])for m in ('bay','strait')},
            factions={m:summarize([r for r in rows if r['faction']==m])for m in ('gale','seawall')})
        print(method,out[method]['all'],flush=True)
    dump(root,'details.json',samples)
    dump(root,'summary.json',out)
    return out

def run(name,source='current',actor='exp8/hp.json:evade3',ticks='10',limit='630',seed='5834992',*arms):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    root=develop8.freeze(name)
    inputs={m:develop8.digest(lab.HERE/(m+'.py')) for m in ('lab','turning','panel8','purchases8','logistics8',
                      'lineup','brigade','maneuver','raider8','challenger','march8','elites')}
    model=actor.partition(':')[0]
    if model not in ('off','shipped'):inputs['model']=develop8.digest(DATA/model)
    if (root/'drivers.json').exists():assert read(root/'drivers.json')==inputs
    else:dump(root,'drivers.json',inputs)
    variants=[actor+(',' if ':' in actor else ':')+'shift-'+arm for arm in (arms or ARMS)]
    assert variants[0].endswith('shift-off')
    panel8.play(name,variants,board(source,int(seed)),2,int(ticks),int(limit))
    compare(root)
if __name__=='__main__':run(*sys.argv[1:])
