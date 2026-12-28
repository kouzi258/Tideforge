"""Pack a self-contained, offline research archive and a separate movie volume.
All matches are from the explicitly whitelisted simulated runs below.
"""
from pathlib import Path
import ast,os,json,csv,io,sys,hashlib,zipfile,tempfile,subprocess,shutil,argparse
import lab,chronoreport10 as hist,blind10,proof10,replicate10 as boot
from chronotest10 import ROOT,read,digest
from chronoreport10 import FOLDER,save
HOME=lab.HERE.parent
KIT=FOLDER/'训练轨迹与复算工具.zip'
REPLAYS=FOLDER/'最终盲测与接手录像.zip'
STUDIES=['chronicle10','chronicle10/lead','chronicle10/behind','recheck10',
         'round10','landing10','selection10','blind10','blind10/transfer','factor10','wiring10','recovery10']
def eligible(folder):
    meta=read(folder/'evidence.json')
    sched=meta['schedule']
    assert digest(folder/'panel.json')==sched['panel_sha256'] and digest(folder/'methods.json')==sched['methods_sha256']
    assert not sched['repeated_descriptors'] and sched['verification_engine']==digest(Path(lab.EXE))
    count=sched['cases']
    manifest=read(folder/'verified.json')
    assert len(manifest)==count*len(sched['order'])==sched['checked_replays']
    cases=read(folder/'panel.json')['panel']
    for i,label in enumerate(sched['order']):
        for j,case in enumerate(cases):
            tag=f'v{i:02}_{j:04}'
            item=read(folder/'films'/(tag+'.json'))
            job=item['job']
            assert job['label']==label and job['tag']==tag and all(job[k]==x for k,x in case.items())
            assert proof10.token(job['bot'])==sched['bot_spec_sha256'][label]
            assert item['checksum']==manifest[tag]['checksum']
            assert not any(job.get(k)for k in ('human','player','rollout'))
            yield i,j,item,manifest[tag]

def players():
    path=lab.HERE
    keys={f.stem for f in path.glob('*10.py')}
    keys.update('quiet8 confirm8 proof10 chronotest10 chronicle10 holdout8 traceppo8 league8 ppo8 fronts8 rollout soundings8 turncoat8 raider8 lineup challenger brigade maneuver harriers8 citadel8 citadel9 gambit'.split())
    known={f.stem:f for f in path.glob('*.py')}
    done=set()
    while keys:
        k=sorted(keys)[0]
        keys.remove(k)
        if k in done or k not in known:continue
        done.add(k)
        file=known[k]
        tree=ast.parse(file.read_text('utf-8-sig'))
        for n in ast.walk(tree):
            if isinstance(n,ast.ImportFrom) and n.module:keys.add(n.module.partition('.')[0])
            if isinstance(n,ast.Import):
                for item in n.names:keys.add(item.name.partition('.')[0])
        yield file

def paths():
    yield Path(lab.EXE),'stage/TideforgeMCP.exe'
    yield Path(lab.EXE).with_name('SDL3.dll'),'stage/SDL3.dll'
    for f in sorted((lab.HERE/'bridge').glob('*')):
        if f.is_file() and f.suffix in ('.py','.cpp','.cmd','.md'):
            yield f,f.relative_to(HOME).as_posix()
    for name in ('compiled.json','certified.json'):
        f=HOME/'build/bridge'/name
        yield f,'training/bridge/evidence/'+name
    for name in ('early.json','all.json','finance.json'):
        f=ROOT/'trajectories10'/name
        yield f,f.relative_to(HOME).as_posix()
    yield HOME/'LICENSE-SDL3.txt','LICENSE-SDL3.txt'
    yield HOME/'vendor/nlohmann/LICENSE.MIT','LICENSE-nlohmann.txt'
    for f in players():yield f,f.relative_to(HOME).as_posix()
    for f in (*lab.HERE.glob('*10.md'),lab.HERE/'visitor10.sha256'):
        yield f,f.relative_to(HOME).as_posix()
    for d,g in [('arena/bots','*.py'),('arena/sdk','*.py'),('arena/data','*.json')]:
        for f in sorted((HOME/d).glob(g)):yield f,f.relative_to(HOME).as_posix()
    for f in sorted((ROOT/'chronicle10/players').glob('*/*.py')):
        yield f,f.relative_to(HOME).as_posix()
    for sub in [*STUDIES,'cadence10','pool10','route10','branches10','acquire10','rhythm10']:
        base=ROOT/sub
        for f in sorted(base.glob('*.json')):
            name=f.relative_to(HOME).as_posix()
            # Historical declarations store absolute folders. Retain their
            # original manifest as evidence but do not apply its local paths
            # to a different machine. The kit has a full file inventory.
            if f==ROOT/'chronicle10/lock.json':name='training/runs/chronicle10/original/lock.json'
            yield f,name
        if sub in STUDIES:
            for f in sorted((base/'films').glob('v*.json')):
                yield f,f.relative_to(HOME).as_posix()
    for entry in ('approved8/best.json','cadence10/trace.jsonl.gz','regatta/archive.json','crossing/archive.json','skippers/archive.json'):
        f=ROOT/entry
        yield f,f.relative_to(HOME).as_posix()

