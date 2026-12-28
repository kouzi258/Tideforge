"""Openable pairs, chosen for teaching examples only, after all scoring."""
from pathlib import Path
import hashlib,os,json,sys
import chronoreport10 as hist
read=hist.read
DST=hist.FOLDER/'精选录像'
table=[
 ('history',58,'守矿和第二条矿线','无网络版在 61 秒时从一座配车矿厂降为零。完整版到 200 秒时已有两座配车矿厂，316 秒观察到新造的直升机。'),
 ('history',52,'矿线中断后卖楼','完整版 67 秒时失去唯一一条配车矿线。108 秒同一批出售兵营、四段围墙和电厂。无网络版保住矿线，在 234 秒和 294.5 秒先后观察到两架新直升机。'),
 ('behind',8,'逆风先出机场还是重工','70 秒前逐帧相同。关网络先付机场，93.5 秒观察到首架直升机。完整版先付重工再付机场，最终落败。后续决策也发生了变化，单凭这组无法断定先造机场一定好。'),
 ('history',54,'开局四千的长局','领航在东侧。完整版 329 秒再下精炼厂订单，340 秒时有两条配车矿线。关掉主网络与关掉全部网络均落败。'),
 ('history',1,'四万开局的消耗战','对手为全力不可能。关网与开网版前两辆坦克的订单接近，之后的生产计划分开，双方都打掉上百个目标。')]
def run():
    assert os.environ.get('TF_QUIET')=='1'
    blocks=['# 领航精选录像','','在游戏主菜单选择「对局回放」，打开同一目录里的 .tfr 文件。每组三份录像共用开局、对手和席位，未决局保持原有时长。下列案例在赛后按战术差异挑选，不用于估计胜率。矿线按配有矿车的精炼厂计，不保证每一刻都在交矿。','']
    for name,num,title,body in table:
        root=hist.ROOT if name=='history'else hist.ROOT/name
        modes=read(root/'methods.json')
        folder=('常规'if name=='history'else '逆风')+f'{num:02}·'+title
        cases=read(root/'panel.json')['panel']
        q=cases[num-1]
        checks=read(root/'verified.json')
        blocks+=[f'## {folder}', '',f'双方各 {q["cash"]:,}。领航在'+('东侧'if q['side']else'西侧')+'，使用'+('海堤' if q['f']=='seawall'else '岚翼')+'。'+body,'']
        for index,(m,s) in enumerate([('off','无网络'),('shipped:no-ppo','只关主网络'),('shipped','完整网络')]):
            key=f'v{modes.index(m):02}_{num-1:04}'
            record=read(root/'films'/(key+'.json'))
            data=(root/'films'/record['replay']).read_bytes()
            assert hashlib.sha256(data).hexdigest()==checks[key]['sha256']
            result=dict(win='胜',loss='负',draw='未决')[record['result']]
            t=int(record['seconds'])
            fname=f'{index+1}-{s}-{result}.tfr'
            blocks.append(f'- [{s} · {result} · {t//60:02}:{t%60:02}]({folder}/{fname})')
            hist.save(DST/folder/fname,data)
        blocks.append('')
    hist.save(DST/'观看指南.md','\n'.join(blocks).encode('utf8'))
    print('Selected',len(table),'sets',len(table)*3,'films',flush=True)
if __name__=='__main__':run()
