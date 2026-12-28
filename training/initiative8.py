"""Expansion and conversion tests, split from the sealed release evaluation.

Search for strong rivals using equal cash, independently of any player's
history. Then vary seats, factions, cash and map for a paired intervention.
Archived difficult development games are clearly separated from new draws.
"""
from collections import Counter
from pathlib import Path
import json,os,random,sys,math
import lab,contest8,panel8,develop8
from elites import dump

ROOT=lab.HERE/'runs'
SEED=4728083
# Two public fields for the search, then a new draw against the survivors.
SEARCH=(('strait','gale',4500,0),('bay','seawall',14260,1))
OPTIONS=dict(exit_at=(0,0,0,18,36,48,63,86,126),shore=tuple(range(12)),watch=(0,1,1,2),
             doctrine=(0,1,2),stance=(0,1,2),sell=(0,1),paint=(0,1),push=(0,1,2),lure=(0,1))
BASES=(63,575,1599)
STEPS=(0,2048,6144,14336,30720)
N=112

def read(p):return json.loads(p.read_bytes())
def guard(src,flags):
    assert src.count('safety63')==1
    return src.replace('safety63','safety'+str(flags))

def stamp(name,source,flags):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    if (ROOT/'final8/lock.json').exists():raise RuntimeError('Already locked')
    assert source in read(ROOT/'trialleague/methods.json') and flags in BASES
    root=develop8.freeze(name)
    files={k:develop8.digest(lab.HERE/(k+'.py'))for k in (
        'initiative8','archipelago8','harriers8','sortie8','brigade','maneuver','lab','contest8','panel8','challenger','elites','march8')}
    actor=source.partition(':')[0]
    files[actor]=develop8.digest(ROOT/actor)
    lock=dict(mode=name,seed=SEED,source=source,baseline=flags,programs=files)
    if (root/'course.json').exists():assert read(root/'course.json')==lock
    else:dump(root,'course.json',lock)
    return root

