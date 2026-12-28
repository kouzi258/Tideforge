"""Inspect terminal regions, force deployment and spending after a recorded game."""
from collections import Counter
from math import dist
from pathlib import Path
import lab,sys
from review8 import load
def who(us,seat):
    active=[v for v in us if v['side']==seat and not v.get('aboard')]
    c=Counter(v['kind'] for v in active)
    return ' '.join(k[:4]+(str(v) if v>1 else '')for k,v in c.items())
def show(p):
    q,g=load(p,200)
    seat=q['job']['side']
    print(p.stem,q['result'],q['earned'],q['kills'],q['bad'],q['seconds'])
    print('plans',Counter(v[2] for v in q['strategy'] if v[1]=='build'),'sales',q['sales'])
    for row in g:
        t=row['seconds']
        if t==0 or t%120 and row!=g[-1]:continue
        u=row['units']
        v=[a for a in u if a['side']==seat and not a.get('aboard')]
        spots=[a for a in u if a['side']==1-seat and a.get('keeps_in_play')]
        print(int(t),'cash',[x['economy']['cash'] for x in row['sides']],'targets',sum(seat in a['visible_to']for a in spots),len(spots),
            'engaged',sum(bool(a.get('engaged'))for a in v),'idle',sum(a.get('order')=='stop' and not a.get('keeps_in_play') for a in v),
            who(u,seat),'vs',who(u,1-seat))
    def show_units(s,selected):
        for a in selected:
            print(s,a['kind'],a['id'],','.join(str(round(x)) for x in a['at']),int(a['hp']),a.get('order',''),a.get('target',''),','.join(str(round(x))for x in a.get('dest',[])),bool(a.get('moving')))
    show_units('red',spots[:16]);show_units('me',[a for a in v if not a.get('keeps_in_play') or a['kind']=='MCV'][:22])
    print('last',q['strategy'][-4:],q['intelligence'][-4:])
if __name__=='__main__':
    for arg in sys.argv[1:]:show(lab.HERE/'runs'/(arg+'.json'))
