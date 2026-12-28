"""Four rounds of MAP-Elites. New simulated 0.1 s prefixes for the learner."""
import os,json,random,sys,time
from pathlib import Path
from collections import Counter
import lab,regatta8 as reg,turn10,proof10,league8
import fast10
fast10.use()
from chronotest10 import read,digest,lock,ROOT,inventory
import recheck10 as repeat
SEED=85371291
TRIAL=ROOT/'pool10'
FIELDS=[
 ('strait','seawall','gale',4000,0,'shipped'),
 ('bay','gale','seawall',4000,1,'off'),
 ('bay','seawall','gale',6740,1,'shipped:no-ppo'),
 ('strait','gale','gale',12347,0,'shipped'),
 ('bay','gale','seawall',22651,0,'shipped'),
 ('strait','seawall','seawall',46219,1,'off')]
PROGS=('fast10','route10','lab','pool10','elites','league8','turncoat8','regatta8','soundings8','turn10','recheck10','chronotest10','panel8','march8')
WAVES,BATCH=4,16
def seed_pool():
    return read(ROOT/'regatta/archive.json')
def fingerprint():
    return dict(seed=SEED,fields=FIELDS,waves=WAVES,batch=BATCH,limit=900,ticks=2,engine=digest(Path(lab.EXE)),patrol=fast10.runtime(),
       source={k:digest(lab.HERE/(k+'.py')) for k in PROGS},bots=inventory(lab.ARENA/'bots'),
       data=inventory(lab.ARENA/'data','*.json'),sdk=inventory(lab.ARENA/'sdk'),
       ancestry=digest(ROOT/'regatta/archive.json'),previous=digest(ROOT/'recheck10/panel.json'))
def breed(stage,archive,old,used):
    r=random.Random(SEED+stage*1210789)
    previous=sorted(old.values(),key=lambda q:(-q['quality'],q['id']))
    batch=[]
    for i in range(BATCH):
        uid=stage*BATCH+i
        while True:
            source='cross'
            if i<3 or not stage and i<8:
                elite=r.choice(previous[:18])
                gene=league8.mutate(elite['gene'],r)
                parents=['regatta-'+str(elite['id'])]
                source='mutant'
            elif not stage or i>=BATCH-3:
                gene={k:r.choice(v)for k,v in reg.SPACE.items()}
                parents=[]
                source='new'
            else:
                gene,parents=reg.child(r,uid,archive)
                if not parents:source='new'
            token=proof10.token(gene)
            if token not in used:break
        used.add(token)
        batch.append(dict(id=uid,wave=stage,source=source,gene=gene,parents=parents))
    return batch
def jobs(batch):
    for player in batch:
        for j,(m,f,ef,cash,side,style) in enumerate(FIELDS):
            yield dict(root=str(TRIAL/'films'),tag='wave%03d_%02d'%(player['id'],j),
                       map=m,f=f,ef=ef,side=side,cash=cash,
                       bot=dict(module='turncoat8',params=player['gene']),label='Adaptive',
                       rival=repeat.chrono.controller(style),other=style,ticks=2,limit=900,
                       record=True,metrics=True,archive=True)
def branch(row,flip):
    src=row['job']
    cfg=dict(map=src['map'],cash=src['cash'],side=1-src['side'] if flip else src['side'],
             f=src['ef' if flip else 'f'],ef=src['f' if flip else 'ef'],
             rival=src['bot'if flip else 'rival'],other=src['label' if flip else 'other'],
             overture=src['rival' if flip else 'bot'],source=src['tag'],movie=row['replay'])
    for t,a,b in row['curve']:
        if not 70<=t<=223 or t>=row['seconds'] or min(a[3],b[3])<1:continue
        if flip:a,b=b,a
        if not (turn10.ahead(a,b) or turn10.ahead(b,a)):continue
        return dict(**cfg,turnover=t,position=[t,a,b],severity='ahead' if turn10.ahead(a,b) else 'deficit')
def run():
    assert os.getenv('TF_QUIET')=='1' and not os.getenv('TF_TRAIN_FREEZE')and __debug__
    assert (ROOT/'recheck10/evidence.json').exists()
    n=int(os.getenv('TF_WORKERS',2))
    lock(TRIAL/'lock.json',fingerprint())
    old=seed_pool()
    used={proof10.token(q['gene'])for q in old.values()}
    used.update(proof10.token(z['rival']['params'])for z in read(ROOT/'recheck10/panel.json')['panel'] if z['other']=='pivot')
    archive={}
    summary=[]
    prefixes=[]
    for stage in range(WAVES):
        now=time.monotonic()
        batch=breed(stage,archive,old,used)
        lock(TRIAL/f'draw{stage}.json',batch)
        tasks=sorted(jobs(batch),key=lambda z:(z['cash'],z['map']),reverse=True)
        result=lab.series(tasks,n,False)
        for row in result:
            for flip in (False,True):
                taken=branch(row,flip)
                if taken:prefixes.append(taken)
        better=0
        for i,member in enumerate(batch):
            k=len(FIELDS)
            rows=result[i*k:(i+1)*k]
            assert len(rows)==k and all(t['job']['bot']['params']==member['gene'] for t in rows)
            cell,behavior=reg.profile(rows)
            score=reg.rating(rows)
            member.update(cell=cell,behavior=behavior,quality=score,
                          results=[x['result']for x in rows],refused=sum(sum(x['bad'].values())for x in rows))
            if cell not in archive or score>archive[cell]['quality']:
                better+=int(cell in archive)
                archive[cell]=member
        lock(TRIAL/f'members{stage}.json',batch)
        lock(TRIAL/f'elites{stage}.json',archive)
        summary.append(dict(wave=stage+1,n=len(result),cells=len(archive),replacements=better,
                   generation_wins=sum(v['result']=='win'for v in result),best=max(x['quality']for x in archive.values()),
                   severity=dict(Counter(q['severity']for q in prefixes))))
        print(summary[-1],'elapsed',round(time.monotonic()-now,1),flush=True)
    lock(TRIAL/'lock.json',fingerprint())
    lock(TRIAL/'prefixes.json',prefixes)
    lock(TRIAL/'archive.json',archive)
    lock(TRIAL/'history.json',summary)
if __name__=='__main__':run()
