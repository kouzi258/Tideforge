"""Paired industrial opening probes on the public training opponents."""
import lab,openings,sys
from panel8 import play
from options8 import OPENINGS
def targeted():
    # Two sides of the bay, large field and limited funds. Include a few
    # richer flanks rather than tuning against a single lost replay.
    for i in (0,4,8,12,16,20,40,44,48,52,56,60,64,68,2,22,1,9,21,3,7,11,15,19,23,59):
        x=openings.panel(i)
        yield dict(**x,other=x['rival'])
if __name__=='__main__':
    opts=['off:front2,escort2,open-'+a for a in OPENINGS]
    play(sys.argv[1],opts,list(targeted()),int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]))
