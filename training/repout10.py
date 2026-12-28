"""Join the two primary tables only for display. Never pool effects or records."""
import os,io,csv,hashlib,zipfile,collections
from pathlib import Path
import proof10,chronoreport10 as hist
from chronoreport10 import read,save,text,WEB,FOLDER
SRC=hist.HERE
BASE=hist.ROOT
R=BASE.parent/'recheck10'
FAMILY=dict(impossible_full='native',impossible_attack='native',Phoenix='early',Breaker='early',
            field='archived',patrol='archived',flotilla='archived',town='town',raider='raider',
            pivot='adapt',coast='adapt',opening='opening',ambush='independent',rotate='independent',
            battery='independent',blackout='independent')
def assemble():
    spec=read(R/'lock.json')
    assert spec['primary']==['shipped','off']
    check=read(R/'verified.json')
    manifest=read(R/'panel.json')
    cases=manifest['panel']
    audit=read(R/'evidence.json')
    assert audit['schedule']['panel_sha256']==hashlib.sha256((R/'panel.json').read_bytes()).hexdigest()
    arms=read(R/'methods.json')
    assert len(cases)==512 and len(check)==len(cases)*len(arms)==1536
    evidence=read(R/'action.json')
    assert len(evidence['records'])==len(cases)
    raw=io.StringIO(newline='')
    archive=FOLDER/'网络复测与完整录像.zip'
    part=archive.with_suffix('.zip.part')
    rows=[]
    total=0
    matrix={m:[]for m in arms}
    with zipfile.ZipFile(part,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3,allowZip64=True)as z:
        for name in ('panel','verified','methods','action','lock','impact','evidence'):
            z.write(R/(name+'.json'),'recheck/'+name+'.json')
        for filename,h in spec['source'].items():
            assert hashlib.sha256((SRC/filename).read_bytes()).hexdigest()==h
            z.write(SRC/filename,'sources/'+filename)
        for f in ('gap10.py','impact10.py','IMPACT_10.md','chronotest10.py','repout10.py'):
            z.write(SRC/f,'sources/'+f)
        for j,q in enumerate(cases):
            probe=evidence['records'][j]
            stages=[]
            for i,m in enumerate(arms):
                key=f'v{i:02}_{j:04}'
                a=read(R/'films'/(key+'.json'))
                assert a['job']['label']==m and all(a['job'][k]==v for k,v in q.items())
                stages.append(hist.clip(a))
                total+=check[key]['ticks']
                matrix[m].append(dict(result=a['result'],checksum=a['checksum'],seconds=a['seconds'],
                                bad=sum(a['bad'].values()),rival_bad=sum(a['rival_bad'].values())))
                film=f'recheck/{j+1:03}/v{i:02}.tfr'
                buf=(R/'films'/a['replay']).read_bytes()
                assert hashlib.sha256(buf).hexdigest()==check[key]['sha256']and a['checksum']==check[key]['checksum']
                z.writestr(film,buf)
                record=dict(number=j+1,branch=i,player=m,challenger=q['other'],group=FAMILY[q['other']],map=q['map'],
                         side=q['side'],f=q['f'],ef=q['ef'],cash=q['cash'],result=a['result'],duration=a['seconds'],
                         income=a['earned'][0],income_against=a['earned'][1],first_plan=stages[-1]['plan'][0][1],
                         first_changed_order_vs_full=(probe['first_difference'].get(m)or{}).get('t',''),
                         kills=a['kills'][0],losses=a['kills'][1],path=film,**check[key])
                if not j and not i:
                    writer=csv.DictWriter(raw,list(record))
                    writer.writeheader()
                writer.writerow(record)
            rows.append(dict(number=j+1,turn=None,stages=stages,**{k:q[k]for k in ('map','f','ef','cash','other','side')}))
        csvdata=raw.getvalue().encode('utf-8-sig')
        z.writestr('recheck/matches.csv',csvdata)
        robust={}
        grades={'4000':[],'4001-7000':[],'7001-22000':[],'22001-33000':[],'33001-49999':[],'50000':[]}
        for j,q in enumerate(cases):
            for n,(band,indices) in enumerate(grades.items()):
                if q['cash']<=(4000,7000,22000,33000,49999,50000)[n]:
                    indices.append(j)
                    break
        for family in sorted(set(FAMILY.values())):
            subset=[i for i,q in enumerate(cases)if FAMILY[q['other']]!=family]
            robust[family]=proof10.paired(matrix['off'],matrix['shipped'],subset,False)
        sensitivity=dict(leave_one_family_out=robust,
                         by_cash={k:proof10.table(matrix,arms,v)for k,v in grades.items()if v},
                         labels=FAMILY)
        text(R/'sensitivity.json',sensitivity)
        z.write(R/'sensitivity.json','recheck/sensitivity.json')
        z.writestr('README.md',f"""# 领航 · 独立复测

同一编号的三个文件是一组配对。游戏主菜单点击「对局回放」，打开解压后的 .tfr 文件。v00 关闭全部模型，v01 仅关闭 PPO，v02 使用原完整策略。512 个开局共 1,536 场，复核 {total} 帧。本组和历史 96 组分开计分。对手类型是预设意图，实战是否执行取决于观测和决策。不是玩家胜率。

recheck/matches.csv 汇总资金、首个计划、与完整版首条有差别的成功指令时间和原始录像路径。时间为空表示不适用或公共时段内两边的有效命令未出现差异。action.json 可看命令内容。evidence.json 是预先指定检验的汇总，sensitivity.json 另外报告剔除任一对手族后的差值、按开局资金的结果。训练前的原控制器和旧版本快照在另一份对照录像包内。
""".encode('utf8'))
    with zipfile.ZipFile(part)as z:
        assert z.testzip()is None and len([n for n in z.namelist()if n.endswith('.tfr')])==1536
        assert len(set(z.namelist()))==len(z.namelist())
    part.replace(archive)
    save(FOLDER/'复测逐局.csv',csvdata)
    for f in ('sensitivity','action','evidence','impact'):
        save(FOLDER/('复测-'+f+'.json'),(R/(f+'.json')).read_bytes())
    print('Verified',len(check),total,archive.stat().st_size,flush=True)
    return dict(label='recheck',methods=arms,rows=rows,totals=audit['overall'],engine=audit['schedule']['verification_engine'],
             checked=audit['schedule']['checked_replays'],primary=audit['network'],probe=evidence['summary'],aux=audit['auxiliary'],robust=robust)
def web(board):
    views=read(BASE/'action.json')
    save(FOLDER/'首轮动作核对.json',(BASE/'action.json').read_bytes())
    data=dict(studies=[hist.audit(root,kind)for kind,root in hist.STUDIES]+[board],
              units={f:{q['kind']:q['name']for q in read(hist.BASE/'arena/data'/f'{f}.json')} for f in ('seawall','gale')},
              demo=False,probe=read(BASE/'effect.json'),original=views['summary'])
    assert len({s['engine']for s in data['studies']})==1
    import json
    js='window.CHRONICLE='+json.dumps(data,ensure_ascii=False,allow_nan=False,separators=(',',':'))+';\n'
    save(WEB/'history10.js',js.encode('utf8'))
    for f in ('chronicle.html','chronicle.js','chronicle.css','history10.js'):save(FOLDER/f,(WEB/f).read_bytes())
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__
    import sys
    if '--web' in sys.argv:board=read(R/'board.json')
    else:
        board=assemble()
        text(R/'board.json',board)
    web(board)
