"""Small development scrimmages for the four built-in opponents.

Use with quiet8.py. Supply a different folder name per revision and set
TIDEFORGE_MCP to the appropriate build. These games are deliberately separate
from both the frozen experiment and the post-approval menu comparison.
The observer runs only when all the controllers have finished.
"""
import argparse, json, os, statistics, subprocess
from pathlib import Path
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import lab, confirm8, holdout8

TIERS=('practice','standard','hard','impossible')
def bot(book,**kw):
    if book.startswith('@'):
        return dict(module=book[1:],params=kw)
    if book[0].isupper() or book in ('rush','harbor','student'):
        return book
    return dict(module='gambit',params=dict(book=book,**kw))

def deck():
    # A range of attack strengths. Vary cash, route, side and map independently
    # of the defender. Cover all four opening draws for both new factions.
    scripts=[
        ('raid',4000,dict(start=7,lane=9)), ('air',4000,dict(start=10,lane=-10)),
        ('Roller',4000,{}), ('take',4000,dict(start=5,lane=7)),
        ('capture',5400,dict(start=6,lane=-12)), ('sapper',7660,dict(start=9)),
        ('@harriers8',8460,dict(strength=2,angle=1,power=1)),('armor',9150,dict(start=12,lane=14)),
        ('rush',12620,{}),('boom',13730,dict(start=32,home=1)),('Nomad',15800,{}),('infantry',18020,dict(start=10)),
        ('Breaker',24050,{}),('harbor',31150,{}),('air',40650,dict(start=14,lane=12)),('student',50000,{}),
        ('@harriers8',4000,dict(strength=1,angle=-1)),('wall',4000,dict(home=1)),
        ('Drifter',4000,{}),('assault',4000,dict(start=5,lane=-12)),
    ]
    configs=[]
    for i,(key,cash,kw) in enumerate(scripts):
        j=(i+i//4)%4
        f='seawall' if j<2 else 'gale'
        configs.append(dict(map='strait' if j%2 else 'bay',f=f,ef=lab.opposite(f),
                      side=0,record=True,ticks=10,limit=720,cash=cash,bot=bot(key,**kw),label=key.lstrip('@')))
    return configs

def audit(path):
    row=json.loads(path.read_bytes())
    j=row['job']
    film=path.parent/row['replay']
    with film.open(encoding='utf8') as f:
        header=json.loads(next(f))
    data=dict(case=j['tag'],rival=j['rival'],attacker=j['label'],cash=j['cash'],
              map=j['map'],native_faction=j['ef'],opening=header.get('native_plan',0),
              status={'win':'loss','loss':'win','draw':'draw'}[row['result']],
              seconds=row['seconds'],earned=row['earned'][1],enemy_earned=row['earned'][0],
              kills=row['kills'][1],losses=row['kills'][0],checksum=row['checksum'])
    peaks=Counter()
    dates={}
    start=[]
    end=None
    # Read the referee's verified replay. Visibility samples are 10 s apart
    # and should never be interpreted as the actual first contact time.
    with subprocess.Popen([lab.EXE,'--replay-data',str(film),'world','200'],stdout=subprocess.PIPE)as p:
        for raw in p.stdout:
            r=json.loads(raw)
            if r['type']=='end':end=r['record']['end']
            if r['type']!='frame':continue
            t=r['seconds']
            ready=[u for u in r['units'] if u['side']==1 and u['ready']]
            live=Counter(u['kind'] for u in ready)
            for k in ('Refinery','Hauler','Barracks','Factory','Airfield','Gunship','Rifle','Rocket','Mariner','Tank','Engineer'):
                peaks[k]=max(peaks[k],live[k])
            if t<=120:
                for u in ready:
                    if u['kind'] in ('Plant','Barracks','Refinery','Factory','Turret','Airfield','Academy') and u['kind'] not in start:
                        start.append(u['kind'])
            if live['Refinery']>=2 and live['Hauler']>=2:dates.setdefault('two_mines',t)
            if r['sides'][1]['technology']>=2:dates.setdefault('tech2',t)
            if r['sides'][1]['technology']==3:dates.setdefault('tech3',t)
            if any(u['side']==0 and u['kind'] in ('Base','MCV','Refinery','Hauler') and
                   1 in u['visible_to'] for u in r['units']):dates.setdefault('scouted',t)
            if t in (90,180,300):
                money=r['sides'][1]['economy']
                data[str(t)]=dict(cash=money['cash'],earned=money['earned'],mines=live['Refinery'],
                                  haulers=live['Hauler'],tech=r['sides'][1]['technology'])
        assert p.wait()==0 and end and end['checksum']==row['checksum'] and end['tick']==round(row['seconds']*20),j['tag']
    return dict(data,dates=dates,peaks=peaks,start=start)

def play(label):
    if os.getenv('TF_QUIET')!='1' or os.getenv('TF_TRAIN_FREEZE'):raise RuntimeError('Use quiet8.py')
    root=lab.HERE/'runs'/label
    films=root/'films'
    jobs=[dict(cfg,tag=f'case{i+1:02}-{name}',root=str(films),rival=name,other=name)
          for i,cfg in enumerate(deck())for name in TIERS]
    holdout8.lock(root/'design.json',dict(jobs=jobs,engine=confirm8.digest(Path(lab.EXE)),runner=confirm8.digest(Path(__file__))))
    lab.series(jobs,2)
    with ThreadPoolExecutor(max_workers=2)as pool:
        rows=list(pool.map(audit,[films/(j['tag']+'.json') for j in jobs]))
    confirm8.write(root/'records.json',rows)
    for name in TIERS:
        rr=[q for q in rows if q['rival']==name]
        print(name,Counter(q['status'] for q in rr),'mines',sum('two_mines'in q['dates']for q in rr),
              'T2',sum('tech2'in q['dates']for q in rr),'scouted by 120s',sum(q['dates'].get('scouted',721)<=120 for q in rr),
              'median net',statistics.median(q['earned']-q['enemy_earned']for q in rr),flush=True)
    print('Verified',len(rows),'games',sum(round(q['seconds']*20)for q in rows),'ticks',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('label')
    play(p.parse_args().label)
