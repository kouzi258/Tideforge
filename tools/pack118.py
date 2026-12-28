"""Package the game and review files without local saves or human replays.
For the final frozen test use the verified result tree, not personal data.
"""
from pathlib import Path
import hashlib,json,os,sys,subprocess,zipfile,shutil
HERE=Path(__file__).resolve().parents[1]
OUT=HERE.parent
PLAY=OUT/'play-0.11.8'
PREFIX='铸潮-0.11.8-'
verify_dir=HERE/'training/runs/final8'
BUILD=Path(os.environ.get('TIDEFORGE_MCP',HERE/'stage/TideforgeMCP.exe')).resolve().parent
def sha(p):
    with p.open('rb')as f:
        h=hashlib.sha256()
        for block in iter(lambda:f.read(4*1024*1024),b''):h.update(block)
        return h.hexdigest()
def program(*args):
    print(*args,flush=True)
    subprocess.run([sys.executable,'-B','-u','-X','utf8',*map(str,args)],check=True,cwd=HERE)
EXCLUDE={'__pycache__','.git','.vs','runs','players'}
def walkfiles(folder):
    if folder.is_symlink():return
    if folder.is_file():
        yield folder
        return
    if not folder.is_dir():return
    # Do not descend into private training runs or save trees, even to enumerate them.
    for parent,dirs,files in os.walk(folder,followlinks=False):
        dirs[:]=sorted(d for d in dirs if d.casefold()not in EXCLUDE and not (Path(parent)/d).is_symlink())
        for f in sorted(files):yield Path(parent)/f

def include(root,subpaths):
    for sub in subpaths:
        folder=root/sub
        for p in walkfiles(folder):
            key=p.relative_to(root)
            if not p.is_file() or p.is_symlink() or p.suffix in ('.tmp','.pyc','.log','.bak','.part','.user'):continue
            if any(n.casefold()in EXCLUDE for n in key.parts):continue
            yield p,key.as_posix()
def game():
    yield from include(PLAY,('',))
def source():
    yield from include(HERE,('.gitignore','README.md','CMakeLists.txt','build.ps1','LICENSE-SDL3.txt','vendor',
                             'src','tests','docs','tools','server','arena','training'))
    # The sealed challenge manifest plus its original scripted starting lines
    # are sufficient to recompute the final paired tournament.
    films=set()
    for split in ('check','train'):
        path=HERE/'training/runs/turning'/(split+'.json')
        yield path,path.relative_to(HERE).as_posix()
        for case in json.loads(path.read_bytes()):
            p=HERE/'training/runs/rivermouth/films'/case['movie']
            assert p.parent==(HERE/'training/runs/rivermouth/films')
            if p in films:continue
            films.add(p)
            yield p,p.relative_to(HERE).as_posix()
    for p in (verify_dir/'lock.json',verify_dir/'reversal-sensitivity.json'):
        yield p,'training/published/'+p.name
    proof=HERE/'training/runs/gradient8'
    for name in ('checks.json','helmsman.jsonl.gz','harborlight.jsonl.gz','fronts.jsonl.gz','matchplay.jsonl.gz'):
        yield proof/name,'training/published/gradient8/'+name
    for sub in ('approved8','fronts','matchplay','helmsman','exp8','relief','forecast','trade','crossing','skippers',
                'rivermouth','harborlight','regatta','bursar','dockfinal8','trialfront','trialleague',
                'departure','runwaycheck','initiative','breakwater-search','landfall','hinterland','stronghold-r1','firstline','foothold','guardpost','landcheck','landreview'):
        folder=HERE/'training/runs'/sub
        for p in sorted(folder.glob('*.json')):
            if p.name in ('archive.json','history.json','config.json','fit.json','model.json','search.json','best.json','best.manifest.json','approval.json','hp.json','hg.json','heads.json','policy24.json','policy16.json','policy12.json',
                          'policy8.json','policy4.json','fields.json','prefixes.json','actor.json','paired.json','methods.json',
                          'arrival.json','ruling.json','analysis.json','sorties.json','families.json','results.json','genes.json','design.json','income.json'):
                yield p,'training/published/'+sub+'/'+p.name

def bundle(dest,files,must):
    temp=dest.with_suffix('.zip.part')
    seen=set()
    with zipfile.ZipFile(temp,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=4,allowZip64=True)as z:
        for p,key in files:
            if key in seen:continue
            assert not key.startswith('/') and '..' not in Path(key).parts
            z.write(p,key)
            seen.add(key)
    with zipfile.ZipFile(temp)as z:
        assert set(must)<=set(z.namelist()),set(must)-set(z.namelist())
        assert z.testzip() is None
        assert all('玩家对' not in n for n in z.namelist() if n.endswith('.tfr'))
    temp.replace(dest)
    print(dest,len(seen),dest.stat().st_size,flush=True)
def ensure():
    manifest=json.loads((verify_dir/'lock.json').read_bytes())
    assert sha(PLAY/'TideforgeMCP.exe')==manifest['engine']
    for name,value in manifest['code'].items():
        if name.startswith('arena/'):assert sha(PLAY/name)==value,name
    for rel in ('README.md','arena/helm/index.html','arena/helm/results.csv','arena/helm/ledger.js','arena/helm/details.js','arena/helm/rivals.html','arena/helm/rivals.js','arena/helm/levels.js','arena/helm/levels.csv','arena/helm/fieldtrial.csv'):
        assert sha(HERE/rel)==sha(PLAY/rel),rel
    for group in json.loads((PLAY/'arena/helm/films/selection.json').read_bytes()):
        for f in group['films']:
            assert sha(PLAY/'arena/helm'/f['path'])==f['sha256']
            assert sha(PLAY/'arena/helm/data'/(f['id']+'.js'))==f['frames_hash']
def run(steps):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use training/quiet8.py')
    allgames=OUT/(PREFIX+'领航-全场回放与对战数据.zip')
    author=OUT/(PREFIX+'Bot参赛资料.zip')
    gamezip=OUT/(PREFIX+'领航-Windows-x64.zip')
    sourcezip=OUT/(PREFIX+'源码.zip')
    if 'evidence' in steps:program('training/evidence8.py','final8',allgames)
    if 'install' in steps:
        subprocess.run(['cmake','--install',str(BUILD),'--config','Release','--prefix',str(PLAY)],check=True,cwd=HERE)
    if 'bundle' in steps:
        ensure()
        program('tools/bot_bundle.py','--output',author)
        bundle(gamezip,game(),['Tideforge.exe','TideforgeMCP.exe','SDL3.dll','arena/bots/Helm.py','arena/helm/results.csv'])
        bundle(sourcezip,source(),['CMakeLists.txt','training/held8.json','training/runs/turning/check.json',
                                  'arena/bots/Helm.py','training/ppo8.py','training/traceppo8.py','training/published/gradient8/matchplay.jsonl.gz'])
    if 'checksums' in steps:
        out=OUT/(PREFIX+'SHA256.txt')
        records=[sha(p)+'  '+p.name for p in (gamezip,sourcezip,author,allgames)]
        out.write_text('\n'.join(records)+'\n',encoding='utf8')
        print(*records,sep='\n',flush=True)
if __name__=='__main__':run(sys.argv[1:] or ['evidence','install','bundle','checksums'])
