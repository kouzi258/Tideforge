"""Assemble candidate heads by explicit name. A manifest records all changes."""
import argparse,sys,hashlib,json
from pathlib import Path
import lab,helm_net
from elites import dump

ROOT=lab.HERE/'runs'
def read(name,log):
    path=ROOT/name
    s=path.read_bytes()
    log[name]=hashlib.sha256(s).hexdigest()
    return json.loads(s)
def make(actor,industry='dockmaster',expedition='dockpilot',navigation='cartographer',comeback='off',
         prior=None,margin=None,early=None,production=None,recover=None,sea=None,outlook=None,procurement=None,trade=None,investment=None):
    trace={}
    q=read(actor,trace)
    if prior!=None:q['prior']=prior
    for key,d,extra in (('expedition',expedition,sea),('industry',industry,production),('navigation',navigation,margin),('comeback',comeback,recover),
                        ('outlook',outlook,None),('procurement',procurement,trade),('investment',investment,None)):
        if d=='off':q.pop(key,None)
        elif d:
            h=read(d+'/model.json',trace)
            if extra!=None:h['margin']=extra
            if key=='navigation' and early!=None:h['early']=early
            q[key]=h
    helm_net.validate(q)
    return q,trace

def create(folder,fn,**kwargs):
    folder.mkdir(exist_ok=True,parents=True)
    q,source=make(**kwargs)
    path=folder/(fn+'.json')
    if path.is_file() and json.loads(path.read_text('utf8'))!=q:raise ValueError('Candidate locked '+fn)
    dump(folder,path.name,q)
    digest=hashlib.sha256(path.read_bytes()).hexdigest()
    dump(folder,fn+'.manifest.json',dict(parameters=kwargs,inputs=source,sha256=digest))
    print(fn,round(q['prior'],2),round(q.get('navigation',{}).get('margin',0),3),digest[:14],flush=True)
def bundle(filename):
    source=ROOT/filename
    q=json.loads(source.read_text('utf8'))
    helm_net.validate(q)
    head='"""Frozen policy used by Helm. Exported with training/blend8.py. No runtime learning."""\n'
    prefix='SOURCE='+repr(filename)+'\nSHA256='+repr(hashlib.sha256(source.read_bytes()).hexdigest())+'\nPOLICY='
    target=lab.ARENA/'bots/helm_weights.py'
    target.write_text(head+prefix+repr(q)+'\n',encoding='utf8')
    print(filename,target,len(target.read_bytes()))
def candidates(d):
    for it in (4,12,20,32,40):
        create(d,'v%02d'%it,actor='helmsman/actor%03d.json'%it,early=.06)
    for code,opts in [('stay',dict(navigation='off')),('sail',dict(margin=0.,early=0.)),
           ('wait',dict(margin=.045,early=.17)),('guard',dict(margin=.09,early=.16,production=.045,sea=.05)),
           ('calm',dict(prior=2.65,early=.05)),('bold',dict(prior=.8,early=.025))]:
        create(d,code,actor='helmsman/actor040.json',**opts)
if __name__=='__main__':
    if sys.argv[1]=='bundle':bundle(sys.argv[2])
    elif sys.argv[1]=='candidates':candidates(ROOT/sys.argv[2])
    else:create(ROOT/sys.argv[1],sys.argv[2],**json.loads(sys.argv[3]))