def variation(randomizer,pool,i):
    r=randomizer
    if not pool or r.random()<.23:
        x={k:r.choice(values)for k,values in OPTIONS.items()}
        if i<8:
            x.update(exit_at=(0,0,0,0,18,36,48,86)[i],watch=i%3,shore=i,doctrine=i//3)
        return x,[]
    a,b=r.choices(list(pool.values()),k=2)
    mut=r.choice(list(OPTIONS))
    child={k:r.choice(values) if k==mut or r.random()<.15 else
            (a if r.random()<.72 else b)['gene'][k] for k,values in OPTIONS.items()}
    return child,[a['id'],b['id']]

def niche(rows):
    # Use actual in-game actions. A late planned escape with a dead yard is
    # not counted as a successful withdrawal.
    spent=Counter()
    for q in rows:
        for t,k,cost in q['training']:spent[k]+=cost
    relocate=sum(any(x[1]=='abandon'for x in q['maneuvers'])for q in rows)
    water=max(q['descriptors'].get('water_mcv',0) for q in rows)
    travel='withdraw' if relocate else 'coast' if water>8 else 'close'
    air=spent['Sam']+spent['Cutter']+spent['Skyguard']
    heavy=spent['Cruiser']+spent['Carrier']
    cell=(travel,'layered'if air>=2300 else 'guard'if air else 'open',
          'battery' if heavy else 'skirmish' if spent['Frigate'] else 'shore')
    stats=dict(moves=relocate,water=water,aa=air,heavy=heavy,skirmish=spent['Frigate'])
    return '/'.join(cell),stats

def rating(rows):
    value=0.
    for q in rows:
        a,b=q['earned']
        value+=contest8.OUTCOME[q['result']]+.08*(a-b)/(a+b+1)
        value+=.06*math.tanh((q['kills'][0]-q['kills'][1])/11)-.02*min(1,sum(q['bad'].values())/5)
    return round(value/len(rows),6)

def search(source,flags,name='breakwater-search'):
    root=stamp(name,source,flags)
    rival=panel8.variants(guard(source,flags))
    pool={};history=[];lineage=[];seen=set()
    r=random.Random(SEED)
    for wave in range(4):
        batch=[]
        while len(batch)<8:
            gene,parents=variation(r,pool,len(lineage))
            key=tuple(gene.items())
            if key in seen:continue
            seen.add(key)
            item=dict(id=len(lineage),wave=wave,gene=gene,parents=parents)
            lineage.append(item);batch.append(item)
        jobs=[]
        for entry in batch:
            for j,(terrain,faction,money,side) in enumerate(SEARCH):
                jobs.append(dict(root=str(root/'films'),tag=f"g{entry['id']:04}_{j}",
                    bot=dict(module='archipelago8',params=entry['gene']),rival=rival,map=terrain,
                    f=faction,ef=lab.opposite(faction),cash=money,side=side,label='Archipelago',
                    other='Helm',limit=540,ticks=10,archive=True,metrics=True,record=True))
        rows=lab.series(jobs,2,False)
        improved=0
        for i,item in enumerate(batch):
            group=rows[i*len(SEARCH):(i+1)*len(SEARCH)]
            assert len(group)==len(SEARCH) and all(q['job']['bot']['params']==item['gene']for q in group)
            key,detail=niche(group)
            item.update(cell=key,quality=rating(group),behavior=detail,results=[q['result'] for q in group])
            if key not in pool or pool[key]['quality']<item['quality']:
                improved+=int(key in pool)
                pool[key]=item
        history.append(dict(wave=wave,matches=len(lineage)*len(SEARCH),occupied=len(pool),
                    improvements=improved,outcomes=dict(Counter(q['result'] for q in rows)),
                    best=max(x['quality']for x in pool.values())))
        for key,items in [('genes',lineage),('archive',pool),('history',history)]:dump(root,key+'.json',items)
        print(history[-1],flush=True)
    return root

def serial_orders(q):
    # Explicit, conservative proxy: four consecutive, spaced replacement
    # orders in 240 s with no simultaneous mine, research or fleet project.
    # This does not infer aircraft deaths from purchases.
    sequence=[]
    pauses={'Refinery','Shipyard','Academy','Lab','Cruiser','Gun','Bombard','Carrier','Factory','Orbital'}
    for t,k,cost in q['training']:
        if k in pauses:sequence=[]
        if k!='Gunship':continue
        if sequence and (t-sequence[-1]<21 or t-sequence[-1]>100):sequence=[]
        sequence=[s for s in sequence if t-s<=240]+[t]
        if len(sequence)>=4:return True
    return False

def lead(q):
    return next((t for t,a,b in q['curve'] if 70<=t<=240 and a[2]>0 and
        a[0]>=b[0]-400 and (a[1]>b[1]+860 or b[2]<a[2] and a[1]>b[1]+200)),None)

def prospect(q):
    # These comparisons describe capital allocation, never an assertion
    # of causal effects during a match, nor labels given to a live agent.
    counts=Counter(k for t,k,c in q['training'])
    commissioned=Counter(k for t,k,uid in q['commissioned'])
    return dict(win=q['result']=='win',loss=q['result']=='loss',draw=q['result']=='draw',
        lead=lead(q) is not None,minutes=q['seconds']/60,refinery=q['metrics'].get('mines',0)>=2,
        second=any(a[2]>=2 for t,a,b in q['curve']),tech=any(a[6]>=2 for t,a,b in q['curve']),
        naval=bool(commissioned['Cruiser']+commissioned['Carrier']),serial=serial_orders(q),
        first_air=bool(counts['Gunship']),orders=counts['Gunship'],
        aircraft=commissioned['Gunship'],first_loss='worker_loss'in q['milestones'],
        relief=any(x[1]=='local-response' for x in q['intelligence']),
        upkeep=any(x[1]=='upkeep-stop' for x in q['intelligence']),
        salvage=any(x[1]=='deny-retake' for x in q['intelligence']),
        played=any(x[1]=='follow-through' for x in q['intelligence']),
        mission=any(x[1]=='flank-scout' for x in q['intelligence']),
        paid=any(x[1]=='order-paid' for x in q['intelligence']),bad=sum(q['bad'].values()),
        earned=q['earned'][0],net=contest8.OUTCOME[q['result']])

def reuse():
    # Rehearsal, not validation: these are intentionally biased toward
    # episodes where a previous version did not make good use of a lead.
    eligible={}
    for name,index in [('trialfront',2),('dockfinal8',3),('trialleague',0)]:
        rows=read(ROOT/name/'panel.json')['panel']
        for i,row in enumerate(rows):
            q=read(ROOT/name/'films'/f'v{index:02}_{i:04}.json')
            if not q['curve'] or q['seconds']<240 or row.get('turnover'):continue
            x=prospect(q)
            key=contest8.identity(row)
            score=7*x['serial']+4*x['lead']+2*x['first_air']+2*(not x['tech'])+2*(not x['refinery'])+int(x['loss'])
            candidate=(score,round(x['minutes'],4),name,i)
            if key not in eligible or eligible[key][0]<candidate:eligible[key]=candidate,row
    chosen=sorted(eligible.values(),key=lambda z:z[0],reverse=True)[:24]
    if len(chosen)<24:raise ValueError('Insufficient long training episodes')
    return [(dict(d),f'{grade[2]}/{grade[3]}')for grade,d in chosen]

def panel(pool):
    elite=sorted(read(pool/'archive.json').values(),key=lambda v:(-v['quality'],v['id']))
    rng=random.Random(SEED+9)
    old=reuse()
    cases=[q for q,k in old]
    tags=['rehearsal']*len(cases)
    origins=[k for q,k in old]
    for num in range(11):
        cash=[4000,rng.randint(4001,5260),rng.randint(5261,7375),rng.randint(7376,10000),
              rng.randint(10001,14400),rng.randint(14401,22500),rng.randint(22501,49000),50000]
        rng.shuffle(cash)
        for j in range(8):
            money=cash[j]
            f=('seawall','gale')[j//2%2]
            terrain=('bay','strait')[j%2]
            side=j//4
            ef=f if num%3==1 else lab.opposite(f)
            if num<4:
                feature=elite[(num*8+j)%len(elite)]
                rival=dict(module='archipelago8',params=feature['gene'])
                label='Rebase-'+str(feature['id']);tag='elite'
            elif num<6:
                gene={k:rng.choice(v)for k,v in OPTIONS.items()}
                gene.update(shore=rng.randrange(12),exit_at=0 if num==4 else rng.randint(27,83),watch=1+j%2)
                rival=dict(module='archipelago8',params=gene)
                label='Offshore-'+str(num*8+j);tag='new'
            elif num==6:
                rival=dict(module='challenger',params=dict(route=2 if j%2 else 1,aim=j//2%2,escort=1,push=1,paint=1))
                label='Entrance';tag='counter'
            elif num==7:
                rival=dict(module='challenger',params=dict(route=0,wing=1 if j%3 else 2,stance=1,push=1))
                label='EarlyAir';tag='counter'
            elif num==8:rival=label='Phoenix' if j%3 else 'Breaker';tag='counter'
            else:
                rival=dict(module='harriers8',params=dict(strength=1+j%3,angle=(j+num)%3-1,
                    power=num-9,paint=int(num==10),sell=j%2,stance=j%3,push=j//4))
                label='Harrier-'+str(num*8+j);tag='patrol'
            row=dict(f=f,ef=ef,map=terrain,side=side,cash=money,delay=0,other=label,rival=rival)
            used={contest8.identity(v) for v in cases}
            while contest8.identity(row) in used:
                row['cash']=rng.randint(4001,6000) if money<=6000 else rng.randint(22001,49999)
            cases.append(row)
            tags.append(tag);origins.append(label)
    assert len(cases)==N and len(set(map(contest8.identity,cases)))==N
    return cases,tags,origins

def first_change(a,b):
    if a['checksum']==b['checksum']:return min(a['seconds'],b['seconds'])
    def rows(q):
        with (Path(q['job']['root'])/q['replay']).open(encoding='utf8')as stream:
            next(stream)
            for line in stream:
                r=json.loads(line)
                if 'tick' not in r:return
                yield r
    key='enemy_actions' if a['job']['side']else 'actions'
    for v,w in zip(rows(a),rows(b)):
        assert v['tick']==w['tick']
        if v[key]!=w[key]:return v['tick']/20
        assert v['states']==w['states']
    raise AssertionError('Divergent state without different orders')

def analyse(root,tags):
    methods=read(root/'methods.json')
    games=[[read(root/'films'/f'v{j:02}_{i:04}.json')for i in range(N)]for j in range(len(methods))]
    detail=[[prospect(q) for q in group]for group in games]
    first=[min(first_change(games[0][i],row[i])for row in games[1:])for i in range(N)]
    entry=[lead(q)for q in games[0]]
    masks=dict(all=list(range(N)),fresh=[i for i,k in enumerate(tags) if k!='rehearsal'],
              common_lead=[i for i,t in enumerate(entry) if t is not None and t<=first[i]],
              block=[i for i,x in enumerate(detail[0]) if x['serial']])
    for tag in dict.fromkeys(tags):masks[tag]=[i for i,v in enumerate(tags) if v==tag]
    report={}
    for name,which in masks.items():
        if not which:continue
        samples=[[row[i]for i in which] for row in games]
        report[name]=[]
        for j,rows in enumerate(samples):
            scores=contest8.evaluate(rows,samples[0])
            data={k:round(sum(detail[j][i][k] for i in which),2) for k in detail[0][0]}
            report[name].append({**data,**scores})
        print(name,[(r['win'],r['loss'],r['draw'],r['refinery'],r['tech'],r['naval'],r['serial'],r['bad'])
                     for r in report[name]],flush=True)
    dump(root,'paired.json',report)
    dump(root,'analysis.json',dict(first=first,entry=entry,groups=masks,data=detail))
    return report

def run(source,flags,name='initiative'):
    corpus=search(source,flags)
    root=stamp(name,source,flags)
    trials,tags,origins=panel(corpus)
    compare=[guard(source,flags|d)for d in STEPS]
    meta=dict(tags=tags,origins=origins,steps=list(STEPS),archive=develop8.digest(corpus/'archive.json'))
    if (root/'families.json').exists():assert read(root/'families.json')==meta
    else:dump(root,'families.json',meta)
    panel8.play(name,compare,trials,2,10,720)
    analyse(root,tags)
    import sortie8
    sortie8.test()
    sortie8.series(root)

if __name__=='__main__':run(sys.argv[1],int(sys.argv[2]),*sys.argv[3:])
