"""Trace first changed action, accepted order, simulation and purchase.

Post-match only. This does not select a candidate or mutate an experiment.
Only checked matches appear. A unique pair denotes two complete journals
(initial state, both command streams, replies and every game-state hash),
excluding policy names and the name-dependent journal footer.
"""
import os,sys,csv,io,json,hashlib
from concurrent.futures import ProcessPoolExecutor
from collections import Counter
from statistics import median
from pathlib import Path
from functools import lru_cache
from chronoreport10 import FOLDER,save,read
ROOT=Path(__file__).resolve().parent/'runs'
WORK=ROOT/'trajectories10'
def token(buf):return hashlib.sha256(buf).hexdigest()
def compact(v):return json.dumps(v,ensure_ascii=False,sort_keys=True,separators=(',',':'))
@lru_cache(maxsize=2)
def prices(faction):
    assert faction in ('seawall','gale')
    table=ROOT.parent.parent/'arena/data'/(faction+'.json')
    assert token(table.read_bytes())==read(ROOT/'round10/frozen.json')['data'][table.name]
    return {x['kind']:x['cost']for x in read(table)}
def confirm_purchases(lines,data):
    job=data['job']
    side=job['side']
    receipt='enemy_results'if side else 'results'
    actions='enemy_actions'if side else 'actions'
    price=prices(job['f'])
    training=[]
    for line in lines:
        if b'"cmd":"train"'not in line:continue
        q=json.loads(line)
        assert len(q[actions])==len(q[receipt])
        for a,b in zip(q[actions],q[receipt]):
            if a['cmd']=='train'and b.get('ok'):
                k=a['kind']
                training.append([q['tick']/20,k,price[k]])
    assert training==data['training'],(job['tag'],len(training),len(data['training']))
def decisions(record):
    return Counter(tuple(u) for u in record['training']if u[2]>0)
def classes(orders):
    return ','.join(sorted({x['cmd']+('/'+x['kind']if 'kind'in x else '')for x in orders}))or '—'
def item(path,label,index,arm,known):
    tag=f'v{arm:02}_{index:04}'
    data=read(path/'films'/(tag+'.json'))
    job=data['job']
    assert job['label']==label and job['ticks']==2 and job['record'] and job['tag']==tag
    stamp=known[tag]
    assert stamp['checksum']==data['checksum']and stamp['ticks']==round(20*data['seconds'])
    raw=(path/'films'/data['replay']).read_bytes()
    assert token(raw)==stamp['sha256']
    first,body=raw.split(b'\n',1)
    payload,end=body.rstrip(b'\r\n').rsplit(b'\n',1)
    head=json.loads(first)
    head.pop('labels')
    assert json.loads(end)['end']['checksum']==data['checksum']
    key=hashlib.sha256(compact(head).encode())
    key.update(payload)
    lines=payload.splitlines()
    confirm_purchases(lines,data)
    return data,lines,key.hexdigest(),head,tag
def first_paid(a,b):
    first=(a-b)+(b-a)
    return min((v[0]for v in first),default=None)
