"""Use the independently certified patrol calculation only in training jobs.
Outside the research harness the original arena modules are left alone.
"""
from pathlib import Path
import os,sys,hashlib,json
import route10

def fingerprint(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()

def use():
    if os.getenv('TF_QUIET')!='1' or os.getenv('TF_RAW_PATROL')=='1':
        return False
    here=Path(__file__).parent
    p=here/'runs/route10/proof.json'
    import operations
    proof=json.loads(p.read_bytes())
    assert proof['source']==fingerprint(route10.__file__)
    assert proof['original']==fingerprint(operations.__file__)
    assert proof['check']==fingerprint(here/'routecheck10.py')
    assert len(proof['rows'])==16 and proof['total']>0
    perf=proof['performance']
    assert perf['points']==40000 and perf['searches']==5680 and perf['speed']>1
    route10.install()
    return True

def runtime():
    import operations
    return 'route10' if operations.Operations.search is route10.search else 'original'
