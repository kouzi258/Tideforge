"""Releasable ordered replays and standard UTF-8 results. No player movies."""
from collections import Counter
from pathlib import Path
import argparse,io,csv,sys,json,hashlib,zipfile,os
import lab,holdout8,report8

RUN=lab.HERE/'runs'
def load(p):return json.loads(p.read_bytes())
def sha(buf):return hashlib.sha256(buf).hexdigest()
def stringify(record):
    return json.dumps(record,ensure_ascii=False,separators=(',',':'),allow_nan=False)
def allowed(name):
    return name and not any(c in name for c in '\\/:*?"<>|') and name not in ('.','..')
def articles(root):
    lock=load(root/'lock.json')
    assert lock==holdout8.fingerprint(lock['seed'],lock['methods'])
    for mode,size in (('main',144),('reversal',64),('search',8)):
        d=root/mode
        methods=load(d/'methods.json')
        assert methods==lock['methods']
        verified=load(root/(mode+'-checks.json'))
        assert len(verified)==size*len(methods)
        for i in range(size):
            for n,controller in enumerate(methods):
                tag=f'v{n:02}_{i:04}'
                auth=verified[tag]
                q=load(d/'films'/(tag+'.json'))
                j=q['job']
                assert auth['engine']==lock['engine']
                assert auth['ticks']==round(q['seconds']*20)
                assert q['checksum']==auth['checksum'] and allowed(q['replay'])
                path=d/'films'/q['replay']
                assert path.is_file() and q['job']['tag']==tag
                rel=f'{mode}/{i+1:03}/v{n:02}.tfr'
                a=report8.episode(q)
                pay=a['procurement']
                record=dict(panel=mode,number=i+1,branch=n,bot=controller,opponent=j['other'],
                      map=j['map'],faction=j['f'],enemy_faction=j.get('ef',lab.opposite(j['f'])),
                      seat=j['side'],starting_cash=j['cash'],ticks_per_decision=j['ticks'],
                      takeover_seconds=j.get('turnover',''),status=q['result'],duration=q['seconds'],
                      ticks=auth['ticks'],earned=q['earned'][0],enemy_earned=q['earned'][1],
                      kills=q['kills'][0],enemy_kills=q['kills'][1],decisions=q['decisions'],
                      first_order=(a['approach']['first'] or [0,''])[1],production_90=(a['approach']['works'] or [0,''])[1],
                      accepted_sales=a['sales'],orders=pay['orders'],rejected=a['bad'],sale_races=pay['sold'],
                      mobile_ordered=pay['deliveries']['ordered'],mobile_confirmed=pay['deliveries']['ready'],
                      construction_races=pay['contested'],combat_order_value=pay['amount'],rifle_rocket=pay['mix'][0],other_infantry=pay['mix'][1],
                      combat_vehicles=pay['mix'][2],air=pay['mix'][3],navy=pay['mix'][4],
                      walls=a['walls'],sidesteps=a['steps'],spacing=a['spread'],boats=a['boats'],
                      relocations=a['leg'],recon=a['scouts'],checksum=q['checksum'],sha256=auth['sha256'],
                      original=q['replay'],replay=rel)
                # Keep tactical traces and the seat's recorded evidence. File
                # paths, opponent assignments and future labels do not go to act().
                diagnostic={k:q[k] for k in ('commands','bad','examples','simultaneous_sales','evidence','training',
                      'sales','milestones','strategy','intelligence','shifts','intel','navigation','transport','post_orders',
                      'commissioned','simultaneous_construction',
                      'spacing','fire_steps','handoff','handoff_assets') if k in q}
                diagnostic['approach']=a['approach']
                diagnostic['advance']=a['advance'] if mode=='main' else None
                diagnostic['curve']=q.get('curve',[])
                yield record,diagnostic,path

