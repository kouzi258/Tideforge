"""Run before discovery. Exercise all new modules in a scratch directory.
No observations, pseudo games or synthetic weights go into the training set.
"""
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
import os,tempfile,statistics,random
import lab,circuit10 as c,pilot10,branches10 as b,eco10,preference10,train10,proof10,fast10
from chronotest10 import read,digest,ROOT

def fixture(j):
    case,arm,when=j
    ctl=c.controller
    if arm=='noop':bot=ctl('combine10')
    elif arm=='guide':bot=ctl('pilot10',trial='current',when=when,diagnostic=True)
    elif arm=='all':
        bot=ctl('combine10',trial='prospect',when=when,diagnostic=True,bridge=True,house_guard=True,drop_guard=True)
    else:bot=ctl('pilot10',trial=arm,when=when,diagnostic=True)
    with tempfile.TemporaryDirectory(dir=lab.HERE.parent/'build')as tmp:
        original=ROOT/'chronicle10/films'
        old=read(original/f'v07_{case:04}.json')
        job=dict(old['job'],root=tmp,bot=bot)
        if arm not in ('noop','guide'):job.update(limit=170)
        report=lab.game(job)
        if arm in ('noop','guide'):
            assert old['checksum']==report['checksum'] and digest(original/old['replay'])==digest(Path(tmp)/report['replay'])
        if arm=='all':
            assert b.option(report)['choice']=='prospect'
            assert list(eco10.windows(report))
        if arm not in ('noop','all'):
            choice=b.option(report)
            assert choice and choice['pilot']==when and len(choice['x'])==34,(case,arm,when,choice)
            return choice
        return dict(result=report['result'])

def main():
    assert os.getenv('TF_QUIET')=='1' and __debug__
    n=int(os.getenv('TF_WORKERS',2))
    source=train10.prepare()
    print('Verified expansion of release payload',len(source['w']),fast10.runtime(),flush=True)
    for q in c.sample(817, c.ROOTSET,8,set()):
        if isinstance(q['rival'],dict) or q['rival']not in lab.TIERS:lab.load_bot(q['rival'])
    eco10._check()
    print('All development opponents loaded',flush=True)
    folder=ROOT/'chronicle10/films'
    examples=[]
    for i in range(96):
        info=read(folder/f'v07_{i:04}.json')
        if 145<info['seconds']<215 and any(t[1]=='decision' and 112<=t[0]<160 for t in info['strategy']):
            examples.append(i)
    assert examples
    todo=[(examples[i%len(examples)],a,t)for i,t in enumerate(pilot10.BANDS)for a in ('noop','guide','all','screen','industry','recon')]
    with ProcessPoolExecutor(max_workers=n)as pool:res=list(pool.map(fixture,todo))
    y=[z for z in res if 'pilot'in z]
    assert len(y)==12
    rng=random.Random(919273)
    for k in pilot10.BANDS:
        # Shapes, standard-library precision, serialization, training code only.
        data=[dict(stage=k,x=[rng.random() for _ in range(34)],responses=[dict(points=rng.choice([-1,1,0])) for i in range(5)])for j in range(22)]
        m=preference10.ensemble(k,data,491,3)
        assert len(pilot10.estimate(m,data[0]['x']))==4
    print('Order checks, feature vectors and numerical tests passed',len(res),len(y))
if __name__=='__main__':main()
