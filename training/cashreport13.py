"""Recompute the matched funding question without using a test outcome to choose opponents."""
import os,sys,io,csv,hashlib,json
from collections import Counter
from pathlib import Path
import lab,proof10,cashstats13 as stats
from cash13 import ARMS,P,D,MAIN,MORE,SEED
from chronotest10 import ROOT,read,lock,digest
from chronoreport10 import FOLDER,save
LABELS=dict(nonNeural='规则与线性评分',navigation='加导航',industrial='再加工厂方向',auxiliary='再加威胁预测',shipped='再加 PPO')
NAMES={'low':'4,000 到 10,000','high':'10,001 到 50,000'}
def tag(j,i):return f'v{i:02}_{j:04}'
def check(pack=False):
    study=read(P/'study.json')
    assert study['cases']==digest(P/'cases.json') and study['details']==digest(D/'cases.json')
    assert study['protocol']==digest(lab.HERE/'CASH_13.md')
    identity=study['identity']
    import frozen11
    frozen11.runtime(identity)
    assert identity['engine']==digest(Path(lab.EXE))
    assert identity['seed']==SEED
    for k,v in identity['source'].items():assert digest(lab.HERE/(k+'.py'))==v,k
    for name in ('bots','sdk','data'):
        for file,h in identity[name].items():assert digest(lab.ARENA/name/file)==h
    for k in ARMS:
        m=ROOT/'approved8/best.json'if k in ('shipped','auxiliary')else (P if k=='nonNeural'else D)/(k+'.json')
        assert digest(m)==identity['weight_hash'][k],k
    orig=read(ROOT/'approved8/best.json')
    basic=read(P/'nonNeural.json')
    assert basic['expedition']==orig['expedition']and not basic['navigation']['ensemble']
    nav=read(D/'navigation.json')
    assert nav==dict(basic,navigation=orig['navigation'])
    assert read(D/'industrial.json')==dict(nav,industry=orig['industry'])
    rows=[]
    keys=set()
    tags={}
    frames=0
    for folder,arms in ((P,MAIN),(D,MORE)):
        assert read(folder/'methods.json')==arms
        cases=read(folder/'panel.json')['panel']
        assert cases==read(folder/'cases.json')
        assert len(cases)==(768 if folder==P else 384)
        frozen=read(folder/'frozen.json')
        assert all(frozen[k]==identity[k]for k in ('engine','source','patrol','legacy','seed','bots','sdk','data'))
        assert frozen['weight_hash']=={k:identity['weight_hash'][k]for k in arms}
        assert frozen['tests']=={k:identity['tests'][k]for k in arms}
        seals=read(folder/'verified.json')
        count=len(seals)
        evidence=read(folder/'evidence.json')
        assert count==len(cases)*len(arms)==evidence['schedule']['checked_replays']
        assert not evidence['schedule']['repeated_descriptors']
        tags[folder.name]=digest(folder/'verified.json')
        output={k:Counter()for k in arms}
        for j,q in enumerate(cases):
            pair=j//2 if folder==P else (j//16)*16+(j//2)%8
            key='high'if j%2 else 'low'
            if folder==P:
                symbol=proof10.token({k:q[k]for k in ('f','ef','side','rival','map','cash')})
                assert symbol not in keys and q['group']!='blind'
                keys.add(symbol)
                if not j%2:
                    assert 4000<=q['cash']<=10000<cases[j+1]['cash']<=50000
                    assert dict(q,cash=cases[j+1]['cash'])==cases[j+1]
                    rows.append(dict(low={},high={},lo=q['cash'],hi=cases[j+1]['cash']))
            else:assert q==readbase[pair*2+j%2]
            out=rows[pair][key]
            for index,arm in enumerate(arms):
                code=tag(j,index)
                report=read(folder/'films'/(code+'.json'))
                job=report['job']
                assert job['tag']==code and job['label']==arm and job['bot']==identity['tests'][arm]
                assert all(job[k]==v for k,v in q.items())and job['ticks']==2 and job['limit']==900
                assert not job.get('rollout')and not job.get('human')and not job.get('blitz')
                film=folder/'films'/report['replay']if not pack else lab.HERE.parent/'movies'/folder.name/(code+'.tfr')
                raw=film.read_bytes()
                stamp=seals[code]
                assert stamp['engine']==identity['engine'] and hashlib.sha256(raw).hexdigest()==stamp['sha256']
                assert report['checksum']==stamp['checksum'] and round(report['seconds']*20)==stamp['ticks']
                head=proof10.replay_summary(raw,job,code,report)
                assert all(x['header']==head for x in out.values())
                output[arm][report['result']]+=1
                frames+=stamp['ticks']
                out[arm]=dict(result=report['result'],seconds=report['seconds'],checksum=report['checksum'],
                           header=head,tag=code,sha=stamp['sha256'],panel=folder.name)
        if folder==P:readbase=cases
        for k,cnts in output.items():
            assert all(evidence['overall']['methods'][k][m]==cnts[m]for m in proof10.POINTS)
        print('Checked funds',folder.name,count,flush=True)
    result=stats.paired(rows)
    result.update(evidence=tags,frames=frames,study=digest(P/'study.json'))
    if pack:
        assert read(P/'results.json')==result and read(P/'linked.json')==rows
    else:
        lock(P/'linked.json',rows)
        lock(P/'results.json',result)
    return rows,result

