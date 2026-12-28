"""Optional before/after development evidence for the four in-game tiers.

The menus' five-tier comparison is a separate experiment. Run this only on
the original development folders. Each replay also verifies independently
from the distributed TFR, without these folders or a Python interpreter.
"""
import json,csv,io,os
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import lab,confirm8

RUN=lab.HERE/'runs'
OUT=RUN/'fieldtrial8'
TABLE=lab.ARENA/'helm/fieldtrial.csv'
PHASES={'before':'tier-better8','after':'tier-final10'}
OPPOSITE={'win':'loss','loss':'win','draw':'draw'}
def read(f):return json.loads(f.read_bytes())
def tasks():
    base=None
    for phase,name in PHASES.items():
        folder=RUN/name
        config=read(folder/'design.json')
        jobs=[{k:v for k,v in j.items() if k!='root'}for j in config['jobs']]
        if base is None:base=jobs
        else:assert jobs==base
        records=read(folder/'records.json')
        if phase=='after' and (RUN/'tier-watch9/records.json').is_file():
            # Re-linking the release with the latest embedded manual must not
            # change any of the sequences from the 80 paired development jobs.
            assert records==read(RUN/'tier-watch9/records.json'), 'Rebuild affected native behavior'
        assert len(jobs)==len(records)==80
        assert len({j['tag']for j in jobs})==80
        for j,q in zip(jobs,records):
            assert q['case']==j['tag'] and q['rival']==j['rival'] and j['side']==0
            assert q['attacker']==j['label'] and q['native_faction']==j['ef'] and q['map']==j['map']
            assert q['cash']==j['cash'] and j['ticks']==10 and j['limit']==720
            folder_file=folder/'films'/(j['tag']+'.json')
            m=read(folder_file)
            assert m['job']['tag']==j['tag'] and m['job']['other']==j['other']
            assert m['checksum']==q['checksum'] and m['seconds']==q['seconds']
            assert q['status']==OPPOSITE[m['result']] and q['earned']==m['earned'][1] and q['enemy_earned']==m['earned'][0]
            film=folder_file.parent/m['replay']
            assert film.parent==folder_file.parent and film.suffix=='.tfr'
            with film.open('rb')as stream:hdr=json.loads(next(stream))
            assert not hdr['config'].get('human') and hdr['config']['opponent']==j['rival']
            assert bool(hdr.get('field_screen'))==(phase=='after' and j['rival'] in ('hard','impossible'))
            yield phase,j,q,folder_file,film,config['engine']

def collect():
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    OUT.mkdir(parents=True,exist_ok=True)
    engine=confirm8.digest(Path(lab.EXE))
    rows=list(tasks())
    checks=OUT/'verified.json'
    prev=read(checks) if checks.exists() else {}
    def check(job):
        phase,j,q,path,_,build=job
        if phase=='after':assert build==engine
        key=phase+'/'+j['tag']
        return key,confirm8.check(path,engine,prev.get(key))
    done={}
    with ThreadPoolExecutor(max_workers=min(int(os.getenv('TF_WORKERS','2')),8))as pool:
        for key,verified in pool.map(check,rows):
            done[key]=verified
            if len(done)%20==0:
                confirm8.write(checks,{**prev,**done})
                print('Tier replays',len(done),flush=True)
    assert len(done)==160
    confirm8.write(checks,done)
    out=io.StringIO(newline='')
    for i,(phase,j,q,path,film,build) in enumerate(rows):
        ref=done[phase+'/'+j['tag']]
        dates=q['dates']
        info=dict(phase=phase,case=j['tag'],bot=j['rival'],challenger=q['attacker'],seat=1,
                  map=j['map'],faction=q['native_faction'],cash=q['cash'],opening=q['opening'],result=q['status'],
                  seconds=q['seconds'],earned=q['earned'],challenger_earned=q['enemy_earned'],
                  scouted=dates.get('scouted',''),two_mines=dates.get('two_mines',''),
                  tech2=dates.get('tech2',''),tech3=dates.get('tech3',''),
                  ticks=ref['ticks'],checksum=ref['checksum'],sha256=ref['sha256'],
                  engine=build,verifier=engine,replay='fieldtrial/'+phase+'/'+j['tag']+'.tfr')
        if i==0:
            writer=csv.DictWriter(out,list(info))
            writer.writeheader()
        writer.writerow(info)
    TABLE.write_bytes(out.getvalue().encode('utf-8-sig'))
    print('Verified development games',len(done),sum(q['ticks']for q in done.values()),flush=True)

def attach(zipfile,engine):
    count=ticks=0
    data=TABLE.read_bytes()
    csvrows=list(csv.DictReader(io.StringIO(data.decode('utf-8-sig'))))
    for row,(phase,j,q,path,film,build) in zip(csvrows,tasks(),strict=True):
        target='fieldtrial/'+phase+'/'+j['tag']+'.tfr'
        assert row['replay']==target and row['checksum']==q['checksum'] and row['verifier']==engine
        assert row['engine']==build and row['result']==q['status'] and row['sha256']==confirm8.digest(film)
        assert int(row['ticks'])==round(q['seconds']*20)
        zipfile.write(film,target)
        ticks+=int(row['ticks']);count+=1
    assert count==160
    zipfile.writestr('fieldtrial.csv',data)
    return count,ticks

if __name__=='__main__':collect()
