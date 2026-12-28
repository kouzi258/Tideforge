"""Continue the shipping policy under the real controller frequency.
Before invocation run pool10.py. GPTs, humans and reserved evaluation logs never
supply actions or training targets. Recompute gradients with 'verify'.
"""
import os,json,argparse,random,math,sys,time
from pathlib import Path
from collections import Counter
import lab,helm_net as net,helm_profile,ppo8 as rl,fronts8,league8,traceppo8,proof10
import recheck10 as rep,pool10 as league,warm10,confirm8,turning
from chronotest10 import ROOT,inventory,read,digest,lock
P=ROOT/'cadence10'
ORIGINAL=ROOT/'approved8/best.json'
SETTINGS=dict(name=P.name,seed=51293829,lr=.0012,entropy=.017,decay=24,prior=1.65,batch=64,ticks=2,limit=900)
COUNT=24
FILES=('train10','fast10','route10','pool10','warm10','rollout','ppo8','lab','traceppo8','league8','fronts8','recheck10',
       'turning','holdout8','turn10','chronicle10','chronotest10','gambit','citadel8','citadel9',
       'foe10','soundings8','turncoat8','raider8','lineup','challenger','brigade','maneuver','harriers8','proof10')
def inputs():
    return dict(args=SETTINGS,count=COUNT,patrol=league.fast10.runtime(),mcp=digest(Path(lab.EXE)),modules={k:digest(lab.HERE/(k+'.py')) for k in FILES},
         legacy={k:inventory(rep.chrono.STORE/k)for k in ('preview','rc')},
         bots=inventory(lab.ARENA/'bots'),data=inventory(lab.ARENA/'data','*.json'),sdk=inventory(lab.ARENA/'sdk'),
         archives={k:digest(ROOT/k)for k in ['approved8/best.json','crossing/archive.json','skippers/archive.json',
                     'pool10/archive.json','pool10/prefixes.json','recheck10/panel.json','chronicle10/panel.json']})
def prepare():
    assert os.getenv('TF_QUIET')=='1' and not os.getenv('TF_TRAIN_FREEZE')and __debug__
    rep.chrono.verify()
    s=read(ORIGINAL)
    assert net.read_model('shipped')==s and s['prior']==SETTINGS['prior']
    assert all(k in s for k in ('industry','expedition','navigation','outlook'))
    for m in ('shipped',str(ORIGINAL)):
        b=lab.load_bot(dict(module='Helm',params=dict(model=m)))
        assert b.model==m and b.tactics and b.fixed==-1 and b.guide is None and b.focus==-1
        for k,v in helm_profile.STANDARD.items():
            assert getattr(b,k)==v,(k,getattr(b,k),v)
    lab.game=warm10.game
    return s
def groups():
    old=read(ROOT/'crossing/archive.json')
    caps=read(ROOT/'skippers/archive.json')
    elite=read(league.TRIAL/'archive.json')
    archive=read(league.TRIAL/'prefixes.json')
    seed=SETTINGS['seed']
    def shuffle(items,offset):
        out=list(items)
        random.Random(seed+offset).shuffle(out)
        return out
    # Different opponents can follow the exact same trajectory before their
    # first switch. Expose distinct states first, keeping alternate future
    # replies available if a curriculum ever grows beyond that set.
    data={}
    counts={}
    cache={}
    for i,mode in enumerate(('ahead','deficit')):
        seen=set()
        distinct=[]
        revisit=[]
        for q in shuffle((q for q in archive if q['severity']==mode),11+i):
            key=q['movie'],round(q['turnover']*20)
            if key not in cache:
                cache[key]=turning.prefix_hash(league.TRIAL/'films'/key[0],key[1])
            identity=q['map'],q['side'],q['f'],q['ef'],q['cash'],key[1],cache[key]
            (revisit if identity in seen else distinct).append(q)
            seen.add(identity)
        data[mode]=distinct+revisit
        need=COUNT*(4 if mode=='ahead' else 6)
        counts[mode]=dict(available=len(data[mode]),distinct=len(distinct),used=need,
                         reused=max(0,need-len(distinct)))
    print('Training positions',counts,flush=True)
    lock(P/'positions.json',counts)
    data.update(raids=shuffle(old.values(),17),caps=shuffle(caps.values(),23),elites=shuffle(elite.values(),29))
    return data
