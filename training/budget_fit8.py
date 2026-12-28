"""Grouped validation for the six time-limited production plans."""
import sys,json,hashlib
import industry_fit8 as fit
import options8,procurement,lab
def portable(model,x):
    return options8.scores(model,x,procurement.ARMS,procurement.FEATURES)
def partition(rows):
    # No duplicate genome can train and validate in the same split. For
    # fixed public opponents group by faction, map and spending range.
    groups=[[]for _ in range(6)]
    for i,q in enumerate(rows):
        rival=q['opponent']
        key=rival if rival.startswith(('Captain','Raider','Ambush')) else repr((rival,q['map'],q['f'],q['cash']//5000))
        bucket=int(hashlib.sha256(key.encode()).hexdigest()[:12],16)%len(groups)
        groups[bucket].append(i)
    assert all(groups)
    return groups
if __name__=='__main__':
    fit.ARMS,fit.FEATURES,fit.scores,fit.partition=procurement.ARMS,procurement.FEATURES,portable,partition
    fit.main(sys.argv[1],sys.argv[2:])
