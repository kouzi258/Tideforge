"""Look for a way back onto land when the last usable factory kit failed.
Selected failure cases only; the general benchmark is independent.
"""
import json,os,sys
from collections import Counter
from pathlib import Path
import lab,develop8,turning,zoning8
from elites import dump

ROOT=lab.HERE/'runs'
VALUE={'win':1,'loss':-1,'draw':0}
def read(p):return json.loads(p.read_bytes())

def inventory():
    old=ROOT/'undertest/films'
    known=set()
    for p in sorted(old.glob('v00_*.json')):
        q=read(p)
        selected=(ROOT/'zoning/films'/('z1_'+p.name[-9:])).exists()
        if not selected and not any(v[1]=='cancel-blocked'and v[2]in ('Factory','Airfield','Barracks') for v in q['strategy']):continue
        j=q['job']
        prefix=turning.prefix_hash(old/q['replay'],round(20*j['turnover']))
        if prefix in known:continue
        known.add(prefix)
        yield j

def score(q,base):
    t=q['job']['turnover']
    f=q['job']['root']
    placed=list(zoning8.events(Path(f),q))
    delta=VALUE[q['result']]-VALUE[base['result']]
    return Counter({q['result']:1,'n':1,'triggered':int(any(v[1]=='beach'for v in q['navigation'])),
      'changed':int(q['checksum']!=base['checksum']),'gain':delta,'better':int(delta>0),'worse':int(delta<0),
      'placed':int(any(e[-1] for e in placed)),
      'new_army':int(any(k in ('Tank','Scout','Siege','Mariner','Gunship','Flak','Bomber','Interceptor','Gun','Bombard')
                    for when,k,u in q['commissioned']if when>=t)),
      'cancelled':sum(e[1]=='cancel-blocked'for e in q['strategy']),
      'lost_in_transit':int(any(e[1]=='lost'for e in q['navigation']))})

def run(name='beach'):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    folder=develop8.freeze(name)
    root=folder/'films'
    board=list(inventory())
    assert any(q['tag']=='v00_0044'for q in board)
    pin={s:develop8.digest(lab.HERE/(s+'.py'))for s in
        ('lab','turning','zoning8','beach8','challenger','maneuver','brigade','march8')}
    lock=dict(board=board,modules=pin)
    if (folder/'course.json').exists():assert lock==read(folder/'course.json')
    else:dump(folder,'course.json',lock)
    jobs=[]
    for j in board:
        for i in (7,71):
            params=dict(j['bot']['params'],safety=i)
            jobs.append(dict(j,tag=f"p{i:02}_"+j['tag'][-4:],root=str(root),
                     bot=dict(module='Helm',params=params)))
    groups={v['job']['tag']:v for v in lab.series(jobs,2,False)}
    totals=[Counter(),Counter()]
    active=[]
    for entry in board:
        n=entry['tag'][-4:]
        base,q=[groups[f'p{i:02}_'+n]for i in (7,71)]
        for j,r in enumerate((base,q)):
            turning.verify_prefix(folder,r)
            totals[j].update(score(r,base))
        old=ROOT/'zoning/films'/f'z1_{n}.json'
        if old.exists():assert read(old)['checksum']==base['checksum'],n
        if base['checksum']!=q['checksum']:
            t=next(e[0]for e in q['navigation']if e[1]=='beach')
            assert len({turning.prefix_hash(root/v['replay'],round(t*20))for v in (q,base)})==1
            active.append([n,t,base['result'],q['result']])
    print(totals,flush=True)
    dump(folder,'summary.json',dict(counts=totals,changed=active))
if __name__=='__main__':run(*sys.argv[1:])
