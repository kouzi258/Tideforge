"""Diagnose slow sieges at identical starting positions on both fronts."""
import sys
from panel8 import play
from economics8 import targeted
from openings import panel
def board():
    for i in (3,7,11,15,19,23,27,35,47,1,9,21,0,12,16,20,40,44,48,60,59,2,10,22):
        x=panel(i)
        yield dict(**x,other=x['rival'])
if __name__=='__main__':
    keys=['cap0','cap1','cap2','cap2,wave1','cap2,wave2']
    plans=['off:front2,escort2,watch2,open-secure,'+z for z in keys]
    play(sys.argv[1],plans,list(board()),int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]))
