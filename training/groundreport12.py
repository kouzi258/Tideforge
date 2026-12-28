"""Verify every real movement, replicated action, and result under the frozen rules."""
import os,sys,json,csv,io
from pathlib import Path
from collections import Counter
import lab,groundfarm12 as farm,groundstats12,relief12 as bot
from chronotest10 import ROOT,read,lock,digest
from grounddata12 import DEV,TEST,BRANCHES,ARMS,file,tag,audit,marks,deviations,choose
from chronoreport10 import FOLDER,save
LABEL=dict(original='原绕行',fixed='固定偏好',conditional='神经网络')
OPTION=dict(keep='原绕行',flank='短步侧绕',screen='后撤集结')
WORDS={'towers':'塔','garrison':'驻军楼','eligible':'全部可调整','4000':'4,000 开局','50000':'50,000 开局'}

def evaluate():
    methods=farm.seal()
    model=bot.load_model(DEV/'network.json')
    stamp=read(TEST/'verified.json')
    cases=read(TEST/'cases.json')
    assert len(cases)==len({farm.c.repeat.key(a) for a in cases})==768
    schedule=read(TEST/'allocation.json')
    fresh=farm.allocations(methods,[marks(read(file(TEST,j)))[0]for j in range(len(cases))],model)
    assert fresh==schedule
    seen=set()
    rows=[]
    for j,(case,recipe)in enumerate(zip(cases,schedule,strict=True)):
        base=None
        replies={}
        actual={}
        for name in methods:
            i=BRANCHES.index(name)
            plan=recipe[name]
            src=plan['index']
            if src==i or plan['extra']:
                match=read(file(TEST,j,i))
                assert match['job']==farm.job(TEST,j,i,case,methods)
                q,z=audit(TEST,match)
                if not i:base=q
                assert q==base and z['chosen']==plan['arm']==choose(model,name,base)
                assert z['sha']==stamp[z['tag']]['sha256']
                if i:deviations(replies['original'],z)
                if plan['extra']:deviations(actual[src],z)
                actual[i]=z
                assert z['tag']not in seen
                seen.add(z['tag'])
            replies[name]=actual[src]
            assert replies[name]['chosen']==choose(model,name,base)
        rows.append(dict(case=j,offer=base,replies=replies))
    assert seen==set(stamp)
    lock(TEST/'routes.json',rows)
    result=groundstats12.calculate(rows,cases,list(methods),schedule)
    assert result['total']==len(seen)
    result.update(source={k:digest(TEST/(k+'.json')) for k in ('routes','allocation','verified','sealed','cases')})
    lock(TEST/'decision.json',result)
    print('Controls, chosen waypoints, repeat checks and outcomes verified',result['total'],result['checks'],flush=True)
    print('Choices',result['choices'],'results',result['results'],flush=True)
    for name,v in result['pairs'].items():
        print(name,v['win_up'],v['win_down'],v['delta_win_pp'],v['p_win'],v['win_ci95_pp'],flush=True)
    return result

def export(rows,cases,arms):
    buf=io.StringIO(newline='')
    keys='case branch match source cash side team enemy map opponent offered t uid unit order target fort_id start goal waypoint selection next_seconds observed_seconds hp_left displacement forward margin result end checksum movie_sha256'
    out=csv.writer(buf)
    out.writerow(keys.split())
    for j,(row,scene)in enumerate(zip(rows,cases,strict=True)):
        o=row['offer']
        for k in arms:
            a=row['replies'][k]
            alias=BRANCHES[int(a['tag'][1:3])]
            z=[j+1,k,a['tag'],alias,*[scene[v]for v in ('cash','side','f','ef','map','other')],int(bool(o))]
            if o:
                nxt=a['next_command']
                dt,hp,d,g,dist=a['steps'][-1]
                z+=[o['tick']/20,*[o[v]for v in ('uid','kind','prior','work','fort','from','goal')],
                   o['menu'][a['chosen']],a['chosen'],nxt[0]/20 if nxt else '',dt/20,hp,d,g,dist]
            else:z+=['']*16
            z+=[a['result'],a['seconds'],a['checksum'],a['sha']]
            assert len(z)==len(keys.split())
            out.writerow(z)
    save(FOLDER/'绕塔逐局.csv',buf.getvalue().encode('utf-8-sig'))

