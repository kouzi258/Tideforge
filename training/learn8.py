"""Reproducible offline curriculum. Each batch is sealed before any PPO updates."""
import os,sys
os.environ["OPENBLAS_NUM_THREADS"]="1"
os.environ["OMP_NUM_THREADS"]="1"
from pathlib import Path
import math, json, hashlib, shutil, argparse, random, time
from collections import Counter
import lab
if os.environ.get("HELM_SNAPSHOT"):sys.path.insert(0,os.environ["HELM_SNAPSHOT"])
import ppo8 as rl
from helm_net import ACTIONS
from elites import dump

def hashfile(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def snapshot(folder,fronts=False):
    d=folder/'code'
    d.mkdir(exist_ok=True)
    if (folder/'config.json').exists():
        os.environ['HELM_SNAPSHOT']=str(d)
        return {p.name:hashfile(p) for p in sorted(d.glob('*.py'))}
    for parent,names in [(lab.ARENA/'bots',['Helm','helm_profile','helm_net','strongpoint','consolidation','continuity8','recon','littoral','sea_value','spearhead','survival','options8','campaign','development','navigation','offensive','riposte','procurement','outlook','minescreen','evasion','conversion','oreguard','gridstrike','investment','Phoenix','Breaker','operations','blitz']),
                         (lab.HERE,['lab','learn8','ppo8','rollout','elites','brigade','march8','challenger','maneuver','lineup'])]:
        for name in names:
            x=parent/(name+'.py')
            if not (d/x.name).exists():shutil.copyfile(x,d/x.name)
    if fronts:
        for name in ['raider8','soundings8','fronts8','panel8','turning','league8','turncoat8','prefixes8']:
            f=lab.HERE/(name+'.py')
            if not (d/f.name).exists():shutil.copyfile(f,d/f.name)
    os.environ['HELM_SNAPSHOT']=str(d)
    return {p.name:hashfile(p) for p in sorted(d.glob('*.py'))}

def funding(r,i):
    # Deliberately sample scarce and awkward values more heavily than the easy middle.
    band=i%10
    if band in (0,1):return 4000
    if band==2:return 50000
    if band in (3,4):return r.randrange(4001,6900)
    if band in (5,6):return r.randrange(6900,16000)
    return round(4000*math.exp(r.random()*math.log(12.5)))

def doctrine(path,**extra):
    return dict(module='Helm',params=dict(model=str(path),**extra))

def competitor(r,i,it,root,opponents,probes):
    slot=i%20
    if slot in (0,1,2):return 'Phoenix','Phoenix'
    if slot in (3,4):return 'Breaker','Breaker'
    if slot in (5,6,7):return r.choice(['impossible_full','impossible_attack']),'Native'
    if slot in (8,9,10,11) and opponents:
        pool=opponents if slot in (8,10) else sorted(opponents,key=lambda q:-q['quality'])[:10]
        foe=r.choice(pool)
        return dict(module=probes,params=foe['gene']),'Grid%03d'%foe['id']
    if slot in (12,13):
        return r.choice(['Nomad','Roller','rush','harbor','guard114']),'Legacy'
    if slot in (14,15):
        return doctrine('off',fixed=r.choice([-1,0,1,2,3,4,5])),'Fixed'
    if slot==16:
        return dict(module='challenger',params=dict(route=r.choice([1,2,2,5,3,4]),aim=r.randrange(2),
                 fleet=r.choice([0,1,1,2,3]),wing=r.randrange(3),delay=r.choice([0,0,0,24,50]),
                 stance=r.randrange(4),flank=r.choice([-1,1]),lure=r.randrange(2),
                 switch=r.randrange(65,197),push=r.randrange(3),escort=r.randrange(2),sell=1)),'Novel'
    if not it or slot==17:return doctrine('off'),'Rules'
    past=r.choice([it,it,max(1,it-2),r.randint(1,it)])
    return doctrine(root/f'actor{past:03}.json'),'Mirror%02d'%past

def schedule(root,params,i,archive):
    if getattr(params,'fronts',False):
        import fronts8
        return fronts8.schedule(root,params,i,archive)
    r=random.Random(params.seed+396719*i)
    jobs=[]
    if params.hard:
        failures=json.loads((root/'branches.json').read_text('utf8'))
        captains=list(json.loads((root/'captains.json').read_text('utf8')).values())
        # Balanced random ordering within each pass. Reserve rival clones for later tests.
        route=random.Random(params.seed+47553)
        route.shuffle(failures)
        offset=i*(params.batch//5)
    perm=list(range(params.batch))
    r.shuffle(perm)
    for j,e in enumerate(perm):
        op,label=competitor(r,e,i,root,archive,params.probe)
        native=isinstance(op,str) and op in lab.TIERS
        side=0 if native else r.randrange(2)
        m=r.choice(['bay','strait'])
        faction=r.choice(['seawall','gale'])
        foe=lab.opposite(faction) if r.random()<.74 else faction
        delay=0 if r.random()>.19 else r.choice([6,10,15,20,25,32])
        cash=funding(r,j)
        ticks=params.ticks
        if params.mixed:ticks=r.choice([ticks,ticks,ticks,10,10])
        if params.rapid and (i+e)%14==0:ticks=2
        if params.hard and e%10 in (3,):
            cap=r.choice(captains)
            op=dict(module='lineup',params=cap['gene'])
            label='Captain%03d'%cap['id']
            side=r.randrange(2)
        if params.hard and e%20 in (9,10):
            mode=r.choice(['land','island','feint','survey'])
            op=doctrine('off',fixed=r.choice([1,2,3,4]),transport=mode,embark_at=r.choice([18,34,52]))
            label='Coast-'+mode
            cash=r.randrange(7600,38750)
            side=r.randrange(2)
        if params.hard and e%10 in (4,7):
            branch=failures[(offset+e//10*2+int(e%10==7))%len(failures)]
            jobs.append(dict(tag='e%03d'%j,root=str(root/'episodes'/f'{i:03}'),**branch,
                     bot=doctrine(root/f'actor{i:03}.json'),label='Helm',ticks=20,
                     limit=max(700,params.limit,int(branch['turnover'])+330),
                     rollout=r.randrange(2**31),record=(e==4)))
            continue
        jobs.append(dict(tag='e%03d'%j,root=str(root/'episodes'/f'{i:03}'),map=m,f=faction,ef=foe,cash=cash,
                         bot=doctrine(root/f'actor{i:03}.json'),side=side,rival=op,
                         other=label,label='Helm',ticks=ticks,limit=params.limit,delay=delay,
                         rollout=r.randrange(2**31),record=j in (0,1,2)))
    if params.deployment:
        # Same controller as the deployed player opponent. The policy still
        # learns only from what the acting seat can observe in that match.
        for j,job in enumerate(jobs):
            opts=job['bot']['params']
            opts.update(opening_plan='auto',watchpost=2,frontier=2,
                        steering=params.steering,sweep_method=params.endgame,escort_yard=params.escort)
            if 'overture'in job:continue
            if j%10 in (1,2) and job['other'] in ('Native','Phoenix','Breaker'):
                job.update(map='strait',f='seawall')
            if job['other'].startswith('Mirror'):
                job['rival']['params'].update(opening_plan='auto',watchpost=2,frontier=2,
                    steering=r.choice([0,2,5,6]),escort_yard=r.choice([0,2]))
    return jobs

def main():
    p=argparse.ArgumentParser()
    p.add_argument('name')
    p.add_argument('--archive',default='islands/archive.json')
    p.add_argument('--probe',default='brigade')
    p.add_argument('--seed',type=int,default=688418)
    p.add_argument('--batch',type=int,default=64)
    p.add_argument('--iterations',type=int,default=32)
    p.add_argument('--limit',type=int,default=470)
    p.add_argument('--ticks',type=int,default=20)
    p.add_argument('--workers',type=int,default=6)
    p.add_argument('--lr',type=float,default=.0027)
    p.add_argument('--entropy',type=float,default=.034)
    p.add_argument('--mixed',action='store_true')
    p.add_argument('--rapid',action='store_true')
    p.add_argument('--prior',type=float,default=0.)
    p.add_argument('--initial-scale',type=float,default=1.)
    p.add_argument('--init',default='')
    p.add_argument('--hard',action='store_true')
    p.add_argument('--deployment',default='',help='relative candidate JSON in runs/ with the other pretrained decision heads')
    p.add_argument('--steering',default=0,type=int)
    p.add_argument('--escort',default=0,type=int)
    p.add_argument('--endgame',default=0,type=int)
    p.add_argument('--captains',default='skippers/wave02.json')
    p.add_argument('--decay',type=int,default=32)
    p.add_argument('--fronts',action='store_true')
    p.add_argument('--evasion',type=int,default=3)
    p.add_argument('--transition',default='off')
    p.add_argument('--options',default='',help='Controlled non-policy settings for the training seat')
    p.add_argument('--league',default='',help='Additional training archive inside runs/')
    params=p.parse_args()
    root=lab.HERE/'runs'/params.name
    root.mkdir(exist_ok=True,parents=True)
    hashes=snapshot(root,params.fronts)
    if not (root/'pool.json').exists():
        shutil.copyfile(lab.HERE/'runs'/params.archive,root/'pool.json')
    pool=list(json.loads((root/'pool.json').read_text('utf8')).values())
    metadata=dict(args={k:v for k,v in vars(params).items() if k not in ('workers','iterations')},
                  mcp=hashfile(Path(lab.EXE)),modules=hashes,pool=hashfile(root/'pool.json'))
    if params.hard:
        for file,subpath in [('captains',params.captains),('branches','turning/train.json')]:
            target=root/(file+'.json')
            if params.fronts and file=='branches':
                import prefixes8
                if not target.exists():prefixes8.write(lab.HERE/'runs'/subpath,target,bool(params.league))
                metadata['prefixes']=hashfile(root/'prefixes.json')
            elif not target.exists():shutil.copyfile(lab.HERE/'runs'/subpath,target)
            metadata[file]=hashfile(target)
    if params.league:
        if not params.fronts or not params.hard:raise ValueError('Use the mixed curriculum for league training')
        aliases=root/'adversaries.json'
        if not aliases.is_file():shutil.copyfile(lab.HERE/'runs'/params.league,aliases)
        metadata['adversaries']=hashfile(aliases)
        starts=root/'fields.json'
        if not starts.is_file():
            setup=lab.HERE/'runs'/Path(params.league).parent/'search.json'
            dump(root,starts.name,json.loads(setup.read_bytes())['fields'])
        metadata['fields']=hashfile(starts)
    heads=None
    if params.deployment:
        src=root/'deployment.json'
        if not src.exists():shutil.copyfile(lab.HERE/'runs'/params.deployment,src)
        heads=json.loads(src.read_text('utf8'))
        metadata['fixed_heads']=hashfile(src)
        if 'comeback' in heads:
            raise ValueError('Train recovery separately; a forced macro would invalidate the sampled log-probability')
    if params.init:metadata['initialized_from']=hashfile(Path(params.init))
    info=root/'config.json'
    if info.exists():assert json.loads(info.read_text('utf8'))==metadata
    else:dump(root,info.name,metadata)
    learner=rl.PPO(params.seed)
    if params.init:
        learner.actor=rl.load_actor(params.init)
        for key in ('v','c'):learner.actor[key]*=params.initial_scale
    start=0
    history=[]
    while (root/f'stats{start:03}.json').is_file():
        history.append(json.loads((root/f'stats{start:03}.json').read_text('utf8')))
        start+=1
    if start:learner.load(root/f'state{start:03}.npz')
    print('start',start,params.name,params.batch,params.iterations,len(pool),flush=True)
    for i in range(start,params.iterations):
        began=time.monotonic()
        sha=rl.dump_actor(learner.actor,root/f'actor{i:03}.json',params.prior,heads)
        jobs=schedule(root,params,i,pool)
        rs=lab.series(jobs,params.workers,False)
        # A delayed contestant can be eliminated before taking a single action.
        # Preserve that loss in outcomes, but it supplies no policy gradient.
        paths=[x['trajectory'] for x in rs if x['trajectory']]
        fraction=min(1,i/max(params.decay,1))
        stats=learner.update(paths,lr=params.lr*(1-.57*fraction),entropy=params.entropy*(1-.55*fraction))
        learner.save(root/f'state{i+1:03}.npz')
        dest=rl.dump_actor(learner.actor,root/f'actor{i+1:03}.json',params.prior,heads)
        summary=dict(iteration=i,matches=len(rs),zero_action=len(rs)-len(paths),stats=stats,outcome=Counter(x['result'] for x in rs),
                     choices=Counter(ACTIONS[v['a']].split('+')[0] for t in paths for v in t),
                     objectives=Counter(ACTIONS[v['a']].split('+')[1] for t in paths for v in t),
                     marine=Counter(ACTIONS[v['a']].split('+')[2] for t in paths for v in t),
                     sorties=Counter(v[1] for q in rs for v in q.get('transport',[])),
                     first=Counter(ACTIONS[x[0]['a']].split('+')[0] for x in paths),
                     recovery=Counter(x['result'] for x in rs if x['job'].get('delay')),
                     reversal=Counter(x['result'] for x in rs if x['job'].get('overture')),
                     refused=sum(sum(x['bad'].values()) for x in rs),before=sha,after=dest,
                     duration=round(time.monotonic()-began,1))
        if params.league:
            import league8
            summary['league']=league8.counts(rs)
        history.append(summary)
        dump(root,'history.json',history)
        dump(root,f'stats{i:03}.json',summary)
        print(i+1,summary['outcome'],stats['steps'],round(stats['entropy'],3),round(stats['kl'],4),
              round(stats['movement'],4),summary['first'],summary['refused'],summary['duration'],flush=True)
if __name__=='__main__':main()