def diff(left,right,seat):
    la,x,h1,head,u=left
    lb,y,h2,start,v=right
    assert start==head
    aa=bb=dd=None
    affected=['','']
    role='actions' if not seat else 'enemy_actions'
    rival='enemy_actions'if not seat else 'actions'
    receipts='enemy_results'if seat else 'results'
    for i,(a,b)in enumerate(zip(x,y)):
        if a==b:continue
        m,n=map(json.loads,(a,b))
        assert m['tick']==n['tick']==i*2
        if aa is None:
            assert m[rival]==n[rival],('opponent divergence before any intervention',u,v,i)
            if m[role]!=n[role]:aa=m['tick']/20
        def ok(q):
            assert len(q[role])==len(q[receipts])
            return [action for action,res in zip(q[role],q[receipts])if res['ok']]
        l,r=ok(m),ok(n)
        if bb is None and l!=r:
            bb=m['tick']/20
            lm,rm=[Counter(map(compact,z)) for z in (l,r)]
            affected=[classes([json.loads(k)for k in f])for f in (lm-rm,rm-lm)]
            if affected==['—','—']:affected=['顺序','顺序']
        if m['states']!=n['states']:
            assert aa is not None and len(m['states'])==len(n['states'])
            step=next(t//16+1 for t in range(0,len(m['states']),16)if m['states'][t:t+16]!=n['states'][t:t+16])
            dd=(m['tick']+step)/20
            break
    if dd is None:assert len(x)==len(y)and la['checksum']==lb['checksum'] and la['result']==lb['result']
    a,b=decisions(la),decisions(lb)
    t=first_paid(a,b)
    if t is not None:assert aa is not None and aa<=t
    def total(values):
        basket=Counter()
        for (_,k,c),multiplicity in values.items():basket[k,c]+=multiplicity
        return basket
    return dict(before=u,after=v,raw_order=aa,accepted_until_first_state=bb,first_state=dd,paid=t,
                  first_before=affected[0],first_after=affected[1],different_products=total(a)!=total(b),
                  left=la['result'],right=lb['result'],net=int(lb['result']=='win')-int(la['result']=='win'),
                  pair=token(f'{seat}|{h1}|{h2}'.encode()),identical_journal=h1==h2,
                  same_final=la['checksum']==lb['checksum'])
@lru_cache(maxsize=20)
def directory(f):
    path=ROOT/f
    return path,read(path/'panel.json')['panel'],read(path/'methods.json'),read(path/'verified.json')
def row(info):
    group,folders,pairs,number=info
    stock={}
    expected=None
    for sub in folders:
        path,panel,choices,verified=directory(sub)
        case=panel[number]
        if expected is not None:assert expected==case
        expected=case
        for col,label in enumerate(choices):
            if not any(label in p for p in pairs):continue
            hit=item(path,label,number,col,verified)
            assert all(hit[0]['job'][k]==v for k,v in case.items())
            assert label not in stock
            stock[label]=hit
    return [dict(panel=group,reference=a,candidate=b,case=number+1,seat=case['side'],
                 funds=case['cash'],field=case['map'],rival=case['other'],faction=case['f'],
                 **diff(stock[a],stock[b],case['side'])) for a,b in pairs]
def table(items):
    def hit(key):return [r[key]for r in items if r[key]is not None]
    def outcome(group):
        return dict(n=len(group),won_new=sum(r['net']==1 for r in group),won_lost=sum(r['net']==-1 for r in group),
                    net=sum(r['net']for r in group))
    def metric(key):
        t=hit(key)
        return dict(n=len(t),median=median(t)if t else None,by_10=sum(x<=10 for x in t),by_60=sum(x<=60 for x in t))
    unique={r['pair']:r for r in items}
    assert all(r['net']==unique[r['pair']]['net']for r in items)
    assert len({r['case']for r in items})==len(items)
    assert all(r['same_final'] for r in items if r['identical_journal'])
    return dict(**outcome(items),unique=outcome(list(unique.values())),timings={k:metric(k)for k in
        ('raw_order','accepted_until_first_state','first_state','paid')},identical=sum(x['identical_journal']for x in items),
        same_final=sum(x['same_final']for x in items),changed_products=sum(r['different_products'] for r in items),
        first=Counter(r['first_before']+' → '+r['first_after']for r in items if r['first_before']).most_common(8))
def panels(final):
    yield '首轮',['chronicle10'],[('flotilla','shipped'),('off','shipped')]
    yield '复测',['recheck10','factor10'],[('off','shipped'),('off','mainOnly'),('off','shipped:no-ppo'),('shipped:no-ppo','shipped')]
    if final:
        assert (ROOT/'blind10/decision.json').exists() and (ROOT/'wiring10/contrasts.json').exists()
        yield '终测',['blind10','wiring10'],[('shipped','challenger'),('nonNeural','shipped'),('off','routeRules'),
                    ('routeRules','nonNeural'),('nonNeural','shipped:no-ppo'),('shipped:no-ppo','shipped')]
def main(final):
    items=[]
    totals={}
    detail=[]
    names={'flotilla':'中路试玩','shipped':'完整','off':'全关','shipped:no-ppo':'仅辅助','mainOnly':'仅 PPO',
           'challenger':'入选版','nonNeural':'路线与线性','routeRules':'仅路线复核'}
    jobs=[(name,dirs,pairs,j)for name,dirs,pairs in panels(final)for j in range(len(directory(dirs[0])[1]))]
    with ProcessPoolExecutor(max_workers=min(int(os.getenv('TF_WORKERS','2')),5))as workers:
        for block in workers.map(row,jobs,chunksize=4):items.extend(block)
    doc=['# 对照录像中，第一处分歧在哪里','',
       '每组的两列从相同初始状态出发。核对所有原始录像摘要和逐帧状态。下表的下令、状态、正价生产订单三列是出现变化的对局数。状态变化时刻为 20 帧每秒的校验值首次出现分歧，含战斗、移动、队列和其它模拟状态。','',
       '| 组别 | 基准 → 比较 | 开局 | 下令 | 状态 | 60 秒内状态 | 状态变化时间中位数（秒） | 正价生产订单 | 采购组合 | 新增胜 / 丢胜 | 不同轨迹对 | 去重后净胜差 |',
       '|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|']
    for name,dirs,pairs in panels(final):
        for a,b in pairs:
            hit=[x for x in items if (x['panel'],x['reference'],x['candidate'])==(name,a,b)]
            q=table(hit)
            counts=q['timings']
            t=counts['first_state']
            value='—'if t['median']is None else f"{t['median']:.2f}"
            u=q['unique']
            tag=name+' '+a+'->'+b
            totals[tag]=q
            mode=names[a]+' → '+names[b]
            doc.append(f"| {name} | {mode} | {q['n']} | {counts['raw_order']['n']} | {t['n']} | {t['by_60']} | {value} | {counts['paid']['n']} | {q['changed_products']} | {q['won_new']} / {q['won_lost']} | {u['n']} | {u['net']:+d} |")
            detail.append(f"**{name} · {mode}**  " + '，'.join(f"{k}（{n}）"for k,n in q['first'][:4]))
            print(tag,'paired',q['n'],'state',t['n'],'paid',counts['paid']['n'],'net',q['net'],'unique',u,flush=True)
    doc+=['','时间中位数只统计发生变化的对局。从录像中逐条提取已接受的生产命令，对照该阵营的单位价格和裁判记录。正价生产订单按时间、种类、数量与目录价配对，未计入维修支出、退款、拖动修墙等其它收支。采购组合再去掉下单时刻，包含对局时长不同引起的变化。','',
       '去重时忽略控制器名称，但保留初始设置、座位、双方全部命令、响应及逐帧摘要，基准和比较两份录像都相同才合并。这里仅做敏感性检查。轨迹不同仍可能来自相似的对手，相邻结果也可能相关。主要检验保留原定的全部开局。','',
       '## 最早改变的有效指令','',
       '只核对到第一次状态分岔的那一批为止，抵消两边完全相同的已接受指令后，列出最多四组常见变化。相同的类型可能有不同的单位、位置和目标，横杠表示该侧没有额外指令。最初的变化可能影响后续许多决策，这张表无法单独说明最后靠哪条指令取胜。','']
    for x in detail:doc+=[x,'']
    doc+=['[逐局对照表](最早分歧逐局.csv)','']
    sheet=io.StringIO(newline='')
    writer=csv.DictWriter(sheet,list(items[0]))
    writer.writeheader()
    writer.writerows(items)
    save(FOLDER/'最早分歧逐局.csv',sheet.getvalue().encode('utf-8-sig'))
    save(FOLDER/'最早分歧.md','\n'.join(doc).encode('utf8'))
    save(WORK/('all.json'if final else 'early.json'),json.dumps(totals,ensure_ascii=False,indent=1).encode())
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    main('--final'in sys.argv)
