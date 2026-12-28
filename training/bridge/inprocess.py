"""Optional local protocol for trusted Windows training only.

A program opts into LocalEnv explicitly. The public SDK still starts a separate
engine and the public referee keeps policies in different processes.
"""
from pathlib import Path
from functools import lru_cache
import sys,os,importlib.util,hashlib,json
from tideforge import Env,resolve_exe,encode
from build import HOME,fingerprint

BINDIR=HOME/'build/bridge'
MANIFEST=BINDIR/'compiled.json'

@lru_cache(maxsize=1)
def native():
    if not __debug__ or os.getenv('TF_QUIET')!='1':raise RuntimeError('Run through training/quiet8.py')
    if fingerprint()!=json.loads(MANIFEST.read_bytes()):raise RuntimeError('Rebuild and verify the local trainer')
    spec=importlib.util.spec_from_file_location('_tideforge_local',BINDIR/'_tideforge_local.pyd')
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

class LocalEnv(Env):
    """Exact same call contract for trusted training sessions only."""
    def __init__(self,exe=None,*,ticks=20,replay_dir=None,view='full',transport='engine'):
        if transport!='engine' or not replay_dir:raise ValueError('Use local engine mode with an explicit recording directory')
        self.exe=Path(resolve_exe(exe)).resolve()
        if self.exe!=(HOME/'build/rel9/TideforgeMCP.exe').resolve():raise ValueError('Unexpected release version')
        self.ticks=ticks
        self.view=view
        self.match=None
        self.tick=0
        self.replay=None
        self.replay_dir=Path(replay_dir).resolve()
        self.transport=transport
        self._sequence=0
        self.__table=native().new_table(str(self.replay_dir))
    def _exchange(self,request):
        if self.__table is None:raise RuntimeError('Closed local engine')
        raw=encode(request)
        if len(raw)>1024*1024:raise ValueError('单条消息不得超过 1 MiB')
        return native().request(self.__table,raw)
    def close(self):
        # Last reference ends the Session, also when a user stops mid-game.
        self.__table=None
