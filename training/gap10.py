"""Read-only, independent first-step and first-order audit. No training or tuning."""
from pathlib import Path
import json,statistics,collections,itertools,os,argparse
import lab,helm_net as net,confirm8,proof10
from chronotest10 import R,ROOT,read
GUIDES=(0.,.35,.7,1.,1.35,1.65)
def decide(logits):
    j=max(range(net.N_OUT),key=logits.__getitem__)
    return net.ACTIONS[j]
def inspect(env,job):
    side=job['side']
    fs=[job['f'],job['ef']]
    first=env.reset(map=job['map'],opponent='external' if not isinstance(job['rival'],str)or job['rival']not in lab.TIERS else job['rival'],
          faction=fs[side],enemy_faction=fs[1-side],limit_seconds=900,starting_cash=job['cash'],record=False)
    state=env.observe(1) if side else first
    bot=lab.load_bot(job['bot'])
    info={}
    def sample(x,v,s,prior):
        assert not info and s['tick']==0 and prior and abs(prior[2]-1.65)<1e-9
        base=net.forward(net.read_model(bot.model),x)
        assert net.with_prior(base,*prior)==v
        q=len(net.RECON)*len(net.SEA)
        score=[max(base[i:i+q])for i in range(0,len(base),q)]
        plans={str(w):decide(net.with_prior(base,*prior[:2],w)) for w in GUIDES}
        probs=net.probabilities(v)
        info.update(features=proof10.token(x),rule=net.MACRO[prior[0]],plans=plans,choice=decide(v),
              scores=[round(n,6) for n in score],pressure_edge=round(score[0]-max(score[1:]),6),
              pressure_probability=round(sum(probs[:q]),6),selected_probability=round(max(probs),6))
        return max(range(len(v)),key=v.__getitem__)
    bot.sample_policy=sample
    old=lab.botkit._query
    try:
        lab.botkit._query=lambda name,kwargs:getattr(env,name)(**kwargs,side=side)
        bot.act(state)
    finally:lab.botkit._query=old
    assert info
    return info

def accepted(step,side):
    key='enemy_' if side else ''
    orders=step.get(key+'actions',[])
    replies=step.get(key+'results',[])
    assert len(orders)==len(replies)
    return [v for v,r in zip(orders,replies) if r['ok']]
def diff(root,ref,cur):
    side=ref['job']['side']
    with (root/'films'/ref['replay']).open('rb')as a,(root/'films'/cur['replay']).open('rb')as b:
        next(a);next(b)
        for left,right in zip(a,b):
            old,new=json.loads(left),json.loads(right)
            if 'end'in old or 'end'in new:break
            assert old['tick']==new['tick']
            before=accepted(old,side)
            after=accepted(new,side)
            if before!=after:
                changes=[(x,y)for x,y in itertools.zip_longest(before,after)if x!=y]
                return dict(t=old['tick']/20,original=changes[0][0],changed=changes[0][1])
def run(root):
    names=read(root/'methods.json')
    source=read(root/'panel.json')['panel']
    proofs=read(root/'verified.json')
    methods=['off','shipped:no-ppo','shipped']
    rows=[]
    with lab.tf.Env(exe=lab.EXE,ticks=2) as env:
        for j,q in enumerate(source):
            vs=[]
            for m in methods:
                tag=f'v{names.index(m):02}_{j:04}'
                row=read(root/'films'/(tag+'.json'))
                assert proofs[tag]['checksum']==row['checksum']
                vs.append(row)
            full=vs[2]
            result=inspect(env,full['job'])
            first=next(x for x in full['strategy']if x[1]=='decision')
            assert first[0]==0 and first[2]==result['choice'],j
            comparison={m:diff(root,vs[i],full)for i,m in enumerate(methods[:2])}
            pay={m:full['training'][:1]!=vs[i]['training'][:1] for i,m in enumerate(methods[:2])}
            rows.append(dict(index=j+1,map=q['map'],cash=q['cash'],f=q['f'],ef=q['ef'],first_difference=comparison,
                             first_paid_changed=pay,**result))
    counts={str(t):dict(collections.Counter(r['plans'][str(t)].split('+')[0]for r in rows))for t in GUIDES}
    def summary(kind):
        t=[q['first_difference'][kind]['t']for q in rows if q['first_difference'][kind]]
        return dict(changed=len(t),first_tick=t.count(0),median=statistics.median(t)if t else None,
              first_paid_changed=sum(q['first_paid_changed'][kind]for q in rows))
    overview=dict(n=len(rows),first_accepted_order={k:summary(k)for k in methods[:2]},
                  first_macro=counts,median_pressure_probability=statistics.median(r['pressure_probability']for r in rows),
                  first_max_probability=statistics.median(r['selected_probability']for r in rows),
                  first_inputs=len(set(r['features']for r in rows)))
    previous=collections.Counter()
    for f in (ROOT/'matchplay/episodes').glob('*/*.json'):
        j=read(f)['job']
        previous['handoff' if 'overture'in j else 'standard',j['ticks']]+=1
    overview['previous_schedule']=[[*k,v]for k,v in sorted(previous.items())]
    print(overview,flush=True)
    confirm8.write(root/'action.json',dict(summary=overview,records=rows))
if __name__=='__main__':
    assert os.environ.get('TF_QUIET')=='1'
    parser=argparse.ArgumentParser()
    parser.add_argument('name',choices=['chronicle10','recheck10'])
    run(ROOT/parser.parse_args().name)
