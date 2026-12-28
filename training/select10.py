"""Independent deterministic development comparisons, never the final verdict."""
from pathlib import Path
import os,random,json,sys
from collections import Counter
import lab,circuit10 as c,proof10,confirm8,branches10 as branch,pilot10
from chronotest10 import ROOT,lock,digest,read
SOURCE=('pilot10','branches10','select10','combine10','eco10','bastion10','preference10','rhythm10','credit10','acquire10','creditfit10','reserve10','ppo8')
ROUND=ROOT/'selection10'
SEED=727959131

def points(score):return score['win']*2+score['draw']
def key(methods):
    def rank(k):
        m=methods[k]
        return (points(m),m['win'],-m['rejected'])
    return rank
def previous(name):
    folder=ROOT/name
    report=read(folder/'evidence.json')
    config=read(folder/'frozen.json')
    assert report['schedule']['panel_sha256']==digest(folder/'panel.json')
    assert c.identity(config['tests'],tuple(config['source']),config['seed'])==config
    assert report['schedule']['methods_sha256']==digest(folder/'methods.json')
    assert report['schedule']['bot_spec_sha256']=={k:proof10.token(t) for k,t in config['tests'].items()}
    assert not report['schedule']['repeated_descriptors']
    return report['overall']['methods'], config['tests']

def short():
    lookup={}
    deploy={}
    versions,tests=previous(c.GATE)
    early=max(['epoch6','epoch12','epoch18','epoch24'],key=key(versions))
    lookup[early]=tests[early]
    if key(versions)(early)>key(versions)('shipped'):deploy.update(model=tests[early]['params']['model'])
    defence,guards=previous(c.SHIELD)
    best=max(['guard10','guard01','guard11'],key=key(defence))
    lookup[best]=guards[best]
    for label in (best,'supply'):
        if key(defence)(label)>key(defence)('shipped'):
            lookup[label]=guards[label]
            for k,v in guards[label]['params'].items():
                if k!='model'and v:deploy[k]=v
    return lookup,deploy

def secondary():
    policy=branch.P/'learned.json'
    record=read(branch.P/'model.json')
    assert record['sha']==digest(policy)
    lock(branch.P/'lock.json',branch.manifest())
    training=read(branch.P/'fit.json')
    for k,p in [('samples',branch.P/'samples.json'),('cases',branch.P/'cases.json'),
                  ('net',lab.HERE/'pilot10.py'),('trainer',lab.HERE/'preference10.py'),('optimizer',lab.HERE/'ppo8.py')]:
        assert training[k]==digest(p)
    tested=record['validation']
    keep=[k for k in pilot10.BANDS if k in tested and tested[k]['score_change']>0 and
          tested[k]['new_wins']>=tested[k]['lost_wins']]
    options=dict(pilot=str(policy),diagnostic=True)
    # This is only a short list. Re-evaluate when stages interact.
    yield 'estimate',options
    if keep and set(keep)!=set(tested):
        yield 'filtered',dict(**options,enabled=keep)
    elif len(tested)>1:
        yield 'opening',dict(**options,enabled=['start'])
    yield 'strict',dict(**options,threshold=.045,caution=.9)

def finances():
    path=ROOT/'acquire10'
    fit=read(path/'fit.json')
    for k,v in fit['source'].items():assert v==digest(lab.HERE/f'{k}.py')
    for k in ('cases','samples'):assert fit[k]==digest(path/(k+'.json'))
    evidence=read(path/'model.json')
    model=path/'treasury.json'
    assert digest(model)==evidence['sha']
    held=evidence['held_groups']
    value=lambda phase:(held[phase]['points'],held[phase]['wins'])
    # Use exactly one decision in the better held-out window. Only if both
    # windows gained on their own do we offer a second, reactive replan.
    yield 'funding',dict(treasury=str(model),wait_for_contact=value('62')>value('28'))
    if min(value('28')[0],value('62')[0])>0:yield 'repeat',dict(treasury=str(model),second_quote=True)
def variants():
    raw,deploy=short()
    options=list(secondary())
    tests={'shipped':c.controller(),**raw}
    # Avoid testing identical controllers under a different module name.
    names=['drop_guard','house_guard','bridge','model','pilot','enabled','threshold','caution','treasury','wait_for_contact','second_quote']
    def signature(spec):
        options=spec['params']
        return proof10.token({k:options.get(k) or None for k in names})
    def put(label,spec):
        if signature(spec)not in {signature(u)for u in tests.values()}:tests[label]=spec
    if deploy:put('combined',c.controller('combine10',**deploy))
    for label,data in options:
        put(label,c.controller('pilot10',**data))
    if deploy:
        v=next((d for name,d in options if name=='filtered'),options[0][1])
        put('integrated',c.controller('combine10',**deploy,**v))
    for label,data in finances():put(label,c.controller('credit10',**data))
    assert len(tests)>=6
    return tests
def exclude():
    earlier=c.used((c.GATE,c.SHIELD))
    for q in read(branch.P/'cases.json'):earlier.add(c.repeat.key(q))
    for q in read(ROOT/'acquire10/cases.json'):earlier.add(c.repeat.key(q))
    return earlier

def assess(proof):
    groups=proof['groups']
    rows=proof['overall']['methods']
    base=rows['shipped']
    scores={}
    for name,row in rows.items():
        gains={g:points(r['methods'][name])-points(r['methods']['shipped'])for g,r in groups['other'].items()}
        families={g:points(r['methods'][name])-points(r['methods']['shipped'])for g,r in groups['group'].items()}
        worst=points(row)-points(base)-max([0,*gains.values(),*families.values()])
        cheap=groups['cash_band']['4000']['methods']
        # Choose on dev only. A result propped up by one foe gets no credit
        # for that foe. Exclude highly localized regressions at starting cash.
        low=points(cheap[name])-points(cheap['shipped'])
        scores[name]=dict(net=points(row)-points(base),worst=worst,cheap=low,
                   better=sum(d>0 for d in gains.values()),worse=sum(d<0 for d in gains.values()),
                   wins=row['win']-base['win'],bad=row['rejected']-base['rejected'])
    def criterion(k):
        m=scores[k]
        eligible=m['cheap']>=-4 and m['worst']>0 and m['wins']>0
        return (eligible,m['cheap']>=-4,m['worst'],m['net'],m['wins'],m['better']-m['worse'],-m['bad'])
    order=[k for k in proof['schedule']['order'] if k!='shipped']
    ranking=sorted(order,key=criterion,reverse=True)
    best=scores[ranking[0]]
    return dict(scores=scores,ranked=ranking,preferred=ranking[0],
                clears_original=best['worst']>0 and best['wins']>0 and best['cheap']>=-4)

def run():
    tests=variants()
    print('Development candidates',list(tests),flush=True)
    rows=c.sample(SEED,c.ROOTSET,16,exclude())
    result=c.panel(ROUND,rows,tests,SEED,SOURCE,progress=96)
    outcome=assess(result)
    lock(ROUND/'selection.json',dict(**outcome,source={k:digest(ROOT/k/'evidence.json')for k in (c.GATE,c.SHIELD,ROUND.name)},
         head=digest(branch.P/'model.json'),finance=digest(ROOT/'acquire10/model.json'),weights=c.outputs(tests),preferred_spec=tests[outcome['preferred']]))
    print('Development comparison',outcome,flush=True)
if __name__=='__main__':run()
