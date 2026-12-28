"""Follow-up on shortened approaches and mixed-capital attacks.

These are previous firstline jobs, not a new evaluation sample. The two
most costly mixed-opener regressions are re-run beside examples on which
taking the first available building might waste a valuable infantryman.
"""
import json
import rampart8 as setup,crossings8 as trials,panel8,develop8
from elites import dump

def play(name='guardpost'):
    folder=setup.lock(name,'guardpost',('crossings8','citadel8','fortfield8','harriers8','guardpost8'))
    source=setup.ROOT/'firstline/panel.json'
    prior=json.loads(source.read_bytes())['panel']
    numbers=(16,19,21,9,29,13,25,17)
    deck=[prior[i] for i in numbers]
    # Control, prior survey, home garrison, limited early AA, both,
    # and finally the combined middle- and home-ground controller.
    steps=(0,1023,9215,17407,25599,32767)
    members=[setup.method(setup.BASE|(n<<15))for n in steps]
    design=dict(families=['regression']*len(deck),steps=list(steps),base=setup.BASE,
                seed=trials.SEEDS['screen'],source='firstline',hash=develop8.digest(source),
                repeated=list(numbers),mode='retest')
    if (folder/'design.json').is_file():assert json.loads((folder/'design.json').read_bytes())==design
    else:dump(folder,'design.json',design)
    panel8.play(name,members,deck,2,10,660)
    trials.summary(folder)

if __name__=='__main__':play()
