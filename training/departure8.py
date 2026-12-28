"""Independent opening test, after training and before any held-out game."""
from collections import Counter
from statistics import median
from pathlib import Path
import sys,os,random,json,argparse
import lab,panel8,develop8,contest8
from elites import dump
ROOT=lab.HERE/'runs'
SEED=71829627
OPTIONS=(0,8,16,32,48)
def load(p):return json.loads(p.read_bytes())

def entrants(parent):
    actor,_,flags=parent.partition(':')
    items=flags.split(',')
    index,= (i for i,k in enumerate(items)if k.startswith('portfolio'))
    flag=int(items[index][9:])
    assert 0<flag<8
    for option in OPTIONS:
        items[index]='portfolio'+str(flag|option)
        yield actor+':'+','.join(items)

def cases():
    # Reuse the family and seat design. Do not access the release panel.
    old=contest8.SEED['playoff']
    try:
        contest8.SEED['playoff']=SEED
        rows=list(contest8.cases('playoff'))
    finally:
        contest8.SEED['playoff']=old
    seen={contest8.identity(q)for tag in ('dock','mixed','playoff') for q in contest8.cases(tag)}
    rng=random.Random(SEED+7)
    bands=[(4000,4000),(4001,6419),(6420,7039),(7040,8199),
           (8200,11200),(11201,20800),(20801,49999),(50000,50000)]
    for block in range(12):
        amounts=[rng.randint(lo,hi)for lo,hi in bands]
        rng.shuffle(amounts)
        for j in range(8):
            row=rows[8*block+j]
            row['cash']=amounts[j]
            if contest8.identity(row) in seen:row['ef']=lab.opposite(row['ef'])
            while contest8.identity(row) in seen:
                row['cash']=rng.randint(4001,6419) if amounts[j]<6420 else rng.randint(8201,49999)
            seen.add(contest8.identity(row))
    return rows

def measure(rows,original):
    def early(game):
        return next((t for t,k,uid in game['commissioned']if k in ('Tank','Gunship')and t<=60),None)
    def ore(game):
        return next((k for t,k,c in game['training']if c),'')=='Refinery'
    q=[early(r)for r in rows]
    c=[early(r)for r in original]
    paired=[a-b for a,b in zip(q,c)if a is not None and b is not None]
    plans=Counter(e[2]for r in rows for e in r['strategy']if e[1]=='opening-lane')
    return dict(n=len(rows),mine=sum(map(ore,rows)),selected=dict(plans),
        orders=sum(any(t<=60 and k in ('Tank','Gunship')for t,k,cost in r['training'])for r in rows),
        ready=sum(t is not None for t in q),added=sum(a is not None and b is None for a,b in zip(q,c)),
        gone=sum(a is None and b is not None for a,b in zip(q,c)),paired=len(paired),
        seconds=round(median(paired),2)if paired else None,
        lost=sum(r['milestones'].get('worker_loss',9999)<=60 for r in rows))

def analyse(root):
    contest8.summary(root)
    methods=load(root/'methods.json')
    report=[]
    for i in range(len(methods)):
        rows=[load(root/'films'/f'v{i:02}_{j:04}.json')for j in range(96)]
        if not i:reference=rows
        report.append(measure(rows,reference))
        print('opening',i,report[-1],flush=True)
    dump(root,'arrival.json',report)
    return report

def validation(guard,source,root):
    # The lower flags were selected by initiative; position, industry and
    # mine responses require the later independent paired review as well.
    earlier=guard&32767
    assert source.count('safety63')==1 and earlier in (63,575,1599,2111,2623,3647,6207,6719,7743,14399,14911,15935,30783,31295,32319)
    if guard!=63:assert (ROOT/'landfall/results.json').is_file()
    if earlier&6144:
        assert source.replace('safety63','safety'+str(earlier)) in load(ROOT/'initiative/methods.json')
        assert (ROOT/'initiative/paired.json').is_file()
    if not guard>>15:return {}
    review=ROOT/'landreview'
    plan=load(review/'design.json')
    assert earlier==plan['base']==32319 and plan['mode']=='review' and len(plan['families'])==96
    slot=plan['steps'].index(guard>>15)
    method=source.replace('safety63','safety'+str(guard))
    assert method==load(review/'methods.json')[slot]
    assert load(review/'paired.json')['all'][slot]['n']==96
    assert len(list((review/'films').glob(f'v{slot:02}_*.json')))==96
    before=load(review/'snapshot.json')
    now=load(root/'snapshot.json')
    for section in ('engine','bots','sdk','data','weights'):
        assert before[section]==now[section],('review input changed',section)
    return {file:develop8.digest(review/file)for file in
            ('methods.json','panel.json','design.json','paired.json','snapshot.json','income.json')}

def play(name,source,ticks,guard=63):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    if (ROOT/'final8/lock.json').exists():raise RuntimeError('Already published')
    assert source in load(ROOT/'trialleague/methods.json')
    root=develop8.freeze(name)
    review=validation(guard,source,root)
    participants=list(entrants(source.replace('safety63','safety'+str(guard))))
    weights=source.split(':')[0]
    trials=cases()
    assert len(trials)==96 and participants[0].replace('safety'+str(guard),'safety63')==source
    inputs={k:develop8.digest(lab.HERE/(k+'.py')) for k in ('contest8','departure8','panel8','lab',
            'league8','fronts8','lineup','elites','maneuver','turncoat8','soundings8','raider8','challenger','brigade','march8')}
    lock=dict(mode='departure',seed=SEED,parent=source,guard=guard,code=inputs,weights={weights:develop8.digest(ROOT/weights)},ticks=ticks)
    if review:lock['review']=review
    if (root/'course.json').exists():assert load(root/'course.json')==lock
    else:dump(root,'course.json',lock)
    panel8.play(name,participants,trials,2,ticks,720)
    return analyse(root)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('name')
    p.add_argument('source')
    p.add_argument('--ticks',type=int,default=2,choices=(2,5,10))
    p.add_argument('--guard',type=int,default=63)
    args=p.parse_args()
    play(args.name,args.source,args.ticks,args.guard)
