"""Offline verification, selected synchronized films and a complete test volume."""
from pathlib import Path
import os,sys,json,zipfile,hashlib,subprocess,tempfile
import lab
from chronotest10 import read,ROOT,digest
from chronoreport10 import save,FOLDER
HOME=lab.HERE.parent
DEV=ROOT/'purchase11'
TEST=ROOT/'ordercheck11'
BOOK=FOLDER/'实单学习与回放.zip'
MOVIES=FOLDER/'实单全场录像.zip'

def entries():
    # Use the portable, already verified referee and the same dependency closure.
    with zipfile.ZipFile(FOLDER/'训练轨迹与复算工具.zip')as kit:
        old=json.loads(kit.read('kit10.json'))
        for filename,checksum in old['files'].items():
            if (filename.startswith('training/runs/')and not filename.startswith(('training/runs/chronicle10/players/',
              'training/runs/approved8/','training/runs/crossing/','training/runs/regatta/','training/runs/skippers/',
              'training/runs/route10/'))):continue
            if filename.startswith('training/bridge/'):continue
            src=kit.read(filename)
            assert hashlib.sha256(src).hexdigest()==checksum
            yield filename,src
    for pattern in ['*11.py','ORDER_11.md']:
        for f in sorted(lab.HERE.glob(pattern)):yield f.relative_to(HOME).as_posix(),f.read_bytes()
    for d,pattern in [(DEV,'*.json'),(TEST,'*.json'),(TEST/'films','v*.json'),(ROOT/'objectives11','*.json')]:
        for f in sorted(d.glob(pattern)):yield f.relative_to(HOME).as_posix(),f.read_bytes()
    for n in ('战场控制对照.md','战场控制逐局.csv','实单对照逐局.csv','实单学习.md'):
        yield n,(FOLDER/n).read_bytes()
    # Select only entries registered in the published playlist.
    m=len(read(TEST/'watch.json'))
    a=len(read(TEST/'methods.json'))
    for p in ('index.html','选择清单.csv','details.js','chart.css','review.js'):
        yield 'orders/'+p,(FOLDER/'orders'/p).read_bytes()
    for i in range(m):
        for j in range(a):
            tag=f'g{i+1:02}-{j+1:02}'
            for name in ('films/'+tag+'.tfr','data/'+tag+'.js'):
                yield 'orders/'+name,(FOLDER/'orders'/name).read_bytes()

def pack():
    import numpy
    inventory={}
    temp=BOOK.with_suffix('.zip.part')
    with zipfile.ZipFile(temp,'w',zipfile.ZIP_DEFLATED,compresslevel=4)as z:
        for name,content in entries():
            assert name not in inventory and '..'not in Path(name).parts and not Path(name).is_absolute(),name
            inventory[name]=hashlib.sha256(content).hexdigest()
            z.writestr(name,content)
        details=dict(engine=digest(Path(lab.EXE)),data=inventory,python=sys.version.split()[0],numpy=numpy.__version__)
        z.writestr('purchases11.json',json.dumps(details,ensure_ascii=False,indent=1))
        z.writestr('先读我.md',f"""# 领航实单试验

将整个目录解压到 Windows x64 的短路径。用浏览器打开 `orders/index.html` 可以同步复盘精选场次，在游戏的回放入口打开 `orders/films` 内的单场录像。已核验的全部测试录像单独放在 `实单全场录像.zip`。没有真人对局或个人存档。

## 复算

本机记录使用 Python {details['python']} 和 NumPy {details['numpy']}。只有权重重训需 NumPy 以及兼容的浮点库。其余命令使用 Python 标准库和本包的正式裁判。下面的命令分开执行，默认低负载。决策间隔为 0.1 游戏秒。

```powershell
python -B training/quiet8.py training/replicate11.py scores
python -B training/quiet8.py training/replicate11.py models
python -B training/quiet8.py training/replicate11.py examples
python -B training/quiet8.py training/replicate11.py replay --arm conditional --number 1
```

`scores` 对照全部结算、输入和实际兵单，`models` 重训集成并核对权重，`examples` 逐帧重放精选局，`replay` 重新加载双方控制器，从开战开始比对完整录像的摘要。参数 number 取 1 至 768，arm 可用值为 {', '.join(read(TEST/'methods.json'))}。

开发样本在 `training/runs/purchase11/samples.json`。逐局兵单和终局记录位于 `training/runs/ordercheck11`。日志同时记录发生时间和原局校验值。历史战场控制记录位于 `training/runs/objectives11`，原片见训练档案相应批次。原测试软件的离线构建与压缩包复算是两种不同的工作，摘要保留原本机目录，复算时按相对目录重定位。
""")
    with zipfile.ZipFile(temp)as z:assert z.testzip()is None
    temp.replace(BOOK)
    print('Order kit',len(inventory),BOOK.stat().st_size,flush=True)

