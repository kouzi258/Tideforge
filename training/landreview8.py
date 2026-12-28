"""Paired position review against the same draw, with legal group rosters."""
import json
import rampart8 as setup,crossings8 as trials,panel8,develop8
from elites import dump

def panel():
    rows,tags=trials.panel('review',trials.SEEDS['review'])
    for row in rows:
        rival=row['rival']
        if isinstance(rival,dict) and rival['module']=='citadel8':
            row['rival']=dict(rival,module='citadel9')
    return rows,tags

def play(name='landreview'):
    folder=setup.lock(name,'crossroads',('harriers8','citadel8','citadel9','crossings8','fortfield8','landreview8'))
    deck,families=panel()
    steps=[0,127,8319,49151]
    members=[setup.method(setup.BASE|(n<<15))for n in steps]
    design=dict(families=families,steps=steps,base=setup.BASE,mode='review',
                seed=trials.SEEDS['review'],challenger='citadel9',
                bank=develop8.digest(setup.ROOT/setup.BANK/'archive.json'))
    if (folder/'design.json').exists():assert json.loads((folder/'design.json').read_bytes())==design
    else:dump(folder,'design.json',design)
    panel8.play(name,members,deck,2,5,720)
    trials.summary(folder)

if __name__=='__main__':play()
