"""Inspect handoffs after games, sampling inventories from verified replays."""
import sys,lab,review8,json
from collections import Counter
from math import dist
def show(p):
    q,F=review8.load(lab.HERE/'runs'/(p+'.json'),200)
    j=q['job']
    t=j.get('turnover',0)
    print(p,q['result'],j['f'][:1]+j['map'][:1],j['cash'],t,q['seconds'],j['other'],flush=True)
    for i,f in enumerate(F):
        if f['seconds']<t-10 or f['seconds']>t+130 or (i%3 and f['seconds']>=t+20):continue
        u=[v for v in f['units'] if v['side']==j['side']]
        e=[v for v in f['units'] if v['side']==1-j['side']]
        econ=f['sides'][j['side']]['economy']
        h=[z for z in u if z.get('keeps_in_play') or z['kind']=='MCV']
        vision=[z for z in e if j['side'] in z['visible_to']]
        def key(z):
            code=z['kind']
            if z.get('queue'):code+='+'+str(z['queue'][0].get('kind','?'))
            if not z.get('ready',True):code+='*'
            if z['hp']<z['max_hp']*.6:code+='!'
            return code
        def group(xs):
            d=Counter(key(z) for z in xs)
            return ' '.join(k+(str(v) if v>1 else '')for k,v in d.items())
        print(int(f['seconds']),econ['cash'],group(u),'|',group([v for v in vision if h and min(dist(v['at'],z['at'])for z in h)<40]))
    print('sales',q['sales'])
if __name__=='__main__':
    for fn in sys.argv[1:]:show(fn)
