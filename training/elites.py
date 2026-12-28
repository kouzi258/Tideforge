"""MAP-Elites adversarial league. A single descriptor per candidate across a common panel.
The archive is updated only at the end of a batch to keep worker order irrelevant.
"""
from collections import Counter
import argparse, math, os, random, json, hashlib
from statistics import mean
import lab
from march8 import score
DOM = dict(route=range(6),fleet=range(4),wing=range(3),aim=range(3),flank=(-1,0,1),
           delay=(0,0,0,18,27,38,60),switch=(65,95,125,155,195,235),bold=(17,30,48,60,72),
           lure=(0,1),stance=(0,1,2,3),paint=(0,1),sell=(0,1),push=(0,1,2),escort=(0,1))
# All genomes have exactly the same opponents and economic opportunities.
PANEL=[
    ('bay','gale',4000,'Phoenix',1), ('strait','seawall',4400,'Phoenix',0),
    ('bay','seawall',8900,'Breaker',0),('strait','gale',12000,'Phoenix',1),
    ('strait','seawall',23750,'Breaker',1),('bay','gale',50000,'Phoenix',0)]
def descriptor(a):
    z=Counter()
    for r in a:z.update(r["descriptors"])
    total=sum(z[k] for k in ('ship','aircraft','vehicle','infantry'))
    share=lambda k:z[k]/max(total,1)
    force='fleet' if share('ship')>.19 else 'wing' if share('aircraft')>.31 else 'armor' if share('vehicle')>.24 else 'foot'
    d=max(r['descriptors'].get('max_migration',0) for r in a)
    travel='raid' if d>.74 else 'move' if d>.2 else 'home'
    garrison='fort' if z['garrison_seconds']>60 else 'free'
    early=mean(min(110,r["events"].get("enemy_loss",110)) for r in a)
    attack='fast' if early<32 else 'mid' if early<56 else 'wait'
    return '/'.join([force,travel,garrison,attack]),dict(share=[round(share(k),4) for k in ('ship','aircraft','vehicle','infantry')],first_kill=round(early,3),movement=d,garrison=z['garrison_seconds'])
def quality(rs):
    # A partial credit for disruption in otherwise lost games keeps counter-strategies alive.
    def result(r):
        a,b=r['kills']
        loss=math.tanh((a-b)/9)
        t=min(1,r['seconds']/140)
        return .86*score(r)+.09*loss+.035*t+.02*min(1,r['descriptors'].get("mines_checked",0)/4)
    return round(mean(map(result,rs)),6)

def random_genome(r):
    x={k:r.choice(v) for k,v in DOM.items()}
    if r.random()<.39:x['fleet']=0
    if r.random()<.45:x['wing']=0
    return x
def generate(r,i,archive):
    if not archive and i<12 and 'route' in DOM:
        a=random_genome(r)
        a.update(route=i//2,wing=0,fleet=0,delay=0,aim=i%2,sell=1,escort=i%2)
        if 6<=i<10:a.update(fleet=1+i%2,wing=i%2)
        return a,[]
    if not archive or r.random()<.17:return random_genome(r),[]
    parents=r.choices(list(archive.values()),k=2)
    a,b=[q['gene'] for q in parents]
    child={k:(a if r.random()<.73 else b)[k] for k in DOM}
    force=r.choice(tuple(DOM))
    for k,v in DOM.items():
        if k==force or r.random()<.16:child[k]=r.choice(v)
    return child,[q['id']for q in parents]
def dump(root,name,obj):
    p=root/name
    t=p.with_suffix('.tmp')
    t.write_text(json.dumps(obj,ensure_ascii=False,indent=1),encoding='utf8')
    t.replace(p)

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--name',default='map8')
    p.add_argument('--seed',type=int,default=815714)
    p.add_argument('--workers',type=int,default=6)
    p.add_argument('--waves',type=int,default=7)
    p.add_argument('--size',type=int,default=24)
    p.add_argument('--limit',type=int,default=380)
    p.add_argument('--probe',default='brigade')
    p.add_argument('--initial',default='')
    global DOM,PANEL,random_genome
    opts=p.parse_args()
    if opts.probe=='lineup':
        from lineup import DOM as parameters,PANEL as panel,random_genome as origin
        DOM,PANEL,random_genome=parameters,panel,origin
    base=lab.HERE/'runs'/opts.name
    base.mkdir(exist_ok=True,parents=True)
    if opts.probe=='lineup':
        import shutil
        folder=base/'code'
        folder.mkdir(exist_ok=True)
        for source in [lab.HERE/'lineup.py',*[lab.ARENA/'bots'/(k+'.py') for k in (
                'Helm','helm_net','recon','Phoenix','operations','Breaker','blitz')]]:
            if not (folder/source.name).exists():shutil.copyfile(source,folder/source.name)
        os.environ["TF_TRAIN_FREEZE"]=str(folder)
    config=dict(args={k:v for k,v in vars(opts).items() if k not in ('waves','workers')})
    if (base/'search.json').exists():assert json.loads((base/'search.json').read_text('utf8'))==config
    else:dump(base,'search.json',config)
    r=random.Random(opts.seed)
    hist=[]
    keys=set()
    archive={}
    boot=[]
    if opts.initial:
        boot=[x['gene']for x in json.loads((lab.HERE/'runs'/opts.initial/'archive.json').read_text('utf8')).values()]
    genes=[]
    for it in range(opts.waves):
        wave=[]
        while len(wave)<opts.size:
            ident=len(genes)
            g,parents=(boot[ident],[]) if ident<len(boot) else generate(r,ident,archive)
            key=tuple(g.items())
            if key in keys:continue
            keys.add(key)
            child=dict(id=ident,gene=g,parents=parents,wave=it)
            wave.append(child)
            genes.append(child)
        jobs=[]
        for gene in wave:
            for j,(m,f,c,foe,side) in enumerate(PANEL):
                jobs.append(dict(root=str(base/'films'),tag='m%04d_%d'%(gene['id'],j),map=m,f=f,cash=c,
                      bot=dict(module=opts.probe,params=gene['gene']),rival=foe,side=side,limit=opts.limit,ticks=20,
                      label="探针"+str(gene['id']),other=foe,archive=True))
        results=lab.series(jobs,opts.workers,False)
        upgraded=0
        for child in wave:
            lo=child['id']*len(PANEL)-len(hist)*len(jobs)
            group=results[lo:lo+len(PANEL)]
            assert len(group)==len(PANEL) and all(row["job"]["bot"]["params"]==child["gene"]for row in group)
            cell,data=descriptor(group)
            q=quality(group)
            child.update(cell=cell,behavior=data,quality=q,results=[r['result']for r in group],rejected=sum(sum(r["bad"].values())for r in group))
            if cell not in archive or q>archive[cell]['quality']:
                upgraded+=int(cell in archive)
                archive[cell]=child
        hist.append(dict(wave=it,occupied=len(archive),improvements=upgraded,
                   quality=round(mean(x['quality'] for x in archive.values()),4),best=max(x['quality']for x in archive.values()),
                   matches=len(genes)*len(PANEL),outcomes=Counter(a['result']for a in results),rejected=sum(sum(a['bad'].values())for a in results)))
        for name,obj in [('archive.json',archive),('history.json',hist),('genes.json',genes),('wave%02d.json'%it,archive)]:dump(base,name,obj)
        print(hist[-1],flush=True)
if __name__=='__main__':main()
