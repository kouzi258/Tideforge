"""Protect irreplaceable technology from known firing positions and torpedoes.
Revisit a development cohort where expensive infrastructure had been ordered.
Changing the allowed site never changes the price or the engine placement rules.
"""
from pathlib import Path
from collections import Counter
import os,json,sys
import lab,Helm,turning,panel8,develop8
from littoral import sea_tile
from elites import dump
RUN=lab.HERE/'runs'
KEY=('Academy','Lab','Orbital','Pulse')
VALUE={'win':1,'draw':0,'loss':-1}
def read(p):return json.loads(p.read_bytes())

class Bot(Helm.Bot):
    def __init__(self,**opts):
        super().__init__(**opts)
        self.reason=[]
    def safer_installation(self,b,k,pt,points,cost):
        q=super().safer_installation(b,k,pt,points,cost)
        if k in KEY:
            self.reason.append([self.now,k,pt,q,sea_tile(self.ops.ground,pt),sea_tile(self.ops.ground,q)])
        return q
    def act(self,s):
        out=super().act(s)
        now=s['seconds']
        if self.reason and now-self.reason[-1][0]>60:return out
        for item in reversed(self.reason):
            age=now-item[0]
            if age>60:break
            if not 0<age:continue
            obj=next((u for u in s['own']if u['kind']==item[1]and abs(u['at'][0]-item[3][0])<.1
                      and abs(u['at'][1]-item[3][1])<.1),None)
            if len(item)==6:item.extend([obj['id']if obj else None,0.,0.,0])
            if obj and obj['id']==item[6]:
                item[7]=age
                if obj['ready']:item[8]=age
            item[9]=age
        return out

def pick():
    for study in ('inlet','upper'):
        root=RUN/study
        panel=read(root/'panel.json')['panel']
        for i,row in enumerate(panel):
            r=read(root/'films'/f'v00_{i:04}.json')
            if any(k in KEY for t,k,price in r['training']):
                yield study,i,row

def counts(r,base):
    moves=[a for a in r['maneuvers']if a[2]!=a[3]]
    records=[a for a in r['maneuvers']if len(a)==10 and a[6]!=None]
    full=[a for a in records if a[9]>=30]
    gain=VALUE[r['result']]-VALUE[base['result']]
    return Counter({r['result']:1,'games':1,'net':VALUE[r['result']],
        'better':int(gain>0),'worse':int(gain<0),'moved':int(bool(moves)),
        'ashore':sum(bool(v[4] and not v[5])for v in moves),
        'starts':len(records),'followed':len(full),'lost':sum(v[7]<30 for v in full),
        'marine':int(any(k=='Mariner'for t,k,uid in r['commissioned'])),
        'changed':int(r['checksum']!=base['checksum']),'bad':sum(r['bad'].values())})

def run(name):
    if os.environ.get('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    root=develop8.freeze(name)
    board=list(pick())
    assert any(a=='inlet' and b==65 for a,b,o in board)
    inputs={k:develop8.digest(lab.HERE/(k+'.py'))for k in ['lab','panel8','turning','anchorage8','soundings8']}
    config=dict(code=inputs,board=[list(v)for v in board])
    if (root/'course.json').is_file():assert read(root/'course.json')==config
    else:dump(root,'course.json',config)
    totals=[Counter()for i in range(3)]
    def job(a,i,j,k):
        opts=panel8.variants('exp8/hp.json:evade3')['params']
        return dict(root=str(root/'films'),tag=f'{a}{i:04}_{k}',label='Helm',archive=True,metrics=True,record=True,
            bot=dict(module='anchorage8',params=dict(opts,siting=k)),limit=536 if a=='inlet' else 730,ticks=10,**j)
    for start in range(0,len(board),18):
        batch=board[start:start+18]
        results=lab.series([job(a,i,j,k)for a,i,j in batch for k in range(3)],2,False)
        by_tag={v['job']['tag']:v for v in results}
        for a,i,j in batch:
            base=by_tag[f'{a}{i:04}_0']
            for k in range(3):
                q=by_tag[f'{a}{i:04}_{k}']
                totals[k].update(counts(q,base))
                if base['checksum']==q['checksum']:continue
                t=next(z[0]for z in q['maneuvers']if z[2]!=z[3])
                assert len({turning.prefix_hash(root/'films'/v['replay'],round(t*20)) for v in [base,q]})==1
        dump(root,'summary.json',totals)
        print(start+len(batch),len(board),totals,flush=True)

if __name__=='__main__':run(*sys.argv[1:])
