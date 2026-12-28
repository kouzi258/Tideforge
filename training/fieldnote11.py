"""Explain map control and economic conversion on matching replay prefixes."""
from collections import Counter
from pathlib import Path
import csv,io,os,sys,json
from chronoreport10 import FOLDER,save
from chronotest10 import ROOT,read,lock,digest
from findings10 import label
import objectives11 as obj
P=obj.P
KIND={'house':'普通驻军楼','took_supply':'占补给站','second':'双矿','middle':'中矿','water_ore':'海矿','factory':'重工','tech2':'二本',
      'built_tank':'新坦克','outage':'断矿','resumed':'复矿','engaged_tower':'锁定敌塔','tower_lock':'被塔锁定',
      'loss_after_lock':'锁定后减员','lost_Gunship':'损失直升机','water':'海矿','sea_mcv':'海上基地车','loaded':'运兵船载客','sent_empty_lander':'可见空运兵船',
      'factory_again':'恢复重工','took_workshop':'占汽修厂','took_hospital':'占医院','enemy_building':'夺敌建筑'}
COLUMNS=('house','took_supply','second','middle','water_ore','factory','tech2','built_tank')
COUNTER=('outage','resumed','engaged_tower','tower_lock','loss_after_lock','lost_Gunship','sea_mcv','loaded','sent_empty_lander')
def rows(name):
    key=name.replace('/','-')
    record=read(P/(key+'.json'))
    design=read(P/(key+'-frozen.json'))
    assert design['script']==digest(Path(obj.__file__)) and record['order']==design['labels']
    assert [[r['tag'],r['sha']]for r in record['rows']]==design['cases']
    return record

def matched(panel,labels,group=None,allow=None):
    by={k:{}for k in labels}
    for item in panel['rows']:
        if item['arm']not in by or (group and item['group']!=group)or(allow is not None and item['number']not in allow):continue
        slot=by[item['arm']]
        assert item['number']not in slot
        slot[item['number']]=item
    ids=sorted(by[labels[0]])
    assert all(sorted(r)==ids for r in by.values())
    facts={k:Counter()for k in labels}
    for i in ids:
        end=min(r[i]['clip']for r in by.values())
        assert len({tuple(row[i][name]for name in ('map','cash','side','start','faction'))for row in by.values()})==1
        for name,series in by.items():
            entry=series[i]
            facts[name].update(k for k,t in entry['first'].items()if t<=end)
            facts[name]['short']+=int(end-entry['start']<180)
            facts[name]['games']+=1
    return facts
def table(titles,matched_rows,keys=COLUMNS):
    lines=['| 版本 | 开局 | '+' | '.join(KIND[k]for k in keys)+' |','|---|'+'---:|'*(len(keys)+1)]
    for k,c in matched_rows.items():
        lines.append('| '+titles[k]+' | '+str(c['games'])+' | '+' | '.join(str(c[key])for key in keys)+' |')
    return lines+['']

def chronicle():
    old=rows('chronicle10')
    h=matched(old,old['order'])
    titles={k:label(k)for k in h}
    lines=['# 从归潮到领航，拿下了哪些地方','',
      f"用正式裁判重放同一组 96 个开局的全部 {len(old['rows']):,} 场录像。同一开局下的九个版本均看到最早结束的那一刻，最多 180 秒。有 {h['Phoenix']['short']} 组提前截断。以下按开局计数，一局同类行为只记一次。",'']
    lines+=table(titles,h)+['普通驻军楼要求确有乘员，排除临时工事。占补给站使用工程师完成占领的事件，医院和汽修厂另外统计。双矿要求同时有两座已投产的精炼厂配有矿车，中矿为两张图的 6 号陆上矿，海矿按地图配置识别。重工需要就绪，二本按实际科技等级，新坦克按开局后生成事件统计。','']
    lines+=table(titles,h,COUNTER)+['断矿记录从有配车的矿厂降到零，复矿记录随后再次有配车矿厂。两项无法区分被摧毁、出售或暂时脱离。海上基地车要求确在水面，载客要求运兵船确有乘员。可见空运兵船要求己方空船进入敌方视野。','',
        '锁定是单位当前交战目标。锁定后减员指己方移动单位曾被防御塔瞄准，3 秒内出现同一编号的摧毁事件，排除了基地车。不能据此把击杀归给该塔。占领、出厂和被摧毁取自原始事件，其余状态每 2 秒取样，可能漏掉短暂控制。','']
    transfer=rows('blind10/transfer')
    lines+=['## 领先或落后时接手','',
        '每组从双方相同的交接状态开始，各自最多观察后续 180 秒。交接前已经拥有的矿区、驻军和科技若仍能观测到也计入。只统计发生在交接后的占领和新坦克事件。','']
    for key,title in [('lead','领先接管'),('behind','逆风接管')]:
        tally=matched(transfer,transfer['order'],key)
        lines+=['### '+title,'']+table({k:label(k)for k in tally},tally)
    lines+=['同组对照用于定位战术变化。击败对手可能缩短可观察的时间。各表中的次数不能独立证明某项行动提高了胜率。','',
            '[逐场目标与发生秒数](战场控制逐局.csv)　·　[回到训练档案](index.html)','']
    data=io.StringIO(newline='')
    csvout=csv.writer(data)
    fields=sorted({k for q in (old,transfer)for r in q['rows']for k in r['first']})
    csvout.writerow(['panel','group','number','version','map','faction','side','cash','seconds_from','common_end','sha256',*fields])
    for panel in (old,transfer):
        common={}
        for r in panel['rows']:common[r['number']]=min(r['clip'],common.get(r['number'],1e9))
        for r in panel['rows']:
            stop=common[r['number']]
            csvout.writerow([panel['panel'],r['group'],r['number'],r['arm'],r['map'],r['faction'],r['side'],r['cash'],r['start'],stop,r['sha'],
                *[r['first'][k]if r['first'].get(k,1e9)<=stop else '' for k in fields]])
    save(FOLDER/'战场控制逐局.csv',data.getvalue().encode('utf-8-sig'))
    save(FOLDER/'战场控制对照.md',('\n'.join(lines)+'\n').encode('utf8'))
    print('Objective review',sum(len(q['rows']) for q in (old,transfer)),len(lines),flush=True)

def order_section(ledger):
    panel=rows('ordercheck11')
    arms=panel['order']
    titles={'original':'原单','conditional':'完整输入'}
    allchanges=matched(panel,arms)
    orders={entry['case']+1:entry for entry in ledger
            if entry['replies']['conditional'].get('kind')=='Engineer'and entry['replies']['original'].get('kind')!='Engineer'}
    assert allchanges['original']['games']==sum(row['replies']['conditional'].get('kind')!=row['replies']['original'].get('kind') for row in ledger)
    if not allchanges['original']['games']:
        return ['没有改变的订单，未做条件地图诊断。','']
    note=['### 换完兵，地图发生了什么','',
          '只看原单与完整输入确实下了不同订单的开局。两边共同观察至 180 秒或其中一边先结束。所有数字均为出现过该事件或状态的开局数。条件样本不作为更新依据。','']
    note+=table(titles,allchanges)
    if orders:
        pair=matched(panel,arms,allow=orders)
        note+=['只看完整输入将原单换成工程师的情况。占领记完成的时刻，可能由后续生产的工程师完成。','']
        note+=table(titles,pair,('took_supply','took_hospital','took_workshop','enemy_building','house','second','factory'))
    note+=['[查看战场指标定义与历史对照](战场控制对照.md)','']
    return note

if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and __debug__
    chronicle()