def actor(i):return P/f'actor{i:03}.json'
def helm(index,**opts):return dict(module='Helm',params=dict(model=str(actor(index)),**opts))
def schedule(i,data,exclude):
    rng=random.Random(SETTINGS['seed']+i*482011)
    jobs=[]
    def add(r,kind):
        jobs.append(dict(**r,family=kind))
    for mode,width in (('deficit',6),('ahead',4)):
        items=data[mode]
        for j in range(width):add(items[(i*width+j)%len(items)],mode)
    def sample(group,count,j):
        items=data[group]
        return items[(i*count+j)%len(items)]['gene']
    def opponent(k,j):
        ri=rng.randint
        if k=='elite':
            base=sample('elites',8,j)
            return dict(module='turncoat8',params=base)
        if k=='mutation':
            return dict(module='turncoat8',params=league8.mutate(rng.choice(data['elites'])['gene'],rng))
        if k=='miner':return dict(module='raider8',params=sample('raids',5,j))
        if k=='captain':return dict(module='lineup',params=sample('caps',4,j))
        if k=='guard':
            return rep.deck(rng,['town','ambush','rotate','battery','blackout','town','raider'][j])
        if k=='coast':return rep.deck(rng,'coast')
        if k=='early':return rep.deck(rng,'opening')
        if k=='classic':
            return ('Phoenix','Breaker','impossible_full','impossible_attack')[j]
        if k=='legacy':
            return rep.chrono.controller(rng.choice(['preview','rc']))
        if k=='rival':
            return dict(module='Helm',params=dict(model='off',fixed=rng.randrange(-1,6),opening_plan=rng.choice(['free','air','picket','workshop','auto']),
                   roaming=rng.choice(['auto','stay','gate','coast','extend']),evasion=rng.choice([3,7,27])))
        assert k=='mirror'
        return helm(rng.choice((i,i,0,max(0,i-4),rng.randint(0,i))))
    roles=[('elite',8),('mutation',7),('miner',5),('captain',4),('guard',7),
           ('coast',4),('early',3),('classic',4),('legacy',2),('rival',4),('mirror',6)]
    funds=fronts8.bands(rng)
    clear=[(f,m) for f in ('seawall','gale')for m in ('bay','strait')]*13+[('seawall','strait'),('gale','bay')]
    rng.shuffle(clear)
    for k,n in roles:
        for j in range(n):
            op=opponent(k,j)
            native=isinstance(op,str) and op in lab.TIERS
            cash=funds.pop()
            f,m=clear.pop()
            ef=lab.opposite(f) if rng.random()<.68 else f
            seat=0 if native else rng.randrange(2)
            row=dict(map=m,f=f,ef=ef,cash=cash,rival=op,side=seat,other=op if isinstance(op,str)else k)
            while rep.key(row)in exclude:row['cash']=rng.randint(4001,49999)
            exclude.add(rep.key(row))
            add(row,k)
    assert len(jobs)==64 and not clear
    rng.shuffle(jobs)
    for j,q in enumerate(jobs):
        if q['other']=='shipped:no-ppo':q['other']='shipped-no-ppo'
        assert all(c not in q['other']for c in ('/',':',chr(92)))
        q.update(bot=helm(i),root=str(P/'episodes'/f'{i:03}'),tag=f'e{j:03}',rollout=rng.randrange(2**31),
                 label='Learner',limit=900,ticks=2,record='overture'in q or j<2)
    return jobs
def draw():
    data=groups()
    exclude={rep.key(q)for name in ('recheck10','chronicle10') for q in read(ROOT/name/'panel.json')['panel']}
    tables=[schedule(i,data,exclude)for i in range(COUNT)]
    for table in tables:
        for q in table:
            if 'overture'in q:continue
            if isinstance(q['rival'],dict)and q['rival']['module']!='Helm':lab.load_bot(q['rival'])
    lock(P/'config.json',inputs())
    lock(P/'schedule.json',tables)
    return tables
