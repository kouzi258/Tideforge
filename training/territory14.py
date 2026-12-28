"""Read every placement receipt through the last tick, including failed attempts.
A placed refinery is not necessarily staffed, productive or held until the end.
"""
from pathlib import Path
from collections import Counter
from math import dist
from functools import lru_cache
import os,sys,json,hashlib,csv,io
import lab
from chronotest10 import ROOT,digest,read,lock
from chronoreport10 import save,FOLDER
OUT=ROOT/'territory14'
ARMS='off nonNeural shipped:no-ppo shipped'.split()

@lru_cache
def pads(world):return read(lab.ARENA/'data'/(world+'.json'))['mines']

def inspect(base,case,j,i,arm,verified):
    code=f'v{i:02}_{j:04}'
    m=read(base/'films'/(code+'.json'))
    v=verified[code]
    job=m['job']
    assert all(job[k]==x for k,x in case.items())and job['label']==arm
    src=base/'films'/m['replay']
    raw=src.read_bytes()
    assert hashlib.sha256(raw).hexdigest()==v['sha256'] and v['checksum']==m['checksum']
    assert len(raw)>0 and round(20*m['seconds'])==v['ticks']
    key='enemy_'if case['side']else ''
    mine=pads(case['map'])
    assert mine[6]['pad']==[0,12]and not mine[6]['sea']
    orders=[]
    arrivals=[]
    declined=[]
    for line in raw.splitlines():
        if b'"Refinery"'not in line:continue
        step=json.loads(line)
        if 'tick'not in step:continue
        for a,r in zip(step[key+'actions']or [],step[key+'results']or [],strict=True):
            if a.get('kind')!='Refinery':continue
            t=step['tick']/20
            if a['cmd']=='train'and r.get('ok'):orders.append(t)
            if a['cmd']!='place':continue
            pt=a['at']
            slot=min(range(len(mine)),key=lambda n:dist(pt,mine[n]['pad']))
            gap=dist(pt,mine[slot]['pad'])
            if r.get('ok'):
                assert gap<.71 and mine[slot]['mine']==slot,(a,r,slot)
                arrivals.append([t,slot])
            else:declined.append([t,slot if gap<=.71 else -1,r.get('error','invalid')])
    assert orders==[t for t,k,value in m['training']if k=='Refinery'],(code,orders,m['training'])
    positions=list(dict.fromkeys(i for t,i in arrivals))
    duration=m['seconds']
    return dict(number=j+1,arm=arm,tag=code,side=case['side'],map=case['map'],faction=case['f'],cash=case['cash'],
        other=case['other'],result=m['result'],end=duration,orders=orders,placed=arrivals,rejected=declined,
        positions=positions,sea=any(mine[p]['sea']for p in positions),middle=next((t for t,k in arrivals if k==6),None),
        second=next((t for t,k in arrivals if k!=positions[0]),None),checksum=m['checksum'],sha=v['sha256'])

def gather(name,arms):
    base=ROOT/name
    cases=read(base/'panel.json')['panel']
    engine=digest(Path(lab.EXE))
    out=[]
    for k in arms:
        folder=ROOT/'wiring10'if name=='blind10'and k in ('nonNeural','shipped:no-ppo')else base
        verified=read(folder/'verified.json')
        assert all(v['engine']==engine for v in verified.values())
        assert read(folder/'panel.json')['panel']==cases
        i=read(folder/'methods.json').index(k)
        rows=[inspect(folder,q,j,i,k,verified)for j,q in enumerate(cases)]
        out.extend(rows)
        print(name,k,len(rows),Counter(len(q['positions'])for q in rows),sum(q['middle']is not None for q in rows),flush=True)
    return out

def metrics(group):
    n=len(group)
    return dict(n=n,ordered=sum(len(r['orders'])>=2 for r in group),second=sum(r['second']is not None for r in group),
        three=sum(len(r['positions'])>=3 for r in group),middle=sum(r['middle']is not None for r in group),
        early=sum(r['middle']is not None and r['middle']<=180 for r in group),
        late=sum(r['middle']is not None and r['middle']>180 for r in group),water=sum(r['sea']for r in group),
        failed=sum(any(z[1]==6 for z in r['rejected'])for r in group),long=sum(r['end']>=180 for r in group))

def book(groups):
    names={'off':'全关','nonNeural':'保留规则和线性评分','shipped:no-ppo':'仅关 PPO','shipped':'完整领航'}
    summary={}
    notes=['# 精炼厂真正放在哪里','',
       '逐一核对开局到终场的生产付款和落地回执。第一组为跨代比较中的原完整领航，第二组为后来的 1,024 个盲测开局。只算本方亲自放置成功的精炼厂。矿厂落地后可能未配车、被摧毁或售出，抢来的建筑不计在内。','']
    for study,items in groups.items():
        rows={}
        if study=='chronicle10':rows['历史题 · 完整领航']=items
        else:
            for arm in ARMS:rows[names[arm]]=[q for q in items if q['arm']==arm]
            regular=rows['完整领航']
            rows['完整 · 双岬海峡']=[q for q in regular if q['map']=='strait']
            rows['完整 · 断潮湾']=[q for q in regular if q['map']=='bay']
            rows['完整 · 4,000']=[q for q in regular if q['cash']==4000]
            rows['完整 · 180 秒以上']=[q for q in regular if q['end']>=180]
        for k,r in rows.items():summary[k]=metrics(r)
    notes+=['| 分组 | 局数 | 付费至少两次 | 不同矿位至少两处 | 至少三处 | 海矿 | 中矿前 180 秒 | 中矿较晚 | 中矿有拒单 |',
            '|---|---:|---:|---:|---:|---:|---:|---:|---:|']
    for k,r in summary.items():
        notes+=['| '+k+' | '+' | '.join(str(r[v])for v in ('n','ordered','second','three','water','early','late','failed'))+' |']
    x=summary['完整领航']
    notes+=['',f"盲测的完整领航在 {x['second']} / {x['n']} 局放过至少两处不同矿位，在 {x['middle']} 局放过 6 号中心矿。其中 {x['late']} 局首次放在开战 180 秒之后。分组有重叠，整局统计还会受到存活时间影响。",
       '','两张地图的 6 号矿都在 (0, 12)。同一位置拆除重建只算一个矿位。表内的付费至少两次包含同矿重建与取消，不能用它推断同时运营的矿数。只有尝试在矿点放置且被裁判明确拒绝才记入拒单，规划器放弃的选址不会留下该回执。','',
       '[全部成功落点、下单秒数、失败原因与回放摘要](整局矿位逐局.csv)']
    b=io.StringIO(newline='')
    writer=csv.writer(b)
    keys=list(groups['chronicle10'][0])
    writer.writerow(['sample',*keys])
    for name,rows in groups.items():
        for r in rows:writer.writerow([name,*[json.dumps(r[k],separators=(',',':'))if isinstance(r[k],list)else r[k] for k in keys]])
    save(FOLDER/'整局矿位逐局.csv',b.getvalue().encode('utf-8-sig'))
    save(FOLDER/'整局矿位.md',('\n'.join(notes)+'\n').encode('utf8'))
    lock(OUT/'summary.json',summary)
    print('Scheduled refinery placement review',summary['完整领航'],flush=True)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    panels={'chronicle10':gather('chronicle10',['shipped']),'blind10':gather('blind10',ARMS)}
    book(panels)
