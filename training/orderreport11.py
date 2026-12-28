"""Audit intervention, payment, subsequent field events and paired end states."""
import csv,io,json,os,sys,statistics
from collections import Counter
from pathlib import Path
import lab,proof10,order11,orderfarm11 as farm,orderfit11 as fit
from chronotest10 import ROOT,digest,read,lock
from chronoreport10 import FOLDER,save
from findings10 import decision,frac,hold
DEV,TEST=farm.DEV,farm.TEST
ARM={'original':'原单','fixed':'固定偏好','masked':'屏蔽直接敌情','conditional':'完整输入'}
TITLE={'keep':'保留原单','line':'替换战斗兵','engineer':'工程师先出','skip':'没有窗口',
       'Rifle':'步枪兵','Rocket':'火箭兵','Engineer':'工程师'}
from orderstats11 import slim,clear,calculate

def audited():
    methods=fit.sealed()
    cases=read(TEST/'cases.json')
    verified=read(TEST/'verified.json')
    stats=read(TEST/'evidence.json')
    assert list(methods)==stats['schedule']['order'] and len(cases)==768
    assert len(verified)==stats['schedule']['checked_replays']==len(cases)*len(methods)
    assert len(cases)==len({farm.c.repeat.key(q)for q in cases})
    assert not {farm.c.repeat.key(q)for q in cases}&{farm.c.repeat.key(q)for q in read(DEV/'cases.json')}
    net,shield=read(DEV/'network.json'),read(DEV/'masked.json')
    seen=order11.FEATURES.index('ever_seen')
    on_screen=order11.FEATURES.index('visible_count')
    out=[]
    for j,case in enumerate(cases):
        replies={}
        for i,(name,bot)in enumerate(methods.items()):
            spec,offer,item=farm.paired(TEST,j,i,verified,name)
            assert all(spec[k]==v for k,v in case.items()) and spec['bot']==bot
            if not i:base=offer
            assert name==spec['label'] and offer==base
            assert spec['side']==case['side']and not spec.get('rollout')
            if offer:
                expected=fit.choose(shield if name=='masked'else net,
                          'conditional'if name=='masked'else name,dict(offer=offer))
                assert item['chosen']==expected and offer['menu'][expected]==item['kind']
                assert item['actor']==offer['producer']
            replies[name]=item
        assert len({r['header']for r in replies.values()})==1
        assert len({r.get('prefix')for r in replies.values()})==1
        for label,a in replies.items():
            for other,b in replies.items():
                if a.get('chosen')==b.get('chosen'):
                    assert a['checksum']==b['checksum']and a['result']==b['result']and a['seconds']==b['seconds']
        light=('skip' if not base else 'visible' if base['x'][on_screen]else 'memory'if base['x'][seen]else 'none')
        out.append(dict(case=j,contact=light,offer=base,replies=replies))
    lock(TEST/'transactions.json',out)
    print('Same-prefix cases',len(out),'actual accepted',sum(len(x['replies']) for x in out if x['offer']),flush=True)
    return out

def publish_csv(rows,cases,arms):
    buf=io.StringIO(newline='')
    w=csv.writer(buf)
    w.writerow('case panel map faction foe_tag starting_cash side contact time barracks before after choice price free release_within_14 result seconds checksum header prefix replay_sha256'.split())
    for row,c in zip(rows,cases,strict=True):
        offer=row['offer']or {}
        for arm in arms:
            s=row['replies'][arm]
            w.writerow([row['case']+1,arm,c['map'],c['f'],c['other'],c['cash'],c['side'],row['contact'],
                offer.get('t'),offer.get('producer'),offer.get('menu',{}).get('keep'),s.get('kind'),s.get('chosen'),
                s.get('price'),offer.get('free'),s.get('arrival'),s['result'],s['seconds'],s['checksum'],
                s['header'],s.get('prefix'),s['sha']])
    save(FOLDER/'实单对照逐局.csv',buf.getvalue().encode('utf-8-sig'))
def run():
    rows=audited()
    proof=read(TEST/'evidence.json')
    cases=read(TEST/'cases.json')
    arms=proof['schedule']['order']
    report=calculate(rows,proof,arms,cases,read(DEV/'learned.json')['control'])
    report['source']={name:digest(TEST/(name+'.json')) for name in ('sealed','evidence','transactions','cases','verified')}
    lock(TEST/'decision.json',report)
    publish_csv(rows,cases,arms)
    print('Methods',[(k,hold(proof['overall']['methods'][k])) for k in arms],flush=True)
    print('Substitutions',report['changed'],'direct inputs',report['direct'],'pass',report['passed'],flush=True)
    for k,v in report['differences'].items():print(k,slim(v),flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and __debug__
    run()