def book(result):
    d=read(DEV/'learned.json')
    c=read(DEV/'leaveout.json')['pairs']['conditional']
    p=result['pairs']['original-conditional']
    test=result['window']
    ci=p['win_ci95_pp']
    short='通过预定的胜率检验。'if result['passed']else '没能通过预定的胜率检验。'
    def net(m):return m['win_up']-m['win_down']
    lines=['# 领航遇到塔或驻军楼，换一条移动指令有用吗','',
      f"768 个新开局中，{result['offers']} 局在前 180 秒出现了可以调整的绕行，网络实际调整了 {result['changes']} 局。包括其余沿用原动作的开局，新增 {p['win_up']} 胜，丢掉 {p['win_down']} 胜，净变化 {net(p):+d}。{short}",
      f"胜率变化 {p['delta_win_pp']:+.2f} 个百分点，保守 95% 区间为 {ci[0]:+.2f} 到 {ci[1]:+.2f}，双侧精确 p = {p['p_win']:.5g}。",
      '这是一次单独的额外探索。仅修改原策略最终已经写好的一个移动落点。守矿、驻防、技能、反碾压、避弹和紧急状态优先。随后照常接管，每 0.1 秒都有机会再改令。','',
      '| 策略 | 胜 | 负 | 未决 | 保持 | 侧绕 | 集结 | 无机会 |','|---|---:|---:|---:|---:|---:|---:|---:|']
    for k in result['arms']:
        r=result['results'][k];v=result['choices'][k]
        lines.append('| '+LABEL[k]+' | '+' | '.join(str(r.get(a,0))for a in ('win','loss','draw'))+' | '+
                     ' | '.join(str(v.get(a,0))for a in (*ARMS,'skip'))+' |')
    lines+=['',f"开发集采用上一项实验的 1,152 个自动开局，只复用开发题。逐个重打原路径并比对整份录像，所有原始摘要相同。每种实际可行的新落点都单独跑完全场，共 {d['number']:,} 场。"]
    for a in ARMS[1:]:
        lines.append(f"- {OPTION[a]}在 {d['slots'][a]} 局可用，其中 {d['nonzero'][a]} 局胜、负或未决的结局有变。")
    lines+=['',f"每项新动作训练 24 个网络。按对手家族整体留出做开发诊断，网络净变化 {net(c):+d} 胜。开发集固定偏好为{OPTION[d['fixed']]}。"]
    if d['fixed']=='keep':
        lines+=['固定偏好与原策略在全部开局相同，仅列一行。']
    else:
        z=result['pairs']['fixed-conditional']
        lines.append(f"相对固定偏好，网络净变化 {net(z):+d} 胜，p = {z['p_win']:.5g}，该项只有在网络先超过原策略后才用来判断是否有额外收益。")
    lines+=['','### 兵有没有真的走出去','',
        f"实际换令中有 {test['no_immediate_change']} 局前两帧的状态摘要仍相同。网络分支有 {test['follow']['conditional']['instant']} 局在 0.1 秒后又对同一兵发出有效指令。{test['short']} 组有一方提前结束，未观察满 12 秒。",'',
        '| 比较窗口 | 组数 | 仍在场 | 平均剩余血量 | 阵地射界外 | 比起点更接近目标 |',
        '|---|---:|---:|---:|---:|---:|']
    for b,n in [('common','共同时间'),('complete','满 12 秒')]:
        z=test[b]
        if not z['n']:continue
        for k in ('original','conditional'):
            m=z[k]
            lines.append(f"| {n} · {LABEL[k]} | {z['n']} | {m['present']} | {m['mean_hp']:.1f}% | {m['outside']} | {m['forward']} |")
    lines+=['','共同时间取两条分支都能观测的最后一刻，最多 12 秒。只看动过这条指令的对局。仍在场按本方名单与生命值判断，失去该兵计零。射界按决策时的已知阵地及估计射程计算，不能代替实际伤害。离目标更近的计数也要求该兵仍在场。','',
       '| 分组 | 题数 | 变胜 | 丢胜 | 净变化 |','|---|---:|---:|---:|---:|']
    for k in WORDS:
        z=result['splits'][k]
        if z:lines.append(f"| {WORDS[k]} | {z['n']} | {z['win_up']} | {z['win_down']} | {net(z):+d} |")
    ver=result['repeat_types']
    lines+=['',f"按相同开局、相同落点归并后，有 {result['distinct']:,} 场不同对局。{result['reuse']} 处复用同一份结果。其中 {sum(result['checks'].values())} 次由对应控制器独立重跑，指令、回执与逐帧状态均一致。抽检含无调整机会 {ver.get('skip',0)} 局、有机会但选择原单 {ver.get('keep',0)} 局、选择同一个新落点 {ver.get('changed',0)} 局。检查共运行 {result['total']:,} 场。独立样本仍为 768 组。",'',
        '所有新开局沿用相等资金、原有视野和 900 秒时限。固定偏好和网络用相同菜单。开发训练目标取八成终局得分加两成局部保全，正式判断只看全部开局的配对胜率。预先要求 p 小于 0.025，且保守 95% 区间下界为正。探索不更换正式策略，结果不能代表真人胜率。','',
        '[同步比较绕塔落点](ground/index.html)　·　[逐局动作、坐标和成绩](绕塔逐局.csv)　·　[训练与录像](绕塔训练与录像.zip)']
    save(FOLDER/'绕塔学习.md',('\n'.join(lines)+'\n').encode('utf8'))

def main():
    assert os.getenv('TF_QUIET')=='1'and __debug__
    result=evaluate()
    export(read(TEST/'routes.json'),read(TEST/'cases.json'),result['arms'])
    book(result)
if __name__=='__main__':main()
