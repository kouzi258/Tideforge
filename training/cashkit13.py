"""Ship exactly the funds experiment inputs and their genuine replays."""
from pathlib import Path
from zipfile import ZipFile,ZIP_DEFLATED
import hashlib,os,sys,json,subprocess,tempfile
import lab
from chronotest10 import read,digest
from chronoreport10 import FOLDER,save
from cash13 import P,D,ARMS
from paths12 import packpath,TMP
HOME=lab.HERE.parent
DEST=FOLDER/'资金配对与辅助网络.zip'
def files():
    with ZipFile(FOLDER/'实单学习与回放.zip')as kit:
        for filename,sha in json.loads(kit.read('purchases11.json'))['data'].items():
            if filename.startswith(('orders/','training/runs/purchase11/','training/runs/ordercheck11/',
                                    'training/runs/objectives11/')):continue
            if '/'not in filename and not filename.startswith('LICENSE'):continue
            src=kit.read(filename)
            assert hashlib.sha256(src).hexdigest()==sha
            yield filename,src
    for mask in ('*13.py','CASH_13.md','paths12.py'):
        for f in sorted(lab.HERE.glob(mask)):yield f.relative_to(HOME).as_posix(),f.read_bytes()
    for folder in (P,D):
        for f in sorted(folder.glob('*.json')):yield packpath(f),f.read_bytes()
        for tag,v in read(folder/'verified.json').items():
            row=folder/'films'/(tag+'.json')
            yield packpath(row),row.read_bytes()
            data=(folder/'films'/read(row)['replay']).read_bytes()
            assert hashlib.sha256(data).hexdigest()==v['sha256']
            yield 'movies/'+folder.name+'/'+tag+'.tfr',data
    for k in ('资金复核.md','资金配对逐局.csv'):yield k,(FOLDER/k).read_bytes()
def pack():
    draft=DEST.with_suffix('.zip.part')
    inv={}
    with ZipFile(draft,'w',ZIP_DEFLATED,compresslevel=3)as z:
        for key,data in files():
            assert key not in inv and '..'not in Path(key).parts and not Path(key).is_absolute()
            inv[key]=hashlib.sha256(data).hexdigest()
            z.writestr(key,data)
        report=dict(items=inv,engine=digest(Path(lab.EXE)),python=sys.version.split()[0])
        z.writestr('cash13.json',json.dumps(report,ensure_ascii=False,indent=1))
        z.writestr('先读我.md',f"""# 铸潮 · 资金配对

实验约定在 training/CASH_13.md。先读资金复核.md 再看资金配对逐局.csv，按 archive_path 列可以在游戏里选择完整录像。每对固定对手与地图，每种资金再次固定两边的钱数。384 对全部比较 nonNeural 和 shipped。每类前八对还比较 navigation、industrial 与 auxiliary。前八对以外没有这三个补充配置。

全部解压到 Windows x64 的短目录，使用 Python {report['python']} 运行。scores 用原始记录重算结果和检验，match 从头在原裁判重打一场，复核整份录像摘要。运行环境只需要标准库和随附游戏文件。

    python training/quiet8.py training/replicate13.py scores
    python training/quiet8.py training/replicate13.py match --pair 1 --band low --arm nonNeural
    python training/quiet8.py training/replicate13.py match --pair 1 --band high --arm shipped

训练与这批新测试分开。本包没有真人存档或真人对局。
""")
    with ZipFile(draft)as z:assert z.testzip()is None
    draft.replace(DEST)
    print('Funding archive',len(inv),DEST.stat().st_size,flush=True)
def test():
    with tempfile.TemporaryDirectory(dir=TMP,prefix='cash-kit-')as tmp:
        base=Path(tmp).resolve()
        assert base.parent==(HOME/'build').resolve()
        with ZipFile(DEST)as z:
            assert all((base/p).resolve().is_relative_to(base)for p in z.namelist())
            z.extractall(base)
        env={**os.environ,'PYTHONDONTWRITEBYTECODE':'1'}
        for k in ('PYTHONPATH','TIDEFORGE_MCP','TF_TRAIN_FREEZE','HELM_SNAPSHOT'):env.pop(k,None)
        tests=['scores']+[f'match --pair 1 --arm {k} --band {band}'for k in ARMS for band in ('low','high')]
        for cmd in tests:
            print('Testing',cmd,flush=True)
            subprocess.run([sys.executable,'-B','-u','training/replicate13.py',*cmd.split()],env=env,cwd=base,
                check=True,timeout=1800)
    lines=''.join(digest(f)+'  '+f.name+'\n'for f in (DEST,FOLDER/'资金复核.md',FOLDER/'资金配对逐局.csv'))
    save(FOLDER/'资金复算摘要.txt',lines.encode('utf8'))
    print('Relocated funding tests passed',flush=True)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    for arg in sys.argv[1:]:{'pack':pack,'test':test}[arg]()
