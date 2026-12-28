"""Find real losing prefixes, split by genome, keep both FOW and the rival's state."""
import json,random,hashlib,os,sys
from collections import Counter
from pathlib import Path
import lab
from elites import dump

def prefix_hash(path,tick):
    h=hashlib.sha256()
    with path.open('r',encoding='utf8') as fh:
        next(fh)
        for line in fh:
            q=json.loads(line)
            if 'tick' not in q or q['tick']>=tick:break
            h.update(q['states'].encode('ascii'))
    return h.hexdigest()

def cases(directory):
    pool=[]
    for file in sorted((directory/'films').glob('m*.json')):
        q=json.loads(file.read_text('utf8'))
        j=q['job']
        if q['result']!='loss' or not q['curve']:continue
        # Read one second samples only. Do not look ahead to set the trigger time.
        for t,a,b in q['curve']:
            if t<70 or q['seconds']-t<45:continue
            if a[3]<2 or (a[1]+a[5]<480 and a[2]==0):continue
            behind=b[0]>=a[0]+1100 and a[0]<.7*b[0]
            routed=b[1]-a[1]>1650 and a[1]<.52*b[1]
            if not behind and not routed:continue
            pool.append(dict(overture=j['bot'],turnover=t,position=[t,a,b],side=j['side'],
                 map=j['map'],f=j['f'],cash=j['cash'],rival=j['rival'],other=j['rival'],
                 source=file.stem,severity='both' if behind and routed else 'economy' if behind else 'army',
                 origin_end=q['seconds'],movie=q['replay']))
            break
    return pool

def verify_prefix(root,r):
    j=r['job']
    a=lab.HERE/'runs/rivermouth/films'/j['movie']
    other=root/'films'/r['replay']
    if not r['handoff'] or prefix_hash(a,j['turnover']*20)!=prefix_hash(other,j['turnover']*20):
        raise ValueError('Replay prefix mismatch '+j['source'])
    return True

def build():
    pool=cases(lab.HERE/'runs/rivermouth')
    roots=lab.HERE/'runs'/'turning'
    roots.mkdir(exist_ok=True)
    public=json.loads((lab.HERE/'runs/rivermouth/archive.json').read_text('utf8'))
    used={v['id'] for v in public.values()}
    r=random.Random(418594)
    r.shuffle(pool)
    test=[]
    reserved=set()
    # At most one branch per withheld genome. Balance map and faction, and
    # exclude archive elites that have been seen as opponents in learning.
    counts=Counter()
    for q in pool:
        key=(q['map'],q['f'])
        ident=int(q['source'][1:5])
        if ident in used|reserved or counts[key]>=16:continue
        reserved.add(ident)
        counts[key]+=1
        test.append(q)
    train=[row for row in pool if int(row['source'][1:5]) not in reserved]
    for name,rows in [('train',train),('check',test)]:
        print(name,len(rows),Counter(q['severity'] for q in rows),Counter(q['cash'] for q in rows),flush=True)
        dump(roots,name+'.json',rows)
    dump(roots,'reserved.json',sorted(reserved))

def play(name,methods,rows,workers,limit=880):
    from panel8 import play
    root=lab.HERE/'runs'/name
    report=play(name,methods,rows,workers,20,limit)
    validation=[]
    for file in sorted((root/'films').glob('v*.json')):
        q=json.loads(file.read_text('utf8'))
        validation.append(verify_prefix(root,q))
    dump(root,'prefix_check.json',{'verified':len(validation),'complete':all(validation)})
    print('verified',len(validation),flush=True)

if __name__=='__main__':
    if sys.argv[1]=='build':build()
    else:
        name,which,count,workers=sys.argv[1:5]
        rows=json.loads((lab.HERE/'runs/turning'/(which+'.json')).read_text('utf8'))[:int(count)]
        play(name,sys.argv[5:],rows,int(workers))
