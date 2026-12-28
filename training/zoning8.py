"""Inspect late construction failures in the older development handovers.
Selection is conditional on an old failure. Keep these out of the final score.
"""
import json,os,sys
from collections import Counter
from pathlib import Path
import lab,Helm,develop8,turning
from elites import dump
RUN=lab.HERE/'runs'

def read(path):return json.loads(path.read_bytes())
class Bot(Helm.Bot):
    def __init__(self,chart=True,**kw):
        super().__init__(**kw)
        self.chart=chart
        self.reason=[]

    def industrial_sites(self,k,points,attempts):
        if not self.chart:return points
        result=super().industrial_sites(k,points,attempts)
        if points!=result:
            self.reason.append([self.now,k,len(points),len(result)])
        return result

def events(root,r):
    job=r['job']
    side='enemy_'if job['side']else ''
    with (root/r['replay']).open(encoding='utf8')as f:
        next(f)
        for line in f:
            q=json.loads(line)
            if 'tick' not in q:break
            if q['tick']<job['turnover']*20:continue
            for a,z in zip(q[side+'actions'],q[side+'results']):
                if a.get('cmd')=='place'and a['kind']in ('Airfield','Factory'):
                    yield [q['tick']/20,a['kind'],a['at'],z['ok']]

def report(root,q):
    ev=list(events(root,q))
    bad=[v for v in ev if not v[3]]
    mobile=[(t,k)for t,k,u in q['commissioned'] if k in ('Gunship','Interceptor','Mariner','Seeker',
          'Bomber','Tank','Flak','Gun','Bombard','Barrage','Scout','Siege')]
    return Counter({q['result']:1,'placed':sum(v[3]for v in ev),'mobile':int(bool(mobile)),
        'error':len(bad),'denied':int(bool(bad)),'adjust':int(bool(q['maneuvers']))})

def pick():
    root=RUN/'undertest/films'
    seen=set()
    for src in sorted(root.glob('v00_*.json')):
        q=read(src)
        if not any(k.startswith('place')for k in q['bad']):continue
        j=q['job']
        if not any(not v[3] for v in events(root,q)):continue
        key=turning.prefix_hash(root/q['replay'],round(j['turnover']*20))
        if key in seen:continue
        seen.add(key)
        yield j

def run(name):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    folder=develop8.freeze(name)
    root=folder/'films'
    tasks=[]
    table=[]
    for j in pick():
        table.append(j['tag'])
        for i in (0,1):
            bot=dict(module='zoning8',params=dict(j['bot']['params'],chart=bool(i)))
            tasks.append(dict(j,tag=f"z{i}_"+j['tag'][-4:],root=str(root),bot=bot))
    assert len(table)
    pin={mod:develop8.digest(lab.HERE/(mod+'.py'))for mod in ('lab','zoning8','turning','challenger','maneuver','brigade','march8')}
    spec=dict(modules=pin,jobs=tasks)
    if (folder/'course.json').is_file():assert read(folder/'course.json')==spec
    else:dump(folder,'course.json',spec)
    rows={v['job']['tag']:v for v in lab.series(tasks,2,False)}
    totals=[Counter(),Counter()]
    for case in table:
        a,b=(rows[f"z{i}_"+case[-4:]]for i in (0,1))
        assert a['job']['source']==b['job']['source']
        for m,q in enumerate([a,b]):
            turning.verify_prefix(folder,q)
            totals[m].update(report(root,q))
        if a['checksum']!=b['checksum']:
            assert b['maneuvers']
            tick=round(b['maneuvers'][0][0]*20)
            assert turning.prefix_hash(root/a['replay'],tick)==turning.prefix_hash(root/b['replay'],tick)
    res=dict(n=len(table),counts=totals)
    print(res)
    dump(folder,'summary.json',res)

if __name__=='__main__':run(*sys.argv[1:])
