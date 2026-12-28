"""Shared manifest and training-label checks for portable follow-up studies."""
from pathlib import Path
from collections import Counter
import lab,proof10
from chronotest10 import ROOT,read,digest,inventory

def runtime(full,referee=None):
    assert full['engine']==(referee or digest(Path(lab.EXE)))
    for name,h in full['source'].items():assert digest(lab.HERE/(name+'.py'))==h,name
    for name in ('bots','sdk','data'):
        for f,h in full[name].items():assert digest(lab.ARENA/name/f)==h,(name,f)
    for key,data in full['legacy'].items():
        assert inventory(ROOT/'chronicle10/players'/key)==data,key
    weight=digest(ROOT/'approved8/best.json')
    for name,cfg in full['tests'].items():
        if cfg['params']['model']=='shipped':assert full['weight_hash'][name]==weight,name

def matched(folder,arms,features,ground=False):
    record=read(folder/'samples.json')
    seal=read(folder/'frozen.json')
    design=seal['identity'if ground else 'source']
    runtime(design)
    assert record['frozen']==digest(folder/'frozen.json')
    assert record['verified']==digest(folder/'verified.json')
    assert record['schedule']==seal['sample']==digest(folder/'cases.json')
    assert record['n']==len(record['rows'])==len(read(folder/'cases.json'))==1152
    assert list(arms)==record['arms']and list(features)==record['features']
    seen=set()
    stamps=read(folder/'verified.json')
    tally=Counter()
    for j,r in enumerate(record['rows']):
        q=r['offer']
        names=set(q['menu'])if q else {'keep'}
        assert r['case']==j and set(r['replies'])==names and names<=set(arms)and 'keep'in names
        if ground:assert names==set(r['values'])
        if q:
            assert len(names)>=2 and len(q['x'])==len(features)
            tally.update(names)
        base=r['replies']['keep']
        for name,item in r['replies'].items():
            tag=f'v{arms.index(name):02}_{j:04}'
            if ground:
                assert item['tag']==tag
                if q:
                    assert item['steps'][0][0]==0 and item['steps'][0][1]>0 and item['steps'][0][2:4]==[0,0]
                    assert [x[0]for x in item['steps']]==[dt for dt in [0,2,*range(10,241,10)]
                            if q['tick']+dt<round(item['seconds']*20)]
                else:assert not item['steps']
            else:
                assert item['label']==name
                if q:assert item['kind']==q['menu'][name] and item['actor']==q['producer']
            assert tag not in seen and item.get('chosen','keep')==name
            seen.add(tag)
            v=stamps[tag]
            assert item['points']==proof10.POINTS[item['result']]
            assert item['checksum']==v['checksum']and item['sha']==v['sha256']
            assert round(item['seconds']*20)==v['ticks']and v['engine']==design['engine']
            assert item['header']==base['header']and item.get('prefix')==base.get('prefix')
    assert tally==record['slots']and len(stamps)==record['games']and seen==set(stamps)
