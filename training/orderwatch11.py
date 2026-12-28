"""Select changes in both directions for synchronized review."""
import os,sys,statistics
from pathlib import Path
from collections import Counter
import lab,fieldnote11,mosaic10 as view
from chronotest10 import ROOT,read,digest,lock
from chronoreport10 import save,FOLDER
from orderreport11 import ARM,TITLE,TEST,DEV,slim,clear
from findings10 import frac,hold,decision
def choose(samples,panels):
    picks=[]
    seen=set()
    def gain(row):return row['replies']['conditional']['points']-row['replies']['original']['points']
    def take(title,match):
        for q in samples:
            changed=q['replies']['conditional'].get('kind')!=q['replies']['original'].get('kind')
            j=q['case']
            if j not in seen and changed and match(q):
                picks.append((title,q))
                seen.add(j)
                return
    take('转胜的一张订单',lambda q:gain(q)>0 and q['replies']['conditional']['result']=='win')
    take('一次失胜',lambda q:gain(q)<0 and q['replies']['original']['result']=='win')
    take('开局仅四千',lambda q:panels[q['case']]['cash']==4000)
    take('提前出工程师',lambda q:q['replies']['conditional']['kind']=='Engineer')
    take('已发现对手',lambda q:q['contact'] in ('visible','memory') and
            q['replies']['masked']['kind']!=q['replies']['conditional']['kind'])
    take('尚未接敌',lambda q:q['contact']=='none')
    take('终局输赢相同',lambda q:gain(q)==0)
    # The protocol permits leaving the original untouched on all test cases.
    # A lack of switches must be visible rather than inventing a case.
    if not picks:
        row=next((q for q in samples if q['offer']),samples[0])
        picks=[('原选择得以保留',row)]
    return picks
def films():
    samples=read(TEST/'transactions.json')
    panels=read(TEST/'cases.json')
    picks=choose(samples,panels)
    view.OUT=FOLDER/'orders'
    view.TEMP=ROOT/'mosaic11'
    view.LABELS.update(ARM)
    view.OPPONENTS.update({'reserve-screen':'慢集结 · 掩护','reserve-wing':'慢集结 · 航空','reserve-armor':'慢集结 · 装甲','reserve-coast':'慢集结 · 海岸'})
    chapters=[]
    tags=[]
    for title,q in picks:
        j=q['case']
        t=(q['offer']or {}).get('t',0.)
        origin=q['replies']['original'].get('kind')
        dest=q['replies']['conditional'].get('kind')
        intro=f"这是第 {j+1} 题，双方开局资金 {panels[j]['cash']:,}。"
        if t:
            intro+=f"第 {t:g} 秒，同一座兵营原本购买{TITLE[origin]}，完整输入的决定是{TITLE[dest]}。"
            intro+=dict(visible='下单时能直接看见敌方单位或建筑。',memory='此前已经接敌，下单时敌方离开了视野。',
                       none='下单时还没有看到过敌人。')[q['contact']]
        intro+='对照实际订单、到场时间和矿线。可以切换到屏蔽直接敌情的分支。'
        common=min(r['seconds'] for r in q['replies'].values())
        steps=sorted({z for z in (0.,max(0.,t-2.),t,t+6,t+17,60,95,142) if z<common})
        film=view.group(title,'一张真实订单',j+1,'ordercheck11',intro,dest or 'Rifle',(steps,max(0.,t-3)))
        chapters.append(film)
        tags.append(dict(case=j+1,title=title,at=t))
    view.build(0,custom=chapters)
    # Spare the viewer the training archive on a second machine.
    path=view.OUT/'index.html'
    html=path.read_text('utf8').replace('领航同局回放','兵营换单对照')
    html=html.replace('<a href="../scorecard.html">训练验收</a><a href="../chronicle.html">历史对局</a>',
                      '<a href="../实单学习.md">实单结论</a><a href="../实单对照逐局.csv">订单明细</a>')
    save(path,html.encode('utf8'))
    js=view.OUT/'review.js'
    save(js,js.read_text('utf8').replace('完整的 tactics 文件夹','完整的 orders 文件夹').encode('utf8'))
    for g,tag in zip(chapters,tags,strict=True):
        target=tuple(sorted(g['default']))
        state,order=g['forks']['/'.join(map(str,target))]
        if state is not None:
            assert tag['at']==order and abs(state-tag['at']-.05)<1e-5,(tag,state,order)
    lock(TEST/'watch.json',tags)

