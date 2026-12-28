"""Read-only runtime diagnostics in fresh matches against a native opponent.
Never used for scoring, fitting or frozen match playback.
"""
import os,sys,json,tempfile
from pathlib import Path
from collections import Counter
import lab,helm_net,panel8,confirm8

def probe(mode,folder):
    requests,forward=helm_net.read_model,helm_net.forward
    calls=Counter()
    def read(path):
        calls['read']+=1
        calls['from_'+sys._getframe(1).f_globals.get('__name__','?')]+=1
        return requests(path)
    def act(weights,vector):
        calls['forward']+=1
        return forward(weights,vector)
    spec=dict(tag='trace',map='strait',f='seawall',ef='gale',bot=panel8.variants(mode),
              label='test',rival='impossible_full',other='impossible_full',side=0,cash=7719,
              record=True,metrics=True,archive=True,ticks=2,limit=110)
    # End the trace before the second run. A new interpreter is not
    # necessary here because the policy file itself remains read-only.
    try:
        helm_net.read_model=read
        helm_net.forward=act
        traced=lab.game(dict(root=str(folder/'trace'),**spec))
    finally:
        helm_net.read_model=requests
        helm_net.forward=forward
    ordinary=lab.game(dict(root=str(folder/'reference'),**spec))
    for key in ('result','seconds','checksum','bad','decisions','strategy','training','commissioned'):
        assert traced[key]==ordinary[key],(key,mode)
    assert (calls['forward']>0)==(mode=='shipped'),(mode,calls)
    assert (calls['read']>0)==(mode!='off'),(mode,calls)
    result=dict(controller=mode,checksum=traced['checksum'],frames=round(20*traced['seconds']),
                commands=traced['decisions'],read=calls['read'],forward=calls['forward'],calls=dict(calls))
    print(result,flush=True)
    return result

if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and not os.getenv('TF_TRAIN_FREEZE')
    with tempfile.TemporaryDirectory(prefix='audit-',dir=lab.HERE.parent/'build')as path:
        rows=[probe(mode,Path(path)/str(i))for i,mode in enumerate(('off','shipped:no-ppo','shipped'))]
    confirm8.write(lab.HERE/'runs/chronicle10/effect.json',rows)
