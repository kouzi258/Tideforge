"""Generate the human-readable study log from verified, immutable sources."""
from pathlib import Path
import json,os,sys
from chronoreport10 import FOLDER,read,save
ROOT=Path(__file__).resolve().parent/'runs'
NAME={'Phoenix':'归潮 0.11.7','preview':'领航初测','rc':'领航候选','field':'野战版','patrol':'巡防版','flotilla':'中路试玩版',
      'off':'模型全关','shipped:no-ppo':'仅关 PPO','shipped':'续训前的完整领航','mainOnly':'只用 PPO',
      'challenger':'入选版','sameRules':'新规则配旧权重','sameRulesOff':'新规则关闭模型','routeRules':'仅保留路线复核',
      'nonNeural':'保留路线复核和线性评分','guard10':'空投前检查火力','guard01':'按驻军射程避险','guard11':'空投与驻军避险',
      'supply':'采购响应','combined':'组合配置','estimate':'三个阶段均可调整','filtered':'只在筛选出的阶段调整',
      'opening':'只调整开局','strict':'提高调整门槛','integrated':'组合配置与选策','funding':'调整一次采购','repeat':'允许二次采购调整'}
def label(k):return 'PPO 第 '+k[5:]+' 批'if k.startswith('epoch')else NAME[k]
def table(k):return read(ROOT/k/'evidence.json')
def hold(q):return f"{q['win']} 胜 {q['loss']} 负 {q['draw']} 未决"
def lookup(q,a,b):return next(x for x in q['overall']['contrasts']if (x['reference'],x['candidate'])==(a,b))
def frac(p):return '< 0.0001' if p<1e-4 else f'{p:.4f}'
def part(v):
    return f"{v['win_up']} / {v['win_down']} | {v['delta_win_pp']:+.2f} | {v['win_ci95_pp'][0]:+.2f} 至 {v['win_ci95_pp'][1]:+.2f} | {frac(v.get('adjusted',v.get('adjusted_aux',v['p_win'])))}"
def effects(pairs):
    return ['| 对照版相对基准 | 新增胜 / 丢胜 | 胜率差 | 保守 95% 区间 | p |','|---|---:|---:|---:|---:|']+[
             f'| {name} | {part(item)} |'for name,item in pairs]+['']
def records(data,keys):
    return ['| 版本 | 胜 | 负 | 未决 | 胜率 |','|---|---:|---:|---:|---:|']+[
       f"| {label(k)} | {v['win']} | {v['loss']} | {v['draw']} | {v['win_pct']:.2f}% |"
       for k in keys for v in [data['overall']['methods'][k]]]+['']
def decision(q):
    p=q.get('adjusted',q.get('adjusted_aux',q['p_win']))
    lo,hi=q['win_ci95_pp']
    if p<.05 and lo>0:return '有正收益'
    if p<.05 and hi<0:return '出现退步'
    return '还不能确认稳定收益'
def first_minute():
    data=read(ROOT/'branches10/first60.json')
    names=dict(current='原计划',screen='防守',prospect='扩矿',industry='重工',recon='侦察')
    first_kind=dict(Barracks='兵营',Refinery='精炼厂',Factory='重工厂',Airfield='机场',Plant='电厂')
    lines=['','### 第一分钟，命令有没有变成兵力','',
          f"取 {data['n']} 个开局，每局只调整第一次计划。下表首笔订单和最终战果用全部开局。经济与到场记录只用五条分支均打满 60 秒的 {data['all_60']} 组，避免一边已结束而另一边还在运营。",'',
          '| 首轮计划 | 第一笔订单 | 平均收入 | 平均步兵到场 | 驻军局数 | 补给站局数 | 订重工局数 | 重工产品到场局数 | 胜场 |',
          '|---|---|---:|---:|---:|---:|---:|---:|---:|']
    for k in data['labels']:
        r=data['counts'][k]
        kinds='、'.join(first_kind.get(x,x)+' '+str(n)for x,n in r['first'].items())
        lines.append(f"| {names[k]} | {kinds} | {r['earned']:.0f} | {r['soldiers']:.2f} | {r['garrison']} | {r['station']} | {r['ordered_factory']} | {r['deployed_vehicles']} | {r['all'].get('win',0)} |")
    lines+=['','到场按新造单位首次出现在己方列表计，不计开局赠送或增援。驻军以首次进入中立建筑为准，补给站以实际持有为准。收入使用裁判的累计收入。对同一局改计划有时会改变侦察和交战，因此不能把全部胜负差都归因于第一笔订单。','',
            '[下载 800 条首单与第一分钟记录](开局首单与前60秒.csv)。采购时间列按 60 秒截尾，未下单记 60。','']
    return lines
