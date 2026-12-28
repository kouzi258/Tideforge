"""Can an unspotted battery break up a second group behind the vanguard?

Both teams use public controls in ordinary blitz. An enemy scout can direct
follow-up shots only while a squad is visible. Count both loss and arrival.
"""
from math import dist
from pathlib import Path
from collections import Counter
import sys,hashlib,json,os
from concurrent.futures import ProcessPoolExecutor
import lab,confirm8
from battery8 import position,SPOT,PREFIX
from evasion import FireControl
from operations import Operations
from elites import dump
RUN=lab.HERE/'runs'

def measure(scene):
    root,gun,side,body,route,variant=scene
    tag=f'{gun}_{body}_{side}_{route}_{variant}'
    report=root/'films'/(tag+'.json')
    if report.exists():return json.loads(report.read_bytes())
    fc=FireControl(evasion=variant)
    ops=Operations()
    start=position(SPOT,side)
    back=position([-14,39],side)
    rally=position([2,38 if route=='press' else 48],side)
    forward=position([30 if gun!='Bombard' else 47,39],side)
    firing=position([{'Gun':8,'Barrage':11,'Mortar':7,'Bombard':37}[gun],39],side)
    held=None
    shots=[];errors=[];targets=[];history=[]
    sight=None;trail=None;prior_shot=-1.;started=None
    with lab.tf.Env(exe=lab.EXE,replay_dir=root/'films') as env:
        a=env.reset(map='strait',blitz=True,opponent='external',faction='seawall',enemy_faction='gale',
                    limit_seconds=49,labels=['Column','Battery'],record=True)
        obs=[a,env.observe(1)]
        d,r=obs[side],obs[1-side]
        ops.prepare(d)
        types=('Rocket','Warden') if body=='foot' else ('Tank','Scout')
        ids=[u['id']for u in d['own']if u['kind']in types]
        crew=[u['id']for u in r['own']if u['kind']==gun][:1]
        scout=[u['id']for u in r['own']if u['kind']=='Sentinel']
        assert len(ids)==(6 if body=='foot'else 4) and crew and scout
        vanguard=ids[:-3];rear=ids[-3:]
        arrived=set()
        while True:
            d,r=obs[side],obs[1-side]
            t=d['seconds']
            group=[u for u in d['own'] if u['id'] in ids]
            art=next((u for u in r['own']if u['id'] in crew),None)
            hp=round(sum(u['hp'] for u in group),2)
            if t>=PREFIX:
                if not held:held=dict(hp=hp,units=len(group),formation=[[u['id'],u['at']]for u in group],gun=art['at'])
                if art and art.get('fired_ago',10)<.1 and t-prior_shot>.2:
                    shots.append([t,art['at']])
                    prior_shot=t
                if d.get('trails') and trail is None:trail=t
                if sight is None and any(u['kind']==gun for u in d['enemy']):sight=t
                if not history or history[-1][1:]!=[len(group),hp]:history.append([t,len(group),hp])
                if started is not None:
                    arrived.update(u['id'] for u in group if dist(rally,u['at'])<=4.8)
            if d['terminated'] or d['truncated']:break
            left=[];right=[]
            if not t:
                left=[dict(cmd='move',units=vanguard,at=start),dict(cmd='move',units=rear,at=back)]
                right=[dict(cmd='move',units=crew,at=forward),dict(cmd='move',units=scout,at=position([-10,41],side))]
            elif t==PREFIX:
                left=[dict(cmd='hold',units=ids)]
                right=[dict(cmd='move',units=crew,at=firing),dict(cmd='ground',units=crew,at=start,queue=True)]
            if t==36.5 and group:
                # Separate movement from attack timing. The goal is a crossing,
                # not a duel at the first approach to enemy weapon range.
                left=[dict(cmd='move',units=[u['id']for u in group],at=rally)]
                started=t
            elif started is not None and t>started and int(round(t*20))%10==0:
                # Helm renews interrupted strategic movement. If the one
                # departure order fell inside an active dodge, allow an idle
                # survivor to start after the queued manoeuvre has finished.
                waiting=[u['id'] for u in group if u['id'] not in arrived and
                         u.get('order') in ('hold','stop') and not u.get('queued_orders')]
                if waiting:left=[dict(cmd='move',units=waiting,at=rally)]
            if t>PREFIX and art and len(shots)>len(targets) and t>=prior_shot+.3:
                # The gunners see only their own contacts. Reacquire the largest
                # visible infantry or vehicle group, never a hidden target.
                seen=[u for u in r['enemy'] if u['kind'] in types and u.get('in_vision',True)
                      and dist(u['at'],art['at'])<=art['range']+.3]
                if seen:
                    target=max(seen,key=lambda u:(sum(dist(u['at'],w['at'])<3.7 for w in seen),-u['id']))
                    right.append(dict(cmd='ground',units=crew,at=target['at']))
                    targets.append([t,target['id'],target['at']])
            if t>=PREFIX:left=fc.evade_fire(d,left,ops)
            jobs=(left,right) if not side else (right,left)
            step=min(200,int((PREFIX-t)*20)) if t<PREFIX else 2
            a,_,_,_,data=env.step(jobs[0],ticks=step,enemy_actions=jobs[1])
            obs=[a,data['other']]
            for k,commands in enumerate(jobs):
                for cmd,reply in zip(commands,obs[k]['results']):
                    if not reply['ok']:errors.append([t,k,cmd,reply])
        assert held and held['units']==len(ids) and started and shots
        q=dict(job=dict(side=side,map='strait',ticks=2,other='Battery'+gun,mode=variant,arm=body,aim=route),
               gun=gun,initial=held,shots=shots,retargets=targets,first_gun=sight,first_trail=trail,
               impacts=history,seconds=t,fire_steps=fc.avoided_log,evasions=fc.evaded,spacing=fc.spread_count,
               warned=fc.extra_spreads,first_warned=fc.first_spread,arrivals=len(arrived),
               completed=sum(u['id'] in arrived for u in group),died=len(ids)-len(group),survived=len(group),
               lost=round(held['hp']-hp,2),hp=hp,errors=errors,result=d['result'],checksum=d['checksum'],
               replay=env.replay.name,id=tag)
        dump(report.parent,report.name,q)
        return q

