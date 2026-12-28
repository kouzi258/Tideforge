"""Which weapons finished the units? Only accepts completed simulation logs.

The game and approved bots never load this file. The temporary reader uses
the same release libraries and the playback engine's frame-by-frame check.
"""
import argparse,csv,hashlib,io,json,os,re,subprocess
from pathlib import Path
from collections import defaultdict,deque
from concurrent.futures import ThreadPoolExecutor

BASE=Path(__file__).resolve().parent.parent
HERE=BASE/'training'
RUN=HERE/'runs'
OUT=BASE/'build/impact8'
BINARY=OUT/'observe.exe'
TICKS=20
PATHS=('shipped','shipped:safety32319')
# An impact row is logged for the first enemy hit by each tower and all kills.
KEYS='tick side actor weapon tower house target victim killed x y value military free destroyed_tower'.split()
def read(p):return json.loads(p.read_bytes())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def save(p,value):
    tmp=p.with_suffix('.part')
    tmp.write_text(json.dumps(value,separators=(',',':'),allow_nan=False)+'\n',encoding='utf8')
    tmp.replace(p)
def binary():
    return Path(os.environ['TIDEFORGE_MCP']).resolve()
def fingerprint():
    return {p.name:sha(p)for p in (HERE/'fortaudit8.cpp',HERE/'fortaudit8.py',
          BASE/'src/combat.cpp',BASE/'src/rules.hpp',BASE/'src/game.hpp',binary(),
          binary().parent/'forge.lib',binary().parent/'arena_core.lib')}
def build():
    OUT.mkdir(parents=True,exist_ok=True)
    src=(BASE/'src/combat.cpp').read_text('utf8')
    mark='    tension.impact(dealt,side==t.side?1-side:side,command(t.kind),dead);'
    assert src.count(mark)==1
    trace='    recordImpact(*this,side,from,t,dead);\n'
    code='#include "fortaudit8.cpp"\n'+src.replace(mark,trace+mark)
    (OUT/'impact.cpp').write_text(code,encoding='utf8')
    libs=binary().parent
    args=['cl','/nologo','/DWIN32','/D_WINDOWS','/DUNICODE','/D_UNICODE','/DNOMINMAX',
        '/DWIN32_LEAN_AND_MEAN','/D_WIN32_WINNT=0x0A00','/O2','/Ob2','/DNDEBUG','/std:c++20',
        '/MT','/utf-8','/permissive-','/Zc:__cplusplus','/EHsc','/I'+str(BASE/'src'),'/I'+str(HERE),
        '/Fe:observe.exe','impact.cpp',str(libs/'arena_core.lib'),str(libs/'forge.lib'),
        'kernel32.lib','user32.lib','gdi32.lib','winspool.lib','shell32.lib','ole32.lib',
        'oleaut32.lib','uuid.lib','comdlg32.lib','advapi32.lib']
    subprocess.run(args,cwd=OUT,check=True)
    save(OUT/'inputs.json',dict(inputs=fingerprint(),binary=sha(BINARY)))
def names():
    src=(BASE/'src/rules.hpp').read_text('utf8')
    group=re.search(r'enum class K : int\s*\{([^}]+)',src).group(1)
    return [s.strip().split('=')[0]for s in group.split(',')if s.strip()!='Count']
def observe(path,names):
    run=subprocess.run([BINARY,path],capture_output=True,timeout=600)
    if run.returncode:raise ValueError((path.name,run.returncode,run.stderr[:240]))
    lines=run.stdout.decode('utf8').splitlines()
    report=json.loads(lines.pop())
    assert report['ok'] and report['verified_ticks']==report['tick']
    hits=[]
    for line in lines:
        raw=line.split(',')
        q={k:(float(v)if k in ('x','y')else int(v))for k,v in zip(KEYS,raw,strict=True)}
        assert 0<=q['tick']<=report['tick'] and q['side']in (0,1)
        for k in ('weapon','victim'):q[k]=names[q[k]]
        assert q['tower'] or q['killed']
        hits.append(q)
    return report,hits

def _count(hits,us,include_free=False):
    """Recount each side's direct lethal impacts. Transport losses of the
    occupants, sales, crashes without a lethal hit and friendly fire are out.
    The denominator excludes MCVs, harvesters, buildings and free reinforcements.
    """
    hits_by_tower=defaultdict(deque)
    summary=dict(contact=None,losses=0,price=0,tower=0,towerPrice=0,shotsDown=0,
                 enemyHouse=0,ourHouse=0,ourTower=0,demolished=0,
                 firstTriple=None,firstHouse=None,firstTower=None,source=None)
    for q in hits:
        foe=q['side']!=us
        t=q['tick']
        if foe and q['tower']and summary['contact']is None:summary['contact']=t
        if not q['killed']:continue
        if not foe and q['destroyed_tower']:summary['demolished']+=1
        if not q['military'] or (q['free'] and not include_free):continue
        if not foe:
            if q['house']:summary['ourHouse']+=1
            if q['tower']:summary['ourTower']+=1
            continue
        summary['losses']+=1
        summary['price']+=q['value']
        if q['house']:
            summary['enemyHouse']+=1
            if summary['firstHouse']is None:summary['firstHouse']=t
        if not q['tower']:continue
        if summary['firstTower']is None:summary['firstTower']=t
        summary['tower']+=1
        summary['shotsDown']+=q['victim']=='Gunship'
        summary['towerPrice']+=q['value']
        last=hits_by_tower[q['actor']]
        last.append(t)
        while last[0]<t-60*TICKS:last.popleft()
        if len(last)>=3 and summary['firstTriple']is None:
            summary.update(firstTriple=t,source=q['actor'])
    return summary

