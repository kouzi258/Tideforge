"""Learn when committing scarce ore income changes the final result."""
import json,hashlib,os,sys,random
from pathlib import Path
from collections import Counter
import lab,Helm,investment,options8,develop8,switch8,panel8,turning
from elites import dump
RUN=lab.HERE/'runs'
ARMS=investment.ARMS
VALUE=dict(win=1,loss=-1,draw=0)

class Bot(Helm.Bot):
    def __init__(self,branch,**params):
        super().__init__(investment_mode=branch,**params)
        self.reason=[]
    def choose_investment(self,x,model):
        if self.reason:raise RuntimeError('duplicate first decision')
        self.reason.append([self.now,'normal',x])
        return self.investment_mode

def read(path):return json.loads(path.read_bytes())

def cases(seed,n):
    r=random.Random(seed+193)
    for i,row in enumerate(switch8.draft(seed,n,'unused')):
        row.pop('model')
        if i%4==1:row['map']='strait'
        if i%6==3:row['f']='seawall'
        if i%9==0:row['cash']=r.randint(4000,5500)
        if i%10==1:row['ticks']=5
        row['limit']=r.choice((518,610,680))
        row['label']='Helm'
        yield row

def measure(r,base):
    score=VALUE[r['result']]-VALUE[base['result']]
    p=Counter(kind for t,kind,c in r['training'])
    effective=[k for t,k,uid in r['commissioned']if k in ('Tank','Scout','Siege','Gun','Bombard','Flak','Barrage','Interceptor','Gunship','Mariner','Seeker','Bomber','Cruiser','Carrier','Frigate','Sub','Cutter')]
    t=r['maneuvers'][0][0]
    return Counter({r['result']:1,'lift':score,'better':int(score>0),'worse':int(score<0),
             'opened':int(any(e[1]=='invest'for e in r['shifts'])),
             'different':int(r['checksum']!=base['checksum']),
             'second':int(p['Refinery']>=2),'trucks_lost':int('worker_loss' in r['milestones']),
             'pilot':int('Gunship' in effective),'mobile':int(bool(effective)),
             'new_line':int(bool(set(p)&{'Factory','Airfield','Shipyard'})),
             'failed':sum(r['bad'].values()),'followup_time':int(r['seconds']-t>105)})

def run(name='invoices',actor='exp8/hg.json:evade3,sentry1,sale2',seed=77082137,size=336):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    target=develop8.freeze(name)
    root=target/'films'
    board=list(cases(int(seed),int(size)))
    inputs={k:develop8.digest(lab.HERE/(k+'.py')) for k in
        ('lab','invoices8','switch8','panel8','turning','challenger','lineup','raider8','march8','brigade','maneuver','elites')}
    params=panel8.variants(actor)['params']
    lock=dict(inputs=inputs,board=board,actor=actor,arms=list(ARMS))
    if (target/'course.json').exists():assert read(target/'course.json')==lock
    else:dump(target,'course.json',lock)
    def job(i,k):
        return dict(root=str(root),tag=f'b{i:04}_{k}',bot=dict(module='invoices8',
                    params=dict(params,branch=ARMS[k])),**board[i])
    groups=[]
    summary={arm:Counter()for arm in ARMS}
    for pos in range(0,len(board),24):
        idx=range(pos,min(len(board),pos+24))
        base=lab.series([job(i,0)for i in idx],2,False)
        active=[(i,r)for i,r in zip(idx,base) if r['maneuvers']]
        arms=lab.series([job(i,k)for i,r in active for k in range(1,len(ARMS))],2,False)if active else []
        lookup={r['job']['tag']:r for r in base+arms}
        for i,q in active:
            tags=[f'b{i:04}_{k}'for k in range(len(ARMS))]
            records=[lookup[t]for t in tags]
            t=round(q['maneuvers'][0][0]*20)
            assert all(r['maneuvers']==q['maneuvers']for r in records)
            assert len({turning.prefix_hash(root/r['replay'],t)for r in records})==1
            for arm,r in zip(ARMS,records):
                summary[arm].update(measure(r,q))
            groups.append(tags)
        dump(target,'groups.json',groups)
        dump(target,'summary.json',summary)
        print(pos+len(idx),len(groups),{k:(v['lift'],v['opened'],v['mobile'])for k,v in summary.items()},flush=True)
    return target

def fit(source='invoices',name='bursar'):
    import industry_fit8 as fit8,blend8
    def portable(model,x):
        return options8.scores(model,x,investment.ARMS,investment.FEATURES)
    def split(samples):
        # Fixed genomes do not cross folds, including mirrors. Opening money
        # varies inside each fold, rather than labeling it a novel opponent.
        keys={r['opponent']for r in samples}
        keyorder=sorted(keys,key=lambda k:hashlib.sha256(k.encode()).hexdigest())
        bins=[[]for _ in range(5)]
        counts=Counter(s['opponent']for s in samples)
        for k in sorted(keyorder,key=lambda k:-counts[k]):
            min(bins,key=len).extend(i for i,r in enumerate(samples) if r['opponent']==k)
        assert all(bins)
        return bins
    fit8.ARMS,fit8.FEATURES,fit8.scores,fit8.partition=ARMS,investment.FEATURES,portable,split
    fit8.main(name,[source])
    model=read(RUN/source/'course.json')['actor'].split(':')[0]
    blend8.create(RUN/name,'actor',actor=model,industry=None,expedition=None,navigation=None,
                  comeback=None,investment=name)
if __name__=='__main__':
    root=run(*sys.argv[1:])
    fit(root.name)
