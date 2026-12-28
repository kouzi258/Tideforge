"""Post-test sensitivity to repeated opponents. Only stdlib and exported columns.
Run with python robust14.py <folder with 网络组件同局明细.csv>.
"""
import os,sys,json,csv,io,zipfile,hashlib
from pathlib import Path
from collections import defaultdict,Counter
from itertools import product
PANEL='网络组件同局明细.csv'
INDEX='神经网络隔离结果.json'
CHOICE=[('全部网络','shipped','nonNeural',61),('辅助网络','shipped:no-ppo','nonNeural',52),
        ('加回 PPO','shipped','shipped:no-ppo',9)]
def flip(v):
    """Count sign choices with integer multiplicities; no normal approximation."""
    target=abs(sum(v))
    poly=Counter({0:1})
    for z in v:
        temp=Counter()
        for s,n in poly.items():
            temp[s-z]+=n
            temp[s+z]+=n
        poly=temp
    assert sum(poly.values())==2**len(v)
    return sum(n for s,n in poly.items() if abs(s)>=target)/2**len(v)
def input_table(root):
    src=(root/PANEL).read_bytes()
    proof=(root/INDEX).read_bytes()
    if (root/'神经网络隔离验证录像.zip').is_file():
        with zipfile.ZipFile(root/'神经网络隔离验证录像.zip')as z:
            assert z.read('columns.csv')==src and z.read('contrasts.json')==proof
    pairs=defaultdict(dict)
    for row in csv.DictReader(io.StringIO(src.decode('utf-8-sig'))):
        j=int(row['number'])
        k=row['arm']
        assert k not in pairs[j]and row['result']in {'win','draw','loss'}
        pairs[j][k]=row
    assert sorted(pairs)==list(range(1,1025))
    for j,v in pairs.items():
        assert set(v)=={'nonNeural','shipped:no-ppo','shipped','routeRules','off'}
        assert len({tuple(r[t]for t in ('cash','faction','enemy','map','other','side','group'))for r in v.values()})==1
    return list(pairs.values()),hashlib.sha256(src).hexdigest()
def effects(data,a,b):
    w=lambda r,k:int(r[k]['result']=='win')
    return {j:{'other':r[a]['other'],'group':r[a]['group'],'d':w(r,a)-w(r,b),'before':w(r,b),'after':w(r,a)}
           for j,r in enumerate(data)}
def study(data,label,a,b,goal):
    x=effects(data,a,b)
    total=sum(q['d']for q in x.values())
    n=len(x)
    assert total==goal
    groups={}
    for level in ['other','group']:
        z={}
        for name in dict.fromkeys(q[level] for q in x.values()):
            rows=[q for q in x.values() if q[level]==name]
            ds=[q['d'] for q in rows]
            z[name]=dict(n=len(ds),before=sum(q['before']for q in rows),after=sum(q['after']for q in rows),
                won=ds.count(1),lost=ds.count(-1),change=sum(ds),remaining=total-sum(ds))
        d=[k['change'] for k in z.values()]
        assert len(d)==(16 if level=='other'else 10)
        if level=='other':assert all(q['n']==64 for q in z.values())
        left=min((v['remaining']*100/(n-v['n']),k)for k,v in z.items())
        p=flip(d)
        assert p==sum(abs(sum(s*y for s,y in zip(sig,d)))>=abs(total)
                        for sig in product((-1,1),repeat=len(d)))/(2**len(d))
        groups[level]=dict(table=z,exact=p,positive=sum(v>0 for v in d),negative=sum(v<0 for v in d),
               tied=d.count(0),least=left)
    return dict(title=label,delta=goal,groups=groups)
def export(root):
    assert __debug__
    data,sha=input_table(root)
    runs=[study(data,*q) for q in CHOICE]
    text=['# 结果会不会由一两类对手决定','','用相同的 1,024 组盲测数据复核，每种模拟对手占 64 组。全部网络比较完整领航与规则和线性评分对照。辅助网络在此对照上只开导航、工业和威胁预测。PPO 比较完整领航和仅关闭 PPO 的版本。','',
    '同一对手的 64 局可能相关。先把每种对手的净增胜场合起来，一次翻转一整种对手的符号，再穷举所有可能。再把同类别脚本并在一起，按原有 10 个较粗的分组重复计算。按组翻转假设各组可以独立交换正负，样本少且脚本会共用逻辑，所以只作为敏感性检查。这是赛后补充分析，不改变原先的判定标准。','',
    '| 比较 | 净增胜局 | 对手中正 / 平 / 负 | 按种翻转 p | 按组翻转 p | 任去一种后的最小胜率差 |',
    '|---|---:|---:|---:|---:|---:|']
    for s in runs:
        z=s['groups']['other'];g=s['groups']['group']
        text.append(f"| {s['title']} | {s['delta']:+d} | {z['positive']} / {z['tied']} / {z['negative']} | {z['exact']:.6f} | {g['exact']:.6f} | {z['least'][0]:+.2f} 个百分点 |")
        print(s['title'],z['positive'],z['tied'],z['negative'],z['exact'],g['exact'],z['least'],g['least'])
    text+=['','## 每种对手各 64 组','','| 对手 | 规则和线性 | 辅助 | 完整 | 网络新增 / 丢掉的胜局 | 网络净增 | PPO 净增 |',
        '|---|---:|---:|---:|---:|---:|---:|']
    y,h,p=[s['groups']['other']['table'] for s in runs]
    for k,q in y.items():
        t=h[k];u=p[k]
        assert u['before']==t['after'] and q['after']==u['after']
        text.append(f"| {k} | {q['before']} | {t['after']} | {q['after']} | {q['won']} / {q['lost']} | {q['change']:+d} | {u['change']:+d} |")
    text+=['','去掉一种对手后，剩下 960 组开局。表中平表示两列胜场相同，未分胜负的对局都算未获胜。对手名为实验脚本标识，blind0 至 blind3 是留出的模拟对手。按对手条件敏感性复核不能预测对真人的胜率。','',
           '[逐局原始分列](网络组件同局明细.csv)　·　[包括 10 大类的分组数据](对手敏感性.json)　·　[用 Python 3 复算](robust14.py)']
    (root/'对手敏感性.md').write_bytes(('\n'.join(text)+'\n').encode('utf-8'))
    (root/'对手敏感性.json').write_bytes((json.dumps(dict(sha256=sha,comparisons=runs),indent=2,ensure_ascii=False)+'\n').encode('utf-8'))
    target=root/'robust14.py'
    if not target.exists() or target.resolve()!=Path(__file__).resolve():
        target.write_bytes(Path(__file__).read_bytes())
if __name__=='__main__':export(Path(sys.argv[1])if len(sys.argv)>1 else Path(__file__).resolve().parent)
