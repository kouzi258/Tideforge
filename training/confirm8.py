"""Run the official replay verifier against every named release game, with resume."""
import hashlib,json,sys,os,argparse,subprocess
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor,as_completed
import lab,holdout8
from report8 import digest,load
def write(path,records):
    tmp=path.with_suffix('.part')
    tmp.write_text(json.dumps(records,allow_nan=False,sort_keys=True,indent=1)+'\n',encoding='utf8')
    tmp.replace(path)
def check(file,engine,existing):
    row=load(file)
    replay=file.parent/row['replay']
    sha=digest(replay)
    if (existing and existing['sha256']==sha and existing['checksum']==row['checksum'] and
        existing['engine']==engine and existing['ticks']==round(row['seconds']*20)):
        return existing
    c=subprocess.run([lab.EXE,'--verify-replay',replay],capture_output=True,timeout=600)
    if c.returncode:raise RuntimeError((file,c.stdout[-400:],c.stderr[-160:]))
    verdict=json.loads(c.stdout)
    assert verdict['ok'] and verdict['verified_ticks']==verdict['tick']==round(row['seconds']*20),file
    assert verdict['checksum']==row['checksum'],file
    w=verdict['winner']
    outcome=('draw' if w not in (0,1) else 'win' if w==row['job']['side'] else 'loss')
    assert outcome==row['result'],file
    return dict(ticks=verdict['tick'],checksum=verdict['checksum'],sha256=sha,engine=engine)
def validate(name,mode,workers,partial=False):
    if os.environ.get('TF_QUIET')=='1':workers=min(2,workers)
    root=lab.HERE/'runs'/name
    folder=root/mode
    cfg=load(root/'lock.json')
    engine=digest(Path(lab.EXE))
    assert cfg['engine']==engine
    assert cfg==holdout8.fingerprint(cfg['seed'],cfg['methods'])
    count={'main':144,'reversal':64,'search':8}[mode]
    target=root/(mode+'-checks.json')
    existing=load(target)if target.is_file()else {}
    files=[folder/'films'/f'v{i:02}_{j:04}.json'for i in range(len(cfg['methods']))for j in range(count)]
    full=len(files)
    if partial:files=[f for f in files if f.exists()]
    records={}
    with ThreadPoolExecutor(max_workers=workers)as pool:
        jobs={pool.submit(check,file,engine,existing.get(file.stem)):file.stem for file in files}
        for task in as_completed(jobs):
            records[jobs[task]]=task.result()
            if len(records)%25==0:
                write(target,{**existing,**records})
                print(mode,len(records),full,flush=True)
    write(target,records)
    print(mode,'verified',len(records),'ticks',sum(v['ticks']for v in records.values()),flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('name')
    p.add_argument('mode',choices=['main','search','reversal','all'])
    p.add_argument('--workers',type=int,default=5)
    p.add_argument('--partial',action='store_true')
    args=p.parse_args()
    for mode in (['main','reversal','search']if args.mode=='all' else [args.mode]):
        validate(args.name,mode,args.workers,args.partial)
