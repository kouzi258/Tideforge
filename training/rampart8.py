"""Paired tests for ground control. No human orders or held-out configurations.

Run with quiet8.py. First evolve an independent opponent through MAP-Elites
using realized actions as descriptors. Then sample new maps, budgets, sides
and enemy plans to measure consequences of changes to the defending player.
"""
from pathlib import Path
from collections import Counter
import argparse, json, os, random, math
import lab, panel8, initiative8, contest8, develop8
from elites import dump

ROOT=lab.HERE/'runs'
BANK='hinterland'
SEED=286317463
PARENT=2
BASE=32319
EXERCISE=(('strait','gale',4250,0),('strait','seawall',13870,1))
GENES=dict(quarter=(0,0,0,1,1,2,3), size=(0,2,3,4,6), drive=(0,1,1,2,3,4),
           move_at=(0,27,54,65,78,96,130,168),watch=(0,1,1,2),doctrine=(0,1,2),
           push=(0,1,2),sell=(0,1),paint=(0,1),lure=(0,1))

def read(p):return json.loads(p.read_bytes())
def method(flags=BASE):
    s=read(ROOT/'trialleague/methods.json')[PARENT]
    return initiative8.guard(s,flags)

def lock(name,mode,extra=()):
    if os.getenv('TF_QUIET')!='1' or (ROOT/'final8/lock.json').exists():
        raise RuntimeError('Development requires a quiet job and precedes the final lock')
    root=develop8.freeze(name)
    scripts=('redoubt8','rampart8','archipelago8','initiative8','brigade','maneuver','contest8',
             'panel8','lab','challenger','march8','elites')+tuple(extra)
    check=dict(mode=mode,seed=SEED,source=method(),weight=develop8.digest(ROOT/method().partition(':')[0]),
               scripts={k:develop8.digest(lab.HERE/(k+'.py')) for k in scripts})
    if (root/'manifest.json').exists():assert read(root/'manifest.json')==check
    else:dump(root,'manifest.json',check)
    return root

def sample(r,pool):
    if not pool or r.random()<.25:
        return {k:r.choice(opts)for k,opts in GENES.items()},[]
    a,b=r.choices(list(pool.values()),k=2)
    swap=r.choice(list(GENES))
    return {k:r.choice(opts) if k==swap or r.random()<.14 else
            (a if r.random()<.69 else b)['gene'][k] for k,opts in GENES.items()},[a['id'],b['id']]

def niche(group):
    purchases=Counter(k for q in group for t,k,cost in q['training'])
    held=sum(q['descriptors'].get('garrison_seconds',0) for q in group)
    range_=max(q['descriptors'].get('max_migration',0) for q in group)
    flank=max(q['descriptors'].get('water_mcv',0) for q in group)
    move='shore' if flank>=15 else 'mobile' if range_>=.29 else 'local'
    posts='bunker' if held>=120 else 'hold' if held>=18 else 'pass'
    arm='air' if purchases['Gunship']>purchases['Tank'] else 'siege' if purchases['Gun']+purchases['Bombard']>=2 else 'ground'
    return '/'.join((posts,move,arm)),dict(held=held,migration=range_,water=flank,orders=dict(purchases))

def search():
    path=lock(BANK,'challengers')
    table={};waves=[];genes=[];seen=set()
    r=random.Random(SEED)
    rival=panel8.variants(method())
    for wave in range(5):
        group=[]
        while len(group)<8:
            gene,parents=sample(r,table)
            code=tuple(gene.items())
            if code in seen:continue
            seen.add(code)
            row=dict(id=len(genes),wave=wave,gene=gene,parents=parents)
            genes.append(row);group.append(row)
        jobs=[]
        for row in group:
            for j,(terrain,f,cash,side) in enumerate(EXERCISE):
                jobs.append(dict(root=str(path/'films'),tag=f"d{row['id']:03}_{j}",
                    bot=dict(module='redoubt8',params=row['gene']),rival=rival,map=terrain,
                    f=f,ef=lab.opposite(f),cash=cash,side=side,label='Redoubt',
                    other='Helm',limit=540,ticks=10,archive=True,metrics=True,record=True))
        games=lab.series(jobs,2,False)
        swaps=0
        for i,row in enumerate(group):
            results=games[2*i:2*i+2]
            assert len(results)==2 and all(q['job']['bot']['params']==row['gene'] for q in results)
            cell,detail=niche(results)
            row.update(cell=cell,behavior=detail,quality=initiative8.rating(results),results=[q['result']for q in results])
            if cell not in table or table[cell]['quality']<row['quality']:
                swaps+=int(cell in table)
                table[cell]=row
        waves.append(dict(wave=wave,played=len(genes)*2,occupied=len(table),improved=swaps,
                          outcomes=dict(Counter(q['result']for q in games)),
                          best=max(q['quality']for q in table.values())))
        for key,v in [('genes',genes),('archive',table),('history',waves)]:dump(path,key+'.json',v)
        print(waves[-1],flush=True)
    return path

if __name__=='__main__':search()
