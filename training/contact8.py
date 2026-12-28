"""After-action review of formation cohesion and siege casualties, separated from all play."""
import sys,lab
from collections import Counter
from math import dist
from review8 import load
def run(file):
    q,g=load(file,100)
    seat=q['job']['side']
    friendly=[u for u in g[0]['units']if u['side']==seat][0]['at']
    enemy=[u for u in g[0]['units']if u['side']==1-seat][0]['at']
    print(file,q['result'],q['earned'],q['kills'])
    for row in g:
        if row['seconds']%100:continue
        front=[u for u in row['units']if u['side']==seat and dist(u['at'],enemy)<68]
        red=[u for u in row['units']if u['side']==1-seat and u.get('keeps_in_play')]
        active=[u['kind'] for u in row['units']if u['side']==seat and 0<dist(u['at'],enemy)<104 and u.get("engaged")]
        print(int(row['seconds']),len(front),len(active),','.join(u['kind'][:3]+str(int(dist(u['at'],enemy))) for u in front[:9]),
            'vs',len(red),''.join(u['kind'][:2] for u in red[:12]),flush=True)
    prev={}
    for v in g:
        for u in v['units']:
            if u['side']!=seat or u['kind']not in ('Gun','Bombard','Barrage','Orbital','Cruiser','Carrier'):continue
            prev.setdefault(u['id'],[]).append((int(v['seconds']),u['kind'],round(dist(u['at'],enemy)),u.get('order','-'),int(u['hp']),round(u.get('cooldown',0)),int(u.get('kill_value',0))))
    for k,a in list(prev.items())[-10:]:
        print(k,a[0],a[-1],Counter(s[3]for s in a),flush=True)
if __name__=='__main__':
    for x in sys.argv[1:]:run(lab.HERE/'runs'/(x+'.json'))
