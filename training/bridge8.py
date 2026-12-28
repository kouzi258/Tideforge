"""Stage the only base, protect it, or accept the raid.
Use the upper board as a diagnostic and score separately on new openings.
"""
import sys,os,random,json
from collections import Counter
import lab,Helm,panel8,develop8,turning
from elites import dump
ROOT=lab.HERE/'runs'
MODES=[6,8,9]
def read(p):return json.loads(p.read_bytes())

class Bot(Helm.Bot):
    def __init__(self,arm,**kw):
        super().__init__(steering=max(8,arm),**kw)
        self.arm=arm
        self.reason=[]
    def stage_raid(self,yard,plan):
        choice=super().stage_raid(yard,plan)
        if choice:
            self.reason.append([self.now,yard['id'],choice,round(self.estimate['bank']),
                  round(self.mobile_value),int(self.income),int(self.cash)])
        return choice if self.arm!=6 else None

def design(seed):
    yield from read(ROOT/'upper/panel.json')['panel']
    r=random.Random(seed)
    for i in range(64):
        k=i%8
        label=['impossible_full','impossible_attack','Breaker','Phoenix','Roller','harbor','arms','crossing'][k]
        rival=label
        if k==6:
            rival=dict(module='soundings8',params=dict(mission=r.choice(['bombard_coast','combined','false_port','decoy']),
                release=r.randrange(121,300),stance=r.randrange(10,70),cover=r.randrange(3)))
        if k==7:
            pool=list(read(ROOT/'crossing/archive.json').values())
            rival=dict(module='raider8',params=r.choice(pool)['gene'])
        f=('seawall','gale')[(i//8)%2]
        yield dict(f=f,ef=lab.opposite(f) if (i//8+k)%4 else f,
            map='bay' if (i//16+k)%3==0 else 'strait',
            cash=r.randint(*[(8100,17000),(17001,31000),(31001,50000)][(k+i//8)%3]),
            side=0 if k<2 else ((k+i//16)%2),other=label,rival=rival)
def measure(r,base):
    d=base['maneuvers']
    value=dict(loss=-1,win=1,draw=0)
    outcome=value[r['result']]-value[base['result']]
    c=Counter(n=1,better=int(outcome>0),worse=int(outcome<0),gain=outcome,
              changed=int(base['checksum']!=r['checksum']),trigger=int(bool(d)))
    c[r['result']]+=1
    if d:
        t,uid=d[0][:2]
        orders=[v for v in r['navigation'] if v[1]=='transfer' and v[0]>=t and v[3]==uid]
        c['exposed']+=int(any(v[2]in ('coast','gate') and v[0]<=t+60 for v in orders))
        c['staged']+=int(any(v[2] in ('forward','extend','support')and v[0]<=t+60 for v in orders))
        c['packed']+=int(bool(orders))
        c['lost']+=int(any(v[0]>=t and v[1]=='lost'and v[3]==uid for v in r['navigation']))
        c['resumed']+=int(any(v[0]>t and v[1]=='dock'and v[3]==uid for v in r['navigation']))
        c['replacement']+=sum(1 for v in r['training']if v[0]>=t and v[1]=='MCV')
    return c
def run(name='bridge',seed='19878331'):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    d=develop8.freeze(name)
    root=d/'films'
    panel=list(design(int(seed)))
    assert len(panel)==108
    spec=['exp8/hp.json:evade3,portfolio1,safety7','exp8/hg.json:evade3,resist-off,sentry1,site1']
    scripts={s:develop8.digest(lab.HERE/(s+'.py'))for s in ('bridge8','soundings8','lab','panel8',
                  'turning','raider8','brigade','maneuver','march8')}
    lock=dict(panel=panel,actors=spec,code=scripts)
    if (d/'config.json').exists():assert read(d/'config.json')==lock
    else:dump(d,'config.json',lock)
    def job(i,k):
        opts=panel8.variants(spec[int(i>=44)])['params']
        return dict(root=str(root),tag=f'r{k:02}_{i:04}',label='Helm',ticks=10,
            limit=730 if i<44 else 605,archive=True,record=True,metrics=True,
            bot=dict(module='bridge8',params=dict(arm=k,**opts)),**panel[i])
    totals={key:[Counter()for _ in MODES]for key in ['all','upper','new']}
    pairs={}
    for a,b in [(0,12),(12,28),(28,44),(44,60),(60,76),(76,92),(92,108)]:
        base=lab.series([job(i,6)for i in range(a,b)],2,False)
        jobs=[job(i,k) for i,x in enumerate(base,a) if x['maneuvers'] for k in MODES[1:]]
        tags={r['job']['tag']:r for r in lab.series(jobs,2,False)} if jobs else {}
        for i,x in enumerate(base,a):
            assert x['job']['tag']==f'r06_{i:04}'
            group='upper' if i<44 else 'new'
            rows=[tags.get(f'r{k:02}_{i:04}',x)for k in MODES]
            if x['maneuvers']:
                tick=round(x['maneuvers'][0][0]*20)
                assert all(v['maneuvers'][0]==x['maneuvers'][0]for v in rows)
                assert len({turning.prefix_hash(root/v['replay'],tick)for v in rows})==1
            for j,r in enumerate(rows):
                values=measure(r,x)
                totals['all'][j].update(values)
                totals[group][j].update(values)
            pairs[i]=[r['job']['tag']for r in rows]
        dump(d,'groups.json',pairs)
        dump(d,'summary.json',totals)
        print(b,totals['all'],flush=True)
if __name__=='__main__':run(*sys.argv[1:])
