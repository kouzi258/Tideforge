"""Fixed paired audit, with no access to the reserved final examination."""
from pathlib import Path
import argparse,os,json,random,sys,time,shutil,hashlib
from collections import Counter
import lab,panel8,confirm8,chronicle10,contest8
from concurrent.futures import ThreadPoolExecutor
from holdout8 import lock
ROOT=lab.HERE/'runs'
HERE=lab.HERE.parent
R=ROOT/'chronicle10'
STORE=R/'players'
SEED=276012771
HIST=['Phoenix','preview','rc','field','patrol','flotilla']
METHODS=HIST+['off','shipped','shipped:no-ppo']
PERIOD=2
LIMIT=900

def read(f):return json.loads(f.read_bytes())
def digest(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def inventory(folder,mask='*.py'):
    return {f.name:digest(f)for f in sorted(folder.glob(mask))}
def current():
    code=('lab','panel8','gambit','citadel8','citadel9','harriers8','challenger','chronotest10','chronicle10','march8','contest8')
    return dict(engine=digest(Path(lab.EXE)),sdk=inventory(lab.ARENA/'sdk'),
           data=inventory(lab.ARENA/'data','*.json'),bots=inventory(lab.ARENA/'bots'),
           code={k:digest(lab.HERE/(k+'.py'))for k in code})
def prepare():
    for key in HIST:
        src=HERE.parent/('play-0.11.7'if key=='Phoenix'else 'play-0.11.8-'+key)/'arena/bots'
        dest=STORE/key
        if not dest.exists():
            dest.mkdir(parents=True)
            for f in sorted(src.glob('*.py')):shutil.copyfile(f,dest/f.name)
        if src.is_dir():assert inventory(src)==inventory(dest),(key,'input changed')
    other=HERE.parent/'play-0.11.8-console/arena/bots'
    if other.is_dir():assert inventory(other)==inventory(STORE/'patrol')
    verify()
def verify():
    allfiles={k:inventory(STORE/k)for k in HIST}
    assert all(v for v in allfiles.values())
    lock(R/'lock.json',dict(**current(),archives=allfiles,seed=SEED,methods=METHODS,
              primary=['shipped','off'],prior='flotilla',earlier_player='patrol',paired=True))
def controller(name):
    if name in HIST:
        return dict(module='chronicle10',params={'folder':str(STORE/name),'entry':'Phoenix' if name=='Phoenix'else 'Helm'})
    return panel8.variants(name)

def cases(seed=SEED):
    rng=random.Random(seed)
    used=set()
    fleet=['impossible_full','impossible_attack','Phoenix','Breaker','Roller','Nomad',
           'town','outpost','raider','bulwark','industry','mobile']
    rows=[]
    for k,style in enumerate(fleet):
        money=[4000,4000,50000]
        for lo,hi in [(4001,5599),(5600,7900),(7901,13500),(13501,26499),(26500,49999)]:
            a=rng.randint(lo,hi)
            while a in used:a=rng.randint(lo,hi)
            money.append(a)
            used.add(a)
        rng.shuffle(money)
        for j,cash in enumerate(money):
            m=('bay','strait')[j%2]
            f=('seawall','gale')[j//2%2]
            ef=f if (j+k)%4==0 else lab.opposite(f)
            side=0 if style in lab.TIERS else j//4
            rival=style
            if k in (6,7):
                rival=dict(module='citadel9',params=dict(race=rng.randint(1,6) if k==6 else 0,escort=rng.randrange(3),
                     decoy=rng.randrange(3),reserve=1+j%2,guard=rng.randint(3,7),delay=rng.choice([0,2,5,9,15]),
                     march=rng.randint(13,51),eco=rng.randint(76,134),flank=rng.randrange(3)))
            if k==8:rival=dict(module='harriers8',params=dict(strength=rng.randint(1,3),angle=rng.randrange(-1,2),power=j%2))
            if k in (9,10):
                bank=('wall','take','raid','capture','sapper')if k==9 else ('armor','air','boom','tech','assault')
                rival=dict(module='gambit',params=dict(book=rng.choice(bank),start=rng.randint(3,24),
                        lane=rng.choice([-15,-9,3,8,14]),home=rng.randrange(2),stance=rng.randrange(2),
                        objective=rng.choice(['mine','yard'])))
            if k==11:
                rival=dict(module='challenger',params=dict(route=rng.randrange(6),fleet=rng.randrange(4),
                           wing=rng.randrange(3),push=rng.randrange(3),aim=rng.randrange(2),lure=rng.randrange(2),
                           escort=rng.randrange(2),switch=rng.randint(50,216),delay=rng.choice([0,14,25]),
                           stance=rng.randrange(4),paint=rng.randrange(2),sell=1))
            item=dict(map=m,f=f,ef=ef,side=side,cash=cash,other=style,rival=rival)
            # Avoid duplicate native scenarios at the cheapest amount.
            if item in rows:
                item['ef']=lab.opposite(ef)
            assert item not in rows
            rows.append(item)
    assert len(rows)==96 and len(used)==60
    return rows
def describe(path,rows,methods=METHODS):
    lock(path/'methods.json',methods)
    lock(path/'panel.json',dict(panel=rows,ticks=PERIOD,limit=LIMIT))
    return rows

def tasks(path,rows,indices,methods=METHODS):
    for i in indices:
        m=methods[i]
        for j,q in enumerate(rows):
            yield dict(tag=f'v{i:02}_{j:04}',root=str(path/'films'),bot=controller(m),label=m,
                       record=True,archive=True,metrics=True,ticks=PERIOD,limit=LIMIT,**q)

def play(path,rows,indices,workers,methods=METHODS):
    for i in indices:
        group=list(tasks(path,rows,[i],methods))
        # The same random draw is reused for each generation. Sort only the
        # execution order so the final workers are not stuck on long games.
        group.sort(key=lambda q:(q['map']=='strait',q['cash']),reverse=True)
        t=time.monotonic()
        print('Begin',i,methods[i],len(rows),workers,flush=True)
        results=lab.series(group,workers,False)
        print('Score',i,methods[i],dict(Counter(r['result']for r in results)),
              'wall',round(time.monotonic()-t,2),'sim_seconds',int(sum(r['seconds']for r in results)),flush=True)
        verify()
    if all((path/'films'/f'v{i:02}_{len(rows)-1:04}.json').is_file() for i in range(len(methods))):
        panel8.report(path)
        series=[[read(path/'films'/f'v{i:02}_{j:04}.json')for j in range(len(rows))]for i in range(len(methods))]
        indexes={'all':range(len(rows)),'default':[i for i,r in enumerate(rows)if r['cash']==4000]}
        for faction in ['gale','seawall']:
            indexes[faction]=[i for i,r in enumerate(rows)if r['f']==faction]
        data={}
        for key,members in indexes.items():
            data[key]=[contest8.evaluate([row[i]for i in members],[series[methods.index('off')][i]for i in members])for row in series]
        confirm8.write(path/'paired.json',data)
def check():
    import Helm,helm_net
    rows=cases()
    for q in rows:
        if isinstance(q['rival'],dict):lab.load_bot(q['rival'])
    for name in METHODS:
        controller_obj=lab.load_bot(controller(name))
        print(name,controller_obj.__class__.__module__,getattr(controller_obj,'model',None),
              getattr(controller_obj,'safety',None),flush=True)
        if name in HIST[1:]:
            get,modules=chronicle10.load(str(STORE/name))
            assert get('helm_net')is not helm_net
            assert get('helm_net').read_model('shipped')==get('helm_weights').POLICY
            assert get('Helm')is not Helm
        assert sys.modules['Helm']is Helm and sys.modules['helm_net']is helm_net
def confirm(folder,workers):
    files=list((folder/'films').glob('*.json'))
    assert len(files)==len(read(folder/'panel.json')['panel'])*len(read(folder/'methods.json'))
    engine=digest(Path(lab.EXE))
    cache=folder/'verified.json'
    old=read(cache)if cache.is_file()else {}
    def test(file):
        return file.stem,confirm8.check(file,engine,old.get(file.stem))
    out={}
    with ThreadPoolExecutor(max_workers=workers)as pool:
        for key,row in pool.map(test,files):
            out[key]=row
            if len(out)%50==0:
                confirm8.write(cache,{**old,**out})
                print('Verified',len(out),len(files),flush=True)
    confirm8.write(cache,out)
    print('Verified',len(out),'games',sum(v['ticks']for v in out.values()),'ticks',flush=True)
def main():
    if os.getenv('TF_QUIET')!='1' or os.getenv('TF_TRAIN_FREEZE')or not __debug__:raise RuntimeError('Use quiet8.py')
    args=argparse.ArgumentParser()
    args.add_argument('action',choices=['prepare','play','confirm'])
    args.add_argument('--start',type=int,default=0)
    args.add_argument('--end',type=int,default=len(METHODS))
    p=args.parse_args()
    n=int(os.getenv('TF_WORKERS','2'))
    if p.action=='prepare':
        for q in cases():
            if isinstance(q['rival'],dict):lab.load_bot(q['rival'])
        prepare()
        check()
        describe(R,cases())
    else:
        verify()
        if p.action=='confirm':confirm(R,n)
        else:play(R,describe(R,cases()),range(p.start,p.end),n)
if __name__=='__main__':main()