def first_bill():
    data=read(ROOT/'acquire10/effects.json')
    names={'counter':'反制','column':'装甲','wing':'空军','recon':'侦察','expand':'扩矿'}
    lines=['### 军费分配有没有改变订单','',
           '只比较同一开局、同一时刻且局势完全相同的分支。每个有效窗口都尝试五种采购调整。它们共用原计划作为对照，各行不能相加当独立局面。订单和状态比较到干预后 34 秒或其中一边先结束，胜负比较到终局。','',
           '| 最早介入秒数 | 意图 | 局面 | 状态改变 | 付款种类或时间改变 | 采购组合改变 | 终局分改善 | 终局分下降 |',
           '|---:|---|---:|---:|---:|---:|---:|---:|']
    for r in data['groups']:
        lines.append(f"| {r['phase']} | {names[r['arm']]} | {r['n']} | {r['state']} | {r['purchase']} | {r['basket']} | {r['better']} | {r['worse']} |")
    lines+=['','采购组合忽略付款时刻，按数量与种类核对。终局分按获胜、未决、失败依次下降一级。全部结果只用于检查行动到执行的过程。','']
    return lines
def follow_bill():
    audit=read(ROOT/'trajectories10/finance.json')
    old,new=audit['unchanged'],audit['changed']
    same=old['phases']['当轮仅出现原方案也下的同款订单']
    lost=old['phases']['付款项目未在同次决策成交']
    target=old['n']-same-lost
    assert audit['n']==old['n']+new['n']==len(audit['data'])
    assert old['changed_orders']==old['different_final']==0 and new['n']==new['changed_orders']==new['different_final']
    return ['### 模型改了主意，兵营和工厂是否真的下单','',
        f"按整类对手留出时，采购模型给出 {audit['n']} 次不同建议。按相同输入重跑，所有录像逐字节一致。其中 {new['n']} 次在下次预算复核前就改变了付费订单，且终局校验值不同。其余 {old['n']} 次到共同观察期结束都没改订单，终局校验值也相同。",'',
        f"没有改动的建议中，{same} 次原方案在相同时刻也下了同款订单，{lost} 次有明确付款目标但没有在对应决策时下单，{target} 次没有形成或保留具体付款项。多个原因同时发生时，按执行阶段只归入一项。",'',
        '这里只统计裁判接受且价格大于 0 的生产指令，含建筑。未计入维修、技能、出售及其它收支。共同观察期取双方仍在场的前 34 秒。归因只追踪到下一次预算复核。校验值变化并不代表赢了。','',
        '[逐次核对 72 次建议和订单](采购建议执行追踪.csv)　·　各次预算复核前的决策记录见复算包中的 `training/runs/trajectories10/finance.json`。','']

