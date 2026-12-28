"""What changed after an intervention? Read only frozen simulated rollouts.

This audit never supplies features to a policy, labels to a training run or
performance to a selector. Simultaneous paid orders of identical price and
kind cancel across both branches. State divergence is measured at 20 Hz.
"""
from pathlib import Path
import json,io,csv,sys,statistics,os,hashlib
from collections import Counter,defaultdict
from concurrent.futures import ThreadPoolExecutor
from chronotest10 import ROOT,digest,read,lock
from chronoreport10 import FOLDER,save
import proof10
RANGE=34
def piece(path,i,j,case,sample,record):
    tag=f'v{i:02}_{j:04}'
    row=read(path/'films'/(tag+'.json'))
    job=row['job']
    assert all(job[k]==v for k,v in case.items())and job['ticks']==2 and job['limit']==900 and job['label']==record['arm']
    assert job['tag']==tag and job['record'] and row['checksum']==record['checksum']
    assert record['points']==proof10.POINTS[row['result']]
    movie=path/'films'/row['replay']
    assert digest(movie)==(record['movie'] if 'movie'in record else record['sha'])
    start=sample['t']
    tick=round(start*20)
    assert abs(start*20-tick)<1e-6 and tick%2==0
    end=round(min(row['seconds'],start+RANGE)*20)
    col='enemy_' if case['side']else ''
    checks=[]
    actions={}
    header=None
    prefix=hashlib.sha256()
    with movie.open('rb')as f:
        header=json.loads(f.readline())
        for line in f:
            q=json.loads(line)
            if 'tick'not in q or q['tick']>=end:break
            if q['tick']<tick:
                prefix.update(q['states'].encode('ascii'))
                continue
            assert tick+len(checks)==q['tick']
            checks.extend(q['states'][i:i+16]for i in range(0,len(q['states']),16))
            sent=q[col+'actions']
            reply=q[col+'results']
            assert len(sent)==len(reply)
            orders=[a for a,z in zip(sent,reply)if z['ok']]
            if orders:actions[q['tick']]=orders
    assert len(checks)==end-tick
    prior=[header['initial'],prefix.hexdigest()]
    if path.name=='branches10':prior.reverse()
    assert prior==sample['common']
    return dict(log=row,checks=checks,orders=actions,end=end,begin=tick)

def inspect(args):
    path,case,sample,spec=args
    which=path.name
    j=sample['case']
    parts=[piece(path,i,j,case,sample,rec)for i,rec in enumerate(spec)]
    common=parts[0]
    start=sample['t']
    tick=common['begin']
    phase=sample.get('stage',str(case.get('open_quote')))
    def difference(d):return next(((tick+h+1)/20 for h,(a,b)in enumerate(zip(common['checks'],d['checks']))if a!=b),None)
    for i,other in enumerate(parts[1:],1):
        end=min(common['end'],other['end'])
        observed=difference(other)
        first=None
        for t in range(tick,end,2):
            if common['orders'].get(t,[])!=other['orders'].get(t,[]):
                first=t/20
                break
        def orders(x):
            return Counter(tuple(u)for u in x['log']['training']if start<=u[0]<end/20)
        a,b=orders(common),orders(other)
        if which=='acquire10':assert (a!=b)==spec[i]['orders']
        paidA=Counter((k,c)for (t,k,c),n in a.items()for _ in range(n)if c>0)
        paidB=Counter((k,c)for (t,k,c),n in b.items()for _ in range(n)if c>0)
        payA=Counter({k:v for k,v in a.items()if k[2]>0})
        payB=Counter({k:v for k,v in b.items()if k[2]>0})
        firstPaid=min([v[0]for v in (payA-payB)+(payB-payA)]+[1e10])
        intent=spec[i].get('decision',spec[i]['arm'])!=spec[0].get('decision',spec[0]['arm'])
        if not intent:assert spec[i]['checksum']==spec[0]['checksum']
        yield dict(phase=phase,arm=spec[i]['arm'],number=j+1,group=case['group'],funds=case['cash'],side=case['side'],f=case['f'],
           start=start,window=end/20-start,intent=intent,order=first,frame=observed,paid=None if firstPaid==1e10 else firstPaid,
           basket=paidA!=paidB,final=spec[0]['checksum']!=spec[i]['checksum'],old=spec[0]['points'],new=spec[i]['points'])
def process(args):return list(inspect(args))

def summarize(rows):
    p=defaultdict(list)
    for r in rows:p[r['phase'],r['arm']].append(r)
    out=[]
    for (phase,arm),items in sorted(p.items()):
        n=len(items)
        def count(k):return sum(bool(r[k])for r in items)
        def changed(k):return sum(r[k]is not None for r in items)
        def median(k):
            delays=[round(r[k]-r['start'],2)for r in items if r[k]is not None]
            return round(statistics.median(delays),3)if delays else None
        out.append(dict(phase=phase,arm=arm,n=n,offered=count('intent'),commands=changed('order'),state=changed('frame'),
                     purchase=changed('paid'),basket=count('basket'),end=count('final'),delay=median('frame'),delayPaid=median('paid'),
                     full=sum(abs(r['window']-RANGE)<.001 for r in items),better=sum(r['new']>r['old']for r in items),
                     worse=sum(r['new']<r['old']for r in items)))
    return out

def run(name):
    assert name in ('branches10','acquire10')
    net=name=='branches10'
    place=ROOT/name
    data=read(place/'samples.json')
    cases=read(place/'cases.json')
    records=data['records' if net else 'rows']
    assert len({r['case']for r in records})==len(records)
    tasks=[(place,cases[r['case']],r,r['responses' if net else 'replies'])for r in records]
    with ThreadPoolExecutor(max_workers=min(int(os.getenv('TF_WORKERS',2)),3)) as pool:
        rows=[q for batch in pool.map(process,tasks)for q in batch]
    summary=summarize(rows)
    out=dict(source=digest(place/'samples.json'),cases=digest(place/'cases.json'),window=RANGE,
             positions=len(records),validated=len(rows)+len(records),groups=summary,observations=rows)
    lock(place/'effects.json',out)
    csvfile=io.StringIO(newline='')
    w=csv.DictWriter(csvfile,list(rows[0]))
    w.writeheader()
    w.writerows(rows)
    save(FOLDER/('行动分支与实际执行.csv'if net else '预算分支与实际执行.csv'),csvfile.getvalue().encode('utf-8-sig'))
    print('Training branches',name,len(records),'game checks',out['validated'],flush=True)
    for s in summary:print(s['phase'],s['arm'],s['n'],s['offered'],s['state'],s['purchase'],s['basket'],s['better'],s['worse'],flush=True)
if __name__=='__main__':
    assert __debug__ and os.environ.get('TF_QUIET')=='1'
    for name in sys.argv[1:]:run(name)
