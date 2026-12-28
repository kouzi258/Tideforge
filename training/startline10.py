"""Early economic choices, paired by the actual intervention cases.
No selection or training score uses these retrospective summaries.
"""
from pathlib import Path
import csv,os,statistics,io,hashlib
from collections import Counter
from chronotest10 import ROOT,read,lock,digest
from chronoreport10 import FOLDER,save
P=ROOT/'branches10'
def summarize():
    pack=read(P/'samples.json')
    cases=read(P/'cases.json')
    rows=[r for r in pack['records']if r['stage']=='start']
    stats={}
    original=read(ROOT/'round10/frozen.json')
    for faction in ('seawall','gale'):
        path=ROOT.parent.parent/'arena/data'/(faction+'.json')
        assert digest(path)==original['data'][path.name]
        stats[faction]={r['kind']:r for r in read(path)}
    troops={f:sorted(row['kind'] for row in stat.values() if row['class']=='infantry')for f,stat in stats.items()}
    keys=pack['arms']
    group={key:[]for key in keys}
    equal=Counter()
    for row in rows:
        j=row['case']
        assert row['t']==0 and cases[j]['when']=='start'
        keep=all(z['end']>60 for z in row['responses'])
        for i,head in enumerate(keys):
            source=read(P/'films'/f'v{i:02}_{j:04}.json')
            receipt=row['responses'][i]
            assert source['job']['label']==head==receipt['arm'] and source['checksum']==receipt['checksum']
            assert source['job']['cash']==cases[j]['cash']
            first=next((r for r in source['training'] if r[2]>0),None)
            assert first is not None
            mark=source['milestones']
            early=[z for z in source['training'] if z[0]<60 and z[2]>0]
            def when(key):
                return min([60.]+[r[0]for r in early if r[1]==key])
            def appeared(key):return int(mark.get(key,1e9)<60.)
            deployed=[z for z in source['commissioned']if z[0]<60]
            def arrived(producer):
                return sum(stats[row['f']][z[1]]['factory']==producer for z in deployed)
            record=dict(number=j+1,arm=head,budget=row['cash'],faction=row['f'],map=row['map'],
                  duration=source['seconds'],outcome=source['result'],first=first[1],paid_at=first[0],common60=keep)
            common=dict(refinery=when('Refinery'),barracks=when('Barracks'),factory=when('Factory'),airfield=when('Airfield'),
                        soldiers=sum(z[1]in troops[row['f']]for z in deployed),vehicles=arrived('Factory'),aircraft=arrived('Airfield'),
                        ordered_factory=int(when('Factory')<60),ordered_airfield=int(when('Airfield')<60),
                        paid_tanks=sum(z[1]=='Tank'for z in early),arrived_tanks=sum(z[1]=='Tank'for z in deployed),
                        working=appeared('mines'),deployed_vehicles=int(arrived('Factory')>0),deployed_air=int(arrived('Airfield')>0),
                        garrison=appeared('occupied_seats'),station=appeared('stations'),worker_gone=appeared('worker_loss'),
                        earned=mark['60s_earned'] if keep else None)
            record.update(common if keep else {k:None for k in common})
            group[head].append(record)
            for z in row['responses'][:i]:
                equal[z['arm']+'/'+head]+=int(receipt['checksum']==z['checksum'])
    out={}
    for name,items in group.items():
        hold=[r for r in items if r['common60']]
        values=dict(only_4000=Counter(r['outcome']for r in items if r['budget']==4000),
                  all=Counter(r['outcome']for r in items),n=len(items),
                  first=Counter(r['first']for r in items),first_at=Counter(str(r['paid_at'])for r in items),
                  both=len(hold))
        for k in ('refinery','barracks','factory','airfield','soldiers','earned'):
            values[k]=round(statistics.mean(r[k]for r in hold),3)
        for k in ('garrison','station','worker_gone','working','paid_tanks','arrived_tanks','ordered_factory','ordered_airfield','deployed_vehicles','deployed_air','vehicles','aircraft'):
            values[k]=sum(r[k]for r in hold)
        out[name]=values
        print(name,values['all'],'first',values['first'],'60s',values['both'],values['earned'],values['garrison'],flush=True)
    assert len(rows)==160 and all(a['both']==out[keys[0]]['both'] for a in out.values())
    result=dict(labels=keys,source=digest(P/'samples.json'),n=len(rows),all_60=out[keys[0]]['both'],
                same_checksum=equal,counts=out,arm_definition=troops)
    lock(P/'first60.json',result)
    text=io.StringIO(newline='')
    writer=csv.DictWriter(text,list(group[keys[0]][0]))
    writer.writeheader()
    writer.writerows(sorted((r for items in group.values()for r in items),key=lambda x:(x['number'],keys.index(x['arm']))))
    save(FOLDER/'开局首单与前60秒.csv',text.getvalue().encode('utf-8-sig'))

if __name__=='__main__':
    assert os.environ.get('TF_QUIET')=='1'and __debug__
    summarize()
