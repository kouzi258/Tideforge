"""Paired, contested transport exercises with live opponents."""
import lab,sys,os,json,random
from collections import Counter
from panel8 import metric
from elites import dump

def panel():
    for i in range(12):
        for d,mode in enumerate(('none','survey','feint','land','island')):
            m='bay' if i in (0,3,6,9) else 'strait'
            if m=='bay' and mode=='island':continue
            rival=['Phoenix','Breaker','impossible_full','harbor','Nomad','impossible_attack'][i%6]
            seat=0 if rival in lab.TIERS else (i//2)%2
            yield (mode,dict(map=m,side=seat,rival=rival,other=rival,f=['gale','seawall'][i%2],
                cash=[8400,12750,20000,50000,6500,16537,9870,7700,19350,41000,17890,27900][i],label='Helm',
                bot=dict(module='Helm',params=dict(model='off',transport=mode,embark_at=18,fixed=1 if i%3==0 else 2)),
                ticks=10,archive=True,tag='f%02d_%d'%(i,d),limit=610))

def main():
    root=lab.HERE/'runs'/sys.argv[1]
    jobs=[dict(root=str(root/'films'),**q) for _,q in panel()]
    rs=lab.series(jobs,int(sys.argv[2]),True)
    for mode in ('none','survey','feint','land','island'):
        v=[r for r in rs if r['job']['bot']['params']['transport']==mode]
        print(mode,metric(v),Counter(z[1] for r in v for z in r['transport']),flush=True)
if __name__=='__main__':main()
