"""Public-order live combat at the same 0.1-second observation rate as the game.
Pair earlier orders and confirm that changed outcomes have an actual intervention.
"""
from pathlib import Path
from collections import Counter
from statistics import mean
import json,sys,hashlib
import lab,panel8,strait8,turning
from elites import dump

def scenarios(which):
    if which=='blitz':
        # Native attacks from either army, plus swapping seats against the
        # previous public bot and both sides' same-army formations.
        for m in ('bay','strait'):
            for f in ('gale','seawall'):
                for seat,rival,mirror in [(0,'impossible_full',False),(0,'impossible_attack',False),
                  (0,'Phoenix',False),(1,'Phoenix',False),(1,'Breaker',True)]:
                    yield dict(map=m,blitz=True,cash=None,f=f,ef=f if mirror else lab.opposite(f),
                               side=seat,rival=rival,other=rival)
    elif which=='field':
        yield from strait8.select('proof')
    else:raise ValueError(which)

def load(path):
    return json.loads(path.read_bytes())

def report(root):
    methods=load(root/'methods.json')
    panel=load(root/'panel.json')['panel']
    folder=root/'films'
    stats={}
    def row(i,j):return load(folder/f'v{i:02}_{j:04}.json')
    control=[row(0,j)for j in range(len(panel))]
    def pts(q):return {'win':1,'loss':-1}.get(q['result'],0)
    for i,method in enumerate(methods):
        rows=[row(i,j)for j in range(len(panel))]
        quality=Counter()
        interactions=[]
        for j,(a,b) in enumerate(zip(rows,control)):
            active=a['fire_steps']
            assert not b['fire_steps'],'Put evade0 first'
            if not active:assert a['checksum']==b['checksum'],(i,j)
            else:
                tick=round(active[0][0]*20)
                assert turning.prefix_hash(folder/a['replay'],tick)==turning.prefix_hash(folder/b['replay'],tick),(i,j)
                interactions.append([j,active[0][:2],a['evasions'],a['spacing'],b['result'],a['result'],a['checksum']!=b['checksum']])
            quality['outcomes']+=1
            quality[a['result']]+=1
            quality['opened']+=int(bool(active))
            quality['changed']+=int(a['checksum']!=b['checksum'])
            quality['better']+=int(pts(a)>pts(b))
            quality['worse']+=int(pts(a)<pts(b))
            quality['ultimately_won']+=int(bool(active) and a['result']=='win')
            quality['previously_won']+=int(bool(active) and b['result']=='win')
            quality['rejected']+=sum(a['bad'].values())
            quality['steps']+=a['evasions']
            quality['spread']+=a['spacing']
        stats[method]=dict(counts=dict(quality),pairs=interactions)
        print(method,dict(quality),flush=True)
    dump(root,'matched.json',stats)
if __name__=='__main__':
    name=sys.argv[1]
    if len(sys.argv)>2:
        _,_,which,workers,limit,*methods=sys.argv
        assert 1<=int(workers)<=2
        panel8.play(name,methods,list(scenarios(which)),int(workers),2,int(limit))
    report(lab.HERE/'runs'/name)