def kit():
    frozen,tests=blind10.check()
    import wiring10
    wiring10.check_artifacts()
    assert digest(ROOT/'blind10/sealed.json')==read(ROOT/'blind10/decision.json')['sealed']
    proof=read(ROOT/'cadence10/proof.json')
    meta=read(ROOT/'branches10/fit.json')
    required=set()
    for folder,weight in [('acquire10','treasury.json'),('branches10','learned.json')]:
        base=ROOT/folder
        for name in (weight,'fit.json','model.json','samples.json','cases.json'):
            required.add((base/name).relative_to(HOME).as_posix())
        assert digest(base/weight)==read(base/'model.json')['sha']
        for name in ('samples','cases'):assert digest(base/(name+'.json'))==read(base/'fit.json')[name]
    part=KIT.with_suffix('.zip.part')
    inventory={}
    with zipfile.ZipFile(part,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3)as z:
        for f,name in paths():
            assert f.is_file() and not f.is_symlink()and not name.startswith('/') and '..'not in Path(name).parts
            assert name not in inventory and not name.endswith('.tfr')
            inventory[name]=digest(f)
            z.write(f,name)
        for k,v in frozen['verification']['source'].items():assert inventory['training/'+k+'.py']==v
        assert inventory['training/visitor10.py']==frozen['visitor']
        assert required<=inventory.keys() and inventory['stage/TideforgeMCP.exe']==digest(Path(lab.EXE))
        cfg=dict(version=1,referee=digest(Path(lab.EXE)),python=sys.version.split()[0],numpy=meta['numpy'],files=inventory)
        z.writestr('kit10.json',json.dumps(cfg,ensure_ascii=False,indent=1,sort_keys=True))
        z.writestr('先读我.md',f"""# 铸潮 · 领航研究包

从 Windows x64 的短路径解压，进入解压目录。包含本轮原始裁判、各代脚本、网络权重、模型训练轨迹和逐场结算，全部为模拟对局。没有真人录像。完整回放另见同名测试批次的录像压缩包。初始配置中的本机路径保留原值，复算脚本会把它们转换到解压目录。

训练环境为 Python {cfg['python']} 和 NumPy {cfg['numpy']}，逐位重算需要匹配浮点运算库与 CPU。仿真和比分重查只用标准库。默认单个训练组受限，以下命令逐条运行。

```powershell
python -B training/quiet8.py training/replicate10.py scores --panel recheck
python -B training/quiet8.py training/replicate10.py scores --panel final
python -B training/quiet8.py training/replicate10.py scores --panel wiring
python -B training/quiet8.py training/replicate10.py scores --panel recovery
python -B training/quiet8.py training/replicate10.py gradients
python -B training/quiet8.py training/replicate10.py match --panel final --arm challenger --number 1
python -B training/quiet8.py training/replicate10.py match --panel transfer --arm shipped --number 1
```

- scores 依据原始结算文件重算配对胜负与区间。match 用两个原始控制器重新打完整一局，核对所有录像字节的 SHA-256。编号从 1 起。
- gradients 从第一份主网络和抽样轨迹重做 {proof['batches']} 次梯度更新，再重建辅助选择模型与采购模型。它校验的是学习过程，是否改善看独立测试。
- 可选面板为 history、lead、behind、recheck、final、transfer、recovery、wiring。recovery 复用 transfer 局面，添加三种模型开关。wiring 复用 final 的同一批开局，仅额外增加三个对照。重算 scores 时也核对合并后的五列。各自的 methods.json 给出版本名和零起始列号。CSV 的列名与对应版本一致。
- training/runs/cadence10 下的 trace.jsonl.gz 保存了 {proof['games']} 局、{proof['steps']} 次有效学习决策，proof.json 存每次更新的参数摘要。branches10 下的 samples.json 为同局面分支的标签。训练过程使用模拟双席信息计算赛后回报，在线选手只收到本方视野。
- 训练筛选分数不能代表最终成绩。training/runs/blind10 的 sealed.json 是验收前的锁表，decision.json 是最终判定，evidence.json 保留逐组胜负转化。不同平台可能无法逐位复现，请以本次发布的原始数据与校验结果为准。
""".encode('utf8'))
    with zipfile.ZipFile(part)as z:
        assert len(z.namelist())==len(inventory)+2 and z.testzip()is None
    part.replace(KIT)
    print('Recomputation kit',len(inventory),digest(KIT),KIT.stat().st_size,flush=True)

