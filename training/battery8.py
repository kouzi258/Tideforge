"""Equal-setup artillery experiments, using only public orders and the shipping engine.
One gun fires at predeclared ground, both sides inherit the existing blitz armies.
The defender can only read its own full observation. Data from the other seat
is used exclusively to audit firing and damage after actions have been chosen.
"""
from pathlib import Path
import sys,json
from math import dist
import lab
from operations import Operations
from evasion import FireControl,dangers
from elites import dump

PREFIX=32
SPOT=(-6,39)
def position(p,side):
    return [(-x if side else x)for x in p]

def case(gun='Mortar',side=0,variant=1,body='foot',aim='fixed',save=None,debug=False,ticks=2):
    fc=FireControl(evasion=variant)
    ops=Operations()
    time=46
    base=position(SPOT,side)
    front=position([30 if gun!='Bombard' else 47,39],side)
    firing=position([{'Gun':8,'Barrage':11,'Mortar':7,'Bombard':37}[gun],39],side)
    ids=[];faults=[];seen=[];events=[];shots=[];motions=[];waves=[]
    first_dmg=None;prior={};initial=None;triggered=False;retargets=[]
    with lab.tf.Env(exe=lab.EXE,replay_dir=save) as e:
        a=e.reset(map='strait',blitz=True,opponent='external',faction='seawall',enemy_faction='gale',
                  limit_seconds=time,labels=['Range A','Range B'],record=bool(save))
        states=[a,e.observe(1)]
        d=states[side];r=states[1-side]
        ops.prepare(d)
        units=('Rocket','Warden') if body=='foot' else ('Tank','Scout')
        ids=[u['id']for u in d['own'] if u['kind'] in units]
        guns=[u['id'] for u in r['own'] if u['kind']==gun][:1]
        assert len(ids)==(6 if body=='foot'else 4) and len(guns)==1
        while True:
            d=states[side];r=states[1-side]
            t=d['seconds']
            group=[u for u in d['own']if u['id'] in ids]
            g=next((v for v in r['own']if v['id']==guns[0]),None)
            count=len(group);hp=round(sum(u['hp']for u in group),2)
            if t>=PREFIX:
                if initial is None:
                    initial=dict(hp=hp,units=count,formation=[[v['id'],v['at']]for v in group],gun=g['at'])
                if g and 'fired_ago'in g and g['fired_ago']<ticks/20:
                    shots.append([t,g['at']])
                if d.get('trails') and not seen:seen.append(t)
                if any(v['kind']==gun for v in d['enemy']) and 'sight' not in prior:prior['sight']=t
                if (hp<initial['hp'] or count<len(ids))and first_dmg is None:first_dmg=t
                if not waves or hp!=waves[-1][2] or count!=waves[-1][1]:
                    waves.append([t,count,hp])
                if debug and d['trails'] and len(motions)<9:
                    motions.append([t,d['trails'][0],dangers(d)[:1]])
            if d['terminated'] or d['truncated']:break
            left=[];right=[]
            if not t:
                left=[dict(cmd='move',units=ids,at=base)]
                right=[dict(cmd='move',units=guns,at=front)]
                if aim=='scouted':
                    eyes=[u['id']for u in d['own']if u['kind']=='Sentinel']
                    left.append(dict(cmd='move',units=eyes,at=position([19,40],side)))
                if aim=='track':
                    eyes=[u['id']for u in r['own']if u['kind']=='Sentinel']
                    right.append(dict(cmd='move',units=eyes,at=position([-10,40],side)))
            if t==PREFIX:
                left=[dict(cmd='hold',units=ids)]
                right=[dict(cmd='move',units=guns,at=firing),
                       dict(cmd='ground',units=guns,at=base,queue=True)]
                triggered=True
            elif t>PREFIX and aim=='track' and g and shots and (not retargets or t-retargets[-1][0]>.7):
                observed=[v for v in r['enemy'] if v['kind'] in units and v.get('in_vision',True)]
                if observed:
                    target=min(observed,key=lambda u:(u['hp'],u['id']))
                    if g.get('order')!='attack' or g.get('target')!=target['id']:
                        right=[dict(cmd='attack',units=guns,target=target['id'])]
                        retargets.append([t,target['id']])
            if t>=PREFIX:
                left=fc.evade_fire(d,left,ops)
                if len(left)>64:raise ValueError('command limit')
                if left and t>PREFIX:
                    events.append([t,len(left)])
            cmds=(right,left) if side else (left,right)
            n=min(200,int((PREFIX-t)*20)) if t<PREFIX else ticks
            a,_,term,end,info=e.step(cmds[0],ticks=n,enemy_actions=cmds[1])
            states=[a,info['other']]
            for i,actions in enumerate(cmds):
                for cmd,status in zip(actions,states[i]['results']):
                    if not status['ok']:faults.append([t,i,cmd,status])
        assert triggered and initial['units']==len(ids)
        q=dict(job=dict(side=side,map='strait',ticks=ticks,other='Battery'+gun,mode=variant,arm=body,aim=aim),
               result=d['result'],seconds=t,gun=gun,shots=shots,retargets=retargets,
               initial=initial,first_gun=prior.get('sight'),first_trail=seen[0]if seen else None,
               survived=count,hp=hp,died=len(ids)-count,lost=round(initial['hp']-hp,2),
               first_damage=first_dmg,impacts=waves,responses=events,fire_steps=fc.avoided_log,
               evasions=fc.evaded,spacing=fc.spread_count,errors=faults,checksum=d['checksum'],
               replay=e.replay.name if e.replay else None)
        if debug:q['samples']=motions
        return q

