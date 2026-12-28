"""Describe continuity beyond the registered terminal-hash handoff check."""
from collections import Counter
import hashlib,json,os,sys
from chronotest10 import ROOT,read,lock,digest
from recovery10 import P,R,OLD,ORDER,NEW

def sha(b):
    return hashlib.sha256(b).hexdigest()

def body(folder,tag,tick,stamps):
    p=folder/'films'
    item=read(p/(tag+'.json'))
    raw=(p/item['replay']).read_bytes()
    assert sha(raw)==stamps[folder][tag]['sha256']
    lines=raw.splitlines()
    cfg=json.loads(lines[0])
    cfg.pop('labels',None)
    end=json.loads(lines[-1])['end']
    assert end['checksum']==item['checksum'] and cfg['tick_rate']==20
    assert end['tick']>tick and tick%2==0
    lines=lines[1:-1]
    m=tick//2
    assert json.loads(lines[m])['tick']==tick
    return cfg,lines,end

def replay():
    panels=read(P/'panel.json')['panel']
    arms={p:read(p/'methods.json')for p in (OLD,P)}
    stamps={p:read(p/'verified.json')for p in (OLD,P,R)}
    rows=[]
    for j,q in enumerate(panels):
        tick=round(20*q['turnover'])
        root,original,ref=body(R,q['source'],tick,stamps)
        prefix=original[:tick//2]
        matches=[]
        for k in ORDER:
            p=P if k in NEW else OLD
            tag=f'v{arms[p].index(k):02}_{j:04}'
            head,copy,end=body(p,tag,tick,stamps)
            assert head==root and prefix==copy[:len(prefix)],(j,k)
            if k!='off':continue
            same=copy==original
            diff=None
            if not same:
                i=next(i for i,(x,y)in enumerate(zip(copy,original))if x!=y)
                x,y=json.loads(copy[i]),json.loads(original[i])
                assert x['tick']==y['tick']>=tick
                diff=dict(tick=x['tick'],columns=sorted(k for k in x if x[k]!=y[k]))
                assert set(diff['columns'])&{'actions','enemy_actions','ticks','states'}
            assert not same or ref==end
            matches.append(dict(case=j+1,source=q['source'],group=q['group'],start=tick,
                same=same,same_result=end['result']==ref['result'],same_hash=end['checksum']==ref['checksum'],
                first_changed=diff,original=sha(b'\n'.join(original)),restart=sha(b'\n'.join(copy)),
                prefix=sha(b'\n'.join(prefix))))
        assert len(matches)==1
        rows.append(matches[0])
    lock(P/'continuity.json',dict(rows=rows,study=digest(P/'contrasts.json'),
        verification={p.name:digest(p/'verified.json')for p in (OLD,P,R)}))

def check():
    data=read(P/'continuity.json')
    assert data['study']==digest(P/'contrasts.json')
    assert data['verification']=={p.name:digest(p/'verified.json')for p in (OLD,P,R)}
    rows=data['rows']
    panels=read(P/'panel.json')['panel']
    groups=read(P/'contrasts.json')['groups']
    assert len(rows)==len(panels)==128
    for j,(r,q)in enumerate(zip(rows,panels)):
        assert r['case']==j+1 and r['source']==q['source']and r['group']==q['group']
        assert r['start']==round(20*q['turnover'])and len(r['prefix'])==64
        assert r['same']==(r['original']==r['restart'])==(r['first_changed']is None)
        assert r['same']or r['first_changed']['tick']>=r['start']
        assert not r['same']or (r['same_hash']and r['same_result'])
    for group,g in groups.items():
        xr=[r for r in rows if r['group']==group]
        assert len(xr)==64 and sum(x['same_hash']for x in xr)==g['original_off_vs_restart']['same_checksum']
    stats={k:sum(r[k]for r in rows)for k in ('same','same_hash','same_result')}
    print('Five matched prefixes x 128. Restart comparison',stats,flush=True)
    return stats
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__
    replay()
    check()
