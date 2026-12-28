"""Select the cost of guard duty on observed incursion tactics, including aborted rushes."""
from panel8 import play,gauntlet,probe,sys
import random
def bench(seed):
    yield from list(gauntlet())[:12]
    r=random.Random(seed)
    for i in range(32):
        route=(2,1,2,4,3,0,1,5)[i%8]
        rival=probe(route=route,aim=r.randrange(2),delay=r.choice([0,7,17,28]),flank=r.choice([-1,0,1]),
            push=r.randrange(3),bold=r.choice([21,35,40]),lure=i%2,escort=r.randrange(2),sell=1,
            wing=r.randrange(3),switch=r.randint(82,167),stance=r.randrange(3))
        yield dict(map='strait' if i%7<4 else 'bay',f=r.choice(['seawall','gale']),side=i//2%2,rival=rival,
            cash=r.choice([4000,4000,4200,5530,6230,7130,11090,19670]),other='route'+str(route))
if __name__=='__main__':
    methods=['off:front2,escort2,watch'+str(i) for i in (0,2,3,4)]
    play(sys.argv[1],methods,list(bench(58210)),int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]))
