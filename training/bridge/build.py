"""Compile the optional in-process trainer using the same forge.lib as the referee."""
from pathlib import Path
import os,sys,subprocess,hashlib,json
HOME=Path(__file__).resolve().parents[2]
def digest(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def fingerprint():
    files=['training/bridge/bridge.cpp','training/bridge/build.cmd','training/bridge/inprocess.py',
           'build/rel9/forge.lib','build/rel9/TideforgeMCP.exe','arena/sdk/tideforge.py',
           'build/bridge/_tideforge_local.pyd']
    for base,pattern in [('src/arena','*.inl'),('build/rel9/generated','*.inc'),('src/arena','*.cpp'),
                         ('src/arena','*.hpp'),('src','*.hpp')]:
        files.extend(sorted(f.relative_to(HOME).as_posix()for f in (HOME/base).glob(pattern)))
    return {name:digest(HOME/name)for name in files}
def compile_bridge():
    assert __debug__ and os.getenv('TF_QUIET')=='1' and os.name=='nt'
    assert Path(os.environ['TIDEFORGE_MCP']).resolve()==HOME/'build/rel9/TideforgeMCP.exe'
    cache=(HOME/'build/rel9/CMakeCache.txt').read_text('utf8').splitlines()
    cl=Path(next(row.split('=',1)[1]for row in cache if row.startswith('CMAKE_CXX_COMPILER:FILEPATH=')))
    vs=next(p for p in cl.parents if p.name=='VC')/'Auxiliary/Build/vcvars64.bat'
    assert vs.is_file()
    env={**os.environ,'TF_STUDY_PYTHON':sys.base_prefix,'TF_VCVARS':str(vs)}
    subprocess.run(['cmd.exe','/d','/c',r'training\bridge\build.cmd'],cwd=HOME,env=env,check=True)
    source=fingerprint()
    dest=HOME/'build/bridge/compiled.json'
    dest.write_text(json.dumps(source,sort_keys=True,indent=1),'utf8')
    print('Trainer bridge',digest(dest),len(source),flush=True)
if __name__=='__main__':compile_bridge()
