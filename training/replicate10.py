"""Replay one recorded test from controllers, or recompute the network updates.

This tool needs no old installation. The research kit contains the matching
referee, player code and schedules. Full TFRs live in the separate viewing ZIP.
"""
from pathlib import Path,PureWindowsPath
import os,sys,json,argparse,hashlib,tempfile
os.environ['TF_RAW_PATROL']='1'
base=Path(__file__).resolve().parents[1]
if (base/'kit10.json').is_file():
    os.environ['TIDEFORGE_MCP']=str(base/'stage/TideforgeMCP.exe')
    for k in ('TF_TRAIN_FREEZE','HELM_SNAPSHOT'):os.environ.pop(k,None)
import lab,proof10
from chronotest10 import ROOT,read,digest
TABLES={'history':'chronicle10','lead':'chronicle10/lead','behind':'chronicle10/behind',
        'recheck':'recheck10','final':'blind10','transfer':'blind10/transfer','wiring':'wiring10','recovery':'recovery10'}
def remap(obj):
    if isinstance(obj,dict):return {k:remap(v)for k,v in obj.items()}
    if isinstance(obj,list):return [remap(v)for v in obj]
    if not isinstance(obj,str):return obj
    p=PureWindowsPath(obj)
    if not p.is_absolute():return obj
    parts=p.parts
    i=parts.index('training')
    assert parts[i+1]=='runs' and '..' not in parts
    return str(ROOT.joinpath(*parts[i+2:]))
def verify_input():
    assert __debug__ and os.environ.get('TF_QUIET')=='1'
    p=lab.HERE.parent/'kit10.json'
    if not p.is_file():
        record=read(ROOT/'chronicle10'/'lock.json')
        assert record['engine']==digest(Path(lab.EXE))
        return
    packed=read(p)
    assert digest(Path(lab.EXE))==packed['referee']
    for k,want in packed['files'].items():
        assert '..'not in Path(k).parts and not Path(k).is_absolute()
        assert digest(lab.HERE.parent/k)==want,k
    if (ROOT/'wiring10/contrasts.json').exists():
        import wiring10
        wiring10.check_artifacts()
    print('Checked research files',len(packed['files']),flush=True)
def match(key,number,arm):
    import warm10
    path=ROOT/TABLES[key]
    options=read(path/'methods.json')
    if arm is None:arm='nonNeural'if key in ('wiring','recovery')else 'challenger'if 'challenger'in options else 'shipped'
    if arm not in options:raise SystemExit('Select from '+', '.join(options))
    cases=read(path/'panel.json')['panel']
    if not 1<=number<=len(cases):raise SystemExit('Expected case 1..'+str(len(cases)))
    tag=f'v{options.index(arm):02}_{number-1:04}'
    report=read(path/'films'/(tag+'.json'))
    order=report['job']
    assert order['label']==arm and order['tag']==tag and order.get('rollout')is None
    assert order['ticks']==2 and order['limit']==900 and order['record']
    for k,v in cases[number-1].items():assert order[k]==v,k
    assert proof10.token(order['bot'])==read(path/'evidence.json')['schedule']['bot_spec_sha256'][arm]
    meta=read(path/'verified.json')[tag]
    assert digest(Path(lab.EXE))==meta['engine']
    job=remap(order)
    with tempfile.TemporaryDirectory(prefix='TideforgeReview_')as tmp:
        job['root']=tmp
        got=warm10.game(job)
        film=Path(tmp)/got['replay']
        assert got['result']==report['result']and got['seconds']==report['seconds']
        assert got['checksum']==report['checksum']==meta['checksum']
        assert got['training']==report['training'] and got['commissioned']==report['commissioned']
        assert got['commands']==report['commands'] and got['bad']==report['bad']
        assert digest(film)==meta['sha256']
        print('Identical TFR from live controllers',key,number,arm,got['result'],meta['ticks'],meta['sha256'],flush=True)
def gradients():
    import traceppo8,preference10 as pref
    a=ROOT/'cadence10'
    p=read(a/'proof.json')
    history=read(a/'history.json')
    rebuilt=traceppo8.recompute(a/'trace.jsonl.gz',history)
    assert p==rebuilt
    for i,h in enumerate(rebuilt['matrices']):
        actor=a/f'actor{i:03}.json'
        assert h==traceppo8.actor_hash(read(actor))
        assert digest(actor)==(history[i-1]['after']if i else rebuilt['before'])
    print('Identical weights',p['games'],p['steps'],p['batches'],p['after'],flush=True)
    b=ROOT/'branches10'
    assert digest(b/'learned.json')==read(b/'model.json')['sha']
    weights=read(b/'learned.json')
    samples=read(b/'samples.json')
    config=read(b/'fit.json')
    assert digest(b/'samples.json')==config['samples'] and digest(b/'cases.json')==config['cases']
    assert len(weights['stages'])>=1
    for i,phase in enumerate(pref.pilot.BANDS):
        rows=[r for r in samples['records'] if r['stage']==phase]
        if phase not in weights['stages']:
            assert len(rows)<20
            continue
        calc=pref.ensemble(phase,rows,config['seed']+791321*i,config['bags'])
        assert calc==weights['stages'][phase],phase
        print('Identical alternative model',phase,len(rows),flush=True)
    c=ROOT/'acquire10'
    assert digest(c/'treasury.json')==read(c/'model.json')['sha']
    import creditfit10
    h=read(c/'fit.json')
    assert h['samples']==digest(c/'samples.json')and h['cases']==digest(c/'cases.json')
    snapshot=creditfit10.ensemble(read(c/'samples.json')['rows'],h['seed'],h['nets'])
    assert snapshot==read(c/'treasury.json')
    print('Identical purchase weights',digest(c/'treasury.json'),flush=True)
def report(key):
    root=ROOT/TABLES[key]
    recorded=read(root/'evidence.json')
    fresh=proof10.read_panel(root,recorded['schedule']['order'],list(recorded['groups']))
    for k in ('overall','groups'):
        # An auxiliary report may append Holm values; canonical primary counts
        # and all underlying pair effects must still be identical.
        def normalized(x):
            if isinstance(x,dict):return {s:normalized(v)for s,v in x.items()if s!='adjusted_aux'}
            if isinstance(x,list):return [normalized(v)for v in x]
            return x
        assert normalized(fresh[k])==normalized(recorded[k]),k
    if key=='recovery':
        import recovery10
        recovery10.compare(False)
        recovery10.joined()
        import continuation10
        continuation10.check()
    if key=='wiring':
        import wiring10
        wiring10.combine(False)
        import wealth10
        assert wealth10.report()==read(wealth10.P/'budget.json')
    print('Identical paired counts',key,fresh['schedule']['cases'],flush=True)
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('mode',choices=('match','gradients','scores'))
    parser.add_argument('--panel',choices=tuple(TABLES),default='final')
    parser.add_argument('--number',type=int,default=1)
    parser.add_argument('--arm')
    args=parser.parse_args()
    verify_input()
    if args.mode=='match':match(args.panel,args.number,args.arm)
    if args.mode=='gradients':gradients()
    if args.mode=='scores':report(args.panel)
if __name__=='__main__':main()