def test():
    with tempfile.TemporaryDirectory(dir=HOME/'build',prefix='purchase-kit-')as tmp:
        base=Path(tmp).resolve()
        assert base.parent==(HOME/'build').resolve()
        with zipfile.ZipFile(BOOK)as z:
            assert all((base/p).resolve().is_relative_to(base)for p in z.namelist())
            z.extractall(base)
        env={**os.environ,'PYTHONDONTWRITEBYTECODE':'1'}
        for k in ('PYTHONPATH','TIDEFORGE_MCP','TF_TRAIN_FREEZE','HELM_SNAPSHOT'):env.pop(k,None)
        commands=['scores','models','examples']
        tests=read(TEST/'methods.json')
        rows=read(TEST/'watch.json')
        for i,name in enumerate(tests):
            row=rows[i%len(rows)]
            commands.append(f"replay --number {row['case']} --arm {name}")
        for s in commands:
            subprocess.run([sys.executable,'-B','-u','training/replicate11.py',*s.split()],cwd=base,env=env,check=True)
    print('Order kit extraction and training passed',flush=True)

def films():
    stamps=read(TEST/'verified.json')
    cases=read(TEST/'cases.json')
    names=read(TEST/'methods.json')
    assert len(stamps)==len(names)*len(cases)and len(cases)==768
    temp=MOVIES.with_suffix('.zip.part')
    offsets={}
    with zipfile.ZipFile(temp,'w',zipfile.ZIP_DEFLATED,compresslevel=3)as z:
        for i,label in enumerate(names):
            for j,q in enumerate(cases):
                tag=f'v{i:02}_{j:04}'
                record=read(TEST/'films'/(tag+'.json'))
                reel=TEST/'films'/record['replay']
                assert record['job']['label']==label and record['job']['tag']==tag
                assert all(record['job'][k]==v for k,v in q.items())
                assert record['checksum']==stamps[tag]['checksum']
                raw=reel.read_bytes()
                assert hashlib.sha256(raw).hexdigest()==stamps[tag]['sha256']
                name=f"{j+1:04}/{label}.tfr"
                z.writestr(name,raw)
                offsets[name]=stamps[tag]['sha256']
        z.writestr('sha256.json',json.dumps(offsets,sort_keys=True,indent=1))
        z.write(FOLDER/'实单对照逐局.csv','实单对照逐局.csv')
        z.writestr('先读我.md','每个目录对应表内的一道试题。同目录各场的开局相同。original 为原单，conditional 为完整输入，masked 屏蔽 25 个直接敌情与交战字段。若固定偏好等于原单，复用原单对局。')
    with zipfile.ZipFile(temp)as z:
        assert len(z.namelist())==len(stamps)+3
        for name,h in offsets.items():assert hashlib.sha256(z.read(name)).hexdigest()==h
    temp.replace(MOVIES)
    print('Order match archives',len(offsets),MOVIES.stat().st_size,flush=True)
    hashes=[]
    for item in [BOOK,MOVIES]:
        sha=hashlib.sha256()
        with item.open('rb')as f:
            for part in iter(lambda:f.read(2**20),b''):sha.update(part)
        hashes.append(sha.hexdigest()+'  '+item.name+'\n')
    save(FOLDER/'实单复算摘要.txt',''.join(hashes).encode('utf8'))
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1'and __debug__
    for step in sys.argv[1:]:{'pack':pack,'test':test,'films':films}[step]()
