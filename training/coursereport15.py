"""Report all development/validation outcomes and actual refinery receipts."""
from collections import Counter
import csv,io,os,sys,json
from coursefarm15 import DEV,DEV0,TEST,TEST0,read,lock,video,digest,file,bot,proof10,LABELS
from chronoreport10 import FOLDER,save
LABEL=dict(original='原计划',divert='有机会就改道',adaptive='网络选择')
def result(row,arm):
    return row['alt']if row['offer']and(arm=='divert'or arm=='adaptive'and row['chosen'])else row['old']
def checks(rows,cases,model):
    baseline=read(TEST0/'verified.json');extra=read(TEST/'verified.json')
    assert len(rows)==len(cases)==768
    track=Counter();seen=set();tallies=Counter()
    for i,r in enumerate(rows):
        q=r['offer']
        assert i==r['case']and r['chosen']==bot.take(model,q)
        a,b=r['old'],r['alt']
        assert baseline[a['tag']]['sha256']==a['sha']
        assert a['header']==b['header']and a['prefix']==b['prefix']and bool(q)==b['chosen']
        if not q:assert a['body']==b['body']
        if r['ran']:
            assert extra[b['tag']]['sha256']==b['sha']
            seen.add(b['tag'])
        k='skip' if not q else 'change' if r['chosen']else 'decline'
        assert r['repeat']==(track[k]<(12 if not q else 24))
        if r['repeat']:seen.add('v02_%04d'%i)
        track[k]+=1
    assert seen==set(extra)
    return dict(checked=sum(z['ticks']for z in extra.values()),repeated=sum(r['repeat']for r in rows),ran=len(extra),
        altered=track['change'],offered=len(rows)-track['skip'],no_menu=track['skip'])
def summary(rows,cases):
    n=len(rows)
    totals={}
    data={k:[result(r,k)for r in rows]for k in LABELS}
    for k,column in data.items():
        casesum=Counter(v['result']for v in column)
        active=[v for v in column if v['chosen']]
        def changed(row,v):return row['old']['body']!=v['body']
        totals[k]=dict(win=casesum['win'],loss=casesum['loss'],draw=casesum['draw'],changed=sum(
            changed(r,v)for r,v in zip(rows,column)),accepted=sum(v['use']is not None for v in active),
            course=len(active),moves=sum(v['move']is not None for v in active),
            moved_differently=sum(v['chosen']and v['move']!=r['old']['move']for v,r in zip(column,rows)),
            landed=sum(v['dock']is not None for v in active),placed=sum(v['placement']is not None for v in active),
            center=sum(v['placement']is not None and r['offer']['mine']==6 for r,v in zip(rows,column)),
            objective=sum(v['placement']is not None for v in column),
            keep_mined=sum(v['chosen']and r['old']['placement']is not None for v,r in zip(column,rows)),
            invalid=sum(v['chosen']and v['use']is None for v in column))
    pair=lambda a,b,index:proof10.paired(data[a],data[b],index,False)
    reports={name:pair(a,b,range(n))for name,a,b in [('adaptive','original','adaptive'),
              ('extra','divert','adaptive'),('divert','original','divert')]}
    groups={}
    for name,fn in (('双岬海峡',lambda r,c:c['map']=='strait'),('断潮湾',lambda r,c:c['map']=='bay'),
              ('4,000',lambda r,c:c['cash']==4000),('4,000 至 10,000',lambda r,c:c['cash']<=10000),
              ('高于 10,000',lambda r,c:c['cash']>10000),('存在选项',lambda r,c:r['offer']),
              ('争夺中矿',lambda r,c:r['offer']and r['offer']['mine']==6)):
        part=[j for j,(r,c)in enumerate(zip(rows,cases)) if fn(r,c)]
        if not part:continue
        groups[name]=dict(n=len(part),offers=sum(bool(rows[j]['offer'])for j in part),
             acts=sum(rows[j]['chosen']for j in part),adaptive=pair('original','adaptive',part),divert=pair('original','divert',part))
    passed=lambda d:d['p_win']<.025 and d['win_ci95_pp'][0]>0
    return dict(total=totals,pairs=reports,groups=groups,primary=passed(reports['adaptive']),extra=all(passed(reports[k])for k in ['adaptive','extra']))
def verify_inputs():
    import coursefarm15 as f
    assert f.frozen_model()==read(TEST/'entry.json')['learned']
    for folder,prior in ((DEV,DEV0),(TEST,TEST0)):
        meta=read(folder/'entry.json')
        assert meta['schedule']==digest(folder/'cases.json')
        assert meta['receipts']==digest(prior/'verified.json')
        assert meta['design']==digest(DEV/'design.json')
        data=read(folder/'samples.json')
        assert data['entry']==digest(folder/'entry.json')
        assert data['verified']==digest(folder/'verified.json')
    assert meta['model']==digest(DEV/'network.json')and meta['training']==digest(DEV/'samples.json')
