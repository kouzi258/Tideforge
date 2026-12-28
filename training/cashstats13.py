"""Exact, paired calculations for lower versus higher cash. Python standard library."""
from collections import Counter
from math import comb
import proof10
ARMS=['nonNeural','navigation','industrial','auxiliary','shipped']
def flip(count):
    singles=count[1]+count[-1]
    doubles=count[2]+count[-2]
    distance=abs(sum(k*v for k,v in count.items()))
    if not distance:return 1.
    weights=[comb(singles,k)for k in range(singles+1)]
    limit=(singles+2*doubles-distance)//2
    hits=sum(comb(doubles,j)*sum(weights[:max(0,limit-2*j+1)])for j in range(doubles+1))
    return min(1.,2*hits/(1<<(singles+doubles)))

def bound(count,n):
    levels=[proof10.signed_range(count[1]+count[2],count[-1]+count[-2],n,.025),
            proof10.signed_range(count[2],count[-2],n,.025)]
    return [round(100*(x+y),6)for x,y in zip(*levels)]

def column(q,labels):
    return {k:dict(Counter(a[k]['result']for a in q))for k in labels}
def comparison(q,a,b):
    r=proof10.paired([v[a]for v in q],[v[b]for v in q],range(len(q)),False)
    return {k:r[k]for k in ('n','win_up','win_down','delta_win_pp','delta_score_pp',
                            'same_checksum','transition','fewer_losses')}
def family_check(rows):
    """Flip a whole schedule for one opponent together, 2^24 possible signs."""
    def gap(q):
        def v(d):return int(d['shipped']['result']=='win')-int(d['nonNeural']['result']=='win')
        return v(q['low'])-v(q['high'])
    allgroups=[sum(gap(q)for q in rows[i:i+16])for i in range(0,len(rows),16)]
    assert len(allgroups)==24
    dist=Counter({0:1})
    for g in allgroups:
        f=Counter()
        for x,w in dist.items():
            f[x+g]+=w
            f[x-g]+=w
        dist=f
    assert sum(dist.values())==2**24
    distance=abs(sum(allgroups))
    prob=sum(w for x,w in dist.items()if abs(x)>=distance)/2**24
    central=[q for q in rows if q['lo']>4000 and q['hi']<50000]
    return dict(low_end=sum(q['lo']==4000 for q in rows),high_end=sum(q['hi']==50000 for q in rows),
      blocks=allgroups,whole_group_p=prob,without_endpoints=len(central),middle_net=sum(gap(q)for q in central))
def paired(rows):
    assert len(rows)==384
    def delta(r):
        return int(r['shipped']['result']=='win')-int(r['nonNeural']['result']=='win')
    items=Counter(delta(x['low'])-delta(x['high'])for x in rows)
    n=len(rows)
    assert sum(items.values())==n
    p=flip(items)
    interval=bound(items,n)
    result=dict(n=n,sensitivity=family_check(rows),counts={str(k):items[k]for k in range(-2,3)},
         gap=round(100*sum(k*v for k,v in items.items())/n,6),p=p,ci95=interval,
         passed=interval[0]>0 and p<.05,bands={},details={})
    for key in ('low','high'):
        q=[z[key]for z in rows]
        main=comparison(q,ARMS[0],ARMS[-1])
        result['bands'][key]=dict(arms=column(q,[ARMS[0],ARMS[-1]]),change=main)
        detail=[v for v in q if ARMS[1]in v]
        assert len(detail)==192 and all(set(row)==set(ARMS) for row in detail)
        result['details'][key]=dict(arms=column(detail,ARMS),
           steps=[dict(prev=a,after=b,**comparison(detail,a,b))for a,b in zip(ARMS,ARMS[1:])])
    assert abs(result['bands']['low']['change']['delta_win_pp']-
        result['bands']['high']['change']['delta_win_pp']-result['gap'])<2e-6
    return result
def sanity():
    import itertools
    for a in range(6):
        for b in range(5):
            combos=[sum(p[:a])+2*sum(p[a:])for p in itertools.product((-1,1),repeat=a+b)]
            for n in range(a+1):
                for m in range(b+1):
                    c=Counter({1:n,-1:a-n,2:m,-2:b-m})
                    distance=abs(sum(k*v for k,v in c.items()))
                    assert flip(c)==sum(abs(v)>=distance for v in combos)/len(combos)
                    assert bound(c,14)[0]<=sum(k*v for k,v in c.items())*100/14+1.e-5<=bound(c,14)[1]+2.e-5
if __name__=='__main__':sanity()
