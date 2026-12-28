"""Portable score recomputation and live controller replays for matched cash."""
from pathlib import Path
import os,sys,argparse
BASE=Path(__file__).resolve().parents[1]
if (BASE/'cash13.json').is_file():
    os.environ['TIDEFORGE_MCP']=str(BASE/'stage/TideforgeMCP.exe')
    for k in ('TF_TRAIN_FREEZE','HELM_SNAPSHOT'):os.environ.pop(k,None)
import replicate10 as boot,lab,cashstats13,cashreport13
from chronotest10 import read,digest
boot.TABLES.update(funding='cash13',components='cashparts13')
def verify():
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    manifest=read(BASE/'cash13.json')
    assert digest(Path(lab.EXE))==manifest['engine']
    for k,v in manifest['items'].items():
        f=BASE/k
        assert not Path(k).is_absolute() and f.resolve().is_relative_to(BASE)and digest(f)==v,k
    print('Evidence checked',len(manifest['items']),flush=True)
def match(number,key,band):
    root=boot.ROOT/'cash13'
    if not 1<=number<=384 or key not in cashstats13.ARMS:raise ValueError((number,key))
    entry=read(root/'linked.json')[number-1][band]
    if key not in entry:raise ValueError('No such arm here. Use the first eight of each 16 pairs.')
    item=entry[key]
    panel='funding' if item['panel']=='cash13'else 'components'
    job=int(item['tag'].split('_')[1])+1
    boot.match(panel,job,key)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=['scores','match'])
    p.add_argument('--pair',type=int,default=1)
    p.add_argument('--band',choices=['low','high'],default='low')
    p.add_argument('--arm',choices=cashstats13.ARMS,default='shipped')
    args=p.parse_args()
    verify()
    if args.mode=='match':
        match(args.pair,args.arm,args.band)
    else:
        cashstats13.sanity()
        boot.report('funding')
        boot.report('components')
        rows,stats=cashreport13.check(True)
        print('Matched tests',stats['n'],stats['gap'],stats['ci95'],stats['p'],flush=True)
