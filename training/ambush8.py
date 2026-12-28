"""Search for openings that can beat an opponent that protects its mines.
The phenotype is defined by outcomes in four symmetric matches, never a gene.
Hostile income and army information is used only by this offline scorekeeper.
"""
import sys,random,json,hashlib,math
from collections import Counter
from statistics import mean
from pathlib import Path
import lab, panel8, elites, raider8
from elites import dump
ROOT=lab.HERE/'runs'
DOMAIN=dict(play=raider8.PLAYS,route=(0,1,1,1,2,2,3,4,5),fleet=(0,0,0,1,2,3),
    wing=(0,0,1,2),aim=(0,0,1,2),flank=(-1,0,1),delay=(0,0,0,0,18,36,57),
    switch=(55,89,117,146,201),bold=(18,28,41,56,71),lure=(0,1),
    stance=range(4),paint=(0,1),sell=(0,1),push=range(3),escort=(0,1))
FIELDS=(('bay','seawall',4000,0,2),('strait','gale',4000,1,2),
        ('strait','seawall',9737,0,1),('bay','gale',27614,1,2))

def child(r,idx,archive):
    if idx<len(raider8.PLAYS):
        return dict(play=raider8.PLAYS[idx],route=1 if raider8.PLAYS[idx]!='scout' else 0,
          fleet=0,wing=0,aim=0,flank=0,delay=0,switch=95,bold=31,lure=0,
          stance=1,paint=1,sell=1,push=1,escort=int(idx in (1,3,4))),[]
    if not archive or r.random()<.21:
        return {k:r.choice(v)for k,v in DOMAIN.items()},[]
    a,b=r.choices(list(archive.values()),k=2)
    force=r.choice(tuple(DOMAIN))
    gene={k:(r.choice(v) if k==force or r.random()<.13 else
          (a if r.random()<.76 else b)['gene'][k]) for k,v in DOMAIN.items()}
    return gene,[a['id'],b['id']]

def describe(rows):
    _,data=elites.descriptor(rows)
    raid='coast' if any(q['descriptors'].get('water_mcv',0)>10 and
               q['descriptors'].get('max_migration',0)>.51 for q in rows) else 'land' if data['movement']>.6 else 'home'
    destination='breach' if any(any(v[1]=='shell'for v in q['maneuvers']) for q in rows) else (
                'pivot' if any(any(v[1]=='bypass'for v in q['maneuvers']) for q in rows) else
                'gate' if any(q['descriptors'].get('gate_seconds',0)>=3 for q in rows) else 'raid')
    early='first' if data['first_kill']<42 else 'late'
    costs=Counter()
    for q in rows:
        for t,k,cost in q['training']:
            if t<=155:costs[lab.tf.roster(q['job']['f'])[k]['class']]+=cost
    effort=max(('ship','aircraft','vehicle','infantry'),key=lambda k:costs[k]) if any(costs[k]>0 for k in ('ship','aircraft','vehicle','infantry'))else 'none'
    return '/'.join((raid,destination,early,effort)),dict(data,spending=dict(costs))

def quality(rows):
    # Count wins first. Among otherwise similar scripts prefer real denial
    # and adaptation over suicide attacks that leave no economic position.
    def disruption(q):
        samples=[(a,b)for t,a,b in q['curve'] if 55<=t<=140]
        if not samples:return 0.
        return mean((.75*math.tanh((a[0]-b[0])/2400)+.25*math.tanh((a[2]-b[2]))) for a,b in samples)
    return round(.92*elites.quality(rows)+.08*mean(map(disruption,rows)),6)

def search(name,actor,seed,waves,width,workers):
    root=ROOT/name
    root.mkdir(exist_ok=True,parents=True)
    config={'seed':seed,'width':width,'fields':[list(q)for q in FIELDS],
        'opponent':actor,'sha256':hashlib.sha256((ROOT/actor).read_bytes()).hexdigest(),
        'engine':hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest()}
    if (root/'search.json').is_file():assert json.loads((root/'search.json').read_bytes())==config
    else:dump(root,'search.json',config)
    r=random.Random(seed)
    history=[];archive={};keys=set();genes=[]
    for w in range(waves):
        wave=[]
        while len(wave)<width:
            ident=len(genes)
            g,parents=child(r,ident,archive)
            key=tuple(g[k] for k in DOMAIN)
            if key in keys:continue
            keys.add(key)
            q=dict(id=ident,gene=g,parents=parents,wave=w)
            genes.append(q);wave.append(q)
        jobs=[]
        for q in wave:
            for j,(m,f,c,s,fence) in enumerate(FIELDS):
                rival=panel8.helm(actor,watchpost=2,frontier=2,steering=6,escort_yard=0,
                                 opening_plan='auto',safety=7,portfolio=1,fencing=fence,evasion=3)
                jobs.append(dict(root=str(root/'films'),tag=f"m{q['id']:04}_{j}",bot=dict(module='raider8',params=q['gene']),
                         rival=rival,map=m,f=f,ef=lab.opposite(f),cash=c,side=s,
                         label='Opening',other='Helm',limit=365,ticks=20,archive=True,metrics=True,record=True))
        rows=lab.series(jobs,workers,False)
        changed=0
        for i,q in enumerate(wave):
            group=rows[i*len(FIELDS):(i+1)*len(FIELDS)]
            assert all(v['job']['bot']['params']==q['gene'] for v in group)
            k,b=describe(group)
            score=quality(group)
            q.update(cell=k,behavior=b,quality=score,results=[v['result']for v in group],
                     rejected=sum(sum(v['bad'].values())for v in group))
            if k not in archive or archive[k]['quality']<score:
                changed+=int(k in archive)
                archive[k]=q
        history.append(dict(wave=w,occupied=len(archive),improvements=changed,
              quality=round(mean(x['quality'] for x in archive.values()),4),
              best=max(q['quality'] for q in archive.values()),matches=len(genes)*len(FIELDS),
              outcomes=Counter(q['result']for q in rows),rejected=sum(q['rejected']for q in wave)))
        for file,record in [('history.json',history),('genes.json',genes),('archive.json',archive),
                            ('wave%02d.json'%w,archive)]:dump(root,file,record)
        print(history[-1],flush=True)

if __name__=='__main__':search(*sys.argv[1:3],*map(int,sys.argv[3:]))