def report():
    verify_inputs()
    rows=read(TEST/'samples.json')['rows']
    cases=read(TEST/'cases.json')
    m=bot.load_model(DEV/'network.json')
    proof=checks(rows,cases,m)
    stats=summary(rows,cases)
    lock(TEST/'summary.json',dict(analysis=stats,audit=proof,sources={k:digest(TEST/(k+'.json'))for k in ['entry','cases','samples','verified']}))
    p=stats['pairs']['adaptive']
    dev=read(DEV/'leaveout.json')
    absent=sum(v['no_transfer_record'] for r in rows for v in (r['old'],r['alt']))
    capped=sum(v['nav_limited']and v['dock']is None for r in rows for v in (r['old'],r['alt']))
    verdict='达到超过旧路线的预设门槛。' if stats['primary']else '未达到超过旧路线的预设门槛。'
    learn='同时超过固定改道，符合本次学习收益条件。' if stats['extra']else '还不能认定学会选择时机带来稳定增益。'
    note=['# 基地车突袭和改道扩矿','','实战问题是已有矿在运转时，下一次基地车正面突袭或沿海包抄，有没有更值得去的落脚点。保持相同部队、资金与指令间隔。只改一次基地车的规划，落地、危险撤退和购买一律留给原控制器决定。','',
        f"在 768 组完整开局里，网络采纳了 {proof['altered']} 次改道。对原版增加 {p['win_up']} 胜、丢掉 {p['win_down']} 胜。{verdict}{learn}默认对手保持不变。",'',
        '[两条路线同步回放](course/index.html)　·　[逐局记录](基地车路线逐局.csv)　·　[训练和录像包](基地车选路训练.zip)','',
        '## 网络用到了哪些信息','',
        f"网络通过 {len(m['features'])} 个特征读取本席信息，包含侦察时效、已知墙体、脆弱矿车、火力覆盖、支援、收入与资金估算、占楼、剩余电力和可重建能力。候选陆矿先检查地形、威胁、已有产线和预计收支。预算允许抵达后再等最多 46 秒，预测总时长至多 82 秒。友军支援影响排序，未要求已经有单位守在矿旁。敌方资金、撤退诱导和驻军火力是估计。",'',
        f"开发的 1,152 组原单中，{m['head']['n']} 组有可用的选项。以成对终局得分变化为目标，训练 24 个小网络。按完整脚本类别留出评估，网络在开发题上改了 {sum(dev['choices'])} 次，增加 {dev['adaptive']['win_up']} 胜，丢 {dev['adaptive']['win_down']} 胜。开发成绩不能代替下表。",'',
        '## 保留开局的全部结果','',
        '| 路线 | 胜 | 负 | 未决 | 改道 | 全场轨迹变动 | 收车成功 | 移动 | 附近展开 | 目标矿厂落地 | 相同开局按原计划也落地 |',
        '|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|']
    for key,s in stats['total'].items():
        note.append('| '+LABEL[key]+' | '+' | '.join(str(s[q])for q in 'win loss draw course changed accepted moves landed placed keep_mined'.split())+' |')
    note+=['',f'有选项的原计划和改道记录中，有 {absent} 条缺失转移日志，仅凭同批次收车成功回执和决策记录核对。另有 {capped} 条展开日志可能截断，展开状态标为未知。','', '收车记录为基地车在决策后 3 秒内收到已接受的转换命令。移动为随后 30 秒内收到已接受的移动命令。展开限同一辆车到目标矿 27 格以内，位置取整。落地只算决策后在目标位置成功放下精炼厂，未要求已配车或一直存活。末列只对确实改道的同一子集，统计原计划下也能落地的局数。前三列按所有开局计。','',
        '| 对比 | 多赢 | 丢胜 | 胜率变化 | 保守 95% 区间 | 双侧 p |',
        '|---|---:|---:|---:|---:|---:|']
    for k,name in [('adaptive','网络相对原版'),('extra','网络相对固定改道'),('divert','固定改道相对原版')]:
        z=stats['pairs'][k]
        lo,hi=z['win_ci95_pp']
        note.append(f"| {name} | {z['win_up']} | {z['win_down']} | {z['delta_win_pp']:+.2f} 个百分点 | {lo:+.2f} 至 {hi:+.2f} | {z['p_win']:.5g} |")
    note+=['','| 观察分组 | 开局 | 可改道 | 网络采纳 | 固定改道净胜变化 | 网络净胜变化 |','|---|---:|---:|---:|---:|---:|']
    for name,g in stats['groups'].items():
        net=lambda k:g[k]['win_up']-g[k]['win_down']
        note.append(f"| {name} | {g['n']} | {g['offers']} | {g['acts']} | {net('divert'):+d} | {net('adaptive'):+d} |")
    note+=['',f"测试阶段复用绕塔试验事先封存的 768 个原计划控制局。新跑 {proof['ran']} 场，其中 {proof['repeated']} 场专门复核重复选项，独立复核新录像 {proof['checked']:,} 帧。同一选择只计一次。没有时窗内突袭决策的局面不生成多余分支。此试验与绕塔学习共享控制，不能合并为两轮独立样本。分组相互重叠，只用于诊断，不能外推真人胜率。",'']
    s=io.StringIO(newline='')
    out=csv.writer(s)
    out.writerow('number map cash side faction other decision_seconds entity from original_raid mine pad target route source choice use move dock nav_capped transfer_missing placement result end match sha256'.split())
    for j,(r,c)in enumerate(zip(rows,cases)):
        q=r['offer']or{}
        for k in LABELS:
            v=result(r,k)
            out.writerow([j+1,c['map'],c['cash'],c['side'],c['f'],c['other'],q.get('tick',0)/20 if q else '',q.get('uid'),
              q.get('origin'),q.get('action'),q.get('mine'),q.get('pad'),q.get('point'),k,v['label'],int(v['chosen']),
              v['use'],v['move'],v['dock'],v['nav_limited'],v['no_transfer_record'],v['placement'],v['result'],v['seconds'],'movies/'+v['tag']+'.tfr',v['sha']])
    save(FOLDER/'基地车路线逐局.csv',s.getvalue().encode('utf-8-sig'))
    save(FOLDER/'基地车选路.md',('\n'.join(note)+'\n').encode())
    print('MCV',proof,p['win_up'],p['win_down'],p['p_win'],stats['primary'],stats['extra'],flush=True)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    report()