def result_batch(i,rows,meter,from_hash,to_hash,wall):
    macro=Counter()
    heads=[Counter() for j in range(3)]
    n=0
    for game in rows:
        job=game['job']
        if 'overture' in job:
            assert game['handoff']==job['position']
            tick=job['turnover']*20
            assert turning.prefix_hash(Path(job['root'])/game['replay'],tick)==turning.prefix_hash(league.TRIAL/'films'/job['movie'],tick)
            n+=1
        for j,r in enumerate(game['trajectory']):
            actions=net.ACTIONS[r['a']].split('+')
            if j==0:macro[actions[0]]+=1
            for c,k in zip(heads,actions):c[k]+=1
    assert n==10
    return dict(iteration=i,matches=len(rows),zero_action=sum(not r['trajectory']for r in rows),prefix_checks=n,
                stats=meter,outcome=Counter(r['result']for r in rows),first=macro,all_heads=heads,
                prefixes={k:Counter(r['result']for r in rows if r['job']['family']==k)for k in ('deficit','ahead')},
                refused=sum(sum(q['bad'].values())for q in rows),before=from_hash,after=to_hash,duration=round(wall,1))
def run(target):
    source=prepare()
    draws=draw()
    assert 0<=target<=COUNT
    n=int(os.environ.get('TF_WORKERS',2))
    learner=rl.PPO(SETTINGS['seed'])
    learner.actor=rl.load_actor(ORIGINAL)
    def export(it):return rl.dump_actor(learner.actor,actor(it),SETTINGS['prior'],source)
    export(0)
    assert read(actor(0))==source
    print('Identical network values',digest(ORIGINAL),digest(actor(0)),'iterations',target,flush=True)
    history=[]
    while (P/f'stats{len(history):03}.json').is_file():
        history.append(read(P/f'stats{len(history):03}.json'))
    if history:learner.load(P/f'state{len(history):03}.npz')
    for i in range(len(history),target):
        start=time.monotonic()
        before=export(i)
        if history:assert before==history[-1]['after']
        rows=lab.series(sorted(draws[i],key=lambda q:(q['family']in('ahead','deficit','mirror','elite','mutation'),q['cash'],q['map']),reverse=True),n,False)
        assert [r['job']for r in rows]==draws[i] and len(rows)==SETTINGS['batch']
        paths=[r['trajectory']for r in rows if r['trajectory']]
        k=min(1,i/max(SETTINGS['decay'],1))
        stats=learner.update(paths,lr=SETTINGS['lr']*(1-.57*k),entropy=SETTINGS['entropy']*(1-.55*k))
        learner.save(P/f'state{i+1:03}.npz')
        after=export(i+1)
        assert before!=after
        report=result_batch(i,rows,stats,before,after,time.monotonic()-start)
        lock(P/f'stats{i:03}.json',report)
        history.append(report)
        confirm8.write(P/'history.json',history)
        print('iteration',i+1,dict(report['outcome']),'decisions',stats['steps'],'KL',round(stats['kl'],5),
              'movement',round(stats['movement'],5),'first',dict(report['first']),'seconds',report['duration'],flush=True)
    if history:confirm8.write(P/'history.json',history)
    lock(P/'config.json',inputs())
def verify():
    assert os.getenv('TF_QUIET')=='1' and __debug__
    history=read(P/'history.json')
    assert len(history)==COUNT
    traceppo8.STAGES[P.name]=COUNT
    path=P/'trace.jsonl.gz'
    traceppo8.export(P,path)
    evidence=traceppo8.recompute(path,history)
    assert evidence['after']==digest(actor(COUNT))
    assert evidence['before']==digest(actor(0))
    assert len(set(evidence['matrices']))==COUNT+1
    assert evidence['games']==COUNT*SETTINGS['batch']
    init=read(actor(0))
    for i in range(1,COUNT+1):
        assert digest(actor(i))==history[i-1]['after']
        q=read(actor(i))
        assert traceppo8.actor_hash(q)==evidence['matrices'][i]
        assert all(q[k]==init[k] for k in ['prior','industry','navigation','outlook','expedition'])
    print('Recomputed',evidence['games'],evidence['steps'],evidence['after'],flush=True)
    confirm8.write(P/'proof.json',evidence)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=['learn','verify','both'])
    p.add_argument('--target',type=int,default=COUNT)
    opts=p.parse_args()
    if opts.mode=='both' and opts.target!=COUNT:p.error('Use learn with a partial target')
    if opts.mode in ('learn','both'):run(opts.target)
    if opts.mode in ('verify','both'):verify()