def export(rows,result):
    cases=read(P/'cases.json')
    buf=io.StringIO(newline='')
    writer=csv.writer(buf)
    writer.writerow('pair number cash_group money team enemy side map opponent arm result seconds checksum archive_path sha256'.split())
    for i,z in enumerate(rows):
        for j,k in enumerate(('low','high')):
            n=i*2+j
            case=cases[n]
            for a in ARMS:
                if a not in z[k]:continue
                r=z[k][a]
                writer.writerow([i+1,n+1,k,case['cash'],case['f'],case['ef'],case['side'],case['map'],
                    case['other'],a,r['result'],r['seconds'],r['checksum'],f"movies/{r['panel']}/{r['tag']}.tfr",r['sha']])
    save(FOLDER/'资金配对逐局.csv',buf.getvalue().encode('utf-8-sig'))
    ci=result['ci95']
    ruling='达到预定的复现要求。'if result['passed']else '未达到预定的复现要求。'
    net=lambda x:x['win_up']-x['win_down']
    series=lambda v:' / '.join(str(v.get(k,0))for k in ('win','loss','draw'))
    record=result['bands']
    lines=['# 双方一起改变起始资金，神经网络的收益会变吗','',
           f"384 组新对局，低资金时网络净增 {net(record['low']['change']):+d} 胜，高资金时净增 {net(record['high']['change']):+d} 胜。两档收益相差 {result['gap']:+.2f} 个百分点，保守 95% 区间为 {ci[0]:+.2f} 到 {ci[1]:+.2f}，双侧 p = {result['p']:.5g}。{ruling}",
           '同组两档完全沿用同一脚本、对手参数、阵营、地图和起点。双方资金相等。每列从开战重新运行，末尾未决计入总局数。','',
           '| 开局资金 | 保留规则与线性评分 | 完整网络 | 增胜 / 丢胜 | 胜率变化 |',
           '|---|---|---|---:|---:|']
    for name,n in NAMES.items():
        a=record[name]
        r=a['change']
        lines.append(f"| {n} | {series(a['arms']['nonNeural'])} | {series(a['arms']['shipped'])} | {r['win_up']} / {r['win_down']} | {r['delta_win_pp']:+.2f} 个百分点 |")
    count=result['counts']
    lines+=['','格内按胜 / 负 / 未决排列。从同一组里的低资金收益减去高资金收益，每个收益只看完整网络相对保留规则与线性评分能否多赢一场。', '',
            f"有 {count['1']+count['2']} 组在低资金时收益更好，{count['-1']+count['-2']} 组在高资金时更好，{count['0']} 组收益相同。每组只贡献一个差值。预先要求差值的保守区间下界为正且精确符号翻转检验 p 小于 0.05。",'',
            '### 按顺序恢复三种辅助网络','',
            '每类对手固定取前八组，共 192 组，两档各 192 个开局。添加顺序会影响每一步表现。下面只报告这个顺序的实际净胜变化。','',
            '| 依次启用 | 低资金胜负未决 | 对上一步净增 | 高资金胜负未决 | 对上一步净增 |','|---|---|---:|---|---:|']
    for i,k in enumerate(ARMS):
        values=[LABELS[k]]
        for name in NAMES:
            data=result['details'][name]
            values.extend([series(data['arms'][k]),f"{net(data['steps'][i-1]):+d}"if i else '—'])
        lines+=['| '+' | '.join(values)+' |']
    lines+=['',f"共运行 2,688 场、验证 {result['frames']:,} 帧。主问题和拆分共用部分对局。24 类对手全部为模拟脚本，资金端点仅含带参数的对手。旧观察只用来提出问题，未并入本轮成绩。",'',
        '[完整开局及逐局成绩](资金配对逐局.csv)　·　[录像、模型与复算](资金配对与辅助网络.zip)']
    c=result['sensitivity']
    netByType=c['blocks']
    lines[-1:-1]=[
       '### 对抽样方式有多敏感','',
       f"低档中 {c['low_end']} 组恰好 4,000，高档中 {c['high_end']} 组恰好 50,000。去掉含任一端点的整组后，剩下 {c['without_endpoints']} 组，低档网络净增胜场减去高档净增胜场为 {c['middle_net']:+d}。两档都采用分层与随机混合抽样。",
       '',f"主检验按组计算，区间使用二项抽样假设。同种脚本的表现可能相近，因此也把同种对手的 16 组一起翻转。穷举 24 类对手的全部符号组合后，双侧 p = {c['whole_group_p']:.5g}。这是附加核对，不能替代预定主判断。",
       '', '| 对手 | 低资金净增胜场减去高资金净增胜场 |', '|---|---:|',
       *[f"| {cases[32*i]['other']} | {v:+d} |"for i,v in enumerate(netByType)],'']
    save(FOLDER/'资金复核.md',('\n'.join(lines)+'\n').encode('utf8'))
if __name__=='__main__':
    assert os.environ.get('TF_QUIET')=='1'and __debug__
    rows,result=check()
    export(rows,result)
    print('Matched change',result['gap'],result['ci95'],result['p'],result['passed'],flush=True)
    for name in NAMES:print(name,result['bands'][name]['arms'],result['details'][name]['arms'],flush=True)