def verify():
    with tempfile.TemporaryDirectory(dir=HOME/'build',prefix='portable-review-')as tmp:
        base=Path(tmp).resolve()
        assert base.parent==(HOME/'build').resolve()
        with zipfile.ZipFile(KIT)as z:
            assert all((base/n).resolve().is_relative_to(base) for n in z.namelist())
            z.extractall(base)
        assert (base/'training/quiet8.py').is_file()
        env={**os.environ,'PYTHONDONTWRITEBYTECODE':'1'}
        env.pop('TIDEFORGE_MCP',None)
        env.pop('PYTHONPATH',None)
        package=read(base/'training/runs/blind10/panel.json')['panel']
        hidden=next(i+1 for i,q in enumerate(package)if q['group']=='blind')
        arms=read(base/'training/runs/blind10/methods.json')
        for cmd in ['gradients','scores --panel history','scores --panel lead','scores --panel behind',
                    'scores --panel recheck','scores --panel final',
                    'scores --panel transfer','scores --panel wiring','scores --panel recovery',
                    'match --panel recovery --number 1 --arm nonNeural','match --panel recovery --number 100 --arm off',
                    'match --panel wiring --number 1 --arm nonNeural',
                    'match --panel history --number 1 --arm Phoenix',
                    'match --panel lead --number 1 --arm shipped','match --panel behind --number 1 --arm shipped',
                    'match --panel recheck --number 1 --arm shipped:no-ppo',
                    'match --panel transfer --number 1 --arm challenger',
                    'match --panel transfer --number 1 --arm shipped',
                    'match --panel final --number 1 --arm challenger',
                    *[f'match --panel final --number {hidden} --arm {arm}' for arm in arms]]:
            print('Portable test',cmd,flush=True)
            subprocess.run([sys.executable,'-B','-u','-X','utf8','training/replicate10.py',*cmd.split()],
                            cwd=base,env=env,check=True,timeout=1200)
    print('Portable extraction and controller replays passed',flush=True)

