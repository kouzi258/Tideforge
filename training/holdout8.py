"""Pre-registered paired evaluation. The draw and model lock are separate steps.
No opponent family in this file is selected by looking at candidate win rates.
"""
from pathlib import Path
from collections import Counter
import json, hashlib, argparse, sys, random, os
import lab

SOURCE=lab.HERE.parent
ROOT=lab.HERE/'runs'
PLAN=lab.HERE/'held8.json'
SEED=81198273
GAMBIT=('assault','infantry','air','armor','wall','boom','take','raid','capture','sapper','tech')

def encode(o):
    return json.dumps(o,sort_keys=True,ensure_ascii=False,indent=2,allow_nan=False)+'\n'
def lock(path,obj):
    data=encode(obj)
    path.parent.mkdir(exist_ok=True,parents=True)
    if path.exists():
        if path.read_text('utf8')!=data:raise RuntimeError(f'Frozen manifest mismatch: {path}')
    else:
        with path.open('x',encoding='utf8',newline='\n') as dst:dst.write(data)

def file_hash(f):
    return hashlib.sha256(f.read_bytes()).hexdigest()

def draw(seed=SEED):
    cash_rng=random.Random(seed)
    other=random.Random(seed+1021)
    board=[]
    search=[]
    seen=set()
    for i,kind in enumerate(('impossible_full','impossible_attack','Phoenix','Breaker','gambit','undertow8')):
        for j,(m,f) in enumerate((('bay','gale'),('strait','seawall'),('bay','seawall'),('strait','gale'))):
            for band in range(6):
                cash=4000 if band==0 else 50000 if band==5 else cash_rng.randint(4001,49999)
                if 0<band<5:
                    while cash in seen:cash=cash_rng.randint(4001,49999)
                    seen.add(cash)
                foe=lab.opposite(f) if (band+j+i)%4 else f
                rival=kind
                if kind=='gambit':
                    rival=dict(module=kind,params=dict(book=GAMBIT[(j*6+band)%len(GAMBIT)],start=other.randint(3,27),
                             lane=other.choice([-13,-7,0,7,13]),objective=other.choice(['mine','yard']),
                             home=other.randrange(2),stance=other.randrange(2)))
                if kind=='undertow8':
                    rival=dict(module=kind,params=dict(offset=other.choice([-1,1]),guard=other.randint(2,6),
                              release=other.randint(19,69),rush=other.randint(3,22),
                              relocate=other.randrange(2),picket=other.randrange(2)))
                side=0 if kind in lab.TIERS else (band+j+i)%2
                board.append(dict(map=m,f=f,ef=foe,cash=cash,rival=rival,side=side,other=kind))
    for m in ('bay','strait'):
        for f in ('seawall','gale'):
            for side in (0,1):
                search.append(dict(map=m,f=f,ef=lab.opposite(f),side=side,cash=4000,rival='Drifter',other='Drifter'))
    assert len(board)==144 and len(seen)==96 and len(search)==8
    return dict(seed=seed,ticks=2,limit=1050,search_limit=900,main=board,search=search,
                reversal=dict(file='turning/check.json',ticks=20,limit=880,count=64))

def plan_name(seed):
    return PLAN if seed==SEED else lab.HERE/f'held8-{seed}.json'
def fingerprint(seed,methods):
    sources=[]
    for p in ('arena/bots','arena/sdk','arena/data'):
        sources.extend(q for q in (SOURCE/p).glob('*') if q.suffix in ('.py','.json'))
    for m in ('gambit','undertow8','lab','turning','panel8','holdout8','challenger','brigade','maneuver','march8'):
        sources.append(lab.HERE/(m+'.py'))
    return dict(engine=file_hash(Path(lab.EXE)),methods=methods,seed=seed,panel=file_hash(plan_name(seed)),
                prefixes=file_hash(ROOT/'turning/check.json'),
                code={p.relative_to(SOURCE).as_posix():file_hash(p)for p in sorted(sources)})

def guard(args,register=False):
    plan=draw(args.seed)
    manifest=plan_name(args.seed)
    if not manifest.exists() and args.mode!='plan':raise ValueError("Draw the panel first.")
    lock(manifest,plan)
    if args.mode=='plan':
        print(len(plan['main']),len(plan['search']),file_hash(manifest))
        return
    path=ROOT/args.name/'lock.json'
    methods=args.methods if register else json.loads(path.read_text('utf8'))['methods']
    assert methods and set(('shipped','off','Phoenix'))<=set(methods)
    assert len(methods)==len(set(methods))
    lock(path,fingerprint(args.seed,methods))
    if register:
        print(args.name,file_hash(path),flush=True)
        return
    return plan,methods

def main():
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=['plan','lock','main','reversal','search','verify'])
    p.add_argument('name',nargs='?',default='final8')
    p.add_argument('methods',nargs='*')
    p.add_argument('--seed',type=int,default=SEED)
    p.add_argument('--workers',type=int,default=8)
    args=p.parse_args()
    result=guard(args,args.mode=='lock')
    if not result:return
    q,methods=result
    from panel8 import play
    name=args.name+'/'+args.mode
    if args.mode=='reversal':
        import turning
        cases=json.loads((ROOT/q['reversal']['file']).read_text('utf8'))
        assert len(cases)==q['reversal']['count']
        turning.play(name,methods,cases,args.workers,q['reversal']['limit'])
    elif args.mode in ('main','search'):
        play(name,methods,q[args.mode],args.workers,q['ticks'],q['limit' if args.mode=='main'else'search_limit'])
    elif args.mode=='verify':
        for section,n in [('main',144),('search',8),('reversal',64)]:
            folder=ROOT/args.name/section
            assert json.loads((folder/'methods.json').read_text('utf8'))==methods
            for i in range(len(methods)):
                for j in range(n):
                    r=json.loads((folder/'films'/f'v{i:02}_{j:04}.json').read_text('utf8'))
                    assert (folder/'films'/r['replay']).is_file() and r['checksum']
                    assert r['job']['ticks']==(20 if section=='reversal' else 2)
                    if section!='reversal':assert all(r['job'][k]==v for k,v in q[section][j].items())
            print(section,len(methods)*n,flush=True)
        assert json.loads((ROOT/args.name/'reversal/prefix_check.json').read_text('utf8'))==dict(verified=len(methods)*64,complete=True)
    guard(args)
if __name__=='__main__':main()
