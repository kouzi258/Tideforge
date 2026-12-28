"""Paired MCV handoff trials.

The first group repeats low budget, real-cadence development games.
The second uses new sampled games. A seat-local observer records events
before writing them to the training log. It never affects bot inputs.
"""
import sys,os,json,random
from collections import Counter
from pathlib import Path
import anchors8
import lab,Helm,panel8,develop8,turning
from elites import dump

RUN=lab.HERE/'runs'
ARMS=(7,15,23,31,39,63)
VALUE=dict(win=1,loss=-1,draw=0)

class Bot(Helm.Bot):
    def __init__(self,**params):
        super().__init__(**params)
        self.reason=dict(land=[],loss=[],recover=[],flip=[],cut=0.,rich=0.,peel=[],pack=[],
                         yard=True,factory=False,clock=0.,last_dock={},income=0,secs=0.)
    def motion_log(self,verb,*args):
        super().motion_log(verb,*args)
        d=self.reason
        if verb=='dock':
            d['land'].append([self.now,*args])
            d['last_dock'][str(args[1])]=self.now
        elif verb=='peel':d['peel'].append([self.now,*args])
    def act(self,s):
        out=super().act(s)
        now=s['seconds']
        d=self.reason
        units=s['own']
        live={u['id']:u for u in units if u['kind']=='Base'}
        yard=bool(live) or any(u['kind']=='MCV' for u in units)
        factory=any(u['kind']=='Factory'for u in units)
        if d['yard'] and not yard:d['loss'].append([now,factory])
        elif yard and not d['yard']:d['recover'].append(now)
        dt=now-d['clock']
        if not d['yard'] and not d['factory']:
            d['cut']+=dt
            if d['income']>=2500:d['rich']+=dt
        d.update(clock=now,yard=yard,factory=factory,income=self.cash,secs=now)
        for c in out:
            uid=c.get('actor')
            if c.get('cmd')!='use' or uid not in live:continue
            d['pack'].append([now,uid,round(live[uid]['hp'])])
            if now-d['last_dock'].get(str(uid),-100.)<=3.5:
                d['flip'].append([now,uid,uid in self.ram])
        return out

def read(f):return json.loads(f.read_bytes())
def design(seed):
    # The identical development jobs are anchors, never a blind estimate.
    for i in range(24):
        q=read(RUN/'sortie'/'films'/f'v02_{i:04}.json')['job']
        yield {k:v for k,v in q.items()if k not in ('tag','bot','label','root','record','archive','metrics')}
    r=random.Random(seed)
    for i,q in enumerate(panel8.devset(72,seed)):
        if i%3!=2:q['cash']=r.choice((4000,4300,r.randint(4000,8400)))
        yield dict(q,ticks=10 if i%4 else 5,limit=730)

def describe(row,base):
    d=row['maneuvers']
    diff=VALUE[row['result']]-VALUE[base['result']]
    def down(t):return int(any(0<=v[0]-k[0]<=t for v in d['loss']for k in d['land']))
    return dict(tag=row['job']['tag'],result=row['result'],net=VALUE[row['result']],
           up=int(diff>0),dn=int(diff<0),changed=int(row['checksum']!=base['checksum']),
           land=int(bool(d['land'])),lost=int(bool(d['loss'])),recover=int(bool(d['recover'])),
           peel=int(bool(d['peel'])),flip=int(bool(d['flip'])),down25=down(25),
           screen=int(any(a[1]=='screen'for a in row['navigation'])),
           down60=down(60),repack=len(d['pack']),cash_lock=round(d['rich'],1),
           cut=round(d['cut'],1),bad=sum(row['bad'].values()),elapsed=row['seconds'])
def summary(records):
    c=Counter(row['result']for row in records)
    for r in records:
        for k,x in r.items():
            if k not in ('tag','result'):c[k]+=x
    c['games']=len(records)
    return {k:round(v,1)for k,v in c.items()}

def run(name='lifeboat2',actor='exp8/hpq.json:evade3',seed=469814):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    target=develop8.freeze(name)
    roster=list(design(int(seed)))
    root=target/'films'
    inputs={k:develop8.digest(lab.HERE/(k+'.py'))for k in ['lab','panel8','turning','anchors8','yard8','challenger','elites','march8']}
    lock=dict(inputs=inputs,actor=actor,panel=roster,modes=list(ARMS))
    if (target/'panel.json').exists():assert read(target/'panel.json')==lock
    else:dump(target,'panel.json',lock)
    results={k:[]for k in ARMS}
    history={}
    def job(i,k):
        opts=panel8.variants(actor)['params']
        return dict(root=str(root),tag=f'y{k:02}_{i:04}',bot=dict(module='yard8',params=dict(opts,safety=k)),
                    label='Helm',record=True,metrics=True,archive=True,**roster[i])
    for a,b in ((0,2),(2,12),(12,24),(24,48),(48,72),(72,96)):
        games=lab.series([job(i,k)for i in range(a,b) for k in ARMS],2,False)
        matches={q['job']['tag']:q for q in games}
        for i in range(a,b):
            base=matches[f'y07_{i:04}']
            if i<24:
                history[i]=anchors8.audit(root,i,base)
            for k in ARMS:
                row=matches[f'y{k:02}_{i:04}']
                if base['checksum']!=row['checksum']:
                    # The first landing, move away from a battery or emergency
                    # override must follow an identical game prefix.
                    points=[v[0]for v in row['navigation']+base['navigation'] if v[1] in ('dock','fallback','peel','screen')]
                    points.extend(v[0]for v in row['strategy']+base['strategy'] if v[1] in ('evacuate','move-yard'))
                    assert points,(i,k)
                    assert len({turning.prefix_hash(root/q['replay'],round(min(points)*20)) for q in (base,row)})==1
                results[k].append(describe(row,base))
        table={n:{k:summary(v[first:last])for k,v in results.items()}for n,first,last in
               [('all',0,b),('anchors',0,24),('fresh',24,b)]}
        dump(target,'historical.json',history)
        dump(target,'summary.json',table)
        dump(target,'details.json',results)
        print(b,table['all'],flush=True)
if __name__=='__main__':run(*sys.argv[1:])