def films():
    frozen,tests=blind10.check()
    assert digest(ROOT/'blind10/sealed.json')==read(ROOT/'blind10/decision.json')['sealed']
    part=REPLAYS.with_suffix('.zip.part')
    rows=[]
    total=0
    with zipfile.ZipFile(part,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3,allowZip64=True)as z:
        for label,d in (('blind',ROOT/'blind10'),('transfer',ROOT/'blind10/transfer'),('recovery',ROOT/'recovery10')):
            for name in ['methods','panel','evidence','verified','frozen']:
                z.write(d/(name+'.json'),label+'/'+name+'.json')
            for i,j,item,ver in eligible(d):
                job=item['job']
                name=f'{label}/{j+1:04}/v{i:02}.tfr'
                buf=(d/'films'/item['replay']).read_bytes()
                assert ver['sha256']==hashlib.sha256(buf).hexdigest()
                assert b'"human":true'not in buf.partition(b'\n')[0]
                z.writestr(name,buf)
                total+=ver['ticks']
                rows.append(dict(panel=label,case=j+1,branch=i,method=job['label'],opponent=job['other'],
                      group=job['group'],map=job['map'],faction=job['f'],enemy=job['ef'],side=job['side'],
                      cash=job['cash'],handover=job.get('turnover',''),outcome=item['result'],
                      seconds=item['seconds'],earned=item['earned'][0],enemy_earned=item['earned'][1],
                      kills=item['kills'][0],losses=item['kills'][1],refusals=sum(item['bad'].values()),movie=name,**ver))
                if len(rows)%500==0:print('Checked',len(rows),'films',flush=True)
        raw=io.StringIO(newline='')
        writer=csv.DictWriter(raw,list(rows[0]))
        writer.writeheader()
        writer.writerows(sorted(rows,key=lambda r:(r['panel'],r['case'],r['branch'])))
        csvdata=raw.getvalue().encode('utf-8-sig')
        z.writestr('matches.csv',csvdata)
        for f in ('sealed.json','decision.json','transfer/origin.json'):z.write(ROOT/'blind10'/f,f)
        z.write(lab.HERE/'FINAL_10.md','FINAL_10.md')
        z.write(lab.HERE/'RECOVERY_10.md','RECOVERY_10.md')
        for key in ('contrasts','stability','study','continuity'):z.write(ROOT/'recovery10'/(key+'.json'),'recovery/'+key+'.json')
        z.writestr('先读我.md',f"""# 铸潮 · 最终盲测与接手录像

共 {len(rows):,} 场，逐帧核对 {total:,} 帧。解压后在游戏里选择「对局回放」，按 matches.csv 的 movie 列打开 .tfr 文件。blind 是完整开局，transfer 是同一局面接手，recovery 是交接时刻完全一致的补充对照。两处编号一一对应。每个编号对应同一开局的若干分支。用目录下的 methods.json 核对 v00、v01 等文件的顺序。
 
- shipped 为续训前的完整策略，off 为同代码关闭全部模型，challenger 为锁定的候选。若有 sameRules 和 sameRulesOff，则分别是新规则配原权重和新规则关全部模型。
- side 为 0 时看西侧，1 时看东侧。终局未决记为 draw。名称中的战术只代表对手脚本种类。候选对手会根据侦察与交战重新决策。
- decision.json 记录入选门槛、原始胜负和预先指定的比较。全部场次都在 CSV 中。结果只适用于本批自动对手。训练和验证对局分开，包内无真人比赛。
""".encode('utf8'))
    with zipfile.ZipFile(part)as z:
        assert len({f for f in z.namelist()if f.endswith('.tfr')})==len(rows) and z.testzip()is None
    part.replace(REPLAYS)
    save(FOLDER/'盲测与接手逐局.csv',csvdata)
    save(FOLDER/'最终判定.json',(ROOT/'blind10/decision.json').read_bytes())
    print('Verified movies',len(rows),total,REPLAYS.stat().st_size,flush=True)
def checksums():
    # Check every CSV lookup across the finished archives, including shared films.
    separate=FOLDER/'神经网络隔离验证录像.zip'
    with zipfile.ZipFile(REPLAYS)as trial,zipfile.ZipFile(separate)as detail:
        tables={REPLAYS.name:trial,separate.name:detail}
        csvfile=detail.read('columns.csv')
        assert csvfile==(FOLDER/'网络组件同局明细.csv').read_bytes()
        seen=set()
        for q in csv.DictReader(io.StringIO(csvfile.decode('utf-8-sig'))):
            k=(int(q['number']),q['arm'])
            assert k not in seen
            seen.add(k)
            assert hashlib.sha256(tables[q['zip']].read(q['file'])).hexdigest()==q['sha256']
        assert len(seen)==5120
        print('Verified all shared and isolated columns',len(seen),flush=True)
    files=[KIT,REPLAYS,FOLDER/'对照录像与逐局数据.zip',FOLDER/'网络复测与完整录像.zip',FOLDER/'仅主策略补充录像.zip',FOLDER/'神经网络隔离验证录像.zip',FOLDER/'同步战术回放.zip']
    refs=[]
    for p in files:
        assert p.is_file()
        h=hashlib.sha256()
        with p.open('rb')as f:
            for data in iter(lambda:f.read(2**20),b''):h.update(data)
        refs.append(h.hexdigest()+'  '+p.name)
    save(FOLDER/'SHA256.txt',('\n'.join(refs)+'\n').encode('utf8'))
if __name__=='__main__':
    assert os.environ.get('TF_QUIET')=='1'and __debug__
    parser=argparse.ArgumentParser()
    parser.add_argument('steps',nargs='+',choices=('kit','verify','films','checksums'))
    fs=dict(kit=kit,verify=verify,films=films,checksums=checksums)
    for task in parser.parse_args().steps:fs[task]()