def levels(z,engine):
    base=RUN/'levels8'
    manifest=load(base/'manifest.json')
    assert manifest['engine']==engine and manifest['code']==load(RUN/'final8/lock.json')['code']
    records=load(base/'table.json')
    checks=load(base/'checks.json')
    assert len(records)==len(checks)==200
    source=report8.WEB/'levels.csv'
    rows=list(csv.DictReader(io.StringIO(source.read_text('utf-8-sig'))))
    assert rows==[{k:str(x)for k,x in r.items()} for r in records]
    for q in records:
        assert q['replay']==f"levels/case{q['case']:02}-{q['rival']}.tfr" and allowed(q['original'])
        buf=(base/'films'/q['original']).read_bytes()
        check=checks[Path(q['replay']).stem]
        assert sha(buf)==q['sha256']==check['sha256'] and check['engine']==engine
        assert q['checksum']==check['checksum'] and q['ticks']==check['ticks']
        z.writestr(q['replay'],buf)
    z.write(source,'levels.csv')
    z.write(base/'manifest.json','levels/manifest.json')
    return len(records),sum(q['ticks']for q in records)

def policy(z):
    # Small public manifests only. No job objects with machine-specific paths.
    panels=[]
    for folder in ('dockfinal8','trialfront','trialleague','departure'):
        root=RUN/folder
        course=load(root/'course.json')
        entry=dict(phase=course['mode'],methods=load(root/'methods.json'),stats=load(root/'paired.json'))
        if folder=='departure':
            entry.update(parent=course['parent'],guard=course['guard'],period=course['ticks']/20,
                         early=load(root/'arrival.json'))
            assert entry['methods'][0]==entry['parent'].replace('safety63','safety'+str(entry['guard']))
        panels.append(entry)
    chosen=report8.published(panels)
    for k in ('approval.json','best.json'):z.write(RUN/'approved8'/k,'strategy/'+k)
    for k in ('archive.json','history.json','genes.json'):
        z.write(RUN/'regatta'/k,'strategy/regatta/'+k)
        z.write(RUN/'breakwater-search'/k,'strategy/breakwater-search/'+k)
    for k in ('analysis.json','sorties.json','course.json','families.json','paired.json','methods.json'):
        z.write(RUN/'initiative'/k,'strategy/initiative/'+k)
    import position8
    for k in ('archive.json','history.json','genes.json','manifest.json'):
        z.write(RUN/'hinterland'/k,'strategy/hinterland/'+k)
    for suite in ('stronghold-r1','firstline','foothold','guardpost','landcheck','landreview'):
        folder=RUN/suite
        if not (folder/'paired.json').is_file():continue
        for k in ('methods.json','design.json','paired.json','income.json','snapshot.json','manifest.json','lineage.json'):
            if (folder/k).is_file():z.write(folder/k,'strategy/'+suite+'/'+k)
        study=position8.audit(suite)
        z.writestr('strategy/'+suite+'/positions.csv',position8.workbook(study))
        z.writestr('strategy/'+suite+'/positions.json',stringify(study).encode('utf8'))
    for label in ('departure','runwaycheck'):
        for k in ('sorties.json','paired.json','arrival.json','methods.json','manifest.json','snapshot.json','ruling.json','detail.json'):
            if (RUN/label/k).is_file():z.write(RUN/label/k,'strategy/'+label+'/'+k)
    import airreview8
    evaluated=airreview8.audit(lambda key:z.read('strategy/'+key))
    assert evaluated['approved_index']==load(RUN/'approved8/approval.json')['index']
    z.write(RUN/'landfall/results.json','strategy/landfall.json')
    z.writestr('strategy/selection.json',stringify(dict(deployment=chosen,stages=panels)).encode('utf8'))

