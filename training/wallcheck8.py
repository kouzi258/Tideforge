"""Symmetric, legal-command checks of ore lane fencing in the shipping referee.
No combat scripting in the game engine. Both participants have exactly 4000.
"""
import sys,json,hashlib
from math import dist
from pathlib import Path
import lab
from minescreen import layout,trim

def case(m='strait',seat=0,role='MCV',width=3,length=3,way=1,debug=False,save=None):
    def nearest(s):
        return min(s['mines'],key=lambda m:dist(m['pad'],s['home']))
    def find(s,k):
        return next((v for v in s['own'] if v['kind']==k),None)
    bad=[]
    attack=None
    start_wall=None
    observed=None
    crushed=None
    best=1000.
    last=None
    reached=None
    inside=0
    walls=set()
    last_hp=0
    limit=119
    rows=[]
    with lab.tf.Env(exe=lab.EXE,ticks=10,replay_dir=save) as env:
        s=env.reset(map=m,opponent='external',faction='seawall' if seat==0 else 'gale',
                    enemy_faction='gale' if not seat else 'seawall',limit_seconds=limit,
                    starting_cash=4000,record=bool(save))
        obs=[s,env.observe(1)]
        d=obs[seat];r=obs[1-seat]
        mine=nearest(d)
        pad=mine['pad']
        center=[(a+b)/2 for a,b in zip(mine['load'],mine['unload'])]
        route=[[center[0]+(1-2*seat)*way*17,center[1]]]
        if way==0:route=[[center[0],center[1]-(1-2*seat)*17]]
        if way==2:route=[[center[0],center[1]+(1-2*seat)*15]]
        lines=layout(mine,width,length,seat) if width else []
        index=0
        raid=find(r,role)['id']
        start=17 if role=='Scout' else 5
        initial=False
        entered=False
        while True:
            d=obs[seat];r=obs[1-seat]
            t=d['seconds']
            u=find(r,role)
            miner=find(d,'Hauler')
            base=find(d,'Base')
            refinery=find(d,'Refinery')
            home=d['home']
            if miner:
                last_hp=miner['hp']
                reached=t if reached is None else reached
                if u:
                    best=min(best,dist(miner['at'],u['at']))
                    if dist(center,u['at'])<3.3:inside+=1
            elif reached is not None and crushed is None:crushed=t
            # Public ids are seat-local. There is exactly one of either type.
            if observed is None and any(v['kind']==role for v in d['enemy']):observed=t
            if debug and (t%5==0 or last_hp!=last):
                rows.append([t,d['economy']['earned'],[round(x,1)for x in u['at']] if u else None,
                             [round(x,1)for x in miner['at']] if miner else None,last_hp,len(walls)])
            last=last_hp
            walls|={v['id'] for v in d['own'] if v['kind']=='Wall'}
            if d['terminated'] or d['truncated']:break
            a=[];b=[]
            if not t:
                # Put all other field units away from the mine; no tower, no
                # infantry or heavy armour can save the worker in this check.
                ids=[v['id']for v in d['own'] if v['kind']!='MCV']
                a=[dict(cmd='use',actor=find(d,'MCV')['id']),dict(cmd='move',units=ids,
                   at=[home[0]*.40,home[1]+(1-2*seat)*(58 if m=='strait'else 20)])]
            if base and base['ready']:
                bid=base['id']
                tasks=base.get('queue',[])
                jobs=[q['kind']for q in tasks]
                if not refinery and 'Refinery'not in jobs and d['economy']['cash']>=2500:
                    a.append(dict(cmd='train',kind='Refinery',actor=bid))
                elif refinery and refinery['ready'] and not find(d,'Plant') and 'Plant' not in jobs:
                    a.append(dict(cmd='train',kind='Plant',actor=bid))
                if refinery and index<len(lines) and 'Wall'not in jobs:
                    a.append(dict(cmd='train',kind='Wall',actor=bid))
                for q in tasks:
                    if q['progress']<1:continue
                    k=q['kind']
                    if k=='Wall':
                        if index>=len(lines):
                            a.append(dict(cmd='cancel',actor=bid,index=tasks.index(q)))
                            continue
                        line=trim(lines[index],lambda p:env.sites(kind='Wall',near=p,radius=1,limit=1,side=seat))
                        if debug:print(t,line,flush=True)
                        if not line:
                            index+=1
                            a.append(dict(cmd='cancel',actor=bid,index=tasks.index(q)))
                            continue
                        a.append(dict(cmd='wall',actor=bid,at=line[0],end=line[-1]))
                        if start_wall is None:start_wall=t
                        index+=1
                    else:
                        at=pad if k=='Refinery' else env.sites(kind='Plant',near=[home[0],home[1]+(1-2*seat)*9],radius=15,limit=1,side=seat)[0]
                        a.append(dict(cmd='place',actor=bid,kind=k,at=at))
            if u and t>=start:
                if not initial:
                    b.append(dict(cmd='move',units=[raid],at=route[0]))
                    initial=True
                elif not entered and (dist(route[0],u['at'])<3 or (not u.get('moving') and t>start+4)):
                    entered=True
                    b.append(dict(cmd='move',units=[raid],at=center))
                elif entered:
                    h=next((v for v in r['enemy']if v['kind']=='Hauler'),None)
                    if h and (not u.get('sea') or role=='Scout'):
                        action='crush' if role=='MCV' else 'attack'
                        if u.get('order')!=action or u.get('target')!=h['id'] or t%4==0:
                            if attack is None:attack=t
                            b.append(dict(cmd=action,units=[raid],target=h['id']))
                    elif not u.get('moving') and t%2==0:
                        b.append(dict(cmd='move',units=[raid],at=center))
            cmds=(b,a) if seat else (a,b)
            step,_,_,_,info=env.step(cmds[0],ticks=10,enemy_actions=cmds[1])
            obs=[step,info['other']]
            for i,c in enumerate(cmds):
                for op,result in zip(c,obs[i]['results']):
                    if not result['ok']:
                        bad.append([t,op['cmd'],str(result)[:140]])
        outcome=dict(map=m,seat=seat,role=role,width=width,length=length,way=way,at=start_wall,
          placed=len(walls),cost=50*len(walls),first_seen=observed,attack=attack,worker_loss=crushed,
          ram=r['economy']['crushed'],hp=last_hp if miner else 0,earned=d['economy']['earned'],
          best=round(best,2),entered=inside,errors=bad[:5],checksum=d['checksum'],
          replay=env.replay.name if env.replay else None,seconds=t,
          result=d['result'],job=dict(side=seat,map=m,cash=4000,ticks=10,other='Drill'+role),
          strategy=([[start_wall,'seal-start',mine['mine'],len(walls),len(walls)*50]] if walls else []))
        if debug:outcome['trace']=rows
        return outcome

