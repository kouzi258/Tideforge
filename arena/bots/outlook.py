"""Short-horizon estimates for scouting and purchasing. No information oracle."""
from math import exp,fsum,tanh
import helm_net

FEATURES=helm_net.FEATURES[:62]
CHANNELS=('air','sea','armor','infantry','fort','defence','incursion','mobile')
# Cutoffs refer to normalized, time-decayed evidence, not true enemy counts.
THRESHOLDS=(('foe_air',.13),('foe_ships',.19),('foe_armor',.39),('foe_infantry',.31),
            ('foe_guns',.31),('foe_aa',.30),('home_press',.26),('hostile_mcv',.36))
INDICES=tuple(FEATURES.index(key) for key,_ in THRESHOLDS)

def signals(x):
    return [int(x[i]>=level) for i,(_,level) in zip(INDICES,THRESHOLDS)]

def predict(model,x):
    if (tuple(model['features'])!=FEATURES or tuple(model['channels'])!=CHANNELS or
            len(x)!=len(FEATURES)):
        raise ValueError('Forecast schema mismatch')
    h=[tanh(b+fsum(i*j for i,j in zip(row,x))) for b,row in zip(model['b'],model['w'])]
    return {key:1/(1+exp(-max(-30,min(30,b+fsum(i*j for i,j in zip(row,h))))))
            for key,b,row in zip(CHANNELS,model['c'],model['v'])}

def observation(b):
    return [round(x,6) for x in helm_net.encode(b)[:len(FEATURES)]]
