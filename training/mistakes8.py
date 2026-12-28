"""Replay a failed command through the original decision code. Require hash parity."""
from pathlib import Path
from collections import Counter
import json,sys,os
import lab
source=lab.HERE/'runs'/sys.argv[1]
if (source/'code').is_dir():sys.path.insert(0,str(source/'code'))
from importlib import import_module

def run(tag):
    original=json.loads((source/'films'/(tag+'.json')).read_text('utf8'))
    j=original['job']
    t0=next(iter(original['examples'].values()))[0]
    saved=import_module(j['bot']['module']).Bot
    examples=original['examples']
    class Probe(saved):
        def act(self,s):
            orders=super().act(s)
            for key,(when,action,result) in examples.items():
                if when==s['seconds']:
                    subjects=set(action.get('units',()))|{action.get('target'),action.get('actor')}
                    print(tag,key,t0,action)
                    for u in s['own']+s['enemy']+s['neutral']:
                        if u['id'] in subjects:
                            print({k:u[k] for k in ('id','at','kind','rooted','ready','order','sea','layer','target','cooldown','flight','in_vision','emp','aboard','hp','range','anchored')if k in u})
                    print('related',[a for a in orders if (a.get('actor') or -1)in subjects or set(a.get('units',()))&subjects],flush=True)
            return orders
    globals()['Bot']=Probe
    j['bot']['module']='mistakes8'
    j['root']=str(source/'mistakes')
    j['record']=False
    print('parity',lab.game(j)['checksum']==original['checksum'],flush=True)
if __name__=='__main__':
    sys.modules['mistakes8']=sys.modules[__name__]
    for name in sys.argv[2:]:run(name)
