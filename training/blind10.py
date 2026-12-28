"""Execute the pre-registered comparison. One finalist, no adaptive replacement."""
import os,sys,shutil,argparse
from pathlib import Path
from collections import Counter
import lab,proof10,turning,circuit10 as c,confirm8,blinddraw10 as draw
from blinddraw10 import OUT,read,digest,lock

def check():
    # Do not inspect even the hash of the held-out source until both schedules
    # and the only finalist have been committed to disk.
    frozen=read(OUT/'sealed.json')
    assert frozen['visitor']==draw.REQUIRED and frozen['protocol']==digest(lab.HERE/'FINAL_10.md')
    for k,s in frozen['panels'].items():assert s==digest(OUT/k)
    assert frozen['artifact']['source']==digest(draw.screen.ROUND/'selection.json')
    tests={k:frozen['verification']['tests'][k] for k in frozen['order']}
    assert c.identity(tests,draw.EXTRA,draw.SEED)==frozen['verification']
    assert digest(lab.HERE/'visitor10.py')==draw.REQUIRED
    return frozen,tests

def find(table,x,y):
    return next(p for p in table['contrasts']if p['reference']==x and p['candidate']==y)
def compact(pair):
    return {k:v for k,v in pair.items() if k not in ('improved_cases','regressed_cases','transition','p_win_holm')}
def passed(p):
    return p['delta_win_pp']>0 and p['win_ci95_pp'][0]>0 and p.get('adjusted',p['p_win'])<.05

def report():
    frozen,tests=check()
    plan=frozen['contrasts']
    trial=OUT/'transfer'
    receipts={}
    for folder,columns in ((OUT,list(tests)),(trial,['shipped','challenger'])):
        result=proof10.read_panel(folder,columns,['map','f','cash_band','group','other','side'],
                                   folder/'verified.json',True)
        assert result==read(folder/'evidence.json')
        assert result['schedule']['verification_engine']==frozen['verification']['engine']
        assert not result['schedule']['repeated_descriptors']
        receipts[folder.name]=result
    origin=read(trial/'origin.json')
    for j,r in enumerate(read(trial/'panel.json')['panel']):
        tag=r['source']
        for i in range(2):
            movie=read(trial/'films'/f'v{i:02}_{j:04}.json')['replay']
            assert turning.prefix_hash(trial/'films'/movie,round(r['turnover']*20))==origin['prefix'][tag]
    data=receipts[OUT.name]
    main=compact(find(data['overall'],*plan['primary']))
    other=[compact(find(data['overall'],*p))for p in plan['secondary']]
    running=0.
    for j,p in enumerate(sorted(other,key=lambda v:v['p_win'])):
        p['adjusted']=running=max(running,min(1.,p['p_win']*(len(other)-j)))
    explanation=next((p for p in [main,*other]if [p['reference'],p['candidate']]==plan['attribution']),None)
    omit={}
    for field,parts in data['groups'].items():
        out={}
        for name,q in parts.items():
            r=find(q,*plan['primary'])
            up=main['win_up']-r['win_up']
            down=main['win_down']-r['win_down']
            n=main['n']-r['n']
            out[name]=dict(n=n,gained=up,lost=down,delta=round((up-down)*100/n,4))
        omit[field]=out
    stable=all(z['delta']>0 for z in omit['other'].values())and all(z['delta']>0 for z in omit['group'].values())
    safe=stable and find(data['groups']['cash_band']['4000'],*plan['primary'])['delta_win_pp']>=-4
    cleared=passed(main) and safe and frozen['artifact']['eligible']
    selected=dict(variant=frozen['artifact']['method'],passed_primary=passed(main),robust=safe,cleared_dev=frozen['artifact']['eligible'],
                  newer_weights_help=passed(explanation) if explanation else None,eligible_for_release=cleared)
    completed={k:{a:x['schedule'][a]for a in ('cases','order','checked_replays','verification_engine')}for k,x in receipts.items()}
    summary=dict(sealed=digest(OUT/'sealed.json'),decision=selected,methods=data['overall']['methods'],primary=main,auxiliary=other,
           unseen=data['groups']['group']['blind'],when_omitted=omit,checks=completed,
           matched_handoffs=origin['counts'],recovery=receipts[trial.name]['groups']['group'])
    lock(OUT/'decision.json',summary)
    print('Decision',selected,'\nMain',main,'\nOther',other,flush=True)
def play(which):
    frozen,tests=check()
    root=OUT/'transfer' if which=='transfer' else OUT
    arms=read(root/'methods.json')
    tests={k:tests[k]for k in arms}
    seed=frozen['transfer' if which=='transfer'else 'seed']
    extra=(*draw.EXTRA,'visitor10')
    rows=read(root/'panel.json')['panel']
    assert shutil.disk_usage(root).free>1.5*(2**30)
    c.panel(root,rows,tests,seed,extra,archive=True,progress=128)
    check()
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=('all','main','transfer','report'))
    opt=p.parse_args()
    if opt.mode in ('main','all'):play('main')
    if opt.mode in ('transfer','all'):play('transfer')
    if opt.mode in ('report','all'):report()
