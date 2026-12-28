"""Breaking developed defences without knowing the rival's map position through fog."""
from panel8 import play
from openings import panel
import sys
def board():
    for i in (3,7,11,15,19,23,27,35,47,1,9,13,17,21,12,16,20,40,44,59,55,63,67,71):
        x=panel(i)
        yield dict(**x,other=x['rival'])
if __name__=='__main__':
    methods=['off:front2,escort2,watch2,open-auto,grow'+str(k)for k in (0,1,2,3,4,5)]
    play(sys.argv[1],methods,list(board()),int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]))
