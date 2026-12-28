"""Equivalence of patrol lookup, in random fixtures and actual command replays."""
import time,os,json,types,tempfile,random,hashlib
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
import lab,operations,route10,warm10,confirm8
from chronotest10 import read,digest,R,ROOT
ORIGINAL=(operations.Operations.island,operations.Operations.search)
def compare():
    r=random.Random(820710)
    checks=moves=0
    elapsed=[0.,0.]
    with lab.tf.Env(exe=lab.EXE,ticks=2) as env:
        for m in ('bay','strait'):
            for f in ('gale','seawall'):
                state=env.reset(opponent='external',map=m,faction=f,starting_cash=13555)
                for s in (state,env.observe(1)):
                    a=operations.Operations()
                    b=operations.Operations()
                    b.island=types.MethodType(route10.island,b)
                    b.search=types.MethodType(route10.search,b)
                    a.prepare(s);b.prepare(s)
                    assert a.mainland==b.mainland and a.patrol==b.patrol
                    for _ in range(5000):
                        pt=[r.randint(-340,340)+r.choice([.5,r.random(),-.5,0])for _ in range(2)]
                        assert a.island(pt)==b.island(pt)
                        checks+=1
                    # Exercise every patrol point and ties along the connected edges.
                    for point in a.patrol:assert a.island(point)==b.island(point)
                    for i in range(710):
                        if i%5==0:
                            point=r.choice(a.patrol)
                            for seat in (a,b):
                                seat.assigned[point]=i/2+5
                                seat.checked[point]=i/2-370
                        uid=r.randrange(20)
                        u=dict(id=uid,at=[r.uniform(-242,242),r.uniform(-218,218)],
                          kind=r.choice(('Rocket','Rifle','Tank','Scout','Mortar','Gunship','Hauler')),
                          moving=i%3==1,engaged=i%11==0,order=r.choice(('hold','advance','move')))
                        state=dict(seconds=i/2)
                        got=[]
                        for k,seat in enumerate((a,b)):
                            start=time.perf_counter()
                            got.append(seat.search(state,u))
                            elapsed[k]+=time.perf_counter()-start
                        assert got[0]==got[1] and a.assigned==b.assigned and a.checked==b.checked and a.mission==b.mission,(m,f,i,got)
                        moves+=1
    return dict(points=checks,searches=moves,old=elapsed[0],fast=elapsed[1],speed=elapsed[0]/elapsed[1])
def match(spec):
    folder,i,j=spec
    src=R/folder/'films'
    q=read(src/f'v{i:02}_{j:04}.json')
    original=src/q['replay']
    with tempfile.TemporaryDirectory(prefix='speed-',dir=lab.HERE.parent/'build')as tmp:
        route10.install()
        faster=warm10.game(dict(q['job'],root=tmp,record=True))
        out=Path(tmp)/faster['replay']
        assert faster['checksum']==q['checksum']and faster['result']==q['result']
        assert digest(out)==digest(original),(spec,digest(out),digest(original))
        return dict(case=list(spec),ticks=round(q['seconds']*20),hash=digest(original),
               recorded=q['wall'],new=faster['wall'],checksum=faster['checksum'])
def test():
    assert os.getenv('TF_QUIET')=='1' and __debug__
    n=int(os.environ.get('TF_WORKERS',2))
    perf=compare()
    print('micro',perf,flush=True)
    jobs=[('behind',3,7),('behind',2,7),('lead',2,5),('lead',1,11)]
    jobs+=[('',mode,j)for mode in (6,7,8)for j in (8,51,53,57)]
    with ProcessPoolExecutor(max_workers=n)as pool:rows=list(pool.map(match,jobs))
    root=ROOT/'route10'
    root.mkdir(parents=True,exist_ok=True)
    total=sum(x['ticks']for x in rows)
    confirm8.write(root/'proof.json',dict(source=digest(Path(route10.__file__)),
        original=digest(Path(operations.__file__)),check=digest(Path(__file__)),total=total,performance=perf,rows=rows))
    print('Exact journals',len(rows),total,'ticks',flush=True)
if __name__=='__main__':test()
