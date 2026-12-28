"""Post-match only. Attribute observed targets to individual empty transports.
An explicit attack order is different from autonomous engagement. Never count a
passing unit as a reaction just because it is physically close to the boat.
"""
from collections import Counter,defaultdict
from pathlib import Path
import os,sys,json,subprocess
import lab
from elites import dump
def count(p,stride=40):
    r=json.loads(p.read_text('utf8'))
    s=r['job'].get('side',0)
    agents=defaultdict(lambda:dict(samples=0,revealed=0,first=None,last=None,high=0,peak=0.,peak_ids=[],
        recipients={},samples_engaged=0,orders=0,tracking=0,visible_army=0))
    movie=p.parent/r['replay']
    ok=False
    with subprocess.Popen([lab.EXE,'--replay-data',movie,'world',str(stride)],stdout=subprocess.PIPE)as reader:
        for line in reader.stdout:
            if b'"type":"end"' in line:
                end=json.loads(line)
                ok=end.get('type')=='end'
                continue
            if b'"type":"frame"' not in line:continue
            w=json.loads(line)
            t=w['seconds']
            units=w['units']
            boats=[u for u in units if u['side']==s and u['kind']=='Lander' and not u.get('passengers')]
            for boat in boats:
                uid=boat['id']
                a=agents[uid]
                a['samples']+=1
                if 1-s not in boat.get('visible_to',[]):continue
                a['revealed']+=1
                if a['first'] is None:a['first']=t
                a['last']=t
                attacks=[]
                for u in units:
                    if u['side']!=1-s or u.get('aboard'):continue
                    order=u.get('current_order',{})
                    direct=order.get('cmd')=='attack' and order.get('target')==uid
                    active=u.get('engaged')==uid
                    if not (direct or active):continue
                    entry=a['recipients'].setdefault(u['id'],dict(kind=u['kind'],direct=0,active=0,first=t,last=t))
                    entry['last']=t
                    entry['direct']+=int(direct)
                    entry['active']+=int(active)
                    a['orders']+=int(direct)
                    a['tracking']+=int(active)
                    a['samples_engaged']+=1
                    attacks.append([u['id'],u['kind'],int(direct),int(active)])
                if len(attacks)>a['high']:
                    a.update(high=len(attacks),peak=t,peak_ids=attacks)
    if reader.returncode or not ok:raise ValueError(str(movie))
    return dict(source=p.stem,replay=r['replay'],checksum=r['checksum'],seconds=r['seconds'],stride=stride,ships=agents)
def main(name,pattern,stride=40):
    root=lab.HERE/'runs'/name
    rec=root/'attention'
    rec.mkdir(exist_ok=True)
    for p in sorted((root/'films').glob(pattern)):
        result=rec/p.name
        if result.exists():m=json.loads(result.read_text('utf8'))
        else:
            m=count(p,stride)
            dump(rec,p.name,m)
        for uid,v in m['ships'].items():print(p.stem,uid,v['first'],v['orders'],v['tracking'],v['high'],v['peak'],Counter(x[1]for x in v['peak_ids']),flush=True)
if __name__=='__main__':main(sys.argv[1],sys.argv[2],int(sys.argv[3]) if len(sys.argv)>3 else 40)