def run(name):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    from turning import prefix_hash
    root=RUN/name
    (root/'films').mkdir(parents=True,exist_ok=True)
    digest=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
    engine=digest(Path(lab.EXE))
    guard=dict(engine=engine,algorithm=digest(lab.ARENA/'bots/evasion.py'),script=digest(Path(__file__)))
    if (root/'setup.json').exists():assert guard==json.loads((root/'setup.json').read_bytes())
    else:dump(root,'setup.json',guard)
    modes=(0,3,11)
    cases=[(root,g,k,b,r,v)for g in ('Mortar','Gun','Barrage','Bombard') for k in (0,1)
           for b in ('foot','armor')for r in ('press','flank')for v in modes]
    with ProcessPoolExecutor(max_workers=2)as pool:rows=list(pool.map(measure,cases))
    score=[Counter() for _ in modes]
    pairs=[]
    checks={}
    for idx in range(0,len(rows),len(modes)):
        group=rows[idx:idx+len(modes)]
        for j,row in enumerate(group):
            assert row['initial']==group[0]['initial']
            assert not row['errors'],row['errors'][:2]
            file=root/'films'/(row['id']+'.json')
            checks[row['id']]=confirm8.check(file,engine,None)
            for key in ('died','lost','survived','completed','arrivals','warned','evasions','spacing'):score[j][key]+=row[key]
            score[j]['shots']+=len(row['shots'])
            score[j]['clean']+=row['lost']==0
            score[j]['cases']+=1
        a,b=group[1:]
        if b['first_warned'] is not None:
            tick=round(b['first_warned']*20)
            assert len({prefix_hash(root/'films'/v['replay'],tick)for v in (a,b)})==1
        else:assert a['checksum']==b['checksum']
        pairs.append([v['id'] for v in group])
    dump(root,'verified.json',checks)
    dump(root,'score.json',score)
    dump(root,'pairs.json',pairs)
    print(score,flush=True)
if __name__=='__main__':run(sys.argv[1])