def intro(lock,count,ticks):
    return f"""# 铸潮 · 领航封存对战

共 {count:,} 份完整指令录像，逐帧复核 {ticks:,} 帧。包含胜、负和到时未决。包内只有脚本或内置 AI 之间的对局。

## 观看

先解压，打开 0.11.8 版铸潮，在主菜单按 O 打开任意 tfr。也可以使用游戏中的回放播放器。每个开局单独一个文件夹，按编号放置不同研究方的分支。可用加减速、暂停、拖动进度条。标号从 001 开始，对应离线复盘页的场次。

- main 收录 144 个标准局开局。双方初始资金一致。每 0.1 秒可以决定一次。
- reversal 收录 64 个失利开局的分支。先按原状重演，接手后给每个候选相同的战况。接管时间见 takeover_seconds，比较时使用原开局的 1 秒决策周期。
- search 收录 8 个追踪移动基地车和寻找最后建筑的开局。
- levels 另收录五档对手面对相同挑战的 200 局，与上述三组排名分开。每档 32 局标准、8 局决战。详见 levels.csv，status 按菜单对手的视角记录，对手始终在 1 号席。游戏里的普通不可能保留娱乐行为，测试主表另有全力版本。

- fieldtrial 保存四个内置难度调整前后的 160 场开发对照，单独列在 fieldtrial.csv，不计入封存排名。before 和 after 两个目录各有 80 场，脚本每 0.5 秒做一次决策。result、earned 按内置对手的视角记录。scouted 是每 10 秒抽样第一次看到对方指挥部、基地车、矿车或精炼厂的时间，two_mines 是首次同时拥有至少两座精炼厂和两辆矿车的抽样时间，不保证已交矿。两个版本均由本次发布的裁判逐帧复核。

### 开局投入与空中损失

strategy/runwaycheck/detail.json 的 initial 和 desktop 记录了原开局、抢先空军和空地择时三套策略在两轮开发赛中的表现。method 对应各轮 methods.json 的索引。方案映射和入选依据见 ruling.json。两轮的 sorties.json 都保留逐架出厂、是否始终独飞、终止时间和阵亡位置。这些都是事后资料，不进入控制器。用源码包中的 training/airreview8.py 加这个 ZIP 的路径，可以离线重新计算三套开局的战果、连续损失和入选方案，无需启动游戏。

### 防御塔和驻军的致命一击

defense/summary.json 单独比较标准组的完整领航和退回抢楼、控矿改动前的分支。各组使用同样的开局，原录像按 main/编号/v分支.tfr 排列。只在赛后读取，并在独立回放器中逐帧核对。时间为 20 Hz 的帧号。

defense/hits.csv 记录双方的致命一击和每座塔对每一方敌人第一次命中的事件。killed 为 0 的行只表示第一次命中。side 是攻击方，seat 为该分支研究方，actor 和 target 使用赛后全局编号。x、y 是受击位置。tower 对应四类塔，house 非零表示命中时攻击者仍驻扎在地图建筑里。military 沿用引擎分类，排除所有建筑、矿车和基地车。统计另排除标记 free 的免费增援。value 为受击者的尾刀计价，包含开局兵，不能当作实际花费。

firstTriple 沿用排除免费增援的主指标。allTriple 另计入空降增援，allTower 为包含增援的塔击杀数，towerDrops 记录其中的空降兵。两种统计只要求同一座敌塔在 1,200 帧内击毁三名符合口径的单位。未要求三次击杀连续，也未假定攻击方操控失误。拆塔按攻击直接摧毁敌塔计算。友伤、出售、无致命命中的消失与运输器内的连带损失不在直接击杀内。同一局面换策略可能改变战时长度、敌方是否建塔和能否发生交火。

### 优势后的走向

decisions.jsonl 的 curve 包含赛后时间、研究方和对手的快照。每个快照依次为累计收入、按血量折算的武装单位价值、配车矿数、存续目标数、存续目标折算价值、现金、科技等级。首 240 秒每秒记录，之后每 10 秒及结束时记录。对内置 AI 没有另一席的曲线，留空。该记录不会交给比赛中的 Bot。

主组的 advance 沿用开发组的优势条件。70 至 240 秒，研究方至少有一个配车矿，累计收入落后不超过 400，且武装单位折算价值高出 860 以上，或配车矿更多且该价值高出 200 以上。t 记录首次满足条件的时刻，不含终局帧。initial、peak 分别为当时和随后最多 120 秒内配车矿数的初值和最大值。lost 表示期间至少一次采样无配车矿。tier、top 为科技的初值和最大值。factory、tank 是期间首次受理的重工和坦克付费订单时间。只有 full 为真时能观察满 120 秒。尚未达标、缺少双席曲线、对局结束过早应区分。每个版本自行形成的领先局不能混成同一个起点。

## 分支

"""+"\n".join(f"- v{i:02} 使用 `{name}`" for i,name in enumerate(lock['methods']))+r"""

## 入选策略与陪练

strategy/best.json 是游戏内领航的网络权重，配套设置见 approval.json。selection.json 的 stages 列出逐轮开发赛，deployment.promotions 是每轮保留方案在 methods 数组中的下标，从 0 开始。0 表示原方案继续参赛。各轮开局不同，胜负只在同一轮内比较。

strategy/landreview 是独立于最终测评的开局筛选集。positions.csv 按开局编号与开发方案编号列出每场结果、校验值和首次记录的事件秒数。双矿、三矿按配车统计，可能包含仍在赶路的矿车。dry 是配车后再次无车且现金不足 650 的累计秒数，longest 为最长连续时段。earned300 只在对局持续到 300 秒时有值。patrol、held、repelled 分别表示主动派人抢楼、观察到进驻、发现据点被守。occupied 记录首次发现己方有乘员的楼房，含临时堡垒。center 只计中线矿位放置成功的精炼厂。pivot 和 convoy 记录中路展开和护送矿车决策，不能当作已经开矿。foothold、guardpost 为重复开发组，不能累加到独立样本中。空白代表专项记录未发现相应事件。完整 TFR 的统计涵盖正式测评、五档对手以及 fieldtrial 的 160 场单独对照。其他开发筛选仅保留数据和游戏内选集。

strategy/initiative 记录扩矿、海外侦察与反攻的三组开发对照。fresh 只含新生成的开局，rehearsal 专门挑出历史开发难题。common_lead 只比较分支前已经领先的局面，可能与前两个子集重叠。breakwater-search 是新一轮海上防守陪练的选拔记录。sorties.json 逐局列出直升机出厂与损失事件，含阵亡坐标、全程是否仅有一架在役，以及连续三架独飞、在 240 秒内两两相距不超过 28 的损失记录。未购买的对局不计出厂。这里只统计直升机，不能推断没有友军支援。

strategy/regatta 保存适应性陪练的生成谱系、每代结果和按战术类别选出的优胜者。这些陪练从自己的视角记录胜负。它们只用于训练和研究，游戏菜单里只有一名领航。开发对局不计入封存对战总数。

## 机器读取

results.csv 的一行对应一场，seat 为研究方，0 蓝 1 红。status 用 win、draw、loss，从研究方角度记录。draw 包含到时间未决，保留在分母内。original 是裁判原始文件名，replay 是解压后的相对路径。combat_order_value 统计已受理的作战单位下单额，排除建筑、矿车、工程师和基地车。取消及出售未从下单额扣减。接管局只统计接管后的采购。accepted_sales 与 rejected 等命令统计覆盖整局。

first_order 是接管后首笔获准的非零生产订单。production_90 记录接管后 90 秒内最先下单的重工、机场或船厂。标准局从 0 秒开始。decisions.jsonl 的 approach 提供同一口径的时间、生产意向、各战术首次出现时刻和 watch。watch 分别跟踪首次看见巡洋舰或航母、潜艇、直升机的时间 t，以及相应单位已有与排队合计 have、此后 90 秒内首份订单 buy、是否有整段可观察时间 full。反舰统计鱼雷机，反潜统计猎潜舰与反潜机，对空统计防空兵、防空车、防空塔、防空艇和截击机。订单和实际出厂分开核对。

mobile_ordered 和 mobile_confirmed 分别是战车、军机和战舰的订单数量和确认出厂数量，排除运兵船、矿车、基地车、开局单位及协议增援。出厂确认使用己方首次看到新单位可用的时间。两次观察之间损失的单位或与接手前队列混淆的单位可能漏计。commissioned 按秒数、兵种、单位编号记录新出现的可用单位，含步兵和支援单位。

reversal-sensitivity.json 按开局编号列出完整的接管题、逐帧去重的题、与历史逆风开发集重合及不重合的题。每组都有各分支的胜负和未决统计。主榜始终计入全部原题。

decisions.jsonl 按相同顺序给出已受理订单、伤亡与侦察时刻、拒绝原因和策略摘要。个别调试列表设有长度上限，完整命令以 tfr 为准。研发记录含赛后数据，不能作为比赛时的输入。

在解压出的游戏目录使用自带的 TideforgeMCP.exe。将示例路径替换成实际录像路径。

```powershell
.\TideforgeMCP.exe --verify-replay 'D:\Matches\main\001\v00.tfr'
.\TideforgeMCP.exe --replay-data 'D:\Matches\main\001\v00.tfr' blue
.\TideforgeMCP.exe --replay-data 'D:\Matches\main\001\v00.tfr' red
.\TideforgeMCP.exe --replay-data 'D:\Matches\main\001\v00.tfr' world 20
```

blue 和 red 输出各自观察、指令与执行回执。world 20 输出每秒一份全局战场，含坐标与当前状态。改变最后的采样步长可加密或稀疏时间轴。不同席位的单位编号不能直接对齐。赛后全局信息只用于分析。每份录像的 SHA-256 和终局摘要在 results.csv 中。lock.json 保存程序、规则、题单和控制器摘要。
"""

