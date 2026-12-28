"""Post-game omniscient review. Never imported in a bot."""
import json,sys,subprocess,lab
from pathlib import Path
from collections import Counter
from math import dist
def load(p,step=200):
    stat=json.loads(p.read_text('utf8'))
    path=p.parent/stat['replay']
    frames=[]
    with subprocess.Popen([lab.EXE,'--replay-data',path,'world',str(step)],stdout=subprocess.PIPE) as replay:
        for line in replay.stdout:
            row=json.loads(line)
            if row.get('type')=='frame':frames.append(row)
    if replay.returncode:raise ValueError(path)
    return stat,frames
def inspect(p,step=200):
    q,frames=load(p,step)
    seat=q['job'].get('side',0)
    print(p.stem,q['result'],q['seconds'],q['earned'],q['kills'])
    for f in frames:
        if f['seconds']<=30 or (f['seconds']%60 and f!=frames[-1]):continue
        ours=[x for x in f['units'] if x['side']==seat]
        theirs=[x for x in f['units'] if x['side']==1-seat]
        seen=sum(seat in u['visible_to'] for u in theirs if u.get('keeps_in_play'))
        buildings=[v for v in theirs if v.get('keeps_in_play')]
        military=[v for v in ours if v.get('order') and v['kind'] not in ('Hauler','Engineer','MCV','House') and not v.get('keeps_in_play')]
        idle=[x for x in military if x.get('order') in ('stop','hold') and not x.get('engaged')]
        print('%5.1f'%f['seconds'],f['sides'][seat]['economy']['cash'],len(ours),len(theirs),seen,len(buildings),len(military),len(idle),Counter(v['kind'] for v in idle).most_common(3),[v['kind'] for v in buildings][:6])
    for u in frames[-1]['units']:
        if u['side']==seat and (u.get('moving') or u.get('engaged')):continue
        if u['side']==seat and u.get('keeps_in_play') or u['side']<0:continue
        if u['side']!=seat and not u.get('keeps_in_play'):continue
        print('+' if u['side']==seat else '-',u['id'],u['kind'],list(map(round,u['at'])),u.get('order'),list(map(round,u.get('dest',[]))))
if __name__=='__main__':
    for p in sys.argv[1:]:inspect(lab.HERE/'runs'/(p+'.json'),200)
