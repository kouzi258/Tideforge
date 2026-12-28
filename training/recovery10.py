"""Use the sealed handoffs to describe recovery and uninterrupted control."""
from pathlib import Path
from collections import Counter
import os,sys,json,hashlib,csv,io
import lab,proof10,turning,circuit10 as c,wiring10 as wire
from chronotest10 import ROOT,read,lock,digest
from chronoreport10 import FOLDER,save
P=ROOT/'recovery10'
OLD=ROOT/'blind10/transfer'
R=ROOT/'recheck10'
SEED=1482985100
EXTRA=('warm10','turn10','recovery10','wiring10')
NEW=['off','nonNeural','shipped:no-ppo']
ORDER=NEW+['shipped','challenger']
SOURCES=('training/RECOVERY_10.md','training/recovery10.py','training/warm10.py','training/proof10.py',
        'training/runs/blind10/sealed.json','training/runs/blind10/transfer/origin.json',
        'training/runs/blind10/transfer/panel.json','training/runs/wiring10/design.json')
def source():
    return {path:digest(lab.HERE.parent/path)for path in SOURCES}
def variants():
    w=read(wire.P/'design.json')['variants']
    return {'off':c.controller(model='off'),'nonNeural':w['nonNeural'],'shipped:no-ppo':w['shipped:no-ppo']}
def play():
    wire.check_artifacts()
    rows=read(OLD/'panel.json')['panel']
    assert Counter(q['group']for q in rows)=={'lead':64,'behind':64}
    tests=variants()
    assert list(tests)==NEW and not any(q['other'].startswith('blind')for q in rows)
    lock(P/'study.json',source())
    c.panel(P,rows,tests,SEED,EXTRA,archive=True)
    lock(P/'study.json',source())

def item(path,tag,manifest,engines,verify):
    record=read(path/'films'/(tag+'.json'))
    assert record['job']['tag']==tag and manifest[tag]['checksum']==record['checksum']
    if verify:proof10.check_entry(path,tag,record,manifest,engines,True)
    return record

def reduced(record):
    return dict(result=record['result'],seconds=record['seconds'],checksum=record['checksum'],
                bad=sum(record['bad'].values()),rival_bad=sum(record['rival_bad'].values()))

def compare(verify):
    controls=read(OLD/'origin.json')
    assert read(P/'study.json')==source()
    assert digest(P/'panel.json')==digest(OLD/'panel.json')
    cases=read(P/'panel.json')['panel']
    versions={k:read(k/'methods.json')for k in (OLD,P)}
    assert versions[P]==NEW and versions[OLD]==ORDER[-2:]
    matrices={k:[]for k in ORDER}
    uninterrupted=[]
    manifests={p:read(p/'verified.json')for p in (P,OLD,R)}
    verified=digest(Path(lab.EXE))
    for p in (P,OLD):
        frozen=read(p/'frozen.json')
        assert frozen['engine']==verified
        assert read(p/'evidence.json')['schedule']['checked_replays']==len(manifests[p])==len(cases)*len(versions[p])
        for name,sha in frozen['source'].items():assert sha==digest(lab.HERE/(name+'.py'))
    assert read(P/'frozen.json')['tests']==variants()
    signatures=[]
    engines=set()
    for j,q in enumerate(cases):
        t=q['turnover']
        root=q['source']
        ref=item(R,root,manifests[R],engines,verify)
        assert ref['job']['label']=='off'and q['overture']==ref['job']['bot']
        assert q['position'] in ref['curve']
        uninterrupted.append(reduced(ref))
        expected=controls['prefix'][root]
        def check(p,record):
            job=record['job']
            assert all(job[k]==q[k]for k in ('f','ef','map','side','cash','rival'))
            if verify:
                path=p/'films'/record['replay']
                assert turning.prefix_hash(path,round(t*20))==expected
                with path.open('rb')as h:initial=json.loads(h.readline())['initial']
                return initial
        first=check(R,ref)
        sign=None
        for k in ORDER:
            p=P if k in NEW else OLD
            tag=f'v{versions[p].index(k):02}_{j:04}'
            a=item(p,tag,manifests[p],engines,verify)
            assert check(p,a)==first
            job=a['job']
            assert job['label']==k and all(job[n]==v for n,v in q.items())
            assert job['bot']==read(p/'frozen.json')['tests'][k]and not job.get('rollout')
            assert a['handoff']==q['position']
            if sign is None:sign=a['handoff_assets']
            assert sign==a['handoff_assets']
            matrices[k].append(reduced(a))
        signatures.append([q['severity'],q['source'],t,expected,proof10.token(sign)])
    if verify:assert engines=={verified}
    parts={}
    for mode in ('lead','behind'):
        indices=[j for j,q in enumerate(cases)if q['group']==mode]
        assert len(indices)==64
        group=proof10.table(matrices,ORDER,indices)
        group['original_off_vs_restart']=proof10.paired(uninterrupted,matrices['off'],indices,False)
        for p in (P,OLD):
            prior=read(p/'evidence.json')['groups']['group'][mode]
            for k in versions[p]:assert group['methods'][k]==prior['methods'][k]
        parts[mode]=group
    summary=dict(panel=digest(P/'panel.json'),verification={p.name:digest(p/'verified.json') for p in (P,OLD,R)},
                  study=digest(P/'study.json'),order=ORDER,groups=parts,positions=signatures)
    if verify:lock(P/'contrasts.json',summary)
    else:assert read(P/'contrasts.json')==summary
    for mode,data in parts.items():
        print('Handoffs',mode,[(k,data['methods'][k]['win'])for k in ORDER],
            'restart same',data['original_off_vs_restart']['same_checksum'],flush=True)
    return summary

