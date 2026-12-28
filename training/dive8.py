"""Re-run a decision trace with seat-local probes and confirm the final checksum."""
from pathlib import Path
import sys,os,json
from collections import Counter
import lab
if Path(__file__).resolve()==Path(sys.argv[0]).resolve() and len(sys.argv)>1:
    source=lab.HERE/'runs'/sys.argv[1]/'code'
    if source.is_dir():sys.path.insert(0,str(source))
import Helm
class Bot(Helm.Bot):
    def build_troops(self,hold,short):
        self.escrow=hold
        return super().build_troops(hold,short)
    def act(self,s):
        self.escrow=-1
        a=super().act(s)
        if s['tick']%200==0 and hasattr(self,'estimate'):
            self.reason=getattr(self,'reason',[])
            f=['down','scare','push','anti_ship','sea_dominant','overseas','maritime','remote','stranded','expedition','alert','fort_line','airdenied','do_expand']
            self.reason.append(dict(t=s['seconds'],cash=s['economy']['cash'],supply=self.supply,mines=self.income,
                 saved=self.escrow,next=self.reserve_target,ideal=self.mine_hint,extension=self.extension,
                 buildings=[(x['kind'],x['id'],round(x['hp']),[u['kind'] for u in x.get('queue',[])]) for x in s['own'] if x.get('keeps_in_play')],
                 sites=[(i,k,[round(q)for q in p],t,water)for i,(k,p,t,water) in self.ops.sites.items()],
                 militia=Counter(u['kind'] for u in self.army),home=len(self.cover),post=self.posture,recon=self.intent,
                 response=self.response,flags=[q for q in f if getattr(self,q,None)],
                 head=[round(j)for j in self.ops.anchor],order=Counter(u.get('order','') for u in self.army),
                 garrison=self.garrisoned,power=self.spare_power,tech=s['technology'],
                 movers=[(u['kind'],u['id'],[round(x)for x in u['at']],u.get('order'),u.get('target'),u.get('dest')) for u in self.live if u['kind'] in ('MCV','Hauler','Gunship','Tank','Engineer','Scout','Mariner','Rocket')]))
        return a

if __name__=='__main__':
    # Keep one module instance inside this process for snapshot runs.
    sys.modules['dive8']=sys.modules[__name__]
    orig=lab.HERE/'runs'/sys.argv[1]
    for tag in sys.argv[2:]:
        q=json.loads((orig/'films'/(tag+'.json')).read_text('utf8'))
        job=q['job']
        job['bot']['module']='dive8'
        job['root']=str(orig/'diagnostics')
        job['record']=False
        stats=lab.game(job)
        print(tag,q['checksum']==stats['checksum'],len(stats['maneuvers']),flush=True)
        assert q['checksum']==stats['checksum']
