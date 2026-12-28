"""Stand-alone match/score/learning verifier and the complete independent movement test."""
from pathlib import Path
from zipfile import ZipFile,ZIP_DEFLATED
import hashlib,os,sys,json,subprocess,tempfile
import lab
from chronotest10 import read,digest
from chronoreport10 import FOLDER,save
from grounddata12 import DEV,TEST
from paths12 import packpath,TMP
HOME=lab.HERE.parent
BOOK=FOLDER/'绕塔训练与录像.zip'
def files():
    with ZipFile(FOLDER/'实单学习与回放.zip')as z:
        data=json.loads(z.read('purchases11.json'))['data']
        for name,sha in data.items():
            if name.startswith(('orders/','training/runs/purchase11/','training/runs/ordercheck11/',
                                'training/runs/objectives11/')):continue
            if '/'not in name and not name.startswith('LICENSE'):continue
            src=z.read(name)
            assert hashlib.sha256(src).hexdigest()==sha
            yield name,src
    for pattern in ('*12.py','RELIEF_12.md'):
        for p in sorted(lab.HERE.glob(pattern)):yield p.relative_to(HOME).as_posix(),p.read_bytes()
    for d,pattern in ((DEV,'*.json'),(TEST,'*.json'),(TEST/'films','v*.json')):
        for f in sorted(d.glob(pattern)):yield packpath(f),f.read_bytes()
    for tag,v in read(TEST/'verified.json').items():
        row=read(TEST/'films'/(tag+'.json'))
        data=(TEST/'films'/row['replay']).read_bytes()
        assert hashlib.sha256(data).hexdigest()==v['sha256']
        yield 'movies/'+tag+'.tfr',data
    for n in ('绕塔学习.md','绕塔逐局.csv'):yield n,(FOLDER/n).read_bytes()
    for name in ('index.html','review.js','details.js','chart.css','选择清单.csv'):
        yield 'ground/'+name,(FOLDER/'ground'/name).read_bytes()
    arms=read(TEST/'sealed.json')['order']
    for i,group in enumerate(read(TEST/'watch.json')):
        for j,k in enumerate(arms):
            tag=f'g{i+1:02}-{j+1:02}'
            for f in ('data/'+tag+'.js','films/'+tag+'.tfr'):yield 'ground/'+f,(FOLDER/'ground'/f).read_bytes()
def pack():
    import numpy
    temp=BOOK.with_suffix('.zip.part')
    inventory={}
    with ZipFile(temp,'w',ZIP_DEFLATED,compresslevel=3)as z:
        for name,data in files():
            assert name not in inventory and '..'not in Path(name).parts and not Path(name).is_absolute(),name
            inventory[name]=hashlib.sha256(data).hexdigest()
            z.writestr(name,data)
        meta=dict(engine=digest(Path(lab.EXE)),python=sys.version.split()[0],numpy=numpy.__version__,data=inventory)
        z.writestr('relief12.json',json.dumps(meta,ensure_ascii=False,indent=1))
        z.writestr('先读我.md',f"""# 领航绕塔学习

将整个压缩包解压到 Windows x64 的短路径。打开 ground/index.html 可看同步精选，绕塔学习.md 总结结果。全套测试录像在 movies 目录。用「对局回放」打开任一 .tfr 文件。按绕塔逐局.csv 的 match 列找文件。同一题使用同一实际落点时，会关联到同一份真实模拟。source 为该份录像实际使用的控制器。v00 为原绕行，v01 为固定偏好，v02 为网络。题号从 1 开始，录像文件名末尾的数字从 0 开始。

## 离线复核

复验使用 Python {meta['python']}，重新拟合模型需要相同的 NumPy {meta['numpy']}。下列命令请在解压目录中一次运行一条。

    python training/quiet8.py training/replicate12.py scores
    python training/quiet8.py training/replicate12.py models
    python training/quiet8.py training/replicate12.py match --number 1 --arm conditional
    python training/quiet8.py training/replicate12.py verify

scores 核对所有测试分支及重复对局、指令前缀、实际生效的坐标和回执、逐局决策与统计。models 重算全部训练权重和按对手家族留出的预测。match 可改题号和控制器名称，使用对应策略重打一场。verify 还会用随附裁判重新验证全部独立测试录像。重复验证时不会对个人存档、真人录像或原游戏安装执行任何改动。

原始测试约定见 training/RELIEF_12.md。开发样本和权重见 training/runs/outflank12，独立题单和动作复用表见 training/runs/reliefcheck12。全部开局为模拟对战。本次试验没有替换玩家的正式 AI。
""")
    with ZipFile(temp)as z:assert z.testzip()is None
    temp.replace(BOOK)
    print('Ground study kit',len(inventory),BOOK.stat().st_size,flush=True)

def test():
    with tempfile.TemporaryDirectory(dir=TMP,prefix='ground-kit-')as tmp:
        base=Path(tmp).resolve()
        assert base.parent==(HOME/'build').resolve()
        with ZipFile(BOOK)as z:
            assert all((base/p).resolve().is_relative_to(base)for p in z.namelist())
            z.extractall(base)
        env={**os.environ,'PYTHONDONTWRITEBYTECODE':'1'}
        for k in ('PYTHONPATH','TIDEFORGE_MCP','TF_TRAIN_FREEZE','HELM_SNAPSHOT'):env.pop(k,None)
        cases=read(TEST/'routes.json')
        cmds=['scores','models']
        for arm in read(TEST/'sealed.json')['order']:
            picked=next((r['case']for r in cases if r['replies'][arm]['chosen']!='keep'),0)
            cmds.append(f'match --number {picked+1} --arm {arm}')
        cmds.append('match --number 1 --arm conditional')
        shared=next((q['case']for q in cases if q['replies']['conditional']['chosen']!='keep'and
                     q['replies']['conditional']['tag'].startswith('v01_')),None)
        if shared is not None:cmds.append(f'match --number {shared+1} --arm conditional')
        legacy=next(i+1 for i,q in enumerate(read(TEST/'cases.json'))if q['other']=='flotilla')
        cmds.append(f'match --number {legacy} --arm conditional')
        for cmd in cmds:
            print('Checking',cmd,flush=True)
            subprocess.run([sys.executable,'-B','-u','training/replicate12.py',*cmd.split()],
                           env=env,cwd=base,check=True,timeout=1800)
    report=''.join(digest(p)+'  '+p.name+'\n'for p in (BOOK,FOLDER/'绕塔学习.md',FOLDER/'绕塔逐局.csv'))
    save(FOLDER/'绕塔复算摘要.txt',report.encode('utf-8'))
    print('Portable study checks passed',flush=True)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    for arg in sys.argv[1:]:{'pack':pack,'test':test}[arg]()
