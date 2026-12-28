"""De-duplicate real losing handovers by game state, not just by script ID.
The only input to the sampler is the historical development pool. Do not
read test fixtures before the evaluation is complete.
"""
from pathlib import Path
import random,hashlib,json
from collections import Counter

def key(row,folder):
    import turning
    tick=int(round(row['turnover']*20))
    return str(tick)+':'+turning.prefix_hash(folder/row['movie'],tick)

def separate(rows,identify):
    import fronts8
    training={}
    development={}
    n=Counter()
    for r in rows:
        target='tune' if fronts8.family(r)%5==0 else 'train'
        (development if target=='tune' else training).setdefault(identify(r),r)
        n[target]+=1
    overlap=set(training)&set(development)
    for k in overlap:del training[k]
    return training,development,dict(raw=dict(n),collision=len(overlap),
                available=len(training),unique_dev=len(development),exclusive_dev=len(development)-len(overlap))

def manifest(path,league):
    folder=path.parent.parent/'rivermouth/films'
    data=path.read_bytes()
    source=json.loads(data)
    ids={q['source']:key(q,folder) for q in source}
    train,dev,stats=separate(source,lambda v:ids[v['source']])
    keys=sorted(train)
    # Use the same permutation and disjoint intervals in both courses.
    random.Random(9876461).shuffle(keys)
    keys=keys[192:288] if league else keys[:192]
    assert len(set(keys))==(96 if league else 192)
    return [train[k]for k in keys],dict(input_sha=hashlib.sha256(data).hexdigest(),
                all_counts=stats,scheduled=len(keys),prefixes=keys)

def write(source,destination,league):
    from elites import dump
    items,summary=manifest(source,league)
    dump(destination.parent,'prefixes.json',summary)
    dump(destination.parent,destination.name,items)
    print('Handover selection',summary['all_counts'],'used',len(items),flush=True)

def sample(root,seed):
    import fronts8
    rows=json.loads((root/'branches.json').read_bytes())
    file=root/'prefixes.json'
    if file.is_file():
        info=json.loads(file.read_bytes())
        assert len(rows)==len(set(info['prefixes']))==info['scheduled']
        assert all(fronts8.family(r)%5!=0 for r in rows)
        return rows
    # Compatibility for old snapshots that only split by script identity.
    rows=[q for q in rows if fronts8.family(q)%5!=0]
    random.Random(seed).shuffle(rows)
    return rows

def sensitivity(rows,films,development):
    """Post-evaluation sensitivity check. All official matches remain counted."""
    seen=set()
    subsets={'unique':[],'fresh':[],'seen':[]}
    for i,r in enumerate(rows):
        ident=key(r['job'],films)
        if ident in seen:continue
        seen.add(ident)
        subsets['unique'].append(i)
        subsets['seen' if ident in development else 'fresh'].append(i)
    return subsets
