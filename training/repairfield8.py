"""Finish the two impossible east-seat fixtures in the early position pilot.

Leave every earlier job, replay and manifest untouched. No completed game
changes seats. The new report references 276 original results, and schedules
only the 12 fixtures for which the native seat precondition rejected launch.
The same pilot snapshot is used throughout. Not part of the sealed test.
"""
from pathlib import Path
import hashlib,sys,shutil,json,os
import rampart8 as setup,fortfield8 as field,lab,develop8,panel8
from elites import dump

ROOT=setup.ROOT
PREVIOUS=ROOT/'stronghold'
OUT=ROOT/'stronghold-r1'
def read(path):return json.loads(path.read_bytes())
def file_copy(old,new):
    if not new.exists():shutil.copyfile(old,new)
    assert develop8.digest(old)==develop8.digest(new)

def prepare():
    prior=read(PREVIOUS/'panel.json')
    plan=read(PREVIOUS/'design.json')
    terms=read(PREVIOUS/'methods.json')
    shots=[setup.method(setup.BASE|(i<<15)) for i in plan['steps']]
    assert shots==terms
    deck,families=field.slate(plan['seed'])
    assert families==plan['families']
    moved=[]
    for i,q in enumerate(deck):
        old=prior['panel'][i]
        if q==old:continue
        assert q['side']==0 and old['side']==1 and q==dict(old,side=0) and q['rival'] in lab.TIERS
        moved.append(i)
    assert moved==[19,21],moved
    for k,h in read(PREVIOUS/'manifest.json')['scripts'].items():
        if k!='fortfield8':assert develop8.digest(lab.HERE/(k+'.py'))==h
    return prior,plan,terms,deck,moved

def main():
    if os.getenv('TF_QUIET')!='1' or (ROOT/'final8/lock.json').is_file():raise RuntimeError('development only')
    prior,plan,terms,deck,moved=prepare()
    (OUT/'code').mkdir(parents=True,exist_ok=True)
    for f in (PREVIOUS/'code').glob('*.py'):file_copy(f,OUT/'code'/f.name)
    for key in ('snapshot.json','methods.json','design.json'):file_copy(PREVIOUS/key,OUT/key)
    setup.lock(OUT.name,'land',('fortfield8','harriers8','repairfield8'))
    newplan=dict(prior,panel=deck)
    if (OUT/'panel.json').exists():assert read(OUT/'panel.json')==newplan
    else:dump(OUT,'panel.json',newplan)
    path=OUT/'films'
    path.mkdir(exist_ok=True)
    missing=[]
    accepted={}
    for i,test in enumerate(deck):
        for m,member in enumerate(terms):
            tag=f'v{m:02}_{i:04}'
            job=dict(root=str(path),tag=tag,bot=panel8.variants(member),label='Helm',
                record=True,archive=True,metrics=True,ticks=prior['ticks'],limit=prior['limit'],**test)
            old=PREVIOUS/'films'/(tag+'.json')
            if i in moved:
                assert not old.exists()
                missing.append(job)
                continue
            row=read(old)
            assert row['job']==dict(job,root=str(old.parent))
            movie=old.parent/row['replay']
            assert movie.parent==old.parent and movie.suffix=='.tfr'
            file_copy(old,path/old.name)
            file_copy(movie,path/movie.name)
            accepted[tag]=[develop8.digest(old),develop8.digest(movie)]
    assert len(missing)==12 and len(accepted)==276
    source=dict(original=PREVIOUS.name,retained=accepted,corrected=[q['tag']for q in missing],
                original_panel=develop8.digest(PREVIOUS/'panel.json'),manifest=develop8.digest(PREVIOUS/'manifest.json'))
    dump(OUT,'lineage.json',source)
    print('Verified',len(accepted),'unchanged results, starting',len(missing),'unplayed fixtures',flush=True)
    lab.series(missing,2,False)
    panel8.report(OUT)
    field.analyze(OUT)

if __name__=='__main__':main()
