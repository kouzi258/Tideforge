"""Identify actual positive evidence for a center expansion in already played games.
No use of the other seat's fog, no inference from a missing event in a bounded buffer.
"""
from __future__ import annotations
import csv,io,json,os
from collections import Counter
from math import dist
from territory14 import read,ROOT,FOLDER,save,lock,OUT,ARMS,pads

def decode(row):
    arm=row['arm']
    origin='wiring10' if arm in ['nonNeural','shipped:no-ppo'] else 'blind10'
    f=ROOT/origin/'films'/(row['tag']+'.json')
    d=read(f)
    assert d['job']['label']==arm and str(d['checksum'])==row['checksum'] and d['job']['map']==row['map']
    assert d['result']==row['result'] and d['seconds']==float(row['end'])
    s,i,n=d['strategy'],d['intelligence'],d['navigation']
    center=pads(row['map'])[6]['pad']
    assert center==[0,12]
    horizon=min(180.,d['seconds'])
    places=json.loads(row['placed'])
    # Claims are neither exhaustive (there are direct construction paths) nor guarantees.
    surveys=[(x[0],x[2]) for x in s if x[1]=='survey']
    claims=[(x[0],x[2]) for x in i if x[1]=='fund-site']
    first=lambda vals: min(vals,default=None)
    def query(t):
        mid=first(time for time,m in places if time<=t and m==6)
        xfer=[e for e in n if e[0]<=t and e[1]=='transfer']
        centers=[e for e in xfer if dist(e[4],center)<=27]
        docks=[e for e in n if e[0]<=t and e[1]=='dock' and dist(e[4],center)<=27]
        prepare=first(tm for tm,k in surveys+claims if k==6 and tm<=t)
        ss=[e for e in surveys if e[0]<=t]
        cc=[e for e in claims if e[0]<=t]
        return dict(held=any(e[0]<=t and e[1]=='crossing-held' for e in i),
                    patrol=any(e[0]<=t and e[1]=='crossing-patrol'for e in i),
                    blocked=any(e[0]<=t and e[1]=='crossing-denied'for e in i),
                    first_count=bool(ss),first_mid=bool(ss and ss[0][1]==6),
                    survey=any(k==6 for tm,k in ss),fund=any(k==6 for tm,k in cc),
                    planned=prepare is not None,completed=prepare is not None and mid is not None and mid>=prepare,
                    first_elsewhere=bool(ss and ss[0][1]!=6),center=mid is not None,
                    moves=bool(xfer),attack=any(e[2]in ['gate','coast'] for e in xfer),
                    expand=any(e[2]=='extend'for e in xfer),approach=bool(centers),
                    near_expand=any(e[2]=='extend' for e in centers),docked=bool(docks),
                    dock_fill=any(mid is not None and mid>=e[0]for e in docks),
                    heldplan=any(e[0]<=t and e[1]=='crossing-held' and prepare is not None and prepare>=e[0]for e in i),
                    clipped=(len(s)>=260 and s[-1][0]<t or len(i)>=750 and i[-1][0]<t or len(n)>=155 and n[-1][0]<t))
    def names(k):return [[e[0],e[2],e[3],e[4]]for e in n if e[1]==k]
    return dict(number=int(row['number']),arm=arm,tag=row['tag'],map=row['map'],side=int(row['side']),cash=int(row['cash']),
                result=row['result'],end=d['seconds'],early=query(horizon),all=query(d['seconds']),
                surveys=surveys,claims=claims,placed=places,moves=names('transfer'),docks=names('dock'),
                key_events=[e for e in i if e[1]in {'crossing-held','crossing-patrol','crossing-denied'}],
                nav_len=len(n),strategy_len=len(s),intel_len=len(i),sha=row['sha'])