def show(q):
    print(q['gun'],q['job']['side'],q['job']['arm'],q['job']['mode'],q['job']['aim'],
          len(q['shots']),q['first_gun'],q['first_trail'],q['lost'],q['died'],q['evasions'],q['spacing'],
          len(q['errors']),flush=True)

def suite(name):
    import confirm8,hashlib
    root=lab.HERE/'runs'/name
    folder=root/'films'
    folder.mkdir(parents=True,exist_ok=True)
    engine=hashlib.sha256(Path(lab.EXE).read_bytes()).hexdigest()
    manifest=root/'build.json'
    cfg=dict(engine=engine,algorithm=hashlib.sha256((lab.ARENA/'bots/evasion.py').read_bytes()).hexdigest())
    if manifest.exists():assert json.loads(manifest.read_bytes())==cfg, 'Use a new directory after changes'
    else:dump(root,'build.json',cfg)
    verified={};pairs={}
    if (root/'verified.json').exists():verified=json.loads((root/'verified.json').read_bytes())
    for seat in (0,1):
        for arm in ('foot','armor'):
            for gun in ('Mortar','Gun','Bombard','Barrage'):
                for aim in (('fixed','track') if gun in ('Mortar','Gun') else ('fixed','scouted')):
                    key=f'{gun}_{arm}_{seat}_{aim}'
                    rows=[]
                    for mode in (0,1,2,3):
                        tag=f'{key}_{mode}'
                        file=folder/(tag+'.json')
                        if file.exists():q=json.loads(file.read_bytes())
                        else:
                            q=case(gun,seat,mode,arm,aim,folder)
                            if not q["errors"] and q["shots"]:dump(folder,file.name,q)
                        show(q)
                        assert not q['errors'] and q['shots'],(q['errors'][:3],tag)
                        if aim=='track':assert q['retargets'],tag
                        verified[tag]=confirm8.check(file,engine,verified.get(tag))
                        rows.append(q)
                    assert all(q['initial']==rows[0]['initial'] for q in rows)
                    pairs[key]={k:[v[k] for v in rows]for k in ('lost','died','evasions','spacing','survived')}
                    pairs[key]['rounds']=[len(v['shots'])for v in rows]
                    dump(root,'results.json',pairs)
                    dump(root,'verified.json',verified)
    verdict={}
    for part,selected in [('all',list(pairs)),('foot',[k for k in pairs if '_foot_' in k]),('armor',[k for k in pairs if '_armor_' in k]),
                          ('track',[k for k in pairs if k.endswith('_track')]),('observed',[k for k in pairs if k.endswith('_scouted')])]:
        v=verdict[part]=dict(groups=len(selected))
        for item in ('lost','died','rounds','evasions','spacing'):
            v[item]=[round(sum(pairs[k][item][a] for k in selected),1)for a in range(4)]
        v['clean']=[sum(not pairs[k]['lost'][a] for k in selected) for a in range(4)]
        print(part,v,flush=True)
    assert len(pairs)==32 and len(verified)==128
    dump(root,'score.json',verdict)
    print(len(verified),'checked',sum(q['ticks'] for q in verified.values()),'ticks',flush=True)
if __name__=='__main__':suite(sys.argv[1])
