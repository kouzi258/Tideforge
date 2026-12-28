"""Fixed, paired development matches. This tool never reads the final board.
Launch through quiet8.py. Candidate zero is the parent in every comparison.
"""
from collections import Counter
from pathlib import Path
import json,random,os,sys,math
import lab,panel8,develop8,league8,soundings8
from elites import dump

RUN=lab.HERE/'runs'
SEED={'dock':4197591,'mixed':82618493,'playoff':16317811}
OUTCOME={'win':1,'loss':-1,'draw':0}
MOBILE={'Tank','Scout','Siege','Gun','Bombard','Flak','Barrage','Interceptor',
        'Gunship','Mariner','Seeker','Bomber','Cruiser','Carrier','Frigate','Sub','Cutter'}

def read(p):return json.loads(p.read_bytes())
def pool(folder):
    return sorted(read(RUN/folder/'archive.json').values(),key=lambda x:(-x['quality'],x['id']))

def identity(d):
    return json.dumps({k:v for k,v in d.items() if k!='other'},sort_keys=True)

def cases(mode):
    seen={identity(d) for phase in list(SEED)[:list(SEED).index(mode)] for d in cases(phase)}
    rand=random.Random(SEED[mode])
    broad=mode!='dock'
    playoff=mode=='playoff'
    arms=[(4000,4000),(4000,4000),(4001,5819),(5820,7983),(7984,12890),
          (12891,23800),(23801,49999),(50000,50000)] if broad else [
          (4000,4000),(4000,4000),(4000,4000),(4001,5179),(5180,6300),
          (6301,8210),(8211,10500),(10501,50000)]
    eastern=pool('crossing')
    captains=pool('skippers')
    inland=pool('rivermouth')
    adaptive=pool('regatta') if playoff else []
    ships=list(soundings8.TASKS)
    rand.shuffle(ships)
    # 8 conditions per opponent family. Rotate budgets through all map,
    # faction and seat combinations. Built-in players require the first seat.
    for k in range(12):
        money=[rand.randint(*v) for v in arms]
        rand.shuffle(money)
        for j in range(8):
            terrain=('bay','strait')[j%2]
            f=('gale','seawall')[j//2%2]
            ef=f if (k+j)%4==0 else lab.opposite(f)
            delay=0
            if k<4:
                rival=label=('impossible_full','impossible_attack','Phoenix','Breaker')[k]
            elif k==4:
                rival=label=('impossible_full','impossible_attack','Phoenix','Breaker')[j%4]
                delay=rand.choice((9,16,22,27))
            elif k==5:
                mission=ships[j]
                rival=dict(module='soundings8',params=dict(mission=mission,cover=rand.randrange(3),
                               release=rand.randrange(140,286),stance=rand.randint(8,83)))
                label='Coast-'+mission
            elif k in (6,7,8) and not (k==8 and playoff):
                bank,mod,tag=((eastern,'raider8','Crossing'),(captains,'lineup','Captains'),
                            (inland,'challenger','Inland'))[k-6]
                member=rand.choice(bank[:9] if j%2 else bank)
                rival=dict(module=mod,params=member['gene'])
                label=tag+str(member['id'])
            elif k in (8,9,10) and playoff:
                c=rand.choice(adaptive[:7] if j%2 else adaptive)
                g=league8.mutate(c['gene'],rand)
                while any(v['gene']==g for v in adaptive):
                    g=league8.mutate(g,rand)
                rival=dict(module='turncoat8',params=g)
                label='Unseen-%d-%d'%(c['id'],k*8+j)
            elif k==9:
                rival=panel8.probe(route=rand.randrange(6),fleet=rand.randrange(4),wing=rand.randrange(3),
                        push=rand.randrange(3),aim=rand.randrange(2),lure=rand.randrange(2),escort=rand.randrange(2),
                        switch=rand.randrange(65,192),delay=rand.choice([0,20,38]),stance=rand.randrange(4),
                        paint=rand.choice([0,1]),sell=1)
                label='Composed'
            elif k==10:
                rival=label=rand.choice(('Roller','Drifter','Nomad','rush','harbor','Phoenix','Breaker'))
            else:
                # A fixed third party, never one of the candidates in this run.
                rival=panel8.helm('exp8/hp.json',evasion=3,opening_plan=rand.choice(
                                        ('auto','twin','picket','air','free')),steering=rand.choice((4,6)))
                label='Frozen-Helm'
            seat=0 if isinstance(rival,str) and rival in lab.TIERS else j//4
            match=dict(f=f,ef=ef,map=terrain,side=seat,cash=money[j],delay=delay,other=label,rival=rival)
            if identity(match) in seen:match['ef']=lab.opposite(match['ef'])
            while identity(match) in seen:
                match['cash']=rand.randint(*( (4001,5300) if money[j]<8200 else (25000,49999) ))
            seen.add(identity(match))
            yield match

def evaluate(rows,control):
    assert len(rows)==len(control)
    gain=[OUTCOME[q['result']]-OUTCOME[b['result']]for q,b in zip(rows,control)]
    tally=Counter(q['result']for q in rows)
    better=sum(b>0 for b in gain)
    worse=sum(b<0 for b in gain)
    # Exact sign test of paired outcomes, ties excluded. Descriptive only:
    # development data are used to choose policies across several comparisons.
    n=better+worse
    p=min(1.,math.ldexp(2*sum(math.comb(n,j)for j in range(min(better,worse)+1)),-n))
    return dict(n=len(rows),win=tally['win'],loss=tally['loss'],draw=tally['draw'],
        net=tally['win']-tally['loss'],gain=sum(gain),better=better,worse=worse,paired_p=round(p,5),
        distinct=sum(q['checksum']!=b['checksum'] for q,b in zip(rows,control)),
        invalid=sum(sum(q['bad'].values())for q in rows),
        lost_hauler=sum('worker_loss'in q['milestones'] for q in rows),
        mobile=sum(any(k in MOBILE for t,k,u in q['commissioned'])for q in rows),
        investment=sum(any(a[1]=='invest'for a in q['shifts'])for q in rows))

def summary(root):
    rows=read(root/'panel.json')['panel']
    labels=read(root/'methods.json')
    methods=[[read(root/'films'/f'v{j:02}_{i:04}.json')for i in range(len(rows))]for j in range(len(labels))]
    masks={'all':lambda i:True,'low':lambda i:rows[i]['cash']<=8200,'high':lambda i:rows[i]['cash']>8200,
          'gale':lambda i:rows[i]['f']=='gale','seawall':lambda i:rows[i]['f']=='seawall',
          'delay':lambda i:rows[i]['delay']>0, 'native':lambda i:i<16,'novel':lambda i:rows[i]['other'].startswith('Unseen-'),
          'deep':lambda i:rows[i]['map']=='strait','frozen':lambda i:i>=88}
    result={}
    for label,f in masks.items():
        subset=[[r for i,r in enumerate(v) if f(i)]for v in methods]
        if not subset[0]:continue
        result[label]=[evaluate(v,subset[0])for v in subset]
    dump(root,'paired.json',result)
    for label,x in zip(labels,result['all']):print(label,x,flush=True)
    return result

def play(name,mode,*methods):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    assert len(set(methods))==len(methods) and len(methods)>1
    root=develop8.freeze(name)
    board=list(cases(mode))
    inputs={k:develop8.digest(lab.HERE/(k+'.py'))for k in ('contest8','panel8','lab','league8','fronts8',
        'lineup','elites','maneuver','turncoat8','soundings8','raider8','challenger','brigade','march8')}
    weights={v.split(':')[0]for v in methods if '/' in v}
    lock=dict(mode=mode,seed=SEED[mode],code=inputs,weights={w:develop8.digest(RUN/w)for w in sorted(weights)})
    if (root/'course.json').exists():assert read(root/'course.json')==lock
    else:dump(root,'course.json',lock)
    panel8.play(name,list(methods),board,2,10,720)
    return summary(root)
if __name__=='__main__':play(*sys.argv[1:])