def scan():
    with (FOLDER/'整局矿位逐局.csv').open(encoding='utf-8-sig',newline='')as f:
        rows=[decode(r)for r in csv.DictReader(f) if r['sample']=='blind10']
    assert len(rows)==len({(r['number'],r['arm'])for r in rows})==4096
    assert Counter(r['arm']for r in rows)=={k:1024 for k in ARMS}
    def measure(rows,t):
        stats=[r[t]for r in rows]
        return {'n':len(rows),**{k:sum(s[k]for s in stats)for k in stats[0]}}
    groups=dict(zip(('全关','规则和线性','仅关 PPO','完整'),[[r for r in rows if r['arm']==k]for k in ARMS]))
    all_full=groups['完整']
    groups.update({'完整 · 双岬海峡':[r for r in all_full if r['map']=='strait'],
        '完整 · 断潮湾':[r for r in all_full if r['map']=='bay'],
        '完整 · 4,000':[r for r in all_full if r['cash']==4000],
        '完整 · 部署过路口驻军':[r for r in all_full if r['all']['held']]})
    scores={phase:{name:measure(items,phase)for name,items in groups.items()if items}for phase in ('early','all')}
    assert scores['all']['完整']['center']==43 and scores['early']['完整']['center']==12
    data=io.StringIO(newline='')
    w=csv.writer(data)
    w.writerow(list(rows[0]))
    for r in rows:w.writerow([json.dumps(v,ensure_ascii=False,separators=(',',':'))if isinstance(v,(dict,list))else v for v in r.values()])
    save(FOLDER/'中路调度逐局.csv',data.getvalue().encode('utf-8-sig'))
    lock(OUT/'transit.json',scores)
    return scores
def book(scores):
    clean=scores['all']['完整']
    notes=['# 领航为什么很少开中矿','','原封不动读取盲测的 4,096 份策略和调度记录，再与 [实际放置回执](整局矿位.md) 核对。仅用记录中的正面证据。选址、调度、驻军与建厂可以各自独立发生，几个表格的数字不能累加。','',
           f"完整领航在 {clean['first_count']} 局留下常规矿位勘察记录，首次选中中央矿的有 {clean['first_mid']} 局。全程至少一次通过常规勘察或预留矿位提到中矿的有 {clean['planned']} 局，其中 {clean['completed']} 局随后放下中央矿厂。另一些放置来自开局、基地车或直接建造等路径。",'',
           f"基地车在 {clean['moves']} 局发起转移，其中 {clean['attack']} 局至少一次使用正面或沿岸突袭，{clean['expand']} 局至少一次明确选择扩矿。{clean['docked']} 局曾在中央矿周围约 27 格内展开，{clean['dock_fill']} 局随后首次在中矿落地。移动终点和展开点为日志中的取整坐标，接近中矿不代表计划开矿或已满足建造条件。",'',
           '## 两道实际的选择','',
           '1. 常规探矿优先已有矿厂和基地附近的位置，周围发现敌军会降低评分。双岬海峡出生地离中矿约 175 格，附近还有更近的陆矿和海矿。断潮湾离中矿较近，同时更容易和敌人接触。基地车的导航网络只在若干行动里选一项，选择扩矿时的候选矿位先由风险和距离函数决定。','',
           '2. 驻军指向的是可控路口。领航的常规配置启用了路口驻军与保护矿车，但没有开启实验性的优先中矿、车队护送和中路搬家开关。占楼不会自动产生中矿建造任务。仅凭这些记录无法证明调整后胜率会提高。','']
    def table(phase,title,keys,labels):
        notes.extend(['### '+title,'','| 分组 | '+' | '.join(labels)+' |','|---|'+'---:|'*len(keys)])
        for name,s in scores[phase].items():
            notes.append('| '+name+' | '+' | '.join(str(s[k])for k in keys)+' |')
        notes.append('')
    for p,name in [('early','开战至 180 秒或更早结束'),('all','整局')]:
        table(p,name+' · 选址','n held first_count first_mid survey fund planned completed center clipped'.split(),
            ['局数','路口驻军','有勘察','首次中矿','勘察过中矿','中矿预留','两者之一','之后落地','所有中矿落地','触及记录上限'])
        table(p,name+' · 基地车','n moves attack expand approach near_expand docked dock_fill'.split(),
            ['局数','出发','突袭','扩矿','目标靠近中矿','扩矿且目标靠近','中矿附近展开','展开后首次落地'])
    notes+=['每列按对局计一次。勘察为 survey，预留为 fund-site。预留指规划器选中可用矿位，不意味着钱已付。驻军为 crossing-held，仅指规划器记下的那一座路口建筑。最后一行按整局中是否出现过这条记录筛选，不要求在观察期内。','',
      '判定随后落地使用同局先后顺序，两个事件之间可能发生改令。只要任一日志已满且最后事件早于观察截止就标记记录上限，早期成绩会受对局提前结束影响。没有记录不能直接断言从没考虑过该位置。','',
      '[逐局选址、基地车调度与落点](中路调度逐局.csv)']
    save(FOLDER/'中路调度.md',('\n'.join(notes)+'\n').encode('utf8'))
    print('Navigation',clean)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    book(scan())
