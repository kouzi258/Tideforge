"""Learn recovery actions using a common opening per decision and per-genome folds."""
import sys,json,hashlib
from collections import defaultdict
import industry_fit8 as fit
import lab,options8,riposte
def portable(m,x):
    return options8.scores(m,x,riposte.ARMS,riposte.FEATURES)
def split(rows,n=6):
    by_source={}
    groups=[[] for _ in range(n)]
    for j,row in enumerate(rows):
        name=row['source']
        if name not in by_source:
            by_source[name]=json.loads((lab.HERE/'runs'/name/'course.json').read_text('utf8'))['cases']
        index=int(row['tag'][1:5])
        family=by_source[name][index]['source'].split('_')[0]
        group=int(hashlib.sha256(('family-'+family).encode()).hexdigest()[:12],16)%n
        groups[group].append(j)
    assert min(map(len,groups))>0
    return groups
def main(name,sources):
    old=fit.ARMS,fit.FEATURES,fit.scores,fit.partition
    try:
        fit.ARMS,fit.FEATURES,fit.scores,fit.partition=riposte.ARMS,riposte.FEATURES,portable,split
        fit.main(name,sources)
    finally:fit.ARMS,fit.FEATURES,fit.scores,fit.partition=old
if __name__=='__main__':main(sys.argv[1],sys.argv[2:])
