"""Opportunity cost trials. Public cases plus fresh funding and sides.
The three interventions can be switched independently. No hold-out ids here."""
import random,sys
import lab,panel8,openings
def profile(seed=9132103,n=48):
    rng=random.Random(seed)
    shapes=[('bay','seawall'),('strait','seawall'),('bay','gale'),('strait','gale')]
    for i in (20,23,68,71,92,95,16,19,40,43,88,91):
        p=openings.panel(i)
        yield dict(**p,other=p['rival'])
    for i in range(n-12):
        m,f=shapes[(i//4)%6%4]
        enemy=lab.opposite(f) if rng.random()<.72 else f
        foe=['impossible_full','impossible_attack','Breaker','Phoenix'][i%4]
        yield dict(map=m,f=f,ef=enemy,cash=rng.randint(14500,49999),
                   side=(rng.randrange(2) if foe in ('Breaker','Phoenix') else 0),
                   other=foe,rival=foe)
if __name__=='__main__':
    name,n,seed,j,ticks,limit=sys.argv[1:7]
    panel8.play(name,sys.argv[7:],list(profile(int(seed),int(n)))[:int(n)],int(j),int(ticks),int(limit))
