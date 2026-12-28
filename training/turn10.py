"""Measure conversion and recovery on matched, replay-verified prefixes.
Build only from the earlier script-vs-script games in chronicle10.
"""
import sys,os,random,json,argparse
from pathlib import Path
from collections import defaultdict,Counter
from chronotest10 import read,verify,lock,digest,controller,R,describe,play,confirm
import turning

ARMS=['flotilla','off','shipped','shipped:no-ppo']
SEED=300673122

def ahead(a,b):
    return a[2]>0 and a[0]>=b[0]-400 and (a[1]>b[1]+860 or (a[2]>b[2] and a[1]>b[1]+200))

def arrange(winning):
    folders=R/'films'
    rng=random.Random(SEED+int(winning))
    options=defaultdict(list)
    # Never use the prefix player's eventual outcome or total resources
    # to choose examples. Keep one prefix per public setup in each panel.
    for j in range(96):
        cases=[]
        for i in range(4):
            rec=read(folders/f'v{i:02}_{j:04}.json')
            for t,a,b in rec['curve']:
                if not 70<=t<=240 or t>=rec['seconds'] or a[3]<1 or b[3]<1:continue
                if not (ahead(a,b)if winning else ahead(b,a)):continue
                src=rec['job']
                spec={k:src[k]for k in ('side','map','f','ef','cash','rival','other')}
                cases.append(dict(**spec,overture=src['bot'],turnover=t,position=[t,a,b],
                    severity='leading'if winning else 'behind',source=src['tag'],movie=rec['replay']))
                break
        if cases:
            record=rng.choice(cases)
            options[record['f'],record['map']].append(record)
    for rows in options.values():rng.shuffle(rows)
    picked=[]
    while len(picked)<32 and any(options.values()):
        for group in sorted(options):
            if options[group]and len(picked)<32:picked.append(options[group].pop())
    assert picked
    return picked
def test(name,workers):
    winning=name=='lead'
    root=R/name
    rows=describe(root,arrange(winning),ARMS)
    refs={q['movie']:turning.prefix_hash(R/'films'/q['movie'],q['turnover']*20) for q in rows}
    lock(root/'origin.json',dict(code=digest(Path(__file__)),verify=digest(Path(turning.__file__)),prefix=refs,
           root=digest(R/'lock.json'),seed=SEED+int(winning)))
    print(name,len(rows),Counter((x['map'],x['f'])for x in rows),flush=True)
    play(root,rows,range(len(ARMS)),workers,ARMS)
    cases=0
    for j,q in enumerate(rows):
        launches=[]
        for i in range(len(ARMS)):
            game=read(root/'films'/f'v{i:02}_{j:04}.json')
            assert game['handoff']==q['position']
            fp=turning.prefix_hash(root/'films'/game['replay'],q['turnover']*20)
            assert fp==refs[q['movie']]
            launches.append(game['handoff_assets'])
            cases+=1
        assert all(a==launches[0]for a in launches)
    lock(root/'prefix_check.json',dict(verified=cases,complete=True))
    print('Verified initial states',cases,flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and not os.getenv('TF_TRAIN_FREEZE')
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=['lead','behind','confirm','both'])
    args=p.parse_args()
    workers=int(os.environ.get('TF_WORKERS',2))
    verify()
    for k in ['lead','behind']:
        if args.mode=='confirm':confirm(R/k,workers)
        if args.mode in ('both',k):test(k,workers)
