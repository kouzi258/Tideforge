"""Retest the long land front and compact map with multiple starting budgets and opposition."""
import sys,random,json
import lab,panel8

def routes(n=24,seed=974554):
    roster=('impossible_full','impossible_attack','Breaker','Phoenix')
    g=random.Random(seed)
    for i in range(n):
        foe=roster[i%4]
        money=(4000,g.randint(4600,7900),g.randint(8400,15600),g.randint(18700,28000),g.randint(31000,46000),50000)[i//4%6]
        f='seawall' if i<24 or i>=48 and i%2 else 'gale'
        yield dict(map='strait' if i<48 else 'bay',f=f,cash=money,rival=foe,other=foe,
            side=g.randrange(2) if foe in ('Breaker','Phoenix') else 0,ef=f if i%7==6 else lab.opposite(f))

def select(mode):
    if mode=='deep':
        return [x for i,x in enumerate(routes(48,874145)) if i<24 or i%4<2]
    if mode=='split':
        return [x for i,x in enumerate(routes(72)) if i<24 or i%4<2 and i>=48]
    if mode=='stalled':
        return [x for i,x in enumerate(routes(24))if i%4 in (0,1)]
    if mode=='port':
        return [x for i,x in enumerate(routes(72,3975750)) if i>47]
    if mode=='proof':
        return list(routes(72,753041))
    raise ValueError(mode)
if __name__=='__main__':
    name,mode,workers,ticks,limit=sys.argv[1:6]
    panel8.play(name,sys.argv[6:],select(mode),int(workers),int(ticks),int(limit))