def joined():
    all_rows=read(ROOT/'blind10/panel.json')['panel']
    assert len(all_rows)==1024
    folders={k:(wire.BASE if k in ('shipped','challenger')else wire.P)for k in ('shipped','challenger','nonNeural','shipped:no-ppo')}
    info={p:read(p/'methods.json')for p in set(folders.values())}
    out={k:[]for k in folders}
    for k,p in folders.items():
        verified=read(p/'verified.json')
        for j,q in enumerate(all_rows):
            tag=f'v{info[p].index(k):02}_{j:04}'
            row=read(p/'films'/(tag+'.json'))
            assert row['job']['label']==k and row['checksum']==verified[tag]['checksum']
            assert all(row['job'][n]==v for n,v in q.items())
            out[k].append(reduced(row))
    pref=read(wire.P/'contrasts.json')
    final=read(wire.BASE/'decision.json')
    review=[]
    for base,test,expected in [('nonNeural','shipped',pref['primary']),('nonNeural','shipped:no-ppo',pref['steps'][-2]),
                               ('shipped:no-ppo','shipped',pref['steps'][-1]),('shipped','challenger',final['primary'])]:
        def delta(index):
            stat=proof10.paired(out[base],out[test],index,False)
            return {k:stat[k]for k in ('n','win_up','win_down','delta_win_pp','same_checksum')}
        total=delta(range(1024))
        assert all(total[k]==expected[k]for k in total)
        score=total['win_up']-total['win_down']
        result={}
        for k in ('other','group'):
            labels=sorted({q[k] for q in all_rows})
            diffs={name:delta([i for i,q in enumerate(all_rows) if q[k]==name])for name in labels}
            net={label:row['win_up']-row['win_down']for label,row in diffs.items()}
            assert sum(net.values())==score
            result[k]=dict(net=net,up=sum(v>0 for v in net.values()),down=sum(v<0 for v in net.values()),
               unchanged=sum(v==0 for v in net.values()),omit_min=score-max(net.values()),omit_max=score-min(net.values()))
        for key,fn in [('unseen',lambda q:q['group']=='blind'),('other_cash',lambda q:q['cash']!=4000),
                       ('cash4000',lambda q:q['cash']==4000),('middle',lambda q:4000<q['cash']<50000)]:
            result[key]=delta([i for i,q in enumerate(all_rows)if fn(q)])
        review.append(dict(source=base,candidate=test,overall=total,**result))
    pace={}
    for k,games in out.items():
        pace[k]={}
        for t in (60,120,180,300,600,900):
            stat=Counter(z['result']for z in games if z['seconds']<=t)
            pace[k][str(t)]={n:stat[n]for n in proof10.POINTS}
        assert sum(pace[k]['900'].values())==1024
    summary=dict(study=digest(P/'study.json'),wiring=digest(wire.P/'contrasts.json'),blind=digest(wire.BASE/'decision.json'),
                 checks=review,pace=pace)
    lock(P/'stability.json',summary)
    for q in review:print('Concentration',q['source'],q['candidate'],q['other']['omit_min'],q['unseen'],flush=True)

if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and __debug__
    if 'play'in sys.argv:play()
    if 'check'in sys.argv:compare(True)
    if 'groups'in sys.argv:joined()
