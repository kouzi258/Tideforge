"""Public, deterministic training panel. Scores are relative to the candidate seat."""
import argparse
import lab
from collections import Counter
CASH = (4000, 4400, 7000, 12000, 22500, 50000)
PAIRS = [('bay','seawall'),('strait','gale'),('bay','gale'),('strait','seawall')]
def panel(index):
    m,f=PAIRS[index%4]
    cash=CASH[index//4%len(CASH)]
    opp=('impossible_full','impossible_attack','Breaker','Phoenix')[index//24]
    return dict(map=m,f=f,cash=cash,rival=opp,side=(index//4+index)%2 if opp in ('Breaker','Phoenix') else 0)
def main():
    p=argparse.ArgumentParser()
    p.add_argument('name')
    p.add_argument('bot')
    p.add_argument('begin',type=int)
    p.add_argument('end',type=int)
    p.add_argument('--ticks',type=int,default=10)
    p.add_argument('--workers',type=int,default=6)
    p.add_argument('--limit',type=int,default=720)
    a=p.parse_args()
    out=lab.HERE/'runs'/a.name
    jobs=[dict(root=str(out),tag='base%03d'%i,bot=a.bot,ticks=a.ticks,limit=a.limit,metrics=True,**panel(i)) for i in range(a.begin,a.end)]
    print(Counter(r['result']for r in lab.series(jobs,a.workers)))
if __name__=='__main__':main()