def pack(name,out):
    root=RUN/name
    out=out.resolve()
    out.parent.mkdir(parents=True,exist_ok=True)
    check=load(root/'reversal/prefix_check.json')
    lock=load(root/'lock.json')
    assert check==dict(verified=len(lock['methods'])*64,complete=True)
    index=io.StringIO(newline='')
    counter=Counter()
    ticks=0
    stage=out.with_suffix('.zip.part')
    with zipfile.ZipFile(stage,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3,allowZip64=True)as z:
        z.write(root/'lock.json','lock.json')
        policy(z)
        import fortaudit8
        fortaudit8.attach(z,root)
        z.write(holdout8.plan_name(lock['seed']),'held8.json')
        z.write(root/'reversal/prefix_check.json','prefix_check.json')
        z.write(root/'reversal-sensitivity.json','reversal-sensitivity.json')
        trail=io.BytesIO()
        for i,(r,d,file) in enumerate(articles(root)):
            if i==0:
                writer=csv.DictWriter(index,list(r))
                writer.writeheader()
            writer.writerow(r)
            counter[r['branch'],r['panel'],r['status']]+=1
            ticks+=r['ticks']
            buf=file.read_bytes()
            assert sha(buf)==r['sha256']
            z.writestr(r['replay'],buf)
            trail.write((stringify(dict(replay=r['replay'],**d))+'\n').encode('utf8'))
            if i%100==99:print(i+1,ticks,flush=True)
        count=sum(counter.values())
        assert count==216*len(lock['methods'])
        z.writestr('decisions.jsonl',trail.getvalue())
        text=index.getvalue().encode('utf-8-sig')
        z.writestr('results.csv',text)
        more,elapsed=levels(z,lock['engine'])
        count+=more
        ticks+=elapsed
        import fieldtrial8
        extra,checked=fieldtrial8.attach(z,lock['engine'])
        count+=extra
        ticks+=checked
        z.writestr('README.md',intro(lock,count,ticks).encode('utf8'))
    with zipfile.ZipFile(stage)as z:
        assert len(z.namelist())==len(set(z.namelist())), 'duplicate archive member'
        assert not z.testzip()
        assert len([f for f in z.namelist() if f.endswith('.tfr')])==count
    stage.replace(out)
    (report8.WEB/'results.csv').write_bytes(text)
    print('Verified',count,'movies',ticks,'ticks',out.stat().st_size,'bytes',flush=True)
if __name__=='__main__':
    a=argparse.ArgumentParser()
    a.add_argument('name')
    a.add_argument('dest',type=Path)
    args=a.parse_args()
    pack(args.name,args.dest)
