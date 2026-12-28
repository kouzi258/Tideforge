"""Freeze a single finalist before access to the held-out visitor.
This file must not import, open, parse or execute the visitor module.
"""
from pathlib import Path
from collections import Counter,defaultdict
import random,os,sys
import lab,select10 as screen,proof10,turn10,turning,circuit10 as c
from chronotest10 import ROOT,read,lock,digest
from recheck10 import key,ROOT as REPEAT
OUT=ROOT/'blind10'
SEED=1170694392
TRANSFER=782389011
LINES=(('native','impossible_full'),('native','impossible_attack'),('old','Phoenix'),('helm','flotilla'),
       ('danger','town'),('danger','raider'),('navy','pivot'),('navy','coast'),('own','builder'),
       ('tech','maneuver'),('opening','opening'),('foe','battery'))+tuple(('blind','blind'+str(i))for i in range(4))
REQUIRED='7deef46976b3d7119b12949c72c030f551a0c45ddfe78eb8c29ae9d573a63570'
EXTRA=(*screen.SOURCE,'turn10','blinddraw10','blind10')
COLUMNS=64

def comparisons(spec):
    options=spec['params']
    tests=dict(off=c.controller(model='off'),shipped=c.controller())
    old='shipped'
    dry='off'
    learning=(options.get('model','shipped')!='shipped' or bool(options.get('pilot')) or bool(options.get('treasury')))
    rules={k:v for k,v in options.items()if k not in ('model','pilot','enabled','threshold','diagnostic','caution','treasury','second_quote','wait_for_contact')}
    if not any(rules.values()):rules={}
    if rules:
        dry='sameRulesOff'
        tests[dry]=c.controller(spec['module'],model='off',**rules)
        if learning:
            old='sameRules'
            tests[old]=c.controller(spec['module'],**rules)
    tests['challenger']=spec
    assert len({proof10.token(x)for x in tests.values()})==len(tests)
    side=[]
    if learning and old!='shipped':side.append(['shipped',old])
    if rules:side.append(['off',dry])
    if learning and rules:side.append([old,'challenger'])
    side.append([dry,'challenger'])
    return tests,dict(primary=['shipped','challenger'],secondary=side,attribution=[old,'challenger'] if learning else None,
                full=[dry,'challenger'],new_model=learning,new_rules=rules)

def cases():
    used=screen.exclude()
    for q in read(screen.ROUND/'panel.json')['panel']:used.add(key(q))
    earlier=len(used)
    cases=c.sample(SEED,LINES,COLUMNS,used)
    assert len(cases)==len(used)-earlier==1024
    assert len(Counter(row['other']for row in cases))==16
    counts=Counter(row['cash']for row in cases)
    assert (counts[4000],counts[50000])==(192,96)
    for group in ('map','f'):
        assert set(Counter(q[group]for q in cases).values())=={512}
    return cases

def transfer():
    # Pick only from the older, no-model reference column. Neither the final
    # result nor any later trajectory feature determines eligibility.
    rng=random.Random(TRANSFER)
    todo=defaultdict(lambda:defaultdict(list))
    rows=read(REPEAT/'panel.json')['panel']
    verified=read(REPEAT/'verified.json')
    assert read(REPEAT/'methods.json')[0]=='off'
    for j,q in enumerate(rows):
        if isinstance(q['rival'],str) and q['rival']in lab.TIERS:continue
        tag=f'v00_{j:04}'
        record=read(REPEAT/'films'/(tag+'.json'))
        job=record['job']
        assert job['bot']==c.controller(model='off') or job['bot']==c.chrono.controller('off')
        assert all(q[k]==job[k]for k in q)
        for t,a,b in record['curve']:
            if not 70<=t<=223 or min(a[3],b[3])<1 or t>=record['seconds']:continue
            if not (turn10.ahead(a,b)or turn10.ahead(b,a)):continue
            mode='lead'if turn10.ahead(a,b)else 'behind'
            candidate=dict(**q,overture=job['bot'],source=tag,movie=record['replay'],turnover=t,
                           position=[t,a,b],severity=mode,group=mode)
            todo[mode][q['f'],q['map']].append(candidate)
            break
    chosen=[]
    prefix={}
    counts={}
    for mode in ('lead','behind'):
        bank=todo[mode]
        counts[mode]=sum(map(len,bank.values()))
        for bag in bank.values():rng.shuffle(bag)
        subset=[]
        while len(subset)<64 and any(bank.values()):
            for k in sorted(bank):
                if bank[k] and len(subset)<64:subset.append(bank[k].pop())
        for row in subset:
            p=REPEAT/'films'/row['movie']
            assert digest(p)==verified[row['source']]['sha256']
            prefix[row['source']]=turning.prefix_hash(p,round(row['turnover']*20))
        chosen.extend(subset)
    assert len(chosen)==len(prefix) and len(chosen)>0
    return chosen,dict(eligible=counts,counts=Counter(q['severity']for q in chosen),prefix=prefix)

def decision():
    pick=read(screen.ROUND/'selection.json')
    for k,v in pick['source'].items():assert digest(ROOT/k/'evidence.json')==v
    cells=read(screen.ROUND/'evidence.json')
    proof=screen.assess(cells)
    assert all(pick[k]==v for k,v in proof.items())
    spec=pick['preferred_spec']
    import helm_net
    _,winner_tests=screen.previous(screen.ROUND.name)
    assert winner_tests==screen.variants() and c.outputs(winner_tests)==pick['weights']
    assert pick['head']==digest(ROOT/'branches10/model.json')
    assert pick['finance']==digest(ROOT/'acquire10/model.json')
    assert helm_net.read_model('shipped')==read(ROOT/'approved8/best.json')
    assert winner_tests[pick['preferred']]==spec
    return dict(method=pick['preferred'],eligible=pick['clears_original'],spec=spec,
                source=digest(screen.ROUND/'selection.json'))

def prepare():
    assert os.getenv('TF_QUIET')=='1' and __debug__
    assert 'visitor10'not in sys.modules
    assert (lab.HERE/'visitor10.sha256').read_text('utf8').split()[0]==REQUIRED
    winner=decision()
    tests,policy=comparisons(winner['spec'])
    rows=cases()
    assigned,hand=transfer()
    assert len(set(key(q)for q in rows+assigned))==len(rows)+len(assigned)
    lock(OUT/'methods.json',list(tests))
    c.chrono.describe(OUT,rows,list(tests))
    c.chrono.describe(OUT/'transfer',assigned,['shipped','challenger'])
    lock(OUT/'transfer/origin.json',hand)
    frozen=dict(artifact=winner,visitor=REQUIRED,protocol=digest(lab.HERE/'FINAL_10.md'),contrasts=policy,
           verification=c.identity(tests,EXTRA,SEED),order=list(tests),seed=SEED,transfer=TRANSFER,
           panels={p:digest(OUT/p)for p in ('panel.json','methods.json','transfer/panel.json',
                       'transfer/methods.json','transfer/origin.json')})
    lock(OUT/'sealed.json',frozen)
    assert 'visitor10'not in sys.modules
    print('Frozen',winner['method'],list(tests),len(rows),'transfer',hand['counts'],digest(OUT/'sealed.json'),flush=True)
    return frozen
if __name__=='__main__':prepare()
