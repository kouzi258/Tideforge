"""Observe why a cross-fitted budget override did or did not change purchases.

Replays only the recorded treatment for each changed recommendation. The
test matches archived commands byte for byte. The policy sees no annotations.
"""
from pathlib import Path
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from tempfile import TemporaryDirectory
import os,json,sys,io,csv
import lab,credit10,fast10
from chronotest10 import ROOT,read,digest,lock
from chronoreport10 import FOLDER,save
P=ROOT/'acquire10'

class Traced(credit10.Bot):
    def __init__(self,**kw):
        super().__init__(**kw)
        self.record=[]
        self.live_quote=False
        self.ended=None
        self.quote=None
    def select_budget(self,x):
        if self.live_quote:
            self.ended=self.now
            self.live_quote=False
        n=len(self._offered_quotes)
        value=super().select_budget(x)
        if len(self._offered_quotes)>n:
            assert not self.quote
            self.quote=(self.now,value)
            self.live_quote=True
        return value
    def choose_unit(self):
        item=super().choose_unit()
        if self.live_quote:
            stats=self.ops.stats[item]if item else None
            nonbuilding=bool(stats and stats['factory']!='Base')
            covered=bool(nonbuilding and self.count[stats['factory']]and all(self.count[k]for k in stats['requires']))
            short=bool(covered and not self.pending[item] and self.cash<stats['cost'] and item not in self.s['trainable'])
            self.record.append(dict(time=self.now,goal=item,cash=self.cash,income=self.income,
                  price=stats['cost']if stats else None,ready_but_short=short,
                  stream=self.stream,scare=bool(self.scare),expansion=bool(self.mine_hint),pending=bool(item and self.pending[item]),
                  see_need=bool(self.need_eyes),attempts=[]))
        return item
    def purchase_goal(self):
        plan=super().purchase_goal()
        if self.live_quote:
            q=self.record[-1]
            assert q['time']==self.now
            q['proposal'],q['payment']=plan
        return plan
    def current(self):
        if self.live_quote and self.record and self.record[-1]['time']==self.now:return self.record[-1]
    def review_investment(self):
        result=super().review_investment()
        if (q:=self.current()) is not None:
            q['review']=self.payment
            q['shift']=bool(self.shift_plan)
            q['reserve']=bool(self.commitment)
            q['fleet']=bool(self.fleet_reserve)
        return result
    def read_front(self):
        result=super().read_front()
        if (q:=self.current()) is not None:q['end_plan']=self.payment
        return result
    def buy(self,u,k,keep=0):
        cash=self.cash
        result=super().buy(u,k,keep)
        if (q:=self.current()) is not None:q['attempts'].append([k,keep,cash,bool(result)])
        return result