def book():
    r=read(TEST/'decision.json')
    samples=read(TEST/'transactions.json')
    meta=read(TEST/'evidence.json')
    learn=read(DEV/'learned.json')
    chain=read(DEV/'leaveout.json')
    picked=read(TEST/'watch.json')
    main=r['differences']['original-conditional']
    aux=r['differences']['masked-conditional']
    fixed=TITLE[r['rule']]
    method=r['arms']
    count=r['queries']
    changed=r['changed']
    offers=[z['offer']for z in samples if z['offer']]
    first=statistics.median(o['t']for o in offers) if offers else None
    lines=['# 兵营换单能否改善战果','',
         f"在 {r['cases']} 个新开局中，完整输入的网络改变了 {changed} 笔实际订单。相对原单新增 {main['win_up']} 胜，丢掉 {main['win_down']} 胜。"+('通过了事先设定的检验。'if r['passed'] else '未通过全部检验，保留原有生产策略。'),'',
         '[双屏看换兵前后](orders/index.html)　·　[逐笔订单与校验值](实单对照逐局.csv)','',
         '### 先把意见变成真订单','',
         f"1,152 个开发开局中有 384 个旧控制，先重跑并逐字节核对 384 份录像。连同每次可行的换兵，共 {learn['number']:,} 场。{learn['heads']['line']} 次可改成另一种战斗兵，{learn['heads']['engineer']} 次可提前造工程师。两组可重合。同一张兵单的替代结果对照原单学习。",'',
         f"开发集排除整类对手再预测，按局势选择后净增 {chain['comparisons']['conditional_original']['win_up']-chain['comparisons']['conditional_original']['win_down']:+d} 胜。固定偏好是「{fixed}」，按开发集总分确定。用完整输入与屏蔽直接敌情两套方法，各学两种替代的增分，每项训练 24 个小网络。对所有权重重新训练核对摘要。开发成绩不计入测试。",'',
         f"新开局与此前试题分开，覆盖 24 类对手。使用标准独立裁判逐帧重放 {meta['schedule']['checked_replays']:,} 场。{count} 个开局符合换单条件，{r['cases']-count} 个没有可用窗口，全部参与主比较。"+(f"首次机会的中位时刻是第 {first:g} 秒。 " if first else '')+
         f"其中 {r['contact'].get('visible',0)} 次能直接看到敌方，{r['contact'].get('memory',0)} 次此前见过，{r['contact'].get('none',0)} 次尚未见过。",'',
         '每个窗口只选择一张订单。已核对第一笔火箭兵购买成功、裁判在同一时刻接受同一座兵营的训练指令、先前全部命令和状态一致、另一方同批指令相同。之后原控制器继续执行。最终校验值不同并不等同于获胜。','',
         '| 方案 | 胜 | 负 | 未决 | 保持 | 替换战斗兵 | 改买工程师 | 观察到同款出厂 |','|---|---:|---:|---:|---:|---:|---:|---:|']
    for name in method:
        score=meta['overall']['methods'][name]
        catalog=r['counts'][name]
        selected=catalog['choice']
        lines+=['| '+ARM[name]+' | '+' | '.join(str(score[k])for k in ('win','loss','draw'))+' | '+
          ' | '.join(str(selected.get(a,0))for a in ('keep','line','engineer'))+' | '+str(catalog['ready'])+' |']
    lines+=['','保持和改买只统计有窗口的局面。出厂是 14 秒内观察到新到的同种单位，可能来自另一笔订单。','']
    if 'fixed'not in method:lines+=['固定偏好在开发时选了原单，复用同一份记录。','']
    lines+=['| 对照 | 样本 | 新增胜 / 丢胜 | 胜率差 | 保守 95% 区间 | p |','|---|---:|---:|---:|---:|---:|']
    def add(key,v):
        lo,hi=v['win_ci95_pp']
        lines.append(f"| {key} | {v['n']} | {v['win_up']} / {v['win_down']} | {v['delta_win_pp']:+.2f} | {lo:+.2f} 至 {hi:+.2f} | {frac(v['p_win'])} |")
    add('完整输入对原单',main)
    if 'fixed'in method:add('完整输入对固定偏好',r['differences']['fixed-conditional'])
    add('完整输入对屏蔽敌情',aux)
    for key,desc in [('cash4000','4,000 资金'),('cash50000','50,000 资金'),('prior_sight','见过对手'),('no_sight','尚未见敌')]:
        if key in r['splits']:add(desc,r['splits'][key])
    lines+=['','单位为百分点。先检验完整输入对原单，达到门槛后才检验固定偏好，其余比较仅描述。预定检验要求双侧精确 McNemar 的 p 小于 0.05 且保守区间下界为正。资金和接敌分组均为完整输入相对原单。','',
          f"在训练和决策时屏蔽 25 个敌情、交战与侦察字段，和完整输入相比有 {r['direct']} 张订单不同。两者仍有相同的紧急防守和原生产规则，选择也会受到己方状态影响。不能将这项差异外推为取消侦察的代价。",'']
    lines+=fieldnote11.order_section(samples)
    lines+=['### 精选对照','']
    for i,item in enumerate(picked):
        lines+= [f"- 第 {i+1} 组「{item['title']}」来自第 {item['case']} 题，观察第 {item['at']:g} 秒。"]
    lines+=['','仅针对这批等资脚本对战。不能据此推算对真人的胜率。','']
    save(FOLDER/'实单学习.md',('\n'.join(lines)+'\n').encode('utf8'))
    print('Published actual purchases',len(lines),len(picked),flush=True)

if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and __debug__
    for step in sys.argv[1:]:{'films':films,'book':book}[step]()
