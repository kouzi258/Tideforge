"""Postgame diagnosis of damage incurred by a moving base."""
from collections import Counter
from math import dist
import lab,sys
from review8 import load
def read(p):
    q,g=load(p,40)
    seat=q['job']['side']
    print(p.stem,q['result'])
    prev=None
    for f in g:
        t=f['seconds']
        us=[u for u in f['units'] if u['side']==seat]
        b=next((u for u in us if u['kind']in ('Base','MCV')),None)
        if not b:
            if prev:print('lost',t)
            prev=None;continue
        z=[u for u in f['units']if u['side']==1-seat and seat in u['visible_to']and dist(u['at'],b['at'])<26]
        crew=sum(1 for u in us if 'order' in u and u['id']!=b['id'] and dist(u['at'],b['at'])<20)
        if not prev or b['kind']!=prev['kind'] or prev['hp']-b['hp']>30 or t%20==0 and b['kind']=='MCV':
            print(round(t),b['kind'],[round(v) for v in b['at']],int(b['hp']),b.get('order',''),[round(v)for v in b.get('dest',[])],crew,','.join(k[:4]+str(n) for k,n in Counter(u['kind']for u in z).items()))
        prev=b
if __name__=='__main__':
    for arg in sys.argv[1:]:read(lab.HERE/'runs'/(arg+'.json'))
