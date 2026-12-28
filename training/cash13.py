"""A new matched-budget study. No learning and no reselection on this data."""
from collections import Counter
from pathlib import Path
import os,sys,random
import lab,circuit10 as c,orderfarm11 as old,helm_net,proof10,cashstats13
from cashstats13 import ARMS
from chronotest10 import ROOT,lock,read,digest
SEED=98519013
from paths12 import root
P=root('cash13')
D=root('cashparts13')
CORE=('cash13','paths12','cashstats13','cashreport13','frozen11','orderfarm11','acquire10','reserve10','rhythm10','wiring10')
MAIN=[ARMS[0],ARMS[-1]]
MORE=ARMS[1:-1]
def panels():
    known=c.used((c.GATE,c.SHIELD,'selection10','blind10'))
    for name in ('branches10','purchase11','ordercheck11','outflank12','reliefcheck12'):
        for q in read(root(name)/'cases.json'):known.add(c.repeat.key(q))
    count=len(known)
    draw=c.sample(SEED,old.FOES,16,known)
    assert len(draw)==384
    rng=random.Random(SEED+4)
    used_cash=set(q['cash']for q in draw)
    main=[]
    subset=[]
    for j,q in enumerate(draw):
        if q['cash']<=10000:lo,hi=10001,49999
        else:lo,hi=4001,10000
        for _ in range(640):
            cash=rng.randint(lo,hi)
            outcome=dict(q,cash=cash)
            code=c.repeat.key(outcome)
            if code not in known and cash not in used_cash:break
        else:raise ValueError('cash draw exhausted')
        used_cash.add(cash)
        known.add(code)
        a,b=sorted([q,outcome],key=lambda v:v['cash'])
        assert 4000<=a['cash']<=10000<b['cash']<=50000
        assert dict(a,cash=b['cash'])==b and a['group']!='blind'
        main.extend([a,b])
        if j%16<8:subset.extend([a,b])
    assert len(known)==count+768 and len(subset)==384
    assert all(q['other']==old.FOES[j//32][1]for j,q in enumerate(main))
    for x in (main,subset):
        assert len({c.repeat.key(r)for r in x})==len(x)
        assert len({q['other']for q in x})==24
        for k in ('f','map'):
            assert len(Counter(q[k]for q in x))==2 and all(v==len(x)//2 for v in Counter(q[k]for q in x).values())
    return main,subset

def setup():
    main,extra=panels()
    lock(P/'cases.json',main)
    lock(D/'cases.json',extra)
    source=read(ROOT/'approved8/best.json')
    assert helm_net.read_model('shipped')==source
    control=read(ROOT/'wiring10/nonNeural.json')
    assert control['expedition']==source['expedition']and not control['navigation']['ensemble']
    assert not any(k in control for k in ('industry','outlook'))
    variants=dict(nonNeural=control,navigation=dict(control,navigation=source['navigation']),
           industrial=dict(control,navigation=source['navigation'],industry=source['industry']))
    tests={}
    for key,m in variants.items():
        path=(P if key=='nonNeural'else D)/(key+'.json')
        lock(path,m)
        assert helm_net.read_model(str(path))==m
        tests[key]=c.controller(model=str(path),tactics=False)
    assert digest(P/'nonNeural.json')==digest(ROOT/'wiring10/nonNeural.json')
    tests['auxiliary']=c.controller(tactics=False)
    tests['shipped']=c.controller()
    all_arms={k:tests[k]for k in ARMS}
    for k,v in all_arms.items():
        script=lab.load_bot(v)
        assert script.tactics==(k=='shipped')
    desc=dict(protocol=digest(lab.HERE/'CASH_13.md'),cases=digest(P/'cases.json'),details=digest(D/'cases.json'),
      previous=digest(ROOT/'wiring10/contrasts.json'),identity=c.identity(all_arms,CORE,SEED),order=ARMS,
      used=[digest(root(t)/'cases.json')for t in ('purchase11','ordercheck11','reliefcheck12')])
    lock(P/'study.json',desc)
    return all_arms

def play(stage):
    variants=setup()
    folder,names=(P,MAIN)if stage=='main'else(D,MORE)
    methods={k:variants[k]for k in names}
    assert lab.tf.Env.__name__=='Env'
    c.panel(folder,read(folder/'cases.json'),methods,SEED,CORE,archive=True)
    assert setup()==variants

if __name__=='__main__':
    assert __debug__ and os.environ.get('TF_QUIET')=='1'
    for name in sys.argv[1:]:
        if name=='prepare':
            cashstats13.sanity()
            w=setup()
            print('Frozen',list(w),digest(P/'study.json'),flush=True)
        elif name in ('main','detail'):play(name)
        else:raise ValueError(name)
