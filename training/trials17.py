"""Compact, local results of extra learning studies. Never changes a frozen policy."""
from pathlib import Path
from hashlib import sha256
import os,json
from chronoreport10 import FOLDER,save
HERE=Path(__file__).resolve().parent
from paths12 import root
ROOM=FOLDER/'实战'
WORK=HERE.parent/'build/study17'
INFO=[
    ('order11','07-兵营换单','实单学习','orders','第 13 至 55 秒，保留首批反甲火力后，可换一笔步兵订单。'),
    ('flank12','08-绕塔走位','绕塔学习','ground','接近塔或敌军驻点时，可以改变一个士兵的一次移动。'),
    ('land15','09-前沿扩矿','基地车选路','course','保留原路线，或把一次基地车突袭改成前往陆矿展开。')]
def read(p):return json.loads(p.read_bytes())
def sha(p):return sha256(p.read_bytes()).hexdigest()
def records():
    o=read(root('ordercheck11')/'decision.json')
    g=read(root('reliefcheck12')/'decision.json')
    d=read(root('landtest15')/'summary.json')
    t=d['analysis']
    a=d['audit']
    yield o['queries'],o['changed'],o['differences']['original-conditional'],o['passed']
    yield g['offers'],g['changes'],g['pairs']['original-conditional'],g['passed']
    yield a['offered'],a['altered'],t['pairs']['adaptive'],t['extra']
def digest():
    for _,_,doc,folder,_ in INFO:
        assert (FOLDER/(doc+'.md')).is_file()and(FOLDER/folder/'index.html').is_file()
    lines=['# 三项训练改变了哪些决定','',
        '每项都用 1,152 个开发开局训练，再在 768 个测试开局中与续训前原版配对。绕塔和扩矿共用一批原版对局。每项只改一处决定，三行不能相加。','',
        '| 单项回放 | 有机会 | 改令 | 新增胜 | 丢胜 | 净增胜 | 胜率差 | 保守 95% 区间 | 通过本项门槛 |',
        '|---|---:|---:|---:|---:|---:|---:|---:|---:|']
    for (_,name,_,view,_),(offered,changed,p,ok)in zip(INFO,records(),strict=True):
        assert 0<=changed<=offered<=768 and p['n']==768
        up,down=p['win_up'],p['win_down']
        x,y=p['win_ci95_pp']
        delta=(up-down)*100/768
        assert abs(delta-p['delta_win_pp'])<.00001
        assert up+down<=changed
        lines.append(f"| [{name}]({view}/index.html) | {offered} | {changed} | {up} | {down} | {up-down:+d} | {delta:+.2f} | {x:+.2f} 至 {y:+.2f} | {'是'if ok else '否'} |")
    lines+=['','胜率差和区间以百分点计，未决留在分母里。改令列只记网络主动更改选择的开局，是否执行到位要看回执。固定方案与原版不同时，还要超过固定方案才算学会了取舍。']
    m=read(root('landtest15')/'summary.json')['analysis']['total']['adaptive']
    lines+=['',f"基地车改道后，{m['landed']} 局在目标矿位 27 格内展开，{m['placed']} 局在目标矿位成功下达了放置精炼厂的指令。是否持续采矿还要看矿车和后续战况。"]
    c=read(root('cash13')/'results.json')
    low,high=[c['bands'][b]['change']for b in ('low','high')]
    assert low['n']==high['n']==384
    lowWin=low['win_up']-low['win_down'];highWin=high['win_up']-high['win_down']
    assert abs(c['gap']-(lowWin-highWin)*100/384)<.00001
    x,y=c['ci95']
    ruling='复现了低资金下收益更高的结果。'if c['passed']else'还不能确认网络收益随起始资金变化。'
    lines+=['','## 起始资金会改变网络的收益吗','',
        f"固定对手、阵营、地图和出发位置，做了 384 组对照。启用原版全部网络，在 4,000 至 10,000 开局净增 {lowWin:+d} 胜，在更高资金开局净增 {highWin:+d} 胜。两档收益相差 {c['gap']:+.2f} 个百分点，保守 95% 区间为 {x:+.2f} 至 {y:+.2f}。{ruling}",
        '','[打开资金配对逐局数据](资金配对逐局.csv)　·　[查看同局战术对照](tactics/index.html)']
    return '\n'.join(lines)+'\n'
def desktop():
    client=ROOM/'训练试打客户端'
    p=client/'learned-client.json'
    proof=read(WORK/('certified-'+client.name+'.json'))
    report=read(p)
    keys=report['keys']
    assert sha(p)==proof['manifest']and set(proof['tests'])==set(keys)
    assert all(sha(client/f)==h for f,h in report['files'].items())
    target=ROOM/'试打说明.md'
    text=target.read_text('utf8')
    prefix='## 本轮单项训练试打'
    old=text.split('\n'+prefix)[0].rstrip()
    assert old.startswith('# 铸潮 · 实战比较') and '06-本轮入选版'in old and '本机 PATH'in old
    out=[old,'',prefix,'',
        '07 到 09 使用单独的训练试打客户端，都以 01 为底版。每一版只允许模型在一个机会改变一次选择，可能整局都没有触发。号码只用来识别实验，不表示实力高低。原版和五档难度从原入口启动。','',
        '| 试打入口 | 目录 | 可学习的决定 | 测试中改令 |',
        '|---|---|---|---:|']
    for (k,name,_,_,about),(_,changed,_,_)in zip(INFO,records(),strict=True):
        if k not in keys:continue
        assert len(proof['tests'][k])==3 and any(x['restored']for x in proof['tests'][k])
        link=name+'.lnk'
        for base in [ROOM,ROOM/'最近录像']:assert (base/link).is_file()
        out.append(f'| [{name}]({link}) | {k} | {about} | {changed} / 768 |')
    out+=['','同一对照请保持地图、阵营和等额资金不变。可先打 01，再试对应的单项。最近录像仍按相同编号打开。试打时保持标准经济模式和领航对手。','',
         '每个试打入口都用实际启动的脚本重跑了两种测试开局，并在其中一局额外中断并恢复控制器。三次复算的完整录像摘要均与记录一致。未把这些复算算作新战果。']
    save(target,('\n'.join(out)+'\n').encode())
if __name__=='__main__':
    assert __debug__ and os.environ.get('TF_QUIET')=='1'
    text=digest()
    desktop()
    save(FOLDER/'训练试打对照.md',text.encode())
    print(text,flush=True)