def recovery():
    q=read(ROOT/'recovery10/contrasts.json')
    s=read(ROOT/'recovery10/stability.json')
    notes=['## 保留相同的开局，换一个策略接手','',
     '本节是锁定题单后的补充诊断，不改变选拔和升级条件。用全关脚本开局，从原 512 组复测中取领先与落后各 64 组局面。每一行都接管同一批局面。完整与入选两行来自前面的交接试验，其余三行是新增对照。','',
     '| 版本 | 领先 64 组 | 落后 64 组 |','|---|---|---|']
    groups=q['groups']
    for k in q['order']:
        notes.append('| '+label(k)+' | '+' | '.join(hold(groups[g]['methods'][k]) for g in ('lead','behind'))+' |')
    notes+=['','| 切换项 | 领先时新增胜 / 丢胜 | 落后时新增胜 / 丢胜 |','|---|---:|---:|']
    for a,b,title in [('nonNeural','shipped','启用全部神经网络'),('shipped:no-ppo','shipped','加回 PPO')]:
        def show(g):
            pair=next(v for v in groups[g]['contrasts']if (v['reference'],v['candidate'])==(a,b))
            return f"{pair['win_up']} / {pair['win_down']}"
        notes+=['| '+title+' | '+show('lead')+' | '+show('behind')+' |']
    import continuation10
    verified=continuation10.check()
    restart=sum(g['original_off_vs_restart']['same_checksum']for g in groups.values())
    notes+=['',f"每次接管前先核对逐帧状态摘要和双方资产。接管者用本席视野重建判断，内部记忆可能有差异。另逐条检查 128 组的五种接管方式，交接前的命令、回执和逐帧摘要全部一致。以全关接管对比全关从头打到底，胜负结果相同的有 {verified['same_result']} 组，终局校验值相同的有 {restart} 组，整场指令、回执与逐帧摘要完全相同的有 {verified['same']} 组。原始 512 局和接手样本重叠，不能相加。",'',
        '## 收益是否集中在少数对手上','',
        '以下仍是那 1,024 组开局，按不同角度拆分。正、平、负分别表示净增胜场为正、为零和为负的对手种类数。逐一去掉某个对手或家族，列出剩下的最小到最大净胜场。最后两列是各自子集内的净增胜场。','',
        '| 改动 | 对手正 / 平 / 负 | 去一对手 | 去一家族 | 新对手 256 组 | 去掉四千后 832 组 |',
        '|---|---:|---:|---:|---:|---:|']
    for row,title in zip(s['checks'],('整体神经网络','辅助神经网络','PPO','空投防护'),strict=True):
        v=row['other']
        span=lambda m:f"{m['omit_min']:+d} 至 {m['omit_max']:+d}"
        delta=lambda m:m['win_up']-m['win_down']
        assert row['unseen']['n']==256 and row['other_cash']['n']==832
        notes+= [f"| {title} | {v['up']} / {v['unchanged']} / {v['down']} | {span(v)} | {span(row['group'])} | {delta(row['unseen']):+d} | {delta(row['other_cash']):+d} |"]
    notes+=['','### 胜负在什么时候确定','',
        '每格为该时刻累计胜场 / 累计败场。分母始终是 1,024，余下为尚在对战或未决。同一开局的胜负不能因为换一个时刻重复累计。','',
        '| 版本 | 60 秒 | 120 秒 | 180 秒 | 300 秒 | 600 秒 | 终场 |','|---|---:|---:|---:|---:|---:|---:|']
    for k in ('nonNeural','shipped:no-ppo','shipped','challenger'):
        ts=s['pace'][k]
        notes+=['| '+label(k)+' | '+' | '.join(f"{ts[str(t)]['win']} / {ts[str(t)]['loss']}"for t in (60,120,180,300,600,900))+' |']
    notes+=['','[盲测与接手逐局明细](盲测与接手逐局.csv)　·　[五种模型配置同局明细](网络组件同局明细.csv)','']
    return notes

