"""Reproduce sales involving prerequisites after fixing construction readiness.

The original cashout study is immutable. In the tested salvage paths only
the Mariner needs a prerequisite. A stricter test can first change the batch
only where there would otherwise have been an affected sale and order.
"""
from collections import Counter
from pathlib import Path
import os,json,sys
import lab,develop8,turning,cashout8
from elites import dump
RUN=lab.HERE/'runs'
def read(p):return json.loads(p.read_bytes())

def run(name='receiptcheck',source='cashout'):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    target=develop8.freeze(name)
    root=target/'films'
    original=RUN/source/'films'
    tasks=[]
    cases={}
    wanted=('Hauler','MCV','Refinery','Engineer','Mariner')
    for f in ('seawall','gale'):
        assert [k for k in wanted if lab.tf.roster(f)[k]['requires']]==['Mariner']
    for path in sorted(original.glob('v02_*.json')):
        old=read(path)
        calls=[v for v in old['strategy'] if v[1]=='rescue-order' and v[2]=='Mariner']
        if not calls:continue
        cases[path.stem]=(old,calls[0][0])
        tasks.append(dict(old['job'],root=str(root)))
    assert 'v02_0032' in cases
    sig=dict(board=sorted(cases),source=source,programs={s:develop8.digest(lab.HERE/(s+'.py'))
             for s in ('lab','receiptcheck8','cashout8','panel8','turning','brigade','march8','challenger','maneuver')})
    if (target/'board.json').exists():assert read(target/'board.json')==sig
    else:dump(target,'board.json',sig)
    rows=lab.series(tasks,2,False)
    stats=[Counter(),Counter()]
    report=[]
    for new in rows:
        tag=new['job']['tag']
        old,t=cases[tag]
        assert turning.prefix_hash(original/old['replay'],round(t*20))==turning.prefix_hash(root/new['replay'],round(t*20))
        a,b=cashout8.collect(old),cashout8.collect(new)
        stats[0].update(a)
        stats[1].update(b)
        if tag=='v02_0032':
            assert old['examples']['train requirement'][0]==130.5
            assert not new['bad'].get('train requirement')
            assert not any(v[0]==130.5 for v in new['sales'])
        report.append(dict(tag=tag,first=t,old=old['result'],new=new['result'],
            before=old['bad'],after=new['bad'],same=old['checksum']==new['checksum'],
            orders=[v for v in new['training'] if v[1]=='Mariner']))
    dump(target,'summary.json',dict(totals=stats,records=report))
    print('Rescored',len(report),stats,flush=True)
if __name__=='__main__':run(*sys.argv[1:])