def summarize(hits,us):
    main=_count(hits,us)
    broad=_count(hits,us,True)
    assert main['tower']<=broad['tower'] and main['losses']<=broad['losses']
    assert main['firstTriple']is None or broad['firstTriple']<=main['firstTriple']
    main.update(allTriple=broad['firstTriple'],allSource=broad['source'],
                towerDrops=broad['tower']-main['tower'],allTower=broad['tower'],
                allLosses=broad['losses'])
    return main

def review(root,methods=PATHS,limit=None):
    verify=read(OUT/'inputs.json')
    assert verify==dict(inputs=fingerprint(),binary=sha(BINARY))
    dest=root/'impact'
    dest.mkdir(exist_ok=True)
    labels=read(root/'methods.json')
    n=len(read(root/'panel.json')['panel'])
    indices=[labels.index(k)for k in methods]
    if limit:n=min(n,limit)
    sealed=(root.parent/'lock.json')
    if sealed.is_file():
        assert root.name=='main' and not limit and methods==PATHS and n==144
        lock=read(sealed)
        checked=read(root.parent/'main-checks.json')
        assert lock['engine']==sha(binary())and labels==lock['methods']
    kinds=names()
    assert kinds[0]=='Rifle'and kinds[14]=='Flak'and kinds[-3:]==['None','Station','House']
    def trial(ref):
        i,num=ref
        label=f'v{i:02}_{num:04}'
        rec=read(root/'films'/(label+'.json'))
        file=root/'films'/rec['replay']
        proof=sha(file)
        ticks=round(rec['seconds']*TICKS)
        if sealed.is_file():
            original=checked[label]
            assert (proof,ticks,rec['checksum'])==(original['sha256'],original['ticks'],original['checksum'])
        game=dest/(label+'.json')
        identity=dict(number=num+1,branch=i,seat=rec['job']['side'],method=labels[i],
               checksum=rec['checksum'],ticks=ticks,sha256=proof,reader=verify['binary'])
        if game.is_file():
            data=read(game)
            if identity==data['match']:
                assert data['summary']==summarize(data['impacts'],identity['seat'])
                return data
        final,hits=observe(file,kinds)
        assert final['tick']==ticks and final['checksum']==identity['checksum']
        assert all(a['tick']<=b['tick'] for a,b in zip(hits,hits[1:]))
        output=dict(match=identity,impacts=hits,summary=summarize(hits,identity['seat']))
        save(game,output)
        return output
    stats=[]
    with ThreadPoolExecutor(max_workers=min(8,int(os.getenv('TF_WORKERS','2'))))as pool:
        for game in pool.map(trial,[(i,j)for j in range(n)for i in indices]):
            stats.append(dict(**game['match'],**game['summary']))
            if len(stats)%16==0:print('Impacts',len(stats),n*len(indices),flush=True)
    package=dict(records=stats,inputs=verify,total=sum(r['ticks']for r in stats),branches=indices)
    if not limit:save(root/'batteries.json',package)
    for i in indices:
        rows=[s for s in stats if s['branch']==i]
        def count(k):return sum(s[k] is not None for s in rows)
        print(i,'games',len(rows),'contact',count('contact'),'triple',count('firstTriple'),
            {k:sum(s[k]for s in rows)for k in ('losses','tower','towerPrice','shotsDown','enemyHouse','ourHouse','demolished')},flush=True)
    return stats

def verified(release):
    root=release/'main'
    meta=read(root/'batteries.json')
    cfg=read(release/'lock.json')
    checks=read(release/'main-checks.json')
    assert meta['inputs']['inputs']['TideforgeMCP.exe']==cfg['engine']
    assert [cfg['methods'][i]for i in meta['branches']]==list(PATHS)
    seen=set()
    for stored in meta['records']:
        idx=stored['branch']
        key=f"v{idx:02}_{stored['number']-1:04}"
        result=read(root/'impact'/(key+'.json'))
        assert key not in seen and idx in meta['branches']
        assert stored['reader']==meta['inputs']['binary']
        assert stored['sha256']==checks[key]['sha256']and stored['checksum']==checks[key]['checksum']
        assert stored['ticks']==checks[key]['ticks']and stored['method']==cfg['methods'][idx]
        assert stored==dict(**result['match'],**summarize(result['impacts'],stored['seat']))
        seen.add(key)
        yield stored,result
    assert len(seen)==288
def attach(z,release):
    output=io.StringIO(newline='')
    src=release/'main/batteries.json'
    z.write(src,'defense/summary.json')
    writer=csv.writer(output)
    writer.writerow(['case','branch','seat',*KEYS])
    for r,v in verified(release):
        for e in v['impacts']:writer.writerow([r['number'],r['branch'],r['seat'],*[e[k]for k in KEYS]])
    z.writestr('defense/hits.csv',output.getvalue().encode('utf-8-sig'))

def main():
    if os.getenv('TF_QUIET')!='1' or not __debug__:raise RuntimeError('Use quiet8.py without -O')
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=['build','pilot','final'])
    args=p.parse_args()
    if args.mode=='build':build()
    elif args.mode=='pilot':review(RUN/'landreview',read(RUN/'landreview/methods.json')[:2],3)
    else:review(RUN/'final8/main')
if __name__=='__main__':main()
