"""Position, economy and match outcomes of legal-seat development games.

Only summaries derived from arena jobs are used. No human replays or local
match folders are read. Post-treatment observations must never be interpreted
as randomised subgroups, so the headline filter uses only initial conditions.
"""
import json,csv,hashlib,io,argparse,sys
from pathlib import Path
from collections import Counter

RUN=Path(__file__).resolve().parent/'runs'
def read(p):return json.loads(p.read_bytes())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def first(items):return next(iter(items),None)

def middle_pad(file,side):
    """Both official maps currently have one deposit on the median line.
    A purchase or a rejected placement does not establish control. Scan
    order receipts, not intent, and never use these in a player's input."""
    key='enemy_' if side else ''
    with file.open('rb') as stream:
        header=json.loads(next(stream))
        grid=read(RUN.parent.parent/'arena/data'/(header['config']['map']+'.json'))
        targets=[u['pad']for u in grid['mines']if abs(u['pad'][0])<.01 and not u['sea']]
        if len(targets)!=1:return
        x,y=targets[0]
        for line in stream:
            if b'Refinery' not in line or b'place' not in line:continue
            turn=json.loads(line)
            if 'tick' not in turn:continue
            for entry,ack in zip(turn[key+'actions'],turn[key+'results'],strict=True):
                if entry.get('kind')!='Refinery' or entry['cmd']!='place' or not ack['ok']:continue
                a,b=entry['at']
                if (a-x)**2+(b-y)**2<2.25:return turn['tick']/20

def record(q,replay=None):
    if replay is None:replay=Path(q['job']['root'])/q['replay']
    log=q['intelligence']
    curve=q['curve']
    own=q['training']
    def event(name):return first(t[0] for t in log if len(t)>1 and t[1]==name)
    t300=next((row for row in curve if row[0]>=300),None)
    insufficient=0
    streak=0
    worst=0
    running=False
    for i,(t,a,b) in enumerate(curve):
        if i:
            prev,x,y=curve[i-1]
            if running and x[2]==0 and x[5]<650:
                insufficient+=t-prev
                streak+=t-prev
                worst=max(worst,streak)
            else:streak=0
        if a[2]:running=True
    # Credited receipts include station awards. Cash is the unspent balance.
    return dict(outcome=q['result'],duration=q['seconds'],checksum=q['checksum'],
        patrol=event('crossing-patrol'),held=event('crossing-held'),repelled=event('crossing-denied'),
        bypass=event('go-around'),guard=event('last-drill'),reserve=event('screen-pad'),
        occupied=q.get('milestones',{}).get('occupied_seats'),
        center=middle_pad(replay,q['job']['side']),pivot=event('turn-to-mine'),convoy=event('escort-truck'),
        hire=event('inner-worker'),recovered=event('restart-drill'),post=event('covered-engineer'),
        double=first(t for t,a,b in curve if a[2]>=2),
        triple=first(t for t,a,b in curve if a[2]>=3),
        tech=first(t for t,a,b in curve if a[6]>=2),
        garrison=first(row[0]for row in log if len(row)>2 and row[1]=='contact' and row[2]=='House'),
        gun=first(row[0]for row in log if len(row)>2 and row[1]=='contact' and row[2] in ('Turret','Bastion','Citadel')),
        factory=first(t for t,k,c in own if k=='Factory'),
        tank=first(t for t,k,c in own if k=='Tank'),
        infantry=sum(c for t,k,c in own if k in ('Rifle','Rocket')),
        dry=round(insufficient,2),longest=round(worst,2),
        earned300=t300[1][0] if t300 else None,earned=q['earned'][0],
        invalid=sum(q['bad'].values()))

def audit(name='landreview',partial=False):
    root=RUN/name
    plan=read(root/'design.json')
    setup=read(root/'panel.json')
    choices=read(root/'methods.json')
    rows=[]
    assert plan['steps'][0]==0
    assert len(choices)==len(plan['steps'])
    for k,job in enumerate(setup['panel']):
        paths=[root/'films'/f'v{m:02}_{k:04}.json' for m in range(len(choices))]
        if partial and not all(f.exists() for f in paths):continue
        matches=[]
        for file in paths:
            q=read(file)
            assert all(q['job'][x]==v for x,v in job.items())
            matches.append(record(q,file.parent/q['replay']))
        row=dict(number=k+1,group=plan['families'][k],bot=job['other'],side=job['side'],f=job['f'],ef=job['ef'],
                 cash=job['cash'],map=job['map'],variants=matches)
        rows.append(row)
    active=None
    if name=='landreview' and (RUN/'departure/course.json').exists():
        active=plan['steps'].index(read(RUN/'departure/course.json')['guard']>>15)
    if not partial:
        verdict=read(root/'paired.json')['all']
        for m,r in enumerate(verdict):
            result=Counter(row['variants'][m]['outcome'] for row in rows)
            assert all(result[x]==r[x]for x in ('win','draw','loss')) and len(rows)==r['n']
            assert sum(row['variants'][m]['invalid'] for row in rows)==r['invalid']
    return dict(steps=plan['steps'],chosen=active,seed=plan['seed'],ticks=setup['ticks'],limit=setup['limit'],
                rows=rows,study=name,methods_hash=sha(root/'methods.json'),panel_hash=sha(root/'panel.json'))

def workbook(data):
    f=io.StringIO(newline='')
    w=csv.writer(f)
    core=('number','group','bot','side','f','ef','cash','map')
    detail=list(data['rows'][0]['variants'][0])
    w.writerow([*core,'method','position_flags',*detail])
    for row in data['rows']:
        for i,(flags,r) in enumerate(zip(data['steps'],row['variants'])):
            w.writerow([*(row[k]for k in core),i,flags,*(r[k]for k in detail)])
    return f.getvalue().encode('utf-8-sig')

def show(data):
    n=len(data['rows'])
    print(n,'pairs','w/l/d, active, held, center, bypass, 2, 3, t2, tank, stuck, restart, invalid')
    for i,s in enumerate(data['steps']):
        rows=[a['variants'][i] for a in data['rows']]
        results=Counter(x['outcome']for x in rows)
        print(s,*(results[k] for k in ('win','loss','draw')),
              *(sum(x[k] is not None for x in rows) for k in ('patrol','held','center','bypass','double','triple','tech','tank')),
              sum(x['longest']>=40 for x in rows),sum(x['recovered'] is not None for x in rows),
              sum(x['invalid']for x in rows))

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('study',nargs='?',default='landreview')
    p.add_argument('--partial',action='store_true')
    p.add_argument('--csv',type=Path)
    args=p.parse_args()
    data=audit(args.study,args.partial)
    show(data)
    if args.csv:args.csv.write_bytes(workbook(data))
