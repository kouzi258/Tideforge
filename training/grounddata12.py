"""Audit the real decision and its common prehistory, measured in simulation ticks."""
from math import dist,isfinite
import hashlib,json
from pathlib import Path
import lab,relief12 as bot,proof10
from chronotest10 import ROOT,read,digest
from paths12 import RUNS
DEV=RUNS/'outflank12'
TEST=RUNS/'reliefcheck12'
ARMS=bot.ARMS
BRANCHES=['original','fixed','conditional']
def tag(j,i=0):return f'v{i:02}_{j:04}'
def file(folder,j,i=0):return folder/'films'/(tag(j,i)+'.json')
def video(folder,row):return folder/'films'/row['replay']
def marks(result):
    events=result['maneuvers']
    if not events:return None,'keep',[]
    assert len(events)==1
    t,name,offer,arm,steps=events[0]
    assert name=='ground-choice'and offer['tick']==round(t*20)<bot.STOP and offer['index']>=0
    assert len(offer['x'])==len(bot.FEATURES) and all(isfinite(v)for v in offer['x'])
    assert steps[0][0]==0 and steps[0][1]>0 and steps[0][2:4]==[0.,0.]
    expect=[dt for dt in [0,2,*range(10,bot.SPAN+1,10)]if offer['tick']+dt<round(result['seconds']*20)]
    assert [step[0]for step in steps]==expect,(t,result['seconds'],expect,steps)
    menu=offer['menu']
    assert arm in menu and 'keep'in menu and set(menu)<=set(ARMS)and len(menu)>=2
    assert all(len(p)==2 and all(isfinite(v)for v in p)for p in menu.values())
    assert all(dist(p,menu[k])>=2 for name,p in menu.items() for k in menu if name!=k)
    return offer,arm,steps

def audit(folder,result,*,movie=None):
    job=result['job']
    source=movie if movie is not None else video(folder,result)
    raw=source.read_bytes()
    header=proof10.replay_summary(raw,job,job['tag'],result)
    offer,choice,steps=marks(result)
    core=raw[raw.index(b'\n')+1:].rstrip().rsplit(b'\n',1)[0]
    out=dict(tag=job['tag'],sha=hashlib.sha256(raw).hexdigest(),body=hashlib.sha256(core).hexdigest(),
       result=result['result'],seconds=result['seconds'],checksum=result['checksum'],header=header,
       chosen=choice,steps=steps,points=proof10.POINTS[result['result']])
    if not offer:return offer,out
    prefix=hashlib.sha256()
    key='enemy_'if job['side']else ''
    t0=offer['tick']
    uid=offer['uid']
    assert t0%2==0
    lines=core.splitlines(keepends=True)
    for line in lines[:t0//2]:prefix.update(line)
    row=json.loads(lines[t0//2])
    assert row.pop('tick')==t0
    start=row.pop('states')
    order=row[key+'actions'][offer['index']]
    assert order['cmd']=='move'and order['units']==[uid]and not order.get('queue')
    assert dist(order['at'],offer['menu'][choice])<1e-6
    reply=row[key+'results'][offer['index']]
    assert reply.get('ok') and reply['accepted']==1
    order['at']=None
    # Include all other fields of both controllers, including every receipt.
    prefix.update(proof10.token(row).encode('ascii'))
    out.update(prefix=prefix.hexdigest(),immediate=start,next_command=None)
    for line in lines[t0//2+1:(t0+bot.SPAN)//2+1]:
        row=json.loads(line)
        later=next((a for a,r in zip(row[key+'actions'],row[key+'results'],strict=True)
                    if bot.mentions(a,uid)and r.get('ok')),None)
        if later:
            out['next_command']=[row['tick']-t0,later['cmd']]
            break
    return offer,out

def deviations(a,b):
    assert a['header']==b['header']and a.get('prefix')==b.get('prefix')
    same=a['chosen']==b['chosen']
    if same:
        for key in ('body','steps','seconds','checksum','result','next_command'):
            assert a.get(key)==b.get(key),(a['tag'],b['tag'],key)
    else:
        assert a['body']!=b['body']

def choose(model,branch,offer):
    if not offer or branch=='original':return 'keep'
    if branch=='fixed':return model['fixed']if model['fixed']in offer['menu']else 'keep'
    assert branch=='conditional'
    return bot.select(model,offer)

def utility(replies):
    # Never predict from this diagnostic. It is computed only after all branches finish.
    if not replies['keep']['steps']:return {'keep':0.}
    index=min(len(v['steps'])for v in replies.values())-1
    assert len({v['steps'][index][0]for v in replies.values()})==1
    def score(q):
        dt,hp,d,progress,edge=q['steps'][index]
        local=hp*(.75+.25*max(-1,min(1,(progress or 0)/8)))
        return .8*(q['points']+1)*.5+.2*local
    orig=score(replies['keep'])
    return {k:round(score(q)-orig,9)for k,q in replies.items()}
