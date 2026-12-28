"""Isolate protection of a producing refinery and a mid-map diversion.
All cases here are named repeats, including a successful long-range raid.
Do not count a repeated game as another independent evaluation.
"""
import json
import rampart8 as setup,crossings8 as trials,panel8,fortfield8 as field
from elites import dump

def play(name='foothold'):
    root=setup.lock(name,'reruns',('crossings8','citadel8','fortfield8','harriers8','foothold8'))
    pilot=field.slate()[0]
    numbers=(16,22,39,26,27,35,40,41,42,46)
    rows=[pilot[i] for i in numbers]
    # Equal 660 s horizon. Only the treatment changes, both seats play live.
    steps=(0,63,127,1151,7295,8191)
    members=[setup.method(setup.BASE|(i<<15))for i in steps]
    design=dict(families=['regression']*len(rows),steps=list(steps),base=setup.BASE,seed=field.SEED,
                source='stronghold-r1',repeated=list(numbers),mode='retest')
    if (root/'design.json').is_file():assert json.loads((root/'design.json').read_bytes())==design
    else:dump(root,'design.json',design)
    panel8.play(name,members,rows,2,10,660)
    trials.summary(root)

if __name__=='__main__':play()
