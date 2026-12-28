"""Revisit organic building-sale cases. These are targeted development games."""
import json,sys,random,os
from pathlib import Path
from collections import Counter
import lab,develop8,panel8
from elites import dump
RUN=lab.HERE/'runs'
SCALE=dict(win=1,loss=-1,draw=0)

def read(p):return json.loads(p.read_bytes())
def cases():
    seen=set()
    def keep(j):
        return {key:j[key] for key in ('map','f','ef','side','cash','rival','delay','other') if key in j}
    for folder,pat in [('shortlist','v03_*.json'),('current','*_0.json'),('shelter','v01_*.json'),
                       ('sortie','v02_*.json'),('retool','t*_1.json')]:
        for f in sorted((RUN/folder/'films').glob(pat)):
            r=read(f)
            if not r['sales']:continue
            p=keep(r['job'])
            key=json.dumps(p,sort_keys=True)
            if key in seen:continue
            seen.add(key)
            yield p
    for p in panel8.devset(32,2043134):
        if p['cash']>8100:p['cash']=4000+p['cash']%4096
        yield p
def collect(q):
    sold=[(t,k,delta)for t,k,uid,delta,ok,*v in q['sales']if ok]
    counts=Counter({q['result']:1,'n':1,'sales':len(sold),'ever':int(bool(sold)),
                    'paid':sum(z for t,k,z in sold),'invalid':sum(q['bad'].values()),
                    'duplicate_sale':sum(not v[4]for v in q['sales'])})
    for t,k,delta in sold:
        repurchased=any(k==kind and t<=when<=t+24 for when,kind,c in q['training'])
        counts['rebuy']+=int(repurchased)
        counts['plants']+=int(k=='Plant')
        counts['rebuy_plant']+=int(k=='Plant' and repurchased)
    for item in q['strategy']:
        if item[1]!='sell-convert' or len(item)!=5:continue
        t,_,k,refund,goal=item
        if not any(k==typ and t==at for at,typ,_ in sold):continue
        counts['aim']+=1
        buy=next((at for at,typ,c in q['training']if typ==goal and t<=at<=t+6),None)
        counts['same']+=int(buy==t)
        counts['six']+=int(buy is not None)
        if goal!='Refinery':
            counts['unit']+=1
            counts['observed']+=int(buy is not None and any(u==goal and buy<at<=t+45 for at,u,uid in q['commissioned']))
    return counts
def run(name='cashout',actor='exp8/hg.json:evade3,sentry1'):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    target=develop8.freeze(name)
    root=target/'films'
    board=list(cases())
    drivers={k:develop8.digest(lab.HERE/(k+'.py')) for k in ('lab','cashout8','panel8','lineup','challenger','raider8',
             'brigade','march8','maneuver','soundings8')}
    if (target/'drivers.json').exists():assert read(target/'drivers.json')==drivers
    else:dump(target,'drivers.json',drivers)
    labels=[actor+',sale'+str(k)for k in range(3)]
    panel8.play(name,labels,board,2,10,660)
    metrics=[]
    for i,name in enumerate(labels):
        counts=Counter()
        for j in range(len(board)):
            r=read(root/f'v{i:02}_{j:04}.json')
            base=read(root/f'v00_{j:04}.json')
            c=collect(r)
            diff=SCALE[r['result']]-SCALE[base['result']]
            c.update(dict(up=int(diff>0),down=int(diff<0),net=diff,changed=int(r['checksum']!=base['checksum'])))
            counts.update(c)
        metrics.append(dict(name=name,counts=counts))
        print(metrics[-1],flush=True)
    dump(target,'summary.json',metrics)
if __name__=='__main__':run(*sys.argv[1:])
