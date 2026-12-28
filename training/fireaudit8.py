"""Count observed shells by shooter ID in the completed siegecamp replays.

Only the offline reader sees exact shooter IDs and landing points. No such
fields are exported to the controller or its training features. Counts are
lower bounds because the replay audit samples at four frames per second.
"""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import hashlib, json, os, subprocess, sys
from pathlib import Path
import lab
from elites import dump

def read(p):
    return json.loads(p.read_bytes())

def audit(task):
    directory,tag,role=task
    item=read(directory/'films'/(tag+'.json'))
    source=directory/'films'/item['replay']
    ref=hashlib.sha256(source.read_bytes()).hexdigest()
    dest=directory/'fire'/f'{tag}.json'
    if dest.is_file():
        past=read(dest)
        if ref==past['sha256'] and past['version']==1:return past
    enemy=1-item['job']['side']
    shells={}
    guns=set()
    t=None
    with subprocess.Popen([lab.EXE,'--replay-data',source,'world','5'],stdout=subprocess.PIPE)as proc:
        for line in proc.stdout:
            frame=json.loads(line)
            if frame.get('type')!='frame':continue
            t=frame['tick']
            guns.update(u['id']for u in frame['units']if u['side']==enemy and u['kind']=='Bombard')
            for shot in frame['shots']:
                if shot['side']!=enemy or shot['from']not in guns or shot['amount']<=0:continue
                key=(shot['from'],shot['time'],*shot['end'])
                shells.setdefault(key,dict(gun=shot['from'],seen=t,launch=round(shot['time'],2),
                                            flight=round(shot['flight'],3),target=shot['target']))
    if proc.returncode or t!=round(item['seconds']*20):
        raise RuntimeError(f'Incomplete world replay {tag}')
    record=dict(version=1,tag=tag,arm=role,ticks=t,sha256=ref,
        guns=sorted(guns),shots=list(shells.values()),alert=item['maneuvers'][1])
    dump(dest.parent,dest.name,record)
    return record

def main(name='siegecamp'):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    folder=lab.HERE/'runs'/name
    count=read(folder/'summary.json')['counts']
    cfg=read(folder/'course.json')
    todo=[]
    mapping={}
    for i,_ in enumerate(cfg['board']):
        for j,k in enumerate((3,27)):
            tag=f'g{i:03}_{k}'
            item=read(folder/'films'/(tag+'.json'))
            if not any(row[1]=='first-gun'for row in item['opposing_maneuvers']):continue
            # The interventions that produce the same end result still
            # get their own audit. Do not deduplicate by final checksum.
            todo.append((folder,tag,j))
    assert len(todo)==sum(q.get('ready',0)for q in count)
    (folder/'fire').mkdir(exist_ok=True)
    with ThreadPoolExecutor(max_workers=2)as pool:
        output=list(pool.map(audit,todo))
    totals=[Counter(),Counter()]
    for row in output:
        shots=row['shots']
        totals[row['arm']].update(dict(reviewed=1,live=int(bool(shots)),shots=len(shots),
            seen_guns=len(row['guns']),ticks=row['ticks']))
        if shots:mapping[row['tag']]=[shots[0]['launch'],len(shots),row['alert']]
    dump(folder,'fireproof.json',dict(totals=totals,first=mapping))
    print('Audited heavy artillery',len(output),totals,flush=True)

if __name__=='__main__':main(*sys.argv[1:])
