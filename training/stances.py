"""Fixed option and heuristic controls on training/development tasks."""
import argparse,lab,openings,sys
from collections import Counter
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument("root")
    p.add_argument("--workers",type=int,default=4)
    p.add_argument("--ticks",type=int,default=10)
    p.add_argument("--limit",type=int,default=600)
    p.add_argument("--controls",type=int,nargs='+',default=[-1,0,1,2,3,4,5])
    p.add_argument("--end",type=int,default=72)
    args=p.parse_args()
    jobs=[]
    for i in range(args.end):
        for g in args.controls:
            jobs.append(dict(root=str(lab.HERE/'runs'/args.root),tag='ctrl%d_%03d'%(g+1,i),ticks=args.ticks,
                limit=args.limit,bot=dict(module='Helm',params=dict(model='off',fixed=g)),label='Helm',
                archive=True,metrics=True,**openings.panel(i)))
    rs=lab.series(jobs,args.workers)
    for g in args.controls:
        q=[v for v in rs if v['job']['bot']['params']['fixed']==g]
        print(g,Counter(v['result']for v in q),Counter(k for v in q for k in v['bad']))
