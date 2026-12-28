"""Compare follow-up escort policies against raids, feints and ordinary play."""
import json,sys,os,random
from collections import Counter
import lab,panel8,breakwater8,develop8
from elites import dump

def decks(seed):
    # Re-use older 4,000 credit and mixed challenges, then add unseen
    # high/low cash, opposite seats and two-front pressure.
    yield from breakwater8.challenge(seed,64)
    r=random.Random(seed+1806)
    for i in range(32):
        k=['Scout','Feint','Power','TwoLines','Ground','Navy','Mirror','Pressure'][i%8]
        t=i//8
        f=['seawall','gale'][t%2]
        m=['bay','strait'][t//2]
        if k in ('Scout','Feint','TwoLines','Ground'):
            op=dict(module='raider8',params=dict(play={'Scout':'scout','Feint':'feint','TwoLines':'flank','Ground':'break'}[k],
                    delay=r.choice([0,0,12,25]),lure=1,escort=r.randrange(2),route=0 if k=='Scout' else r.randrange(1,3),
                    wing=r.choice([0,0,1]),switch=r.randint(72,166),flank=r.choice([-1,1]),push=r.randint(1,2),aim=0))
        elif k=='Navy':
            op=dict(module='soundings8',params=dict(mission=r.choice(['swarm','false_port','bluff','screen']),
                                                   stance=13,release=210,cover=1))
        elif k=='Mirror':op=dict(module='Helm',params=dict(model='off',steering=4))
        elif k=='Pressure':op=r.choice(['Breaker','Phoenix'])
        else:op='impossible_full' if t%2 else 'impossible_attack'
        yield dict(f=f,map=m,rival=op,other=k,ef=lab.opposite(f) if r.randrange(3) else f,
                   side=0 if k=='Power' else r.randrange(2),cash=r.choice([4000,4000,r.randint(4001,11680),r.randint(12700,30000)]))

def stats(name):
    root=lab.HERE/'runs'/name
    methods=json.loads((root/'methods.json').read_bytes())
    panel=json.loads((root/'panel.json').read_bytes())
    report=[]
    g=[[]for _ in methods]
    for idx in range(len(panel['panel'])):
        files=[root/'films'/f'v{i:02}_{idx:04}.json'for i in range(len(methods))]
        if not all(p.exists() for p in files):continue
        for group,path in zip(g,files):group.append(json.loads(path.read_bytes()))
    def opening(q):
        m=q['milestones']
        return [m.get('worker_loss',181),m.get('60s_earned'),m.get('120s_earned')]
    for name,rows in zip(methods,g):
        t=Counter();delta=[]
        for q,base in zip(rows,g[0]):
            t[q['result']]+=1
            t['orders']+=q.get('post_orders',0)
            t['active']+=bool(q.get('post_orders'))
            t['wounded']+=bool(q.get('post_hits'))
            t['invalid']+=sum(q['bad'].values())
            loss,a,b=opening(q)
            previous,c,d=opening(base)
            t['first_miner']+=bool('first_worker' in q['milestones'])
            t['lost_110']+=loss<=110
            t['lost_180']+=loss<=180
            if b!=None and d!=None:delta.append(b-d)
            t['saved_110']+=(loss>110>=previous)
            t['new_loss_110']+=(previous>110>=loss)
            t['changed']+=q['checksum']!=base['checksum']
        summary=dict(method=name,n=len(rows),counts=dict(t),common120=len(delta),
                     delta120=round(sum(delta)/len(delta),1) if delta else None)
        print(summary,flush=True)
        report.append(summary)
    dump(root,'escort.json',report)

def main():
    name=sys.argv[1]
    if len(sys.argv)>2:
        _,_,seed,n,workers,ticks,limit,actor=sys.argv
        choices=[actor+(':evade3,sentry' if ':' not in actor else ',sentry')+str(k)for k in range(4)]
        panel8.play(name,choices,list(decks(int(seed)))[:int(n)],int(workers),int(ticks),int(limit))
    stats(name)

if __name__=='__main__':main()
