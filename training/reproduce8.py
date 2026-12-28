"""Recompute one published row, using the local engine and the published policies.
Public data are checked before starting. No player recordings are read.
"""
import argparse,csv,json,os,sys,subprocess
from pathlib import Path
import lab,panel8,turning,holdout8
from elites import dump

def read(p):return json.loads(p.read_bytes())
def check_rows(source,methods):
    out={}
    with source.open('r',encoding='utf-8-sig',newline='')as f:
        for r in csv.DictReader(f):
            bi=int(r['branch'])
            key=(r['panel'],int(r['number']),bi)
            if key in out or not 0<=bi<len(methods) or r['bot']!=methods[bi]:
                raise ValueError('Inconsistent results table')
            out[key]=r
    return out

def replay_levels(root,number,idx,engine):
    import levels8,confirm8
    deck=levels8.deck()
    assert len(deck)==40
    if not 1<=number<=len(deck) or not 0<=idx<len(levels8.SEATS):
        raise ValueError('Unknown challenge. Use cases 1-40 and branches 0-4.')
    job=levels8.job(root/'films',deck[number-1],number-1,idx)
    with (lab.ARENA/'helm/levels.csv').open('r',encoding='utf-8-sig',newline='') as f:
        entries=[q for q in csv.DictReader(f) if int(q['case'])==number and q['rival']==job['rival']]
    if len(entries)!=1:raise ValueError('One reference row required for each challenge.')
    ref=entries[0]
    assert ref['pressure']==job['bot'] and ref['rival_seat']=='1'
    assert ref['map']==job['map'] and ref['faction']==job['ef'] and ref['cash']==str(job.get('cash',''))
    r=lab.game(job)
    tag=job['tag']
    verification=confirm8.check(root/'films'/(tag+'.json'),engine,{})
    actual={'win':'loss','loss':'win','draw':'draw'}[r['result']]
    ok=(verification['ticks']==int(ref['ticks']) and verification['checksum']==ref['checksum'] and
         actual==ref['status'])
    result=dict(ok=ok,method=job['rival'],actual=actual,expected=ref['status'],
                ticks=verification['ticks'],checksum=verification['checksum'],expected_checksum=ref['checksum'],
                replay='films/'+r['replay'])
    dump(root,tag+'-check.json',result)
    return result

def replay(root,mode,number,branch,method,course,reference):
    if mode=='reversal':
        sub=course[mode]
        data=read(holdout8.ROOT/'turning/check.json')
        ticks,limit=sub['ticks'],sub['limit']
    else:
        data=course[mode]
        ticks,limit=course['ticks'],course['limit'if mode=='main'else 'search_limit']
    if not 1<=number<=len(data):raise ValueError('Unknown opening number')
    tag=f'v{branch:02}_{number-1:04}'
    job=dict(root=str(root/'films'),tag=tag,label='Helm'if '/' in method else method.split(':')[0],
        bot=panel8.variants(method),record=True,archive=True,metrics=True,ticks=ticks,limit=limit,**data[number-1])
    r=lab.game(job)
    movie=root/'films'/r['replay']
    if mode=='reversal':turning.verify_prefix(root,r)
    proc=subprocess.run([lab.EXE,'--verify-replay',movie],check=True,capture_output=True,timeout=600)
    verification=json.loads(proc.stdout)
    ok=(verification['ok'] and verification['verified_ticks']==verification['tick']==int(reference['ticks'])
        and verification['checksum']==r['checksum']==reference['checksum'] and r['result']==reference['status'])
    report=dict(ok=ok,method=method,actual=r['result'],expected=reference['status'],
                ticks=verification['verified_ticks'],checksum=r['checksum'],expected_checksum=reference['checksum'],
                replay=str(movie.relative_to(root)))
    dump(root,tag+'-check.json',report)
    return report

def main():
    if os.environ.get('TF_QUIET')!='1' or os.environ.get('TF_TRAIN_FREEZE'):
        raise RuntimeError('Use training/quiet8.py training/reproduce8.py')
    p=argparse.ArgumentParser()
    p.add_argument('--panel',choices=['main','search','reversal','levels'],default='main')
    p.add_argument('--number',type=int,required=True,help='1-based row ID in the selected panel')
    p.add_argument('--branch',type=int,default=0,help='0 for the release policy. In levels, 0-4 are the menu choices, with Helm at 4.')
    p.add_argument('--compare',action='store_true',help='Run every branch of this row')
    args=p.parse_args()
    lockfile=lab.HERE/'published/lock.json'
    if not lockfile.is_file():lockfile=holdout8.ROOT/'final8/lock.json'
    lock=read(lockfile)
    local=holdout8.fingerprint(lock['seed'],lock['methods'])
    if local!=lock:
        keys=[k for k in lock if lock[k]!=local.get(k)]
        raise RuntimeError('Mismatch: '+', '.join(keys)+'. Use the original source and released TideforgeMCP.exe.')
    if args.panel=='levels':
        root=holdout8.ROOT/'repeat8'/holdout8.file_hash(lockfile)[:16]/'levels'
        verified=True
        print(root,flush=True)
        for k in (range(5) if args.compare else [args.branch]):
            result=replay_levels(root,args.number,k,lock['engine'])
            print(json.dumps(result,ensure_ascii=False),flush=True)
            verified=verified and result['ok']
        return 0 if verified else 1
    course=read(holdout8.plan_name(lock['seed']))
    table=check_rows(lab.ARENA/'helm/results.csv',lock['methods'])
    branch=range(len(lock['methods'])) if args.compare else [args.branch]
    if not all((args.panel,args.number,i)in table for i in branch):p.error('No matching row in results.csv')
    root=holdout8.ROOT/'repeat8'/holdout8.file_hash(lockfile)[:16]/args.panel
    print(root,flush=True)
    verified=True
    for i in branch:
        result=replay(root,args.panel,args.number,i,lock['methods'][i],course,table[args.panel,args.number,i])
        print(json.dumps(result,ensure_ascii=False),flush=True)
        verified=verified and result['ok']
    return 0 if verified else 1
if __name__=='__main__':sys.exit(main())
