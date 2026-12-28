"""Portable verification of the once-per-match MCV decision."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib,json,os,sys,subprocess,tempfile
from coursefarm15 import DEV,DEV0,TEST,TEST0,file,video,tag,lab,read,digest
from chronoreport10 import FOLDER,save
from paths12 import packpath,TMP
HOME=lab.HERE.parent
BOOK=FOLDER/'基地车选路训练.zip'
DOCS=['基地车选路.md','基地车路线逐局.csv']
def files():
    with ZipFile(FOLDER/'绕塔训练与录像.zip')as z:
        for name,sha in json.loads(z.read('relief12.json'))['data'].items():
            if name.startswith(('ground/','movies/','training/runs/outflank12/','training/runs/reliefcheck12/')):continue
            if '/'not in name and not name.startswith('LICENSE'):continue
            raw=z.read(name)
            assert hashlib.sha256(raw).hexdigest()==sha
            yield name,raw
    for f in sorted([*lab.HERE.glob('*15.py'),lab.HERE/'COURSE_15.md']):yield packpath(f),f.read_bytes()
    for d in (DEV,TEST):
        for f in sorted(d.glob('*.json')):yield packpath(f),f.read_bytes()
    for d in (DEV0,TEST0):
        f=d/'verified.json'
        yield packpath(f),f.read_bytes()
    for base,alt in [(DEV0,DEV),(TEST0,TEST)]:
        a=read(base/'verified.json')
        b=read(alt/'verified.json')
        rows=read(alt/'samples.json')['rows']
        for j,r in enumerate(rows):
            for i in [0]+([1]if r['ran']else[])+([2]if r['repeat']else[]):
                src=alt if i else base
                f=file(src,j,i)
                yield packpath(f),f.read_bytes()
                if alt==TEST:
                    raw=video(src,read(f)).read_bytes()
                    assert hashlib.sha256(raw).hexdigest()==(b if i else a)[tag(j,i)]['sha256']
                    yield 'movies/'+tag(j,i)+'.tfr',raw
    for k in DOCS:yield k,(FOLDER/k).read_bytes()
    for name in ['index.html','review.js','details.js','chart.css','选择清单.csv']:
        yield 'course/'+name,(FOLDER/'course'/name).read_bytes()
    for i,row in enumerate(read(TEST/'watch.json')):
        for j in range(2):
            name=f'g{i+1:02}-{j+1:02}'
            for f in ('data/'+name+'.js','films/'+name+'.tfr'):yield 'course/'+f,(FOLDER/'course'/f).read_bytes()
def pack():
    import numpy as np
    tmp=BOOK.with_suffix('.zip.part')
    hashes={}
    with ZipFile(tmp,'w',compression=ZIP_DEFLATED,compresslevel=3)as z:
        for k,v in files():
            assert k not in hashes and not Path(k).is_absolute()and '..'not in Path(k).parts
            hashes[k]=hashlib.sha256(v).hexdigest()
            z.writestr(k,v)
        obj=dict(engine=digest(Path(lab.EXE)),python=sys.version.split()[0],numpy=np.__version__,data=hashes)
        z.writestr('course15.json',json.dumps(obj,ensure_ascii=False,indent=1))
        z.writestr('先读我.md',f"""# 基地车改道训练

将全部文件解压到 Windows x64 的短路径。打开 course/index.html 看同步回放，基地车选路.md 中有结论。按基地车路线逐局.csv 的 match 列在游戏里打开 movies 目录中的 .tfr。v00 是原计划控制对局，v01 有合适机会就尝试改道，v02 是少量专供复验的网络独立重打录像。相同选择只引用一次。开发样本、特征、原始标签和新测试全部录像都已随包提供。具体方案见 training/COURSE_15.md。

在解压目录中用 Python {obj['python']} 执行下面的命令。重新拟合需要 NumPy {obj['numpy']}。scores 复算选项和统计，models 重新拟合所有模型，match 可换题号与 original、divert、adaptive 三列，verify 还会把所有独立的测试录像送入裁判逐帧复核。

```
python -B training/quiet8.py training/replicate15.py scores
python -B training/quiet8.py training/replicate15.py models
python -B training/quiet8.py training/replicate15.py match --number 1 --arm adaptive
python -B training/quiet8.py training/replicate15.py verify
```
""".encode('utf8'))
    with ZipFile(tmp)as z:assert z.testzip() is None
    tmp.replace(BOOK)
    print('Route evidence packed',len(hashes),BOOK.stat().st_size,flush=True)
def test():
    with tempfile.TemporaryDirectory(prefix='course15-',dir=TMP)as d:
        base=Path(d).resolve()
        with ZipFile(BOOK)as z:
            assert all((base/k).resolve().is_relative_to(base)for k in z.namelist())
            z.extractall(base)
        env={**os.environ,'PYTHONDONTWRITEBYTECODE':'1'}
        for k in ('PYTHONPATH','TIDEFORGE_MCP','TF_TRAIN_FREEZE','HELM_SNAPSHOT'):env.pop(k,None)
        rows=read(TEST/'samples.json')['rows']
        cases=read(TEST/'cases.json')
        cmds=['models','verify']
        offered=next((r['case']+1 for r in rows if r['offer']),1)
        changed=next((r['case']+1 for r in rows if r['chosen']),offered)
        legacy=next(i+1 for i,q in enumerate(cases)if q['other']=='flotilla')
        for j,key in [(offered,'original'),(offered,'divert'),(changed,'adaptive'),(legacy,'adaptive')]:
            cmds.append(f'match --number {j} --arm {key}')
        for cmd in cmds:
            print('Checking',cmd,flush=True)
            subprocess.run([sys.executable,'-B','-u','training/replicate15.py',*cmd.split()],
                           env=env,cwd=base,check=True,timeout=6000)
    payload=''.join(digest(p)+'  '+p.name+'\n'for p in [BOOK,*[FOLDER/k for k in DOCS]])
    save(FOLDER/'基地车复算摘要.txt',payload.encode('utf8'))
    print('Portable route training and verification passed',flush=True)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    for k in sys.argv[1:]:{'pack':pack,'test':test}[k]()
