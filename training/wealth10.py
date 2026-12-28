"""Explain the fixed full-versus-no-network contrast by opening circumstances.
Subgroups are descriptive. They have no role in selecting or fitting any weights.
"""
from collections import Counter
from chronotest10 import read,ROOT,lock,digest
import proof10
BASE=ROOT/'blind10'
P=ROOT/'wiring10'
ARMS=('nonNeural','shipped:no-ppo','shipped')
TEAM=dict(seawall='海堤',gale='岗翼')
def report():
    src=read(P/'contrasts.json')
    cases=read(P/'panel.json')['panel']
    assert digest(P/'panel.json')==digest(BASE/'panel.json')and len(cases)==1024
    results={}
    for k in ARMS:
        d=BASE if k=='shipped'else P
        pos=read(d/'methods.json').index(k)
        meta=read(d/'verified.json')
        assert src['receipts'][d.name]==digest(d/'verified.json')
        col=[]
        for j,case in enumerate(cases):
            tag=f'v{pos:02}_{j:04}'
            item=read(d/'films'/(tag+'.json'))
            assert item['job']['label']==k and all(item['job'][n]==v for n,v in case.items())
            assert item['checksum']==meta[tag]['checksum']
            col.append(dict(result=item['result'],checksum=item['checksum']))
        results[k]=col
    def part(ids):
        counts={}
        for k in ARMS:
            tally=Counter(results[k][i]['result']for i in ids)
            counts[k]={a:tally[a]for a in ('win','loss','draw')}
        def compare(a,b):
            z=proof10.paired(results[a],results[b],ids,False)
            return {k:z[k]for k in ('n','win_up','win_down','delta_win_pp','delta_score_pp','same_checksum','transition')}
        return dict(n=len(ids),columns=counts,all=compare(ARMS[0],ARMS[2]),aux=compare(ARMS[0],ARMS[1]),ppo=compare(ARMS[1],ARMS[2]))
    allrows=part(range(len(cases)))
    for name,v in zip(('all','aux','ppo'),(src['primary'],src['steps'][-2],src['steps'][-1])):
        assert all(v[k]==y for k,y in allrows[name].items()if k!='transition')
    parts={}
    def subset(title,pred):parts[title]=part([j for j,q in enumerate(cases)if pred(q)])
    subset('4,000',lambda q:q['cash']==4000)
    subset('4,001 到 10,000',lambda q:4000<q['cash']<=10000)
    subset('10,001 到 25,000',lambda q:10000<q['cash']<=25000)
    subset('25,001 到 49,999',lambda q:25000<q['cash']<50000)
    subset('50,000',lambda q:q['cash']==50000)
    subset('4,000 到 10,000 合计',lambda q:q['cash']<=10000)
    subset('超过 10,000 合计',lambda q:q['cash']>10000)
    for a in TEAM:
        subset(TEAM[a],lambda q:q['f']==a)
        for b in TEAM:
            subset(TEAM[a]+' 对 '+TEAM[b],lambda q:q['f']==a and q['ef']==b)
    subset('四类新对手',lambda q:q['group']=='blind')
    assert sum(p['n']for p in list(parts.values())[:5])==len(cases)
    return dict(source=digest(P/'contrasts.json'),cases=digest(P/'panel.json'),total=allrows,groups=parts)

def save():
    record=report()
    lock(P/'budget.json',record)
    for k,q in record['groups'].items():
        print(k,q['n'],[q['columns'][n]['win']for n in ARMS],q['all']['win_up'],q['all']['win_down'],flush=True)
def text():
    data=read(P/'budget.json')
    assert data['source']==digest(P/'contrasts.json')
    parts=data['groups']
    low=parts['4,000 到 10,000 合计']
    high=parts['超过 10,000 合计']
    def net(q):return q['win_up']-q['win_down']
    def counts(q):return '/'.join(str(q[k])for k in ('win','loss','draw'))
    def wins(q):return ' 到 '.join(str(q['columns'][k]['win']) for k in (ARMS[0],ARMS[-1]))
    def lost(q):return ' 到 '.join(str(q['columns'][k]['loss'])for k in (ARMS[0],ARMS[-1]))
    z=data['total']['ppo']['transition']
    lines=['## 在哪些开局更有帮助','',
        f"把前两个资金档合看，4,000 到 10,000 的 {low['n']} 局，开网络前后胜场从 {wins(low)}，净变化 {net(low['all']):+d}。超过 10,000 的 {high['n']} 局，胜场从 {wins(high)}，败场从 {lost(high)}。这是看过总分后的分组观察，不能把 10,000 当成策略切换线。",'',
        '以下三列依次是保留规则和线性评分、再加辅助网络、再加 PPO。格内为胜 / 负 / 未决。净增胜场按相同开局配对，正负分别为多赢和丢胜。','',
        '| 分组 | 题数 | 保留规则和线性评分 | 加辅助网络 | 完整 | 全部网络新增 / 丢胜 | 辅助净增 | PPO 净增 |',
        '|---|---:|---|---|---|---:|---:|---:|']
    for label,q in parts.items():
        lines+=['| '+label+f" | {q['n']} | "+' | '.join(counts(q['columns'][k])for k in ARMS)
           +f" | {q['all']['win_up']} / {q['all']['win_down']} | {net(q['aux']):+d} | {net(q['ppo']):+d} |"]
    lines+=['','分组有重叠，不能累加。阵营以被测领航的一方为先。每组对比固定本方及对方阵营，但不同阵营的对手和题目并非完全相同。不能据此估算阵营本身的平衡性。','',
        f"只加回 PPO 时，原来失败的对局有 {z['loss']['win']} 局转胜、{z['loss']['draw']} 局拖到时限。同时原有胜局中有 {z['win']['loss']} 局转败、{z['win']['draw']} 局未决。胜负互换和拖到时限都在发生，单看败场减少会高估赢下对局的能力。",'']
    return [s.replace('岗翼','岚翼')for s in lines]
if __name__=='__main__':save()
