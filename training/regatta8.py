"""MAP-Elites search for adaptive openings, evaluated on six common fields.

The targets receive normal equal-funds play; selection, descriptor and
quality are computed after each full game. No match leaks into the player.
"""
import sys,os,json,random,hashlib,math
from pathlib import Path
from statistics import mean
from collections import Counter
import lab,elites,panel8,turncoat8,develop8
from elites import dump
RUN=lab.HERE/'runs'
SPACE=dict(lead=tuple(turncoat8.LEAD),follow=tuple(turncoat8.FOLLOW),trigger=turncoat8.SIGNALS,
           start=(45,62,76,95,128,160),policy=(0,0,1,2),cover=(0,1,2),
           depart=(0,22,44,71,109),route=turncoat8.MOVES,landing=turncoat8.ROLES,
           pressure=(0,1,2),launch=(0,16,28,41,60,75))
COMMON=(('bay','gale',4000,0),('strait','seawall',4000,1),
        ('strait','gale',7520,0),('bay','seawall',11588,1),
        ('strait','seawall',23117,0),('bay','gale',44519,1))
TYPES=('infantry','vehicle','aircraft','ship')
BRANCH=('foot','armor','wing','fleet')
def read(p):return json.loads(p.read_bytes())

def child(r,i,archive):
    if not archive or r.random()<.19:
        gene={k:r.choice(v)for k,v in SPACE.items()}
        if i<len(SPACE['lead']):
            gene['lead']=SPACE['lead'][i]
            if gene['lead'] in ('landing','ambush'):gene['landing']='land' if i%2 else 'feint'
            if i%3:gene['route']='stay'
        if i==len(SPACE['lead']):
            # One patient siege starter. It gets no special credit for the
            # chosen order and can be eliminated in the very first wave.
            gene.update(lead='screen',follow='heavy',route='stay',trigger='timeout',
                        start=45,policy=0,pressure=2,cover=2)
        return gene,[]
    a,b=r.choices(list(archive.values()),k=2)
    force=r.choice(list(SPACE))
    z={k:r.choice(v) if force==k or r.random()<.15 else (a if r.random()<.75 else b)['gene'][k]for k,v in SPACE.items()}
    return z,[a['id'],b['id']]

def composition(rows):
    # The "change" axis uses real paid orders on both sides of 90s. The
    # trigger, desired tech line and the red team's script are not labels.
    before=Counter();after=Counter()
    changed=0
    def winner(x):return max(TYPES,key=lambda k:x[k]) if sum(x.values()) else None
    for row in rows:
        f=row['job']['f']
        a=Counter()
        b=Counter()
        for t,k,price in row['training']:
            kind=lab.tf.roster(f)[k]['class']
            if t>240 or kind not in TYPES or k in ('Hauler','MCV','Engineer'):continue
            (a if t<=90 else b)[kind]+=price
        if winner(a) and winner(b) and winner(a)!=winner(b):changed+=1
        before.update(a)
        after.update(b)
    entry=winner(before) or winner(after) or 'infantry'
    return BRANCH[TYPES.index(entry)],changed,dict(before),dict(after)

def profile(rows):
    _,data=elites.descriptor(rows)
    first,pivots,begin,later=composition(rows)
    travel='raid' if data['movement']>.74 else 'move' if data['movement']>.20 else 'home'
    tempo='fast' if data['first_kill']<32 else 'mid' if data['first_kill']<56 else 'wait'
    output='/'.join([first,travel,'change' if pivots>=2 else 'steady',tempo])
    return output,dict(data,pivots=pivots,early_orders=begin,late_orders=later,
             signals=sum(any(v[1]=='pivot' for v in row['maneuvers'])for row in rows),
             journeys=sum(any(v[1]=='transfer' for v in row['navigation'])for row in rows),
             boats=sum(any(v[1]=='sail' for v in row['transport'])for row in rows))
def rating(rows):
    def one(q):
        result={'win':1.,'loss':-1.,'draw':0.}[q['result']]
        a,b=q['earned']
        kills=math.tanh((q['kills'][0]-q['kills'][1])/12)
        # Tie-break only. Even a single result change across the six fields
        # dominates the bounded contributions of fighting and income.
        return result+.036*kills+.019*(a-b)/(a+b+2400)-.012*min(1,sum(q['bad'].values())/4)
    return round(mean(map(one,rows)),6)
def run(name,actor='exp8/hp.json:evade3',seed='9919384',width='20',waves='5'):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    width,waves,seed=map(int,[width,waves,seed])
    root=develop8.freeze(name)
    programs=['lab','elites','turncoat8','soundings8','panel8','regatta8','march8']
    files={k:develop8.digest(lab.HERE/(k+'.py')) for k in programs}
    checkpoint=actor.partition(':')[0]
    if checkpoint not in ('shipped','off'):files['opponent']=develop8.digest(RUN/checkpoint)
    setup=dict(seed=seed,width=width,fields=[list(row) for row in COMMON],limit=440,ticks=20,actor=actor,drivers=files)
    if (root/'search.json').exists():assert read(root/'search.json')==setup
    else:dump(root,'search.json',setup)
    rng=random.Random(seed)
    archive={};history=[];pool=[];seen=set()
    for w in range(waves):
        block=[]
        while len(block)<width:
            gene,parents=child(rng,len(pool),archive)
            key=tuple(gene[k]for k in SPACE)
            if key in seen:continue
            seen.add(key)
            q=dict(wave=w,id=len(pool),gene=gene,parents=parents)
            pool.append(q);block.append(q)
        jobs=[]
        for q in block:
            for j,(m,f,c,s) in enumerate(COMMON):
                jobs.append(dict(root=str(root/'films'),tag=f"e{q['id']:04}_{j}",
                    bot=dict(module='turncoat8',params=q['gene']),rival=panel8.variants(actor),map=m,f=f,ef=lab.opposite(f),
                    cash=c,side=s,label='Pivot',other='Helm',limit=setup['limit'],ticks=setup['ticks'],archive=True,metrics=True,record=True))
        rows=lab.series(sorted(jobs,key=lambda q:(q['map']=='strait',q['cash']),reverse=True),2,False)
        improved=0
        for i,q in enumerate(block):
            rs=rows[i*len(COMMON):(i+1)*len(COMMON)]
            assert len(rs)==len(COMMON) and all(v['job']['bot']['params']==q['gene'] for v in rs)
            desc,behavior=profile(rs)
            q.update(cell=desc,behavior=behavior,quality=rating(rs),
                     results=[v['result'] for v in rs],rejected=sum(sum(v['bad'].values())for v in rs))
            if desc not in archive or q['quality']>archive[desc]['quality']:
                improved+=int(desc in archive)
                archive[desc]=q
        history.append(dict(wave=w,occupied=len(archive),improvements=improved,
           matches=len(pool)*len(COMMON),outcomes=Counter(row['result']for row in rows),
           transitions=sum(q['behavior']['pivots']for q in block),boats=sum(q['behavior']['boats']for q in block),
           rejected=sum(q['rejected']for q in block),quality=round(mean(q['quality']for q in archive.values()),6),
           best=max(q['quality']for q in archive.values())))
        for dest,items in [('genes',pool),('archive',archive),(f'wave{w:02}',archive),('history',history)]:
            dump(root,dest+'.json',items)
        print(history[-1],flush=True)
if __name__=='__main__':run(*sys.argv[1:])
