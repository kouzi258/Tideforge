"""Local storage for generated studies only. Portable archives have no host configuration."""
import json
from pathlib import Path
HOME=Path(__file__).resolve().parents[1]
RUNS=HOME/'training/runs'
TMP=HOME/'build'
MARKER=HOME/'build/volume17.json'
NAMES=('outflank12','reliefcheck12','cash13','cashparts13','landdev15','landtest15')
VOLUME=None
if MARKER.exists():
    raw=MARKER.read_bytes()
    record=json.loads(raw)
    folder=Path(record['scratch'])
    if (Path(record['main'])!=HOME or not folder.is_absolute() or folder.parent!=Path(folder.anchor)
        or folder.name!='Tideforge-Training-118-'+record['token'][:10] or folder.resolve()!=folder
        or (folder/'tideforge-study.json').read_bytes()!=raw):
        raise RuntimeError('Study storage marker mismatch')
    VOLUME=folder
    RUNS=folder/'runs'
    TMP=folder/'tmp'
    for f in (RUNS,TMP):
        if f.resolve()!=f or not f.is_dir():raise RuntimeError('Missing local study folders')
def root(name):
    return RUNS/name if name in NAMES else HOME/'training/runs'/name
def packpath(f):
    if f.is_relative_to(RUNS):
        return ('training/runs/'+f.relative_to(RUNS).as_posix())
    return f.relative_to(HOME).as_posix()