def replay(task):
    row,i,local=task
    if local:
        sys.path.insert(0,str(lab.HERE/'bridge'))
        from inprocess import LocalEnv
        lab.tf.Env=LocalEnv
    assert fast10.use()
    j=row['case']
    ref=read(P/'films'/f'v00_{j:04}.json')
    source=read(P/'films'/f'v{i:02}_{j:04}.json')
    case=source['job']
    check=row['replies'][i]
    assert i and case['label']==check['arm'] and digest(P/'films'/source['replay'])==check['sha']
    assert check['checksum']==source['checksum']and case['bot']['module']=='credit10'
    instrument=Traced(**case['bot']['params'])
    loader=lab.load_bot
    def start(spec):return instrument if spec==case['bot']else loader(spec)
    try:
        lab.load_bot=start
        with TemporaryDirectory(dir=lab.HERE.parent/'build',prefix='credit-test-')as tmp:
            got=lab.game(dict(case,root=tmp))
            assert got['training']==source['training']and got['result']==source['result']
            assert digest(Path(tmp)/got['replay'])==check['sha'],case['tag']
    finally:lab.load_bot=loader
    t=row['t']
    assert (t,check['arm'])==instrument.quote and instrument.record
    horizon=min(t+34,source['seconds'],ref['seconds'])
    end=min(horizon,instrument.ended or 1e8)
    records=[m for m in instrument.record if t<=m['time']<end]
    assert records
    def bills(data,stop,priced):
        return Counter((time,kind,cost)for time,kind,cost in data['training']
                       if (not priced or cost>0)and t<=time<stop)
    assert (bills(source,horizon,False)!=bills(ref,horizon,False))==check['orders']
    paid,ordinary=bills(source,end,True),bills(ref,end,True)
    normal34=bills(ref,horizon,True)
    active34=bills(source,horizon,True)
    goals={(q['time'],q['goal'])for q in records if q['goal']}
    aimed={(q['time'],q['payment'])for q in records if q.get('payment')}
    kept={(q['time'],q['payment'])for q in records if q.get('payment')and q.get('review')==q['payment']}
    ready={(q['time'],q['payment'])for q in records if q.get('payment')and q.get('end_plan')==q['payment']}
    def matching(b):return sum(n for (when,k,cost),n in b.items()if (when,k)in ready)
    common=matching(paid&ordinary)
    added=matching(paid-ordinary)
    stages=[
        ('无具体目标',not goals),
        ('未形成付款项目',not aimed),
        ('复核后未保留付款项目',not kept),
        ('战场计划未保留付款项目',not ready),
        ('同款订单和新增订单均出现',bool(common and added)),
        ('当轮新增对应订单',bool(added)),
        ('当轮仅出现原方案也下的同款订单',bool(common)),
        ('付款项目未在同次决策成交',True)]
    reason=next(k for k,v in stages if v)
    seen=sorted({q['goal']for q in records if q['goal']})
    plans=sorted({q['payment']for q in records if q.get('payment')})
    return dict(number=j+1,arm=check['arm'],opening=case['cash'],first=t,end=end,origin=case['group'],
                different_checksum=check['different'],all_train_34=check['orders'],paid_34=active34!=normal34,
                paid_before_refresh=paid!=ordinary,extra=added,phase=reason,
                goals='/'.join(seen),payment='/'.join(plans),
                choices=len(records),cannot_afford=sum(q['ready_but_short']and not q.get('payment')for q in records),aimed=len(aimed),kept=len(kept),ready=len(ready),common=common,
                earlier_refresh=bool(instrument.ended and instrument.ended<horizon),outcome=check['points']-row['replies'][0]['points'],
                journal=check['sha'],trace=records)
def run(local=False):
    if local:
        bridge=lab.HERE.parent/'build/bridge'
        approved=read(bridge/'certified.json')
        assert approved['manifest']==digest(bridge/'compiled.json')and approved['probe']==digest(lab.HERE/'bridge/prove.py')
        assert approved['pairs']==16 and approved['ticks']>0
    pack=read(P/'samples.json')
    choices=read(P/'crossfit.json')
    tests=[]
    for m in pack['rows']:
        chosen=choices[str(m['case'])]['arm']
        if chosen!='normal':tests.append((m,pack['arms'].index(chosen),local))
    n=min(int(os.getenv('TF_WORKERS',2)),8)
    with ProcessPoolExecutor(max_workers=n)as workers:
        data=[]
        for i,q in enumerate(workers.map(replay,tests),1):
            data.append(q)
            if i%16==0:print('Observed',i,'/',len(tests),flush=True)
    summary={'samples':digest(P/'samples.json'),'choices':digest(P/'crossfit.json'),'n':len(data),'data':data}
    for field in ('unchanged','changed'):
        group=[r for r in data if r['paid_34']==(field=='changed')]
        summary[field]=dict(n=len(group),phases=Counter(q['phase']for q in group),early_refresh=sum(q['earlier_refresh'] for q in group),
                            changed_orders=sum(q['paid_before_refresh']for q in group),
                            matching_orders=sum(q['common']>0 for q in group),different_final=sum(q['different_checksum']for q in group))
        print(field,summary[field],flush=True)
    lock(ROOT/'trajectories10'/'finance.json',summary)
    buf=io.StringIO(newline='')
    writer=csv.DictWriter(buf,[item for item in data[0]if item!='trace'],extrasaction='ignore')
    writer.writeheader()
    writer.writerows(data)
    save(FOLDER/'采购建议执行追踪.csv',buf.getvalue().encode('utf-8-sig'))
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    run('--local'in sys.argv)
