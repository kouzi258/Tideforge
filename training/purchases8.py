"""Summarize actual accepted purchases and observed threats. Does not run a match."""
from collections import Counter
from pathlib import Path
from statistics import mean
import sys,json
RUN=Path(__file__).resolve().parent/'runs'
def read(p):return json.loads(p.read_bytes())
def kinds():
    import lab
    return {f:{k:v['class'] for k,v in lab.tf.roster(f).items()} for f in ('seawall','gale')}
def breakdown(row,classes):
    roster=classes[row['job']['f']]
    orders=row['training']
    groups=Counter()
    cost=Counter()
    basic=0
    keys=Counter()
    for t,k,price in orders:
        if roster[k]=='building' or k in ('Engineer','MCV','Hauler'):continue
        groups[roster[k]]+=price
        cost[k]+=price
        basic+=price*int(k in ('Rocket','Rifle'))
        keys[k]+=1
    total=sum(groups.values())
    window={}
    for event,preferred in (('capital_ship',('Mariner','Sub','Cruiser','Carrier','Gunship')),
                            ('submarine',('Seeker','Frigate')),('gunship',('Skyguard','Sam','Cutter','Interceptor','Flak'))):
        contact=row.get('evidence',{}).get(event)
        if contact is None:continue
        first=contact['first']
        spent=Counter()
        first_reply=None
        for t,k,price in orders:
            if t<first or t>first+90:continue
            if k in preferred and first_reply is None:first_reply=[t-first,k]
            spent[k]+=price
        starts=sum(contact[what].get(k,0) for k in preferred for what in ('owned','pending'))
        window[event]=dict(start=round(first,1),response=first_reply,already=starts,room=round(row['seconds']-first,1),
             mariner=spent['Mariner'],basic=spent['Rifle']+spent['Rocket'],paid=spent)
    return dict(total=total,types=groups,basic=basic,cost=cost,count=keys,basic_share=round(basic/total,4) if total else None,
              contacts=window,game=row['job']['tag'],outcome=row['result'],
              steps=row.get('evasions',0),spread=row.get('spacing',0))
def overview(rows):
    totals=Counter()
    byclass=Counter()
    bykind=Counter()
    for r in rows:
        totals['basic']+=r['basic']
        totals['total']+=r['total']
        totals['high_repeat']+=int(r['total']>=3000 and r['basic_share']>.7)
        totals['long']+=int(r['total']>=3000)
        byclass.update(r['types'])
        bykind.update(r['cost'])
    contacts={}
    for kind in ('capital_ship','submarine','gunship'):
        seen=[r['contacts'][kind]for r in rows if kind in r['contacts']]
        options=[v for v in seen if not v['already'] and v['room']>=90]
        contacts[kind]=dict(seen=len(seen),ready=sum(bool(v['already'])for v in seen),
              comparable=len(options),within_90=sum(bool(v['response'])for v in options),
              mariner=sum(bool(v['mariner'])for v in options),basic=sum(v['basic']for v in options))
    return dict(games=len(rows),**totals,share=round(totals['basic']/max(1,totals['total']),4),
            contacts=contacts,types=byclass,cost=bykind)
def summarize(folder):
    labels=read(folder/'methods.json')
    board=read(folder/'panel.json')['panel']
    roster=kinds()
    results={}
    for i,m in enumerate(labels):
        rows=[]
        for j in range(len(board)):
            p=folder/'films'/f'v{i:02}_{j:04}.json'
            if p.is_file():rows.append(breakdown(read(p),roster))
        report=overview(rows)
        print(i,report['games'],report.get('high_repeat'),report.get('long'),report['share'],
              report['contacts']['capital_ship'],flush=True)
        results[m]=dict(summary=report,rows=rows)
    (folder/'spending.json').write_text(json.dumps(results,ensure_ascii=False,separators=(',',':'))+'\n',encoding='utf8')
    return results
if __name__=='__main__':
    for name in sys.argv[1:]:summarize(RUN/name)
