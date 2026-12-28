"""Recompute PPO from recorded decisions without rerunning the simulator.

Only the current three-head architecture is supported. Each file contains
one starting actor and the episode lists actually supplied to PPO, including
games ending before any decision. No subsequent weight tensors are stored.
"""
from pathlib import Path
import argparse, gzip, hashlib, json, os, sys, tempfile
from collections import Counter
for key in ('OMP_NUM_THREADS','OPENBLAS_NUM_THREADS','MKL_NUM_THREADS'):
    os.environ[key]='1'
import ppo8 as rl
import numpy as np

HERE=Path(__file__).resolve().parent
RUN=HERE/'runs'
OUT=RUN/'gradient8'
PUBLISHED=HERE/'published'/'gradient8'
STAGES={'helmsman':40,'harborlight':20,'fronts':24,'matchplay':12}
FORMAT='Tideforge/ppo8.1'

def encode(x):
    return json.dumps(x,ensure_ascii=False,separators=(',',':'),allow_nan=False).encode()
def digest(path):
    with path.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read(path):
    return json.loads(path.read_bytes())
def require(value,message):
    if not value:raise ValueError(message)

def actor_hash(actor):
    # Compare only the shared network. A second-stage advisor or safety
    # margin can change without changing this matrix.
    return hashlib.sha256(encode([actor[k] for k in 'wbvc'])).hexdigest()

def batch(folder,index,history):
    expect=history[index]
    games=[]
    for path in sorted((folder/'episodes'/f'{index:03}').glob('e*.json')):
        r=read(path)
        job=r['job']
        require(path.stem==job['tag'],'episode order')
        data=[{k:a[k]for k in ('t','dt','x','prior','a','logp','r','g')if k in a}
              for a in r['trajectory']]
        games.append(dict(tag=path.stem,map=job['map'],side=job.get('side',0),f=job['f'],
            cash=job.get('cash'),opponent=job.get('other'),result=r['result'],checksum=r['checksum'],path=data))
    require(len(games)==expect['matches'],'wrong batch size')
    require(all(isinstance(z['opponent'],(str,type(None))) and
             all(c not in (z['opponent'] or '')for c in ('\\','/',':')) for z in games),'non-public label')
    return dict(index=index,episodes=games,before=expect['before'],after=expect['after'],
        steps=expect['stats']['steps'],outcome=expect['outcome'],zero=expect['zero_action'])

def export(folder,dest,limit=None):
    args=read(folder/'config.json')['args']
    history=read(folder/'history.json')
    require(len(history)==STAGES[folder.name],'unfinished run')
    cfg={k:args[k] for k in ('name','seed','lr','entropy','decay','prior','batch')}
    actor=read(folder/'actor000.json')
    head=dict(format=FORMAT,settings=cfg,actor=actor,batches=limit or len(history),
              python=sys.version.split()[0],numpy=np.__version__)
    temp=dest.with_suffix('.part')
    with temp.open('wb')as raw,gzip.GzipFile(fileobj=raw,mode='wb',filename='',mtime=0,compresslevel=4)as fp:
        fp.write(encode(head)+b'\n')
        for i in range(head['batches']):
            fp.write(encode(batch(folder,i,history))+b'\n')
    temp.replace(dest)

def recompute(source,history=None):
    with gzip.open(source,'rt',encoding='utf8')as fp,tempfile.TemporaryDirectory()as temp:
        h=json.loads(next(fp))
        require(h['format']==FORMAT,'unrecognized trajectory data')
        cfg=h['settings']
        actor=h['actor']
        seed_actor=Path(temp)/'seed.json'
        seed_actor.write_bytes(encode(actor))
        learner=rl.PPO(cfg['seed'])
        learner.actor=rl.load_actor(seed_actor)
        def save(n):
            return rl.dump_actor(learner.actor,Path(temp)/f'actor{n:03}.json',cfg['prior'],actor)
        initial=checksum=save(0)
        steps=total=empty=batches=0
        matrices=[actor_hash(actor)]
        for n,line in enumerate(fp):
            block=json.loads(line)
            require(block['index']==n and block['before']==checksum,'incorrect starting policy')
            games=block['episodes']
            require(len(games)==cfg['batch'] and len({x['tag']for x in games})==len(games),'partial or duplicate episode')
            require(Counter(x['result']for x in games)==block['outcome'],'win/loss count mismatch')
            paths=[x['path']for x in games if x['path']]
            require(len(games)-len(paths)==block['zero'],'empty trajectory count mismatch')
            fraction=min(1,n/max(cfg['decay'],1))
            stats=learner.update(paths,lr=cfg['lr']*(1-.57*fraction),entropy=cfg['entropy']*(1-.55*fraction))
            require(stats['steps']==block['steps'] and stats['movement']>0,'training steps or movement')
            checksum=save(n+1)
            if checksum!=block['after']:
                raise ValueError(f"{cfg['name']} batch {n+1} differs, training environment was Python {h['python']} / NumPy {h['numpy']}. Check CPU and floating point libraries.")
            if history is not None:
                old=history[n]
                require(old['before']==block['before'] and old['after']==checksum and
                        old['stats']['steps']==stats['steps'] and old['outcome']==block['outcome'] and
                        old['matches']==len(games),'recorded history does not match')
            matrices.append(actor_hash(rl.model_dict(learner.actor)))
            total+=len(games)
            empty+=block['zero']
            steps+=stats['steps']
            batches+=1
        require(batches==h['batches'],'missing updates')
        return dict(name=cfg['name'],batches=batches,games=total,empty=empty,steps=steps,
                    before=initial,after=checksum,file=digest(source),matrices=matrices)

def verify(folder,names,make):
    log={}
    for name in names:
        stage=RUN/name
        source=folder/(name+'.jsonl.gz')
        if make:export(stage,source)
        history=read((stage if make or folder==OUT else folder.parent/name)/'history.json')
        proof=recompute(source,history)
        require(proof['name']==name and proof['batches']==STAGES[name],'wrong phase')
        print(name,proof['games'],'games',proof['steps'],'decisions',proof['batches'],'matched checkpoints',
              proof['after'][:16],flush=True)
        log[name]=proof
    return log

def main():
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Run with quiet8.py')
    p=argparse.ArgumentParser()
    p.add_argument('task',choices=('export','verify'))
    p.add_argument('--stage',choices=tuple(STAGES))
    a=p.parse_args()
    make=a.task=='export'
    folder=PUBLISHED if not make and PUBLISHED.is_dir() else OUT
    if make:folder.mkdir(parents=True,exist_ok=True)
    names=[a.stage]if a.stage else list(STAGES)
    log=verify(folder,names,make)
    manifest=folder/'checks.json'
    if make:
        old=read(manifest)if manifest.exists()else {}
        old.update(log)
        manifest.write_bytes(encode(old)+b'\n')
    else:
        old=read(manifest)
        require(all(log[name]==old[name]for name in names),'trajectory manifest changed')
    approved=(RUN/'approved8'if folder==OUT else folder.parent/'approved8')/'best.json'
    if approved.is_file():
        weights=actor_hash(read(approved))
        sources=[(k,i)for k,r in log.items()for i,m in enumerate(r['matrices'])if m==weights]
        if len(names)==len(STAGES):require(sources,'the released actor is not from the listed runs')
        print('Shared network matches',sources,flush=True)

if __name__=='__main__':main()
