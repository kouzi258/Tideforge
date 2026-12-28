"""Information available to one commander before committing an expedition."""
from math import dist,exp
from helm_net import saturate
FEATURES=('wide','attack_faction','defend_faction','at','funds','balances','cash',
          'revenue','mines','development','forces','infantry','screen','losses','supply',
          'factory','airfield','harbor','aircraft','shore_crew','watch','formation',
          'mobile','observed','coastal','economy_stale','production_stale','fleet','anti_air','fort',
          'mobile_threat','foreign','danger','dark','above','behind','ready','enemy_front',
          'momentum','known_sites','shore_guard','prize','cash_short','supported')
def encode(b):
    info=b.estimate
    stats=b.ops.stats
    now=b.now
    n=b.count
    home=b.hub
    threat=list(b.roster_seen.values())
    mobilized=sum(v['kind'] in ('Rocket','Tank','Mortar','Sapper','Gunship','Gun','Hero') and
                  dist(v['at'],b.enemy)<b.span*.54 for v in b.army)
    usable=[v for v in b.live if v['kind'] in ('Rocket','Rifle','Sapper','Tank','Mortar','Engineer') and
        not v.get('engaged') and not v.get('emp') and v.get('order') not in ('board','garrison') and
        dist(v['at'],home)<.33*b.span]
    ready=sum(stats[u['kind']]['cost'] for u in usable)
    trade=b.wealth['kills']-b.wealth['losses']
    lead=b.wealth['earned']-info['earned']
    income=b.stream
    tower=sum(max(0,1-dist(p,b.anchor_mine['pad'])/33)*exp((t-now)/75)
                for k,p,t,h,wet in threat if k in ('House','Turret','Bastion','Citadel','Tank','Mortar'))
    targets=sum(k in ('Plant','Barracks','Academy','Refinery','Factory','Airfield') and not sea
                for k,p,t,sea in b.ops.sites.values())
    x=[float(b.big),float(b.gale),float(b.s['enemy_faction']=='gale'),now/180,
       (b.s.get('starting_cash',4000)-4000)/46000,(b.cash-info['bank'])/9000,b.cash/13400,
       income/80,b.income/3,(b.s['technology']-1)*.5,b.mobile_value/9000,n['Rifle']/10,
       len(b.cover)/8,b.shock/2400,b.supply/2,n['Factory'],n['Airfield'],n['Shipyard'],n['Gunship']/5,
       len(usable)/8,(n['Scout']+n['Sentinel'])/3,mobilized/7.,float(info['mobile']),
       float(b.ops.visited),float(b.overseas),b.darkness[1]/100,b.darkness[0]/100,b.fleet_risk,b.aa_value/2000,
       info['fort']/1800,info['ground']/4200,len(b.foreign)/4,b.local_force/2400,info['dark'],trade/12,
       lead/4500,ready/2600,sum(dist(p,home)<.5*b.span and now-t<30 for k,p,t,h,w in threat)/8,
       float(b.push),len(b.ops.sites)/8,tower/2,targets/5,(b.cash-2400)/2900.,float(b.dry_eyes<8)]
    assert len(x)==len(FEATURES)
    return [round(saturate(a),6)for a in x]

ACTIONS=('none','survey','feint','land','island')

def evaluate(m,features):
    if tuple(m['features'])!=FEATURES:raise ValueError('expedition feature schema')
    if len(features)!=len(FEATURES):raise ValueError('expedition observation')
    total=[0.]*4
    for fold in m['ensemble']:
        # Shrunk expected swing in discounted match utility, relative to
        # keeping the money at the same decision. Each arm has its own bias.
        for i,row in enumerate(fold):
            total[i]+=(row[0]+sum(x*y for x,y in zip(features,row[1:])))/len(m['ensemble'])
    return [0.,*total]

def decision(scores,islands,recommendation,margin=0.,trust=.0):
    values=list(scores)
    if not islands:values[4]=-1e6
    values[0]=margin
    if recommendation in ACTIONS[1:]:values[ACTIONS.index(recommendation)]+=trust
    return ACTIONS[max(range(len(values)),key=values.__getitem__)]
