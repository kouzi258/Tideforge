"""Load an unmodified, local historical Python player with its own imports.
Only the public engine interface (botkit + tideforge) is shared. The
opponent, native difficulty and award calculation use the present referee.
"""
import builtins,functools,sys,types
from pathlib import Path
from importlib.util import module_from_spec,spec_from_file_location
import hashlib

@functools.lru_cache(None)
def load(folder):
    root=Path(folder).resolve()
    files={p.stem:p for p in root.glob('*.py')}
    assert 'botkit' not in files and 'tideforge' not in files
    prefix='_tideforge_previous_'+hashlib.sha256(str(root).encode('utf8')).hexdigest()[:16]
    box=types.ModuleType(prefix)
    box.__path__=[str(root)]
    sys.modules[prefix]=box
    group={}
    def local(name,globals=None,locals=None,fromlist=(),level=0):
        if level or name not in files:
            return builtins.__import__(name,globals,locals,fromlist,level)
        if name not in group:
            key=prefix+'.'+name
            module=module_from_spec(spec_from_file_location(key,files[name]))
            sys.modules[key]=module
            group[name]=module
            setattr(box,name,module)
            module.__dict__['__builtins__']=dict(vars(builtins),__import__=local)
            code=compile(files[name].read_bytes(),str(files[name]),'exec',dont_inherit=True)
            exec(code,module.__dict__)
        return group[name]
    return local,group

def Bot(folder,entry='Helm',**kwargs):
    local,_=load(folder)
    return local(entry).Bot(**kwargs)
