"""Recompute the full decision and subgroup counts with just the standard library."""
from collections import Counter
import proof10

def slim(pair):
    keys='n win_up win_down delta_win_pp win_ci95_pp delta_score_pp p_win same_checksum'
    return {k:pair[k]for k in keys.split()}
def clear(p):
    return p['p_win']<.05 and p['win_ci95_pp'][0]>0

def calculate(rows,proof,arms,cases,control):
    grid={a:[q['replies'][a]for q in rows]for a in arms}
    checks={}
    for i,a in enumerate(arms):
        counts=Counter(r['result']for r in grid[a])
        assert all(counts[x]==proof['overall']['methods'][a][x]for x in proof10.POINTS)
        for b in arms[i+1:]:
            q=slim(proof10.paired(grid[a],grid[b],range(len(rows)),False))
            ref=next(v for v in proof['overall']['contrasts']if v['candidate']==b and v['reference']==a)
            assert q==slim(ref)
            checks[a+'-'+b]=q
    groups={}
    for label,subset in [
        ('offered',[j for j,x in enumerate(rows)if x['offer']]),
        ('prior_sight',[j for j,x in enumerate(rows)if x['contact'] in ('memory','visible')]),
        ('no_sight',[j for j,x in enumerate(rows)if x['contact']=='none']),
        ('cash4000',[j for j,c in enumerate(cases)if c['cash']==4000]),
        ('cash50000',[j for j,c in enumerate(cases)if c['cash']==50000])]:
        if not subset:continue
        groups[label]=slim(proof10.paired(grid['original'],grid['conditional'],subset,False))
    gap=checks['original-conditional']
    masks=checks['masked-conditional']
    fixed=checks.get('fixed-conditional',gap)
    def mismatch(a,b):
        return sum(q['replies'][a].get('chosen')!=q['replies'][b].get('chosen') for q in rows)
    diff=mismatch('original','conditional')
    assert diff>=len(rows)-gap['same_checksum']
    counts={a:dict(choice=Counter(q.get('chosen','skip')for q in grid[a]),
                   types=Counter(q.get('kind','skip')for q in grid[a]),
                   ready=sum(q.get('arrival')is not None for q in grid[a]))for a in grid}
    return dict(cases=len(rows),arms=arms,contact=Counter(q['contact']for q in rows),
        queries=sum(1 for s in rows if s['offer']),changed=diff,direct=mismatch('masked','conditional'),
        passed=clear(gap)and clear(fixed),differences=checks,splits=groups,counts=counts,
        rule=control)

