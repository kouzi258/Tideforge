"""Preserve the construction lane when a smaller producer can fit.
Report these selected difficult sites separately from the general matches.
"""
import sys,os
from collections import Counter
import lab,develop8,turning,Helm,beach8
from elites import dump
from beach8 import ROOT,read
ARMS=(7,135,391,63,191,447)
class Bot(Helm.Bot):
    def __init__(self,**opts):
        super().__init__(**opts)
        self.reason=[]
    def industrial_sites(self,k,points,attempts):
        qs=super().industrial_sites(k,points,attempts)
        if k=='Barracks'and points!=qs:self.reason.append([self.now,'site',len(points),len(qs)])
        return qs
    def motion_log(self,name,*args):
        super().motion_log(name,*args)
        if name=='bridge':self.reason.append([self.now,name,*args])

def run(name='shorekit'):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    folder=develop8.freeze(name)
    root=folder/'films'
    board=list(beach8.inventory())
    pin={s:develop8.digest(lab.HERE/(s+'.py'))for s in
        ('lab','turning','zoning8','beach8','shorekit8','challenger','maneuver','brigade','march8')}
    lock=dict(board=board,modules=pin,arms=list(ARMS))
    assert board==read(ROOT/'beach/course.json')['board']
    if (folder/'course.json').exists():assert read(folder/'course.json')==lock
    else:dump(folder,'course.json',lock)
    jobs=[]
    for j in board:
        for i in ARMS:
            params=dict(j['bot']['params'],safety=i)
            jobs.append(dict(j,tag=f'k{i:03}_'+j['tag'][-4:],root=str(root),
                     bot=dict(module='shorekit8',params=params)))
    groups={v['job']['tag']:v for v in lab.series(jobs,2,False)}
    totals=[Counter()for i in ARMS]
    active=[]
    for entry in board:
        n=entry['tag'][-4:]
        matches=[groups[f'k{i:03}_'+n]for i in ARMS]
        assert read(ROOT/'beach/films'/f'p07_{n}.json')['checksum']==matches[0]['checksum']
        for i,r in enumerate(matches):
            base=matches[i//3*3]
            turning.verify_prefix(folder,r)
            c=beach8.score(r,base)
            logs=r['maneuvers']
            c['triggered']=int(bool(logs))
            c['armed']=int(any(v[1]=='bridge'and v[2]=='Factory'for v in logs))
            c['paid_yard']=int(any(k=='MCV'for t,k,cost in r['training']))
            totals[i].update(c)
            if base['checksum']!=r['checksum']:
                assert logs,(n,i)
                t=min(log[0]for log in logs)
                assert len({turning.prefix_hash(root/v['replay'],round(t*20))for v in (r,base)})==1
                active.append([n,ARMS[i],t,base['result'],r['result']])
    print(totals,flush=True)
    dump(folder,'summary.json',dict(counts=totals,changed=active))
if __name__=='__main__':run(*sys.argv[1:])
