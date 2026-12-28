"""Adaptive PPO curriculum. Uses completed games from earlier batches only."""
from collections import Counter,defaultdict
from pathlib import Path
import json,random
import fronts8

FAMILIES=('adaptive','mutant','screen','native','legacy','mirror','rules')
SIDES=('seawall','gale')
SLOTS=(6,6,6,8,4,10,4)
def read(p):return json.loads(p.read_bytes())

def counts(rows):
    out=defaultdict(Counter)
    for row in rows:
        item=row['job']
        k=item.get('family','handoff')
        out[k][row['result']]+=1
        if k in ('adaptive','mutant'):
            source=int(item['other'].removeprefix(k))
            out['parent/'+str(source)][row['result']]+=1
        if k!='handoff':
            out[item['f']][row['result']]+=1
            out[item['map']][row['result']]+=1
    return dict(out)

def difficulty(history,k):
    # Flat pseudocounts, and a nonzero floor on all opponents. A draw
    # increases attention less than a loss. No current game is inspected.
    t=Counter()
    for r in history:t.update(r.get(k,{}))
    return .25+((1.5+t['loss']+.42*t['draw'])/(3+sum(t.values())))**1.25*3.2

def practice_weight(challenger,starts,terrain,cash,past):
    # Only old sparring results and public setup fields. A win in the
    # archive is from the sparring side, a league loss from the learner.
    score={'win':1.,'draw':.23,'loss':0.}
    prior=0.
    if starts:
        if len(challenger['results'])!=len(starts):raise ValueError('Mismatched search data')
        for (board,_,opening,_),res in zip(starts,challenger['results']):
            near=min(opening,cash)/max(opening,cash)
            prior+=score[res]*near**2*(1. if board==terrain else .5)
    return (1+4*prior)*difficulty(past,'parent/'+str(challenger['id']))

def rotation(fields,starts,past,it,seed):
    """Cycle through every elite and its variants, then target past weaknesses."""
    rings={}
    picked=defaultdict(set)
    rng=random.Random(seed+34721*it+291)
    for i,k in enumerate(('adaptive','mutant')):
        order=sorted(fields,key=lambda q:q['id'])
        random.Random(seed+179*i).shuffle(order)
        rings[k]=[order[(it*3+j)%len(order)] for j in reversed(range(min(3,len(order))))]
    def choose(k,terrain,cash):
        if rings[k]:
            q=rings[k].pop()
        else:
            if len(picked[k])==len(fields):picked[k].clear()
            deck=[f for f in fields if f['id'] not in picked[k]]
            q=rng.choices(deck,weights=[practice_weight(f,starts,terrain,cash,past) for f in deck])[0]
        picked[k].add(q['id'])
        return q
    return choose

def mutate(g,r):
    import turncoat8 as t
    space=dict(lead=tuple(t.LEAD),follow=tuple(t.FOLLOW),route=t.MOVES,landing=t.ROLES,
               start=range(40,158),depart=range(0,112),cover=(0,1,2),pressure=(0,1,2),
               trigger=t.SIGNALS,policy=(0,1,2),launch=range(70))
    gene=dict(g)
    for key in r.sample(tuple(space),r.choice((2,3,4))):
        gene[key]=r.choice([v for v in space[key]if v!=gene[key]])
    return gene

def schedule(root,p,it,pool):
    import lab
    if p.batch!=64 or not p.fronts or not p.deployment:raise ValueError('Expected a frozen 64-game PPO batch')
    r=random.Random(p.seed+1572769*it)
    past=[read(root/f'stats{t:03}.json')['league']for t in range(max(0,it-5),it)]
    fields=list(read(root/'adversaries.json').values())
    fields.sort(key=lambda q:(-q['quality'],q['id']))
    schedule_file=root/'fields.json'
    choose=rotation(fields,read(schedule_file) if schedule_file.exists() else [],past,it,p.seed)
    captains=list(read(root/'captains.json').values())
    import prefixes8
    old=prefixes8.sample(root,p.seed+8934)
    opening=fronts8.bands(r)
    slots=[k for k,n in zip(FAMILIES,SLOTS) for _ in range(n)]
    slots+=r.choices(FAMILIES,[difficulty(past,k)for k in FAMILIES],k=56-len(slots))
    r.shuffle(slots)
    # Balanced anchor seats keep both factions and maps in every batch.
    def allocate(pair):
        q=list(pair)*19+r.choices(pair,[difficulty(past,k)for k in pair],k=18)
        r.shuffle(q)
        return q
    factions=allocate(SIDES)
    maps=allocate(('bay','strait'))
    tasks=[]
    def challenger(k,j):
        if k in ('adaptive','mutant'):
            elite=choose(k,maps[j],opening[j+8])
            gene=mutate(elite['gene'],r) if k=='mutant'else elite['gene']
            return dict(module='turncoat8',params=gene),k+str(elite['id'])
        if k=='screen':
            actor,module=(r.choice(pool),p.probe) if r.random()<.55 else (r.choice(captains),'lineup')
            return dict(module=module,params=actor['gene']),module+str(actor['id'])
        if k in ('native','legacy'):
            name=r.choice(('impossible_full','impossible_attack') if k=='native' else
                          ('Phoenix','Breaker','Phoenix','Breaker','rush','harbor'))
            return name,name
        if k=='mirror':
            past_it=r.choice((it,max(0,it-1),max(0,it-4),0,r.randrange(it+1)))
            opts=dict(model=str(root/f'actor{past_it:03}.json'),**fronts8.tuning(p))
            if r.random()<.33:opts.update(steering=r.choice((4,6)),opening_plan=r.choice(('air','twin','picket','free','auto')))
            return dict(module='Helm',params=opts),'Mirror%02d'%past_it
        opts=dict(model='off',fixed=r.choice((-1,0,1,2,3,4,5)),roaming=r.choice(('auto','gate','extend','coast','stay')),
                  stop_after=1,portfolio=r.choice((1,3,7)),sentry=r.randrange(3),evasion=r.choice((3,7)))
        return dict(module='Helm',params=opts),'Rules'
    for i in range(64):
        bot=dict(module='Helm',params=dict(model=str(root/f'actor{it:03}.json'),**fronts8.tuning(p)))
        if i<8:
            start=old[(it*8+i)%len(old)]
            tasks.append(dict(**start,bot=bot,family='handoff',ticks=20,limit=max(750,p.limit,int(start['turnover'])+345)))
            continue
        j=i-8
        k=slots[j]
        op,label=challenger(k,j)
        f=factions[j]
        other=f if r.random()<.25 else lab.opposite(f)
        seat=0 if isinstance(op,str) and op in lab.TIERS else r.randrange(2)
        tasks.append(dict(bot=bot,map=maps[j],f=f,ef=other,side=seat,cash=opening[i],
              family=k,rival=op,other=label,ticks=r.choices((2,5,10,20),(1,3,8,12))[0],
              limit=p.limit,delay=r.choice((0,0,0,0,0,0,5,12))))
    r.shuffle(tasks)
    for j,q in enumerate(tasks):
        q.update(tag=f'e{j:03}',root=str(root/'episodes'/f'{it:03}'),label='Helm',
                 rollout=r.randrange(2**31),record=j<6)
    return tasks
