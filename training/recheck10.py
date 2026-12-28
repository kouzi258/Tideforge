"""An out-of-sample replication for the original controller, never for model selection."""
import os,sys,random,time,argparse,json
from pathlib import Path
from collections import Counter
import lab,proof10,confirm8,chronotest10 as chrono,turncoat8 as turn,soundings8 as sea
from chronotest10 import digest,read,lock
ROOT=chrono.ROOT/'recheck10'
SEED=201674389
GROUPS=['impossible_full','impossible_attack','Phoenix','Breaker','field','patrol','flotilla',
        'town','raider','pivot','coast','opening','ambush','rotate','battery','blackout']
MODES=['off','shipped:no-ppo','shipped']
def deck(r,style):
    ri=r.randint
    draw=lambda a:r.choice(tuple(a))
    if style in GROUPS[:4]:return style
    if style in GROUPS[4:7]:return chrono.controller(style)
    if style=='town':
        return dict(module='citadel9',params=dict(race=ri(0,6),escort=ri(0,2),delay=draw((0,2,5,9,12)),
                     decoy=ri(0,2),reserve=ri(1,2),guard=ri(3,7),march=ri(12,55),eco=ri(72,136),flank=ri(0,2)))
    if style=='raider':
        return dict(module='harriers8',params=dict(angle=ri(-1,1),power=ri(0,1),strength=ri(1,3)))
    if style=='pivot':
        return dict(module='turncoat8',params=dict(lead=draw(turn.LEAD),follow=draw(turn.FOLLOW),
                trigger=draw(turn.SIGNALS),start=ri(40,157),policy=ri(0,2),cover=ri(0,2),depart=ri(0,111),
                route=draw(turn.MOVES),landing=draw(turn.ROLES),pressure=ri(0,2),launch=ri(0,69)))
    if style=='coast':
        return dict(module='soundings8',params=dict(mission=draw(sea.TASKS),stance=ri(6,85),release=ri(150,310),cover=ri(0,2)))
    if style=='opening':
        return dict(module='gambit',params=dict(book=draw(('assault','infantry','air','armor','wall','boom','take','raid','capture','sapper','tech')),
              start=ri(3,24),lane=draw([-15,-9,3,8,14]),home=ri(0,1),stance=ri(0,1),objective=draw(['mine','yard'])))
    assert style in GROUPS[12:]
    return dict(module='foe10',params=dict(style=style,flank=draw((-1,1)),delay=draw((0,0,0,4,7,12)),screen=ri(1,3)))
def key(q):
    return proof10.token({k:q[k]for k in ('side','map','f','ef','rival','cash')})
def sampling():
    r=random.Random(SEED)
    first=read(chrono.R/'panel.json')['panel']
    seen={key(q)for q in first}
    used={q['cash']for q in first}
    rows=[]
    for i,style in enumerate(GROUPS):
        side_max=1 if style in lab.TIERS else 2
        positions=[(side,m,f,ef)for side in range(side_max) for m in ('bay','strait')
                         for f in ('seawall','gale') for ef in ('seawall','gale')]
        demands=[(4000,4000)]*(4 if i<2 else 8)+[(50000,50000)]*(2 if i<2 else 3)
        demands+=[(a,b) for a,b,n in [(4001,6450,5),(6451,10000,4),(10001,16000,4),
                            (16001,29000,4),(29001,49999,4)]for _ in range(n)]
        if i<2:demands+=[(4001,6600),(6601,9950),(9951,16000),(16001,29000),(29001,49999)]
        assert len(demands)==32
        allpos=positions*(32//len(positions))
        r.shuffle(allpos)
        for lo,hi in demands:
            value=r.randint(lo,hi)
            while lo!=hi and value in used:value=r.randint(lo,hi)
            for side,m,f,ef in allpos:
                q=dict(map=m,f=f,ef=ef,side=side,other=style,rival=deck(r,style),cash=value)
                if key(q) not in seen:break
            else:raise RuntimeError((style,value))
            allpos.remove((side,m,f,ef))
            rows.append(q)
            used.add(value)
            seen.add(key(q))
    assert len(rows)==512 and len(seen)==len(rows)+len(first)
    return rows

def seal():
    chrono.verify()
    inputs=['recheck10.py','foe10.py','turncoat8.py','soundings8.py','proof10.py','RECHECK_10.md',
            'brigade.py','maneuver.py','warm10.py','confirm8.py']
    manifest=dict(engine=digest(Path(lab.EXE)),prior= digest(chrono.R/'lock.json'),
           seed=SEED,methods=MODES,bots=chrono.current()['bots'],primary=['shipped','off'],
           source={f:digest(lab.HERE/f)for f in inputs})
    rows=sampling()
    print(len(rows),Counter(str(t['cash'])if t['cash'] in (4000,50000) else 'varied' for t in rows),
          Counter((t['side'],t['map'],t['f'])for t in rows),flush=True)
    for q in rows:
        if isinstance(q['rival'],dict):lab.load_bot(q['rival'])
    lock(ROOT/'lock.json',manifest)
    return chrono.describe(ROOT,rows,MODES)
def contrast(p):
    return {k:v for k,v in p.items() if k not in ('transition','improved_cases','regressed_cases','p_win_holm')}
def report():
    audit=proof10.read_panel(ROOT,MODES,['map','f','side','cash_band','other'],ROOT/'verified.json',True)
    assert not audit['schedule']['repeated_descriptors']
    assert audit['schedule']['checked_replays']==len(MODES)*512
    effects=audit['overall']['contrasts']
    primary=audit['network']
    aux=sorted([p for p in effects if p!=primary],key=lambda p:p['p_win'])
    assert len(aux)==2
    prev=0.
    for i,p in enumerate(aux):
        prev=max(prev,min(1.,p['p_win']*(2-i)))
        p['adjusted_aux']=prev
    audit['auxiliary']=[contrast(p)for p in aux]
    confirm8.write(ROOT/'evidence.json',audit)
    print('Full network',contrast(primary),flush=True)
    for p in aux:print('Ablation',contrast(p),flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and not os.getenv('TF_TRAIN_FREEZE') and __debug__
    p=argparse.ArgumentParser()
    p.add_argument('phase',choices=['prepare','play','confirm','all'])
    args=p.parse_args()
    n=int(os.environ.get('TF_WORKERS',2))
    cases=seal()
    if args.phase in ('play','all'):
        for i,m in enumerate(MODES):
            start=time.monotonic()
            jobs=list(chrono.tasks(ROOT,cases,[i],MODES))
            jobs.sort(key=lambda j:(j['other'] in ('field','patrol','flotilla','pivot','coast'),j['cash'],j['map']),reverse=True)
            print('Start',m,len(jobs),flush=True)
            batch=lab.series(jobs,n,False)
            print(m,len(batch),dict(Counter(x['result']for x in batch)),'elapsed',round(time.monotonic()-start),flush=True)
            seal()
    if args.phase in ('confirm','all'):
        chrono.confirm(ROOT,n)
        report()