def compile_book():
    old=table('chronicle10')
    repeat=table('recheck10')
    fourth=table('factor10')
    lead,deficit=map(table,['chronicle10/lead','chronicle10/behind'])
    step=table('round10')
    defence=table('landing10')
    sel=table('selection10')
    end=table('blind10')
    transfer=table('blind10/transfer')
    final=read(ROOT/'blind10/decision.json')
    split=read(ROOT/'wiring10/contrasts.json')
    probes=read(ROOT/'wiring10/probes.json')
    n=final['decision']['variant']
    ruling=final['decision']['eligible_for_release']
    assert split['primary']['reference']=='nonNeural'and split['primary']['candidate']=='shipped'
    counts=0
    frames=0
    for key in ('chronicle10','chronicle10/lead','chronicle10/behind','recheck10','factor10','blind10','blind10/transfer','wiring10','recovery10'):
        meta=read(ROOT/key/'verified.json')
        assert len(meta)==table(key)['schedule']['checked_replays']
        counts+=len(meta)
        frames+=sum(m['ticks']for m in meta.values())
    old3=lookup(old,'off','shipped')
    second=lookup(repeat,'off','shipped')
    net=split['primary']
    ppo=split['steps'][-1]
    policy=final['primary']
    add=[]
    add+=['# 铸潮 · 领航从归潮到新策略的同局验证','',
       f"保留路线规则和线性海运评分后，启用原版全部神经网络，胜率差为 **{net['delta_win_pp']:+.2f} 个百分点**，{decision(net)}。单独在辅助模型之上加回 PPO，差值为 {ppo['delta_win_pp']:+.2f} 个百分点，{decision(ppo)}。",
       '',f"本次开发复赛选中「{label(n)}」。盲测 1,024 个等资开局，和续训前的原版相比，新增 {policy['win_up']} 个胜场，丢掉 {policy['win_down']} 个胜场。"+('通过预定验收，具备升级资格。'if ruling else '未通过全部升级条件，保留原版。'),'',
       '[在同一时钟下看两边战局](tactics/index.html)　·　[查看所有比较和分组](scorecard.html)　·　[查看历代同局记录](chronicle.html)','',
       '## 从最老到最近一次试玩','',
       '先跑留存版本，再使用同一版代码切换模型。每列都打相同的 96 局。历史版本各自带原有脚本和权重，统一使用当前裁判、地图和单位规则。与巡防版代码一样的指挥台副本没有重复计入。','']
    add+=records(old,['Phoenix','preview','rc','field','patrol','flotilla','off','shipped:no-ppo','shipped'])
    add+=['候选、野战、巡防三版各自携带的模型权重相同。中路试玩和续训前完整领航的模型权重也相同。相邻版本还改变了决策程序，无法单凭代际差推断学习是否成功。','',
          '同一局面接手时，恢复接手方可见的情报和己方部队，核对前缀与资产。首轮观测初始化有一处缺失，已在独立的 warm10 适配器中按己方观测恢复矿厂、配车和收入。首轮的四个接手版本均使用同一处理。','',
          '| 接手条件 | 可用局面 | 中路试玩 | 全关 | 仅关 PPO | 完整 |','|---|---:|---|---|---|---|']
    for title,data in [('领先',lead),('落后',deficit)]:
        add.append('| '+title+' | '+str(data['schedule']['cases'])+' | '+' | '.join(hold(data['overall']['methods'][k])for k in ('flotilla','off','shipped:no-ppo','shipped'))+' |')
    add+=['','## 用 512 个新开局复测模型开关','']
    add+=records(fourth,['off','mainOnly','shipped:no-ppo','shipped'])
    add+=effects([('首轮 96 题，完整对全关',old3),('复测，完整对全关',second),
         *[(('复测，启用辅助配置' if u['reference']=='off' else '复测，在辅助配置上启用 PPO')+' *',u)for u in repeat['auxiliary']],
         *[(('追加，只用 PPO 对全关'if u['reference']=='off'else '追加，在 PPO 上启用辅助配置')+' *',u)for u in fourth['additional']]])
    add+=['单位均为百分点，胜率分母包括未决。主问题使用同一开局的双侧精确 McNemar 检验，需要 p 小于 0.05 且保守区间排除 0。星号是各自一组内的 Holm 校正结果。原复测和追加列各自校正。首轮与复测分开，不把相同对局重复计算。',
      '',f"完整对全关的复测结果为 {decision(second)}。全关时也跳过部分基地车路线复核。辅助配置还含线性海运评分，因此需要下文的隔离比较。",'',
      '## 继续训练后发生了什么','']
    train=read(ROOT/'cadence10/proof.json')
    validation=read(ROOT/'branches10/model.json')['validation']
    movement=read(ROOT/'cadence10/motion.json')['policies'][-1]
    budget=read(ROOT/'acquire10/model.json')['held_groups']
    bank=read(ROOT/'acquire10/samples.json')
    learned=read(ROOT/'branches10/samples.json')
    start=validation['start']
    add+=[
      f"- MAP-Elites 在 384 场搜索中保留了 16 种实测行为组合。另测了先攒兵的对手，32 组中有 24 组主力晚出发。",
      f"- 以实战 0.1 秒的下令间隔完成 {train['games']:,} 场 PPO 训练，采集 {train['steps']:,} 个决策。含 144 次劣势和 96 次优势接手。按轨迹重算 {train['batches']} 次更新，所有权重摘要一致。",
      f"- 同一输入重新决策，最终 PPO 改变了 {movement['overall']['switches'][0]:,} 次作战方向。但标准开局中，首个作战方向仍有 {movement['groups']['start']['choices']['pressure']:,} / {movement['groups']['start']['n']:,} 选正面施压。",
      f"- 五种行动分支共 {learned['episodes']:,} 局。按整类对手留出预测，开局 {start['n']} 个局面中，{start['applied']['current']} 个沿用原计划，净增 {start['new_wins']-start['lost_wins']:+d} 胜。接触阶段净增 {validation['contact']['new_wins']-validation['contact']['lost_wins']:+d} 胜。",
      f"- 采购模型在 {bank['n']} 个有效窗口比较六种安排，含未触发的控制局共 {bank['trials']:,} 场。按整类对手留出预测，早期和稍后两个窗口净增胜场分别为 {budget['28']['wins']:+d}、{budget['62']['wins']:+d}。留组结果只用于挑选候选。",
      '', '[行动分支与实际执行](行动分支与实际执行.csv)　·　[采购分支与实际执行](预算分支与实际执行.csv)','',
      '### 开发初筛与复赛','', '主策略初筛和战术初筛使用不同的 160 题。复赛另抽 320 题。各自都有同组原版，不能跨组直接相减。','']
    add[-4:]=first_minute()+first_bill()+follow_bill()+add[-4:]
    for title,study in [('主策略初筛',step),('战术初筛',defence),('候选复赛',sel)]:
        add+=[f'**{title}**','']+records(study,study['schedule']['order'])
    summary=read(ROOT/'selection10/selection.json')
    pick=summary['preferred']
    assert n==pick and summary['clears_original']==final['decision']['cleared_dev']
    subset=sel['groups']['cash_band']['4000']
    f=summary['scores'][pick]
    chosen=lookup(sel,'shipped',pick)
    latest=lookup(sel,'shipped','epoch18')
    banked=lookup(sel,'shipped','funding')
    add+=['### 为什么选了这一版','',
        '先按胜 2 分、未决 1 分、负 0 分比较。再分别拿掉每一种对手和整个对手家族，用剩下的最小分差检查稳定性。候选必须在最不利的剔除后仍领先，全组多赢，并且 4,000 开局总分损失不超过 4 分。','',
        f"原版在 {subset['n']} 个 4,000 开局赢 {subset['methods']['shipped']['win']} 场，「{label(pick)}」赢 {subset['methods'][pick]['win']} 场。入选版全组多 {f['net']} 分，排除最有利的对手后只多 {f['worst']} 分。",'',
        f"第 18 批 PPO 新增 {latest['win_up']} 胜也丢了 {latest['win_down']} 胜，未决减少，按上述计分比原版少 {-summary['scores']['epoch18']['net']} 分。采购模型和原版的终局校验值相同的有 {banked['same_checksum']} 局，空投防护和原版相同的有 {chosen['same_checksum']} 局。开发选择看过多个候选，这些差异不能直接计为升级证据。",'',
        '入选版只改变了空投前的火力检查，权重和原版相同。盲测中两列用原权重，另两列关闭模型，分别核对原规则和新规则。该项只能验证空投防护。完整网络的贡献另用下方的隔离试验检验。','']
    add+=['## 唯一候选的盲测','',
      '先锁定候选、代码、权重与题单，再启用子代理封存的四类对手。未见对手共 256 个开局，其余为已知类型的新开局。所有对局双方起始资金相同。4,000 和 50,000 的端点只覆盖可变参数对手。','']
    add+=records(end,end['schedule']['order'])
    add+=effects([('入选版对原版',policy)]+[(label(z['candidate'])+' 相对 '+label(z['reference'])+' *',z)for z in final['auxiliary']])
    overall=lookup(end,'off','shipped')
    def wins_delta(bucket,key):
        rows=end['groups'][bucket][key]['methods']
        return rows['shipped']['win']-rows['off']['win']
    positive=sum(wins_delta('other',s)>0 for s in end['groups']['other'])
    add+=[f"续训前完整策略比全关新增 {overall['win_up']} 胜、丢掉 {overall['win_down']} 胜，16 类对手中有 {positive} 类净增。陌生对手上净增 {wins_delta('group','blind')} 胜，4,000 开局净增 {wins_delta('cash_band','4000')} 胜，去掉所有 4,000 开局后仍净增 {overall['win_up']-overall['win_down']-wins_delta('cash_band','4000')} 胜。",'',
          f"按阵营拆开看，海堤净增 {wins_delta('f','seawall')} 胜，岚翼净增 {wins_delta('f','gale')} 胜。这里比较的是完整开关，包含规则路径变化。是否来自网络本身请看下方隔离试验。",'']
    add+=['| 验收项 | 结果 |','|---|---|']
    for t,k in [('开发复赛达标','cleared_dev'),('盲测主要胜率检验与区间同时通过','passed_primary'),('去掉单类对手仍改善且低资金降幅未越线','robust'),('同规则下新模型单独获益','newer_weights_help')]:
        add+=['| '+t+' | '+{None:'未更换网络',True:'通过',False:'未通过'}[final['decision'][k]]+' |']
    add+=['','| 情景 | 样本 | 续训前 | 入选版 |','|---|---:|---|---|']
    for desc,part in [('新对手',final['unseen']),('4,000 开局',end['groups']['cash_band']['4000']),
                      ('50,000 开局',end['groups']['cash_band']['50000']),('领先接手',final['recovery']['lead']),('逆风接手',final['recovery']['behind'])]:
        add.append('| '+desc+' | '+str(part['n'])+' | '+hold(part['methods']['shipped'])+' | '+hold(part['methods']['challenger'])+' |')
    add+=['','接手题单来自较早复测对局，在满足条件的时刻截取。接手局和赛后分组不计入主要胜率检验。','',
          '## 原版中神经网络本身的增量','',
          '仍用同一批 1,024 个盲测开局。复用原版的完整与全关记录，另外补三列。路线复核方案保留原版的开局保护和路线代价判断，起始网络路线分设为零。线性海运评分有独立的决策时钟。','']
    add+=records(split,['off','routeRules','nonNeural','shipped:no-ppo','shipped'])
    add+=effects([('完整对保留规则与线性评分',net)]+[(t+' *',z)for t,z in zip(
       ['恢复路线规则','加入线性海运评分','加入辅助神经网络','加入 PPO'],split['steps'])])
    add+=['四个相邻步骤使用单独一组 Holm 校正。切换顺序可能影响每一步的边际贡献。此检验只问续训前的领航启用网络有何影响，结论不能替代续训版本的盲测。','',
          '用两个原生对手进行运行时核验。按最低、最高资金取样。如有预期调用未见到，按题单顺序增补至多八局。数字是各探针的合计调用次数，不能直接比较使用频率。','',
          '| 分支 | 仅复核路线 | 线性海运 | 导航网络 | 工业网络 | 威胁预测 | PPO |','|---|---:|---:|---:|---:|---:|---:|']
    for arm in ('off','routeRules','nonNeural','shipped:no-ppo','shipped'):
        counts0=probes['total'][arm]
        add+=['| '+label(arm)+' | '+' | '.join(str(counts0.get(k,0))for k in ('ruleReview','evaluate','navigation','industry','predict','forward'))+' |']
    for arm,gaps in probes['not_observed'].items():
        if gaps:add+=['',f"{label(arm)} 的探针没有触发 {', '.join(gaps)}。"]
    import wealth10
    add+=['']+wealth10.text()+recovery()
    add+=['','## 复查资料','',f'有录像的正式对照与补充各列共检查 {counts:,} 场、{frames:,} 帧。另列训练与开发筛选，不计入上述核验次数。全部实验是本机自动对战。双方只用各自视野，赛后复盘可看全局。正常比赛最长 900 游戏秒。获胜概率只针对这里的抽样对手，不能估算对真人胜率。','']
    for name,file in [('首轮录像','对照录像与逐局数据.zip'),('第二轮录像','网络复测与完整录像.zip'),('仅主策略','仅主策略补充录像.zip'),
          ('盲测与接手','最终盲测与接手录像.zip'),('隔离验证','神经网络隔离验证录像.zip'),('同步战术回放','同步战术回放.zip'),
          ('权重、轨迹与复算工具','训练轨迹与复算工具.zip'),('压缩包摘要','SHA256.txt')]:
        assert (FOLDER/file).is_file()
        add.append('- ['+name+']('+file+')')
    if (FOLDER/'最早分歧.md').is_file():add+=['','[第一条不同的命令与第一帧不同的状态](最早分歧.md)']
    if (FOLDER/'实战/试打说明.md').is_file():add+=['','[打开实战比较与快捷方式说明](实战/试打说明.md)']
    body='\n'.join(add)+'\n'
    save(FOLDER/'领航验证与训练结论.md',body.encode('utf8'))
    print('Readable checks',counts,frames,len(body),flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and __debug__
    compile_book()
