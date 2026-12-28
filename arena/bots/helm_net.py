"""Small, portable policy. Training is offline. Inference uses only the Python standard library."""
from math import tanh, exp, fsum
from functools import lru_cache

MACRO = ('pressure', 'screen', 'prospect', 'flank', 'flight', 'industry')
RECON = ('production','economy','coast','track')
SEA = ('none','survey','feint','land','island')
ACTIONS = tuple(m+'+'+r+'+'+s for m in MACRO for r in RECON for s in SEA)
FEATURES = (
    'time','opening','balance','income','mine_count','power','army','army_forward',
    'tech','barracks','airfield','factory','aa','wings','siege','garrison',
    'faction','foe_faction','distance','coast','yard','enemy_yard','scout_stale','mine_dark',
    'enemy_spend','enemy_income','unexplained','foe_ground','foe_air','foe_ships',
    'defences','fleet_risk','air_risk','hostile_mcv','home_press','damage','mine_risk','cut_off',
    'trade','combat_edge','moved','support','loss_shock','deficit','contact','savings',
    'foe_aa','foe_guns','foe_armor','foe_infantry','production_age','economy_age',
    'coast_age','track_age','known_airbase','known_harbor','known_tech','scouts',
    'intel_balance','detection','force_damage','disconnected',
) + tuple('previous_' + a for a in MACRO) + tuple('recon_'+r for r in RECON) + (
    'shipyard','transport','boat_contact','sea_alert','islands','landing_crew','shore_pressure',
    'information_cost','transfer_opportunity','spare_force','ferry_orders','excess_aa',
)
N_IN, N_OUT = len(FEATURES), len(ACTIONS)
WIDTH_OUT = len(MACRO)+len(RECON)+len(SEA)
VERSION = 3

def expand(model):
    # Optional warm start. Existing macro and reconnaissance logits are unchanged.
    if model.get('version')==2 and tuple(model['features'])==FEATURES[:-12]:
        if tuple(model['actions'])!=tuple(m+'+'+r for m in MACRO for r in RECON):raise ValueError("Bad parent")
        model=dict(model,version=VERSION,features=FEATURES,actions=ACTIONS,
                   w=[row+[0.]*12 for row in model['w']],
                   v=model['v']+[[0.]*len(model['b']) for _ in SEA],
                   c=model['c']+[.62,.0,-.12,-.10,-.24])
    return model

def validate(model):
    if (model.get("version") != VERSION or tuple(model["features"]) != FEATURES or
            tuple(model["actions"]) != ACTIONS):
        raise ValueError("Helm policy schema mismatch")
    h = len(model['b'])
    if not (1 <= h <= 256 and len(model['w']) == h and len(model['c']) == WIDTH_OUT
            and len(model['v']) == WIDTH_OUT and all(len(x)==N_IN for x in model['w'])
            and all(len(x)==h for x in model['v'])):
        raise ValueError("Helm policy dimensions")
    return model

@lru_cache(maxsize=24)
def read_model(path):
    if path == 'shipped':
        from helm_weights import POLICY
        return validate(POLICY)
    # Only the offline evaluator supplies non-default model paths.
    import json
    with open(path, encoding='utf8') as fh:
        return validate(expand(json.load(fh)))

def forward(net, x):
    if len(x)!=N_IN:
        raise ValueError("Helm observation schema")
    def linear(rows, b, inp):
        return [bias + fsum(i*j for i,j in zip(row,inp)) for row,bias in zip(rows,b)]
    hidden = [tanh(z) for z in linear(net['w'], net['b'], x)]
    logits=linear(net['v'],net['c'],hidden)
    p=len(MACRO)
    q=p+len(RECON)
    return [m+r+s for m in logits[:p] for r in logits[p:q] for s in logits[q:]]

def with_prior(logits,macro,intent,weight):
    cycle=len(RECON)*len(SEA)
    return [v+weight*((i//cycle==macro)+.28*(i%cycle//len(SEA)==intent)) for i,v in enumerate(logits)]

def probabilities(logits, temperature=1.0):
    top = max(logits)
    a = [exp((p-top)/temperature) for p in logits]
    total = sum(a)
    return [q / total for q in a]

def saturate(z):
    return min(1., max(-1., z))

def encode(b):
    own = b.ops.stats
    foe = b.ops.enemies
    n = b.count
    ec = b.wealth
    info = b.estimate
    earned = ec['earned']
    militia = sum(own[u['kind']]['cost'] * u['hp']/u['max_hp'] for u in b.live
                  if own.get(u['kind'],{}).get('military') and own[u['kind']]['weapon']['base_damage']>0)
    opening = b.s.get('starting_cash',4000)
    army_foe = info['ground']+info['planes']+info['ships']
    tech=b.s['technology']
    trade = ec['kills']-ec['losses']
    reserve=info['bank']
    width=b.span
    x = [
        b.now/260, (opening-4000)/18000, b.cash/7000, b.stream/76, b.income/3, b.spare_power/35,
        militia/9000, b.forward/6, (tech-1)/2, n['Barracks']/3, n['Airfield']/2, n['Factory']/2,
        (n['Sam']*2+n['Skyguard']+n['Flak']+n['Interceptor'])/5,
        (n['Gunship']+n['Mariner']+n['Bomber'])/5,
        (n['Mortar']+n['Barrage']+n['Gun']+n['Bombard'])/5, b.garrisoned/6,
        1 if b.gale else -1, 1 if b.s['enemy_faction']=='gale' else -1, width/220-1,
        float(b.remote or b.maritime), float(b.any_yard>0), len(b.ops.sites)/6, info['stale']/70,
        info['dark'], info['spent']/11000, info['stream']/65, reserve/7000, info['ground']/5200,
        info['planes']/3700, info['ships']/3700, info['fort']/2600, b.fleet_risk, b.air_risk,
        info['mobile'], b.local_force/4000, b.wound/550, b.mine_risk, float(b.down), trade/10,
        (militia-army_foe)/max(2800,militia+army_foe), info['moved'], b.supply/2, b.shock/1800,
        (earned-info['earned'])/max(2200,earned+info['earned']), len(b.s['enemy'])/9,
        (b.cash-reserve)/max(3000,b.cash+reserve),
    ]
    x += [b.aa_value/1800,b.siege_value/2400,b.enemy_armor/3000,b.enemy_foot/2100,
          *[t/90 for t in b.darkness],b.production['Airfield'],b.production['Shipyard'],
          b.production['Academy']+b.production['Lab'],(n['Scout']+n['Sentinel']*2)/3,
          b.readiness,b.sight,b.shock/3400,float(b.stranded)]
    x += [float(i == b.posture) for i in range(len(MACRO))]
    x += [float(i == b.intent) for i in range(len(RECON))]
    x.extend([n['Shipyard']/2,n['Lander']/2,b.reading['Lander']+.65*b.reading['Lift'],b.hazard,
              float(bool(b.ops.book['islands'])),sum(n[k] for k in ('Rifle','Rocket','Engineer','Mortar','Tank'))/16,
              b.reading['Frigate']+b.reading['Sub']+b.reading['Mariner'],b.dry_eyes/80,
              min(1.,len(b.foreign)/3.),(len(b.army)-len(b.cover))/12.,float(b.dock_intent!='none'),
              (n['Flak']+n['Sam']+n['Interceptor']+n['Skyguard']-b.estimate['planes']/710)/4])
    assert len(x) == N_IN
    return [float(saturate(k)) for k in x]
