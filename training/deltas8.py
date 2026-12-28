"""Compact, resumable matched summaries. Only completed siblings enter comparisons."""
from collections import Counter,defaultdict
import json,sys,math
from pathlib import Path
def read(file):return json.loads(file.read_text('utf8'))
def board(key):
    root=Path(__file__).resolve().parent/'runs'/key
    cache=root/'mini.json'
    items=read(cache) if cache.exists() else {}
    labels=read(root/'methods.json')
    n=len(labels)
    for f in (root/'films').glob('v*.json'):
        if f.stem in items:continue
        try:
            z=read(f)
        except json.JSONDecodeError:continue
        j=z['job']
        actions=z.get('navigation',[])
        legs=[e[2]for e in actions if e[1]=='transfer']
        items[f.stem]=dict(v=z['result'][0],seconds=round(z['seconds']),cost=j['cash'],foe=j['other'],
           map=j['map'],f=j['f'],moves=legs,broken=any(e[1]=='lost'for e in actions),
           money=z['earned'][0]-z['earned'][1],ally=j['side'],checksum=z['checksum'],bad=sum(z['bad'].values()))
    cache.write_text(json.dumps(items),encoding='utf8')
    panel=read(root/'panel.json')['panel']
    games={}
    for k,v in enumerate(panel):
        names=[f'v{j:02}_{k:04}' for j in range(n)]
        if not all(a in items for a in names):continue
        games[k]=[items[x] for x in names]
    return labels,games
def score(r):return dict(w=1,d=0,l=-1)[r['v']]
def summary(key,full=False):
    labels,g=board(key);n=len(labels)
    print(key,'complete',len(g))
    def describe(x):
        return str(sum(q['v']=='w'for q in x))+'-'+str(sum(q['v']=='l'for q in x))+'-'+str(sum(q['v']=='d'for q in x))
    for k in ['all','sb','ss','gb','gs','4000','50000']:
        groups=[a for i,a in g.items() if k=='all' or a[0]['f'][0]+a[0]['map'][0]==k or str(a[0]['cost'])==k]
        if groups:print(k,len(groups),*[describe(list(a))for a in zip(*groups)])
    if full:
        for i,z in g.items():
            if len({x['v']for x in z})==1:continue
            a=z[0]
            print(i,a['f'][0]+a['map'][0],a['foe'][:8],a['cost'],' '.join(x['v']+str(x['seconds'])+('!' if x['broken'] else '')for x in z))
if __name__=='__main__':
    for name in sys.argv[1:]:summary(name.strip('+'),name.endswith('+'))