def display(q):
    print(q['map'],q['seat'],q['role'],q['way'],q['width'],q['length'],q['placed'],q['first_seen'],
          q['attack'],q['worker_loss'],q['ram'],q['earned'],q['best'],q['errors'][:2],flush=True)
    if 'trace' in q:print(q['trace'],flush=True)
def suite(name):
    import confirm8
    from elites import dump
    root=lab.HERE/'runs'/name
    folder=root/'films'
    folder.mkdir(exist_ok=True,parents=True)
    engine=hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest()
    checked={}
    results={}
    for m in ('strait','bay'):
        for seat in (0,1):
            for role,angles in [('MCV',(1,-1,0,2)),('Scout',(1,-1))]:
                for way in angles:
                    pair=[]
                    block=f'{m}_{seat}_{role}_{way}'
                    for width in (0,3):
                        tag=f'{block}_{width}'
                        file=folder/(tag+'.json')
                        if file.is_file():q=json.loads(file.read_bytes())
                        else:
                            q=case(m,seat,role,width,3,way,save=folder)
                            dump(folder,file.name,q)
                        display(q)
                        checked[tag]=confirm8.check(file,engine,None)
                        pair.append(q)
                    assert pair[0]['cost']==0 and pair[1]['cost'] in (200,300)
                    results[block]=dict(map=m,side=seat,unit=role,way=way,
                          earned=[x['earned'] for x in pair],net=pair[1]['earned']-pair[0]['earned']-pair[1]['cost'],
                          losses=[x['worker_loss'] for x in pair],cost=pair[1]['cost'],
                          issued=[x['attack']for x in pair],errors=[len(x['errors']) for x in pair])
    dump(root,'verified.json',checked)
    dump(root,'results.json',results)
    print('verified',len(checked),'ticks',sum(x['ticks'] for x in checked.values()),flush=True)

if __name__=='__main__':
    if sys.argv[1]=='--suite':
        suite(sys.argv[2])
        sys.exit()
    for arg in sys.argv[1:]:
        m,s,k,w,n,way,debug=arg.split('/')
        display(case(m,int(s),k,int(w),int(n),int(way),bool(int(debug))))
