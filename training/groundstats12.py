"""All score calculations from verified choices. Does not require NumPy."""
from collections import Counter
from statistics import mean
import proof10

def window(changes):
    # Both policies have a real observation at each included moment.
    keys=('original','conditional')
    common=[]
    for q in changes:
        x,y=[q['replies'][k]['steps']for k in keys]
        last=min(len(x),len(y))-1
        assert x[last][0]==y[last][0]
        common.append([x[last],y[last]])
    full=[v for v in common if v[0][0]==240]
    def stats(pairs):
        result={'n':len(pairs)}
        for i,key in enumerate(keys):
            data=[p[i]for p in pairs]
            result[key]=dict(present=sum(s[1]>0 for s in data),
                mean_hp=round(100*mean(r[1]for r in data),4)if data else None,
                outside=sum(s[1]>0 and s[4]>0 for s in data),
                forward=sum(s[1]>0 and s[3]>0 for s in data),
                back=sum(s[1]>0 and s[3]<0 for s in data))
        both=[p for p in pairs if p[0][1]>0 and p[1][1]>0]
        result['both']=len(both)
        result['progress_delta']=round(mean(y[3]-x[3]for x,y in both),5)if both else None
        return result
    nexts={}
    for k in keys:
        steps=[q['replies'][k].get('next_command')for q in changes]
        nexts[k]=dict(instant=sum(bool(r and r[0]==2)for r in steps),by_second=sum(bool(r and r[0]<=20)for r in steps))
    return dict(changed=len(changes),complete=stats(full),common=stats(common),short=len(common)-len(full),
        no_immediate_change=sum(q['replies']['original']['immediate']==q['replies']['conditional']['immediate']for q in changes),
        follow=nexts)

def calculate(rows,cases,arms,allocated):
    n=len(rows)
    assert n==len(cases)==len(allocated)==768
    assert arms in (['original','conditional'],['original','fixed','conditional'])
    col={k:[z['replies'][k]for z in rows]for k in arms}
    results={k:dict(Counter(r['result']for r in data))for k,data in col.items()}
    votes={k:dict(Counter(r['chosen']if q['offer']else 'skip' for q,r in zip(rows,data,strict=True)))for k,data in col.items()}
    pairs={}
    for i,a in enumerate(arms):
        for b in arms[i+1:]:
            pairs[a+'-'+b]=proof10.paired(col[a],col[b],range(n),False)
    base=pairs['original-conditional']
    fixed=pairs.get('fixed-conditional',base)
    def clear(q):return q['p_win']<.025 and q['win_ci95_pp'][0]>0
    def group(index):
        if not index:return None
        z=proof10.paired(col['original'],col['conditional'],index,False)
        return {k:z[k]for k in ('n','win_up','win_down','delta_win_pp','same_checksum')}
    active=[j for j,q in enumerate(rows)if q['offer']]
    changes=[q for q in rows if q['replies']['conditional']['chosen']!='keep']
    assert len(changes)>=n-base['same_checksum']
    support={'eligible':group(active),'towers':group([i for i in active if rows[i]['offer']['work']!='House']),
             'garrison':group([i for i in active if rows[i]['offer']['work']=='House'])}
    for x in (4000,50000):support[str(x)]=group([j for j,c in enumerate(cases)if c['cash']==x])
    runs=sum(len(set(a['index']for a in assignments.values()))for assignments in allocated)
    repeat={k:sum(x[k]['extra']for x in allocated)for k in arms}
    kinds=Counter(('skip' if not rows[i]['offer']else 'keep'if v['arm']=='keep'else 'changed')
                      for i,x in enumerate(allocated)for v in x.values()if v['extra'])
    assert sum(kinds.values())==sum(repeat.values())
    return dict(repeat_types=dict(kinds),arms=arms,cases=n,results=results,choices=votes,offers=len(active),changes=len(changes),
                treatments=Counter(q['offer']['kind']for q in changes),
                splits=support,pairs=pairs,passed=clear(base)and clear(fixed),window=window(changes),
                distinct=runs,checks=repeat,total=runs+sum(repeat.values()),reuse=len(arms)*n-runs)
