"""Sequential preflight, paired test and verification. All called through quiet8."""
from pathlib import Path
import sys,os,subprocess,json,hashlib,shutil,time,argparse
import lab

def call(*args):
    print(time.strftime('%Y-%m-%d %H:%M:%S'),*args,flush=True)
    subprocess.run(list(map(str,args)),cwd=lab.HERE.parent,check=True)

def run(*args):
    call(sys.executable,'-B','-u','-X','utf8',*args)

def previous():
    # Only local verification. Do not publish player matches or player names.
    folder=Path(os.environ.get('APPDATA',''))/'Tideforge/Tideforge/Arena/Players'
    if not folder.is_dir():return
    checks=[]
    for file in sorted(folder.glob('*.tfr'),key=lambda p:p.stat().st_mtime_ns,reverse=True):
        # A desktop session can be recording concurrently. Never try to
        # validate, lock or interrupt its unfinished journal.
        if file.stat().st_size==0:continue
        try:
            with file.open('r',encoding='utf8')as stream:header=json.loads(next(stream))
        except (PermissionError,StopIteration):continue
        if header.get('version')!='0.11.7':continue
        row=subprocess.run([lab.EXE,'--verify-replay',file],check=True,capture_output=True,timeout=480)
        verdict=json.loads(row.stdout)
        assert verdict['ok'] and verdict['verified_ticks']==verdict['tick']
        checks.append([verdict['verified_ticks'],verdict['checksum']])
        if len(checks)>=5:break
    print('Legacy replay verification',len(checks),sum(r[0] for r in checks),[r[0] for r in checks],flush=True)

def check():
    run('tools/arena_guide.py')
    call(lab.EXE,'--export','arena/data')
    run('training/test_ppo.py')
    run('training/test_orelog8.py')
    run('training/test_afterlead8.py')
    run('training/test_fortaudit8.py')
    run('training/airreview8.py','training/runs')
    call('ctest','--test-dir',Path(lab.EXE).resolve().parent,'-C','Release','--output-on-failure','-j','2')
    previous()
    if all((lab.HERE/'runs'/label/'records.json').is_file()for label in ('tier-better8','tier-final10')):
        run('training/fieldtrial8.py')
    if (lab.HERE/'runs/approved8/approval.json').is_file():
        run('training/traceppo8.py','export')
    run('training/battery8.py','crossfireC')
    run('training/wallcheck8.py','--suite','railcheckC')
    for now,old,key in [('crossfireC','crossfireB','score'),('railcheckC','railcheck','results')]:
        def get(d,k):return json.loads((lab.HERE/'runs'/d/(k+'.json')).read_bytes())
        def states(d):return {n:(a['ticks'],a['checksum'])for n,a in get(d,'verified').items()}
        assert states(now)==states(old),now
        assert get(now,key)==get(old,key),key
        print('Reproduced',now,len(states(now)),flush=True)

def play(name,methods):
    path=lab.HERE/'runs'/name
    if not methods:methods=json.loads((path/'lock.json').read_bytes())['methods']
    if shutil.disk_usage(lab.HERE).free<4*1024**3:raise RuntimeError('Free disk space low')
    run('training/holdout8.py','lock',name,*methods)
    for phase in ('reversal','search','main'):
        run('training/holdout8.py',phase,name,'--workers',2)
    run('training/holdout8.py','verify',name)
    run('training/confirm8.py',name,'all','--workers',2)
    if name=='final8' and 'shipped:safety32319' in methods:
        run('training/fortaudit8.py','final')
    run('training/report8.py','--test',name,'--relief','relief')
    print('Complete',name,flush=True)

if __name__=='__main__':
    if os.environ.get('TF_QUIET')!='1' or os.environ.get('TF_TRAIN_FREEZE'):
        raise RuntimeError('Use quiet8.py with release players')
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=('check','previous','test'))
    p.add_argument('name',nargs='?',default='final8')
    p.add_argument('variants',nargs='*')
    args=p.parse_args()
    if args.mode=='check':check()
    elif args.mode=='previous':previous()
    else:play(args.name,args.variants)
