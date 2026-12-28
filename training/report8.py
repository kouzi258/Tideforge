"""Build the bundled, offline training ledger from completed experiments only."""
from collections import Counter
from pathlib import Path
import argparse,json,hashlib,sys,math
HERE=Path(__file__).resolve().parent
RUN=HERE/'runs'
WEB=HERE.parent/'arena'/'helm'
def load(p):
    return json.loads(p.read_text('utf8'))
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
def tally(rows,key):
    counts=Counter()
    for row in rows:counts.update(row.get(key,{}))
    return dict(counts)
def compact(item,*keys):
    return {k:item[k] for k in keys if k in item}
def pivots(folder,item):
    # A script's intended branch is not proof that its units were paid for
    # or even became available. Distinguish all three in the offline view.
    rows=[]
    for n,expected in enumerate(item['results']):
        p=folder/'films'/f"e{item['id']:04}_{n}.json"
        r=load(p)
        j=r['job']
        assert j['bot']['params']==item['gene'] and r['result']==expected
        stamp=next((x for x in r['maneuvers'] if x[1]=='pivot'),None)
        route=next((x for x in r['navigation'] if x[1]=='transfer'),None)
        paid={(t,k) for t,k,cost in r['training']}
        realized=[x for x in r['maneuvers'] if (x[0],x[1])in paid]
        initial=[k for t,k,_ in realized if stamp is None or t<stamp[0]]
        order=next((x for x in realized if stamp and x[0]>=stamp[0]),None)
        receipt=None
        if order:
            # At the change point there may already be units on the line.
            # Do not claim which of two identical aircraft was delivered.
            receipt=next((t for t,k,uid in r['commissioned'] if t>=order[0] and k==order[1]),None)
        rows.append(dict(m=j['map'],side=j['side'],f=j['f'],cash=j['cash'],end=r['seconds'],status=r['result'],
            initial=item['gene']['lead'],paid=initial,trigger=stamp[5] if stamp else None,t=stamp[0] if stamp else None,
            chosen=stamp[3]if stamp else None,route=route[2] if route else None,
            ordered=order[1] if order else None,orderSec=order[0]if order else None,seenSec=receipt))
    return rows

def diversity(folder):
    history=load(folder/'history.json')
    archive=load(folder/'archive.json')
    cells={name:compact(r,'id','wave','quality','results','behavior') for name,r in archive.items()}
    if folder.name=='regatta':
        pool=load(folder/'genes.json')
        assert len(pool)*6==history[-1]['matches']
        lineage=[dict(compact(r,'id','wave','quality','parents','gene','cell','results'),trials=pivots(folder,r)) for r in pool]
        fields=lambda r:[(q['m'],q['side'],q['f'],q['cash'])for q in r['trials']]
        assert all(r['id']==i and fields(r)==fields(lineage[0]) and
                   all(0<=p<i and lineage[p]['wave']<r['wave'] for p in r['parents']) for i,r in enumerate(lineage))
        assert all(lineage[v['id']]['cell']==k and pool[v['id']]==v for k,v in archive.items())
        return dict(log=history,cells=cells,lineage=lineage)
    return dict(log=history,cells=cells)
def policy(folder):
    h=load(folder/'history.json')
    log=[]
    for row in h:
        assert sum(row['outcome'].values())==row['matches']
        log.append([row['matches'],row['stats']['steps'],row['outcome'].get('win',0),
                    row['outcome'].get('loss',0),round(row['stats']['entropy'],4),
                    round(row['stats']['kl'],6),round(row['stats']['return'],5),
                    row.get('reversal',{}).get('win',0),sum(row.get('reversal',{}).values())])
    return dict(schedule=[r['league']for r in h if 'league'in r],
                prefixes=load(folder/'prefixes.json')['scheduled'] if (folder/'prefixes.json').is_file() else 0,
                log=log,outcome=tally(h,'outcome'),macro=tally(h,'choices'),eyes=tally(h,'objectives'),
                sea=tally(h,'marine'),reversal=tally(h,'reversal'),steps=sum(row[1] for row in log),
                episodes=sum(row[0] for row in log),first=h[0]['before'],last=h[-1]['after'])
def conditional(folder):
    q=load(folder/'fit.json')
    if 'cross'in q:
        clean=lambda v:dict(win=v['wins'],loss=v['losses'],draw=v['ties'])
        a=q['cross']
        return dict(n=q['n'],base=clean(q['fixed']['none']),chosen=clean(a),plus=a['improved'],minus=a['worsened'],
                    counts=compact(a,'none','survey','feint','land','island'))
    a=q['chosen']['stats']
    tally=lambda v:compact(v,'win','loss','draw')
    return dict(n=a['n'],base=tally(q['control']),chosen=tally(a),plus=a['improved'],minus=a['worse'],
                counts=a['choices'])
def exercises(charts):
    for folder,key in [('crossfireB','battery'),('railcheck','walls')]:
        target=RUN/folder
        if not (target/'verified.json').is_file():continue
        tests=load(target/'verified.json')
        if len(tests)!=(128 if key=='battery' else 48):continue
        cases=load(target/'results.json')
        if key=='walls':
            result={}
            for attack in ('MCV','Scout'):
                group=[q for q in cases.values() if q['unit']==attack]
                assert group
                result[attack]=dict(n=len(group),kept=[sum(q['losses'][k] is None for q in group)for k in range(2)],
                       cost=[min(q['cost']for q in group),max(q['cost']for q in group)],
                       diff=round(sum(q['net']for q in group)/len(group)))
        else:
            if not (target/'score.json').exists():continue
            result=load(target/'score.json')
        charts[key]=dict(score=result,checked=len(tests),ticks=sum(v['ticks'] for v in tests.values()))
    if (RUN/'forecast/fit.json').exists():charts['outlook']=load(RUN/'forecast/fit.json')['scores']

    for stem in ('resolve','sortie'):
        if (RUN/stem/'matched.json').is_file():
            q=load(RUN/stem/'matched.json')
            charts[stem]=[q[k]['counts'] for k in load(RUN/stem/'methods.json')]
    if (RUN/'barrier/breakdown.json').is_file():
        q=load(RUN/'barrier/breakdown.json')
        charts['barrier']=[q[k]['all'] for k in load(RUN/'barrier/methods.json')]
    if (RUN/'shelter/escort.json').is_file():
        charts['sentry']=[v['counts'] for v in load(RUN/'shelter/escort.json') if v['n']==96]
    if (RUN/'retool/summary.json').is_file():
        r=load(RUN/'retool/summary.json')
        charts['retool']=[r[k]for k in ('stay','air','motor','cover','adapt')]
    if (RUN/'voyage/summary.json').is_file():
        rows=load(RUN/'voyage/summary.json')
        charts['voyage']=[rows[m]['all'] for m in load(RUN/'voyage/methods.json')]
    if (RUN/'survey/summary.json').is_file():
        rows=load(RUN/'survey/summary.json')
        charts['survey']=[rows[str(i)] for i in range(3)]
    if (RUN/'column/score.json').is_file():
        checks=load(RUN/'column/verified.json')
        assert len(checks)==96
        charts['column']=dict(score=load(RUN/'column/score.json'),checked=len(checks),
                              ticks=sum(x['ticks'] for x in checks.values()))
    if all((RUN/'wake'/group/'comparison.json').exists()for group in ('resolve','sortie')):
        charts['wake']=[load(RUN/'wake'/group/'comparison.json')['counts']for group in ('resolve','sortie')]

    if all((RUN/'longarc'/group/'comparison.json').exists()for group in ('resolve','sortie')):
        checks=load(RUN/'longarc/column/verified.json')
        assert len(checks)==32
        charts['longarc']=[load(RUN/'longarc'/group/'comparison.json')['counts']for group in ('resolve','sortie')]
        extra=load(RUN/'longarc/column/score.json')
        extra['shots']=sum(len(load(RUN/'longarc/column/films'/(k+'.json'))['shots']) for k in checks)
        charts['column']['score'].append(extra)
        charts['column']['checked']+=len(checks)
        charts['column']['ticks']+=sum(x['ticks']for x in checks.values())
    for phase in ('inlet','undertest','upper','shortlist'):
        if (RUN/phase/'scores.json').is_file():
            metrics=load(RUN/phase/'scores.json')
            charts[phase]=[metrics[k]['all']for k in load(RUN/phase/'methods.json')]
    for phase in ('lifeboat','cashout','blackout','zoning','anchorage','escortair','invoices','bridge','beach','siegecamp','shorekit','skyroom','receiptcheck'):
        file=RUN/('lifeboat2' if phase=='lifeboat' else phase)/'summary.json'
        if file.is_file():charts[phase]=load(file)
    if (RUN/'siegecamp/fireproof.json').is_file():
        charts['fireproof']=load(RUN/'siegecamp/fireproof.json')['totals']
        assert all(q.get('reviewed',0)==s.get('ready',0) for q,s in zip(charts['fireproof'],charts['siegecamp']['counts']))
    if (RUN/'inlet/activity.json').is_file():
        a=load(RUN/'inlet/activity.json')
        charts['coast']=[a[k]for k in load(RUN/'inlet/methods.json')]
    if (RUN/'lifeboat2/historical.json').is_file():
        old=load(RUN/'anchors8/verified.json')
        current=load(RUN/'lifeboat2/historical.json')
        charts['anchors']=dict(checked=len(old),ticks=sum(q['ticks']for q in old.values()),
                              active=len(current),same=sum(q['same']for q in current.values()))
    panels=[]
    for folder in ('dockfinal8','trialfront','trialleague','departure'):
        if (RUN/folder/'paired.json').is_file():
            study=load(RUN/folder/'paired.json')
            spec=load(RUN/folder/'course.json')
            cases=load(RUN/folder/'methods.json')
            record=dict(phase=spec['mode'],methods=cases,stats=study)
            if spec['mode']=='departure':
                assert spec['parent'].replace('safety63','safety'+str(spec['guard']))==cases[0]
                record.update(early=load(RUN/folder/'arrival.json'),period=spec['ticks']/20,parent=spec['parent'],guard=spec['guard'])
            panels.append(record)
    charts['selection']=panels
    if (RUN/'runwaycheck/ruling.json').is_file():
        choices=load(RUN/'runwaycheck/ruling.json')
        for label,checks in choices['hashes'].items():
            for key,expected in checks.items():
                assert digest(RUN/label/key)==expected,(label,key)
        charts['runway']=dict(options=choices['options'],selected=choices['selected'],groups=choices['groups'])
    if (RUN/'landfall/results.json').is_file():charts['landfall']=load(RUN/'landfall/results.json')
    if (RUN/'initiative/paired.json').is_file():
        charts['initiative']=dict(groups=load(RUN/'initiative/paired.json'),
              waves=load(RUN/'breakwater-search/history.json'),
              setup=load(RUN/'initiative/course.json')['baseline'])
        if (RUN/'initiative/sorties.json').is_file():
            charts['initiative']['wings']=load(RUN/'initiative/sorties.json')['groups']

    if (RUN/'landreview/paired.json').is_file():
        import position8
        charts['position']=position8.audit()

CLASSES=None

def classes():
    global CLASSES
    if CLASSES is None:
        import purchases8
        CLASSES=purchases8.kinds()
    return CLASSES

def payments(row):
    if 'training' not in row or not row['job'].get('archive'):return None
    import purchases8
    p=purchases8.breakdown(row,classes())
    amounts=p['types']
    g=p['contacts'].get('capital_ship')
    mix=[p['basic'],amounts['infantry']-p['basic'],amounts['vehicle'],amounts['aircraft'],amounts['ship']]
    assert sum(mix)==p['total'] and min(mix)>=0
    fleet=None
    if g:
        contact=row['evidence']['capital_ship']
        already=sum(contact[what].get('Mariner',0) for what in ('owned','pending'))
        fleet=[g['start'],g['room'],bool(already),bool(g['mariner']),g['basic']]
    landed=None
    if 'commissioned'in row:
        roster=classes()[row['job']['f']]
        def mobile(k):
            return k not in ('Engineer','Hauler','MCV') and roster[k] in ('vehicle','ship','aircraft') and k!='Lander'
        field=Counter(k for t,k,uid in row['commissioned'] if mobile(k))
        ordered=Counter(k for t,k,paid in row['training'] if mobile(k))
        assert not field-ordered
        landed=dict(ordered=sum(ordered.values()),ready=sum(field.values()),
                    mariner=bool(g and any(k=='Mariner' and 0<=t-g['start']<=90 for t,k,uid in row['commissioned'])))
    return dict(mix=mix,amount=p['total'],fleet=fleet,deliveries=landed,
                contested=len(row.get('simultaneous_construction',[])),
                losses=row['milestones'].get('worker_loss'),miner='first_worker'in row['milestones'],
                sold=len(row.get('simultaneous_sales',[])),
                orders=sum(row['commands'].values()),shift=any(q[1]=='ready' for q in row.get('shifts',[])))

def trail(row):
    """Earliest logged events of each kind, after a possible handover only."""
    if 'training' not in row or not row['job'].get('archive'):return []
    start=row['job'].get('turnover',0)or 0
    events={}
    def take(t,action,k,slot=''):
        if t<start:return
        old=events.get(slot or action)
        if old is None or t<old[0]:events[slot or action]=[t,action,k]
    production=('Factory','Airfield','Shipyard')
    for t,event,k,*_ in (v for v in row.get('intelligence',[]) if len(v)>=3):
        if event in ('dispatch','inspect'):take(t,event,k)
        if event=='contact':
            if k in ('MCV','Hauler','Base','Refinery'):take(t,'observe',k,'money')
            if k in production+('Academy','Lab'):take(t,'observe',k,'factory')
            if k in ('Cruiser','Carrier','Sub','Gunship','Bomber','Siege','Bombard'):take(t,'observe',k,'threat')
    for t,event,k,*_ in (v for v in row.get('navigation',[]) if len(v)>=3):
        if event=='transfer':take(t,event,'MCV')
    for t,event,*_ in row.get('transport',[]):
        if event=='sail':take(t,event,'Lander')
    for t,k,uid,amount,ok,*_ in row['sales']:
        if ok:take(t,'sold',k)
    for t,k,price in row['training']:
        if k in production:take(t,'paid',k,'production')
        if k in ('Academy','Lab'):take(t,'paid',k,'advance')
        if k=='Mariner':take(t,'paid',k,'marine')
    if row.get('commissioned'):
        roster=classes()[row['job']['f']]
        for t,k,uid in row.get('commissioned',[]):
            if k in ('Hauler','MCV','Lander'):continue
            if roster[k] in ('vehicle','ship','aircraft'):take(t,'ready',k)
            if k=='Mariner':take(t,'ready',k,'marine_ready')
    return [list(v) for v in sorted(set(map(tuple,events.values())))]

# Use side-local evidence (sampled by lab at most every half-second) and
# receipts. The post-match view must not attribute a plan to a legacy bot.
WATCH = {
    'capital_ship':('Mariner',),
    'submarine':('Frigate','Seeker'),
    'gunship':('Flak','Sam','Interceptor','Skyguard','Cutter'),
}
def posture(row):
    if 'training' not in row or not row['job'].get('archive'):return None
    start=row['job'].get('turnover') or 0
    orders=[(t,k) for t,k,cost in row['training'] if t>=start and cost>0]
    initial=next(iter(orders),None)
    plant=next(((t,k) for t,k in orders if k in ('Airfield','Factory','Shipyard')
              and t-start<=90),None)
    plan=next(([t,k] for t,event,k,*rest in row.get('strategy',[]) if event=='allocation' and t>=start),None)
    answers={}
    for t,event,*args in row.get('intelligence',[]):
        if event=='answer' and t>=start and args[0]!='neutral':
            answers.setdefault(args[0],t)
    watch={}
    for channel,suitable in WATCH.items():
        c=row.get('evidence',{}).get(channel)
        if not c or c['first']<start:continue
        t=c['first']
        have=sum(c[src].get(k,0) for k in suitable for src in ('owned','pending'))
        buy=next(((when,k) for when,k in orders if t<=when<=t+90 and k in suitable),None)
        watch[channel]=dict(t=t,have=have,buy=buy,full=row['seconds']>=t+90)
    return dict(first=initial,works=plant,plan=plan,answers=answers,watch=watch)

def conversion(row):
    """Within-policy description only, using the initiative8 threshold.

    Ties at the terminal tick are not a lead from which the policy could
    still act. Native matches don't have both seats' post-match snapshots.
    """
    curve=row.get('curve')
    if not curve or row['job'].get('turnover') or row['job'].get('blitz'):return None
    end=row['seconds']
    key=next(((t,a,b) for t,a,b in curve if 70<=t<=240 and t<end and
              a[2]>0 and a[0]>=b[0]-400 and (a[1]>b[1]+860 or (a[2]>b[2] and a[1]>b[1]+200))),None)
    if key is None:return dict(t=None)
    t,a,b=key
    stop=min(t+120,end)
    owned=[x for s,x,y in curve if t<=s<=stop]
    first=lambda kind:next((s for s,k,c in row['training'] if k==kind and t<=s<=stop and c>0),None)
    return dict(t=t,income_gap=a[0]-b[0],force_gap=a[1]-b[1],initial=a[2],enemy=b[2],
                peak=max(x[2]for x in owned),lost=any(not x[2]for x in owned),
                tier=a[6],top=max(x[6]for x in owned),factory=first('Factory'),
                tank=first('Tank'),duration=stop-t,full=end>=t+120)

def episode(row):
    return dict(outcome=row['result'],duration=row['seconds'],earned=row['earned'],kills=row['kills'],
           hash=row['checksum'],bad=sum(row['bad'].values()),leg=len([1 for v in row.get('navigation',[]) if v[1]=='transfer']),
           boats=sum(v[1]=='sail' for v in row.get('transport',[])),
           scouts=row.get('intel',{}).get('recon_legs',0),sales=sum(bool(e[4]) for e in row['sales']),
           procurement=payments(row),trail=trail(row),approach=posture(row),advance=conversion(row),
           first=row.get('handoff'),replay=row['replay'],steps=row.get('evasions',0),spread=row.get('spacing',0),
           walls=row.get('metrics',{}).get('walls_placed',0),firstShot=(row.get('fire_steps')or [[None]])[0][0])
def comparison(folder,title,labels):
    panel=load(folder/'panel.json')
    methods=load(folder/'methods.json')
    games=[]
    for index,case in enumerate(panel['panel']):
        row=compact(case,'f','cash','side','map','other','ef','severity','turnover')
        row['ef']=case.get('ef','seawall' if case['f']=='gale' else 'gale')
        row['number']=index+1
        row['variants']=[]
        for i in range(len(methods)):
            q=load(folder/'films'/('v%02d_%04d.json'%(i,index)))
            assert all(q['job'][k]==v for k,v in case.items())
            assert q['job']['ticks']==panel['ticks']
            if q.get('handoff_assets'):
                if i==0:row['assets']=q['handoff_assets']
                assert row['assets']==q['handoff_assets']
                assert q['handoff'][1][5]==row['assets']['current']
            row['variants'].append(episode(q))
        games.append(row)
    return dict(title=title,games=games,methods=methods,labels=labels,ticks=panel['ticks'],seconds=panel['limit'])
def sensitivity(release,table):
    # The test was sealed by genome. Check whether dissimilar algorithms
    # nevertheless arrived at the identical pre-intervention game state.
    # Keep every case in the official score, with two extra views.
    import prefixes8
    source=RUN/'rivermouth/films'
    old={prefixes8.key(q,source)for q in load(RUN/'turning/train.json')}
    baseline=[load(release/'reversal/films'/('v00_%04d.json'%i))for i in range(len(table['games']))]
    groups=prefixes8.sensitivity(baseline,source,old)
    unique=set(groups['unique'])
    fresh=set(groups['fresh'])
    for i,q in enumerate(table['games']):
        q['prefix']='new' if i in fresh else 'seen' if i in unique else 'repeat'
        q['prefix_hash']=prefixes8.key(baseline[i]['job'],source)
    groups['all']=list(range(len(baseline)))
    report={}
    for group,idx in groups.items():
        results=[Counter(table['games'][i]['variants'][j]['outcome']for i in idx)
                 for j in range(len(table['methods']))]
        report[group]=dict(count=len(idx),rows=[i+1 for i in idx],outcome=dict(zip(table['methods'],results)))
    table['overlap']={k:v['count']for k,v in report.items()}
    (release/'reversal-sensitivity.json').write_text(json.dumps(report,indent=1)+'\n',encoding='utf8')
    print('Handover sensitivity',table['overlap'],flush=True)

def published(panels):
    """Follow actual promotion inputs. A late checkpoint need not be the winner."""
    route=('dockfinal8','trialfront','trialleague','departure')
    approval=load(RUN/'approved8/approval.json')
    final=route.index(approval['study'])
    assert len(panels)>final
    picked=panels[final]
    selected=approval['index']
    assert picked['stats']['all'][selected]==approval['result']
    assert picked['methods'][selected].partition(':')[0]==approval['source']
    assert digest(RUN/approval['study']/'paired.json')==approval['score_file']
    weights=load(RUN/'approved8/best.json')
    assert digest(RUN/approval['source'])==approval['model']
    assert weights==load(RUN/approval['source'])
    def flags(method):
        source,_,settings=method.partition(':')
        return source,frozenset(k for k in settings.split(',') if k)
    route_taken=[]
    for i,stage in enumerate(panels[:final+1]):
        if i<final:
            parent=flags(panels[i+1].get('parent',panels[i+1]['methods'][0]))
            matches=[j for j,v in enumerate(stage['methods']) if flags(v)==parent]
            # Do not claim a continuous line of descent if the parent was
            # assembled separately. The comparison remains in the evidence.
            route_taken.append(matches[0] if len(matches)==1 else None)
        else:route_taken.append(selected)
    options=approval['settings']
    inactive={k for k,f in (('comeback','comeback'),('procurement','purchase'),('investment','investment_mode'))
              if options.get(f,'auto')!='auto'}
    if options.get('purchase')=='off':inactive.add('investment')
    return dict(promotions=route_taken,settings=options,
                extra=[k for k in ('industry','expedition','navigation','outlook',
                     'procurement','investment','comeback') if weights.get(k) and k not in inactive],
                blitz=approval['blitz_evasion'],sha256=digest(RUN/'approved8/best.json'))

def gradients(charts,schedule):
    folder=RUN/'gradient8'
    evidence=load(folder/'checks.json')
    records=[]
    q=load(RUN/'approved8/best.json')
    actor=hashlib.sha256(json.dumps([q[k] for k in 'wbvc'],separators=(',',':'),allow_nan=False).encode()).hexdigest()
    for key in ('helmsman','harborlight','fronts','matchplay'):
        proof=evidence[key]
        p=charts['policy'][schedule.index(key)]
        assert (proof['before'],proof['after'])==(p['first'],p['last'])
        assert (proof['batches'],proof['steps'],proof['games'])==(len(p['log']),p['steps'],p['episodes'])
        assert proof['file']==digest(folder/(key+'.jsonl.gz'))
        records.append(dict(phase=schedule.index(key),batches=proof['batches'],steps=proof['steps'],empty=proof['empty'],
            same=[k for k,id in enumerate(proof['matrices'])if id==actor],last=proof['after']))
    assert any(r['same']for r in records)
    charts['gradients']=records

def generate(name,relief=None):
    schedule=['rudder','lookout','admiral','helmsman']
    if (RUN/'harborlight/stats019.json').exists():schedule.append('harborlight')
    if (RUN/'fronts/stats023.json').exists():schedule.append('fronts')
    if (RUN/'matchplay/stats011.json').exists():schedule.append('matchplay')
    charts=dict(elites=[diversity(RUN/key) for key in ('islands','rivermouth','skippers')],
        policy=[policy(RUN/key) for key in schedule],
        options=[conditional(RUN/key)for key in ['dockpilot','dockmaster','cartographer']+([relief]if relief else [])])
    if (RUN/'crossing/archive.json').exists():
        cross=diversity(RUN/'crossing')
        if len(cross['log'])==5:charts['elites'].append(cross)
    if (RUN/'regatta/history.json').is_file() and len(charts['elites'])==4:
        mixed=diversity(RUN/'regatta')
        if len(mixed['log'])==5:charts['elites'].append(mixed)
    if (RUN/'trade/fit.json').exists() and relief:charts['options'].append(conditional(RUN/'trade'))
    if relief and (RUN/'bursar/fit.json').exists():charts['options'].append(conditional(RUN/'bursar'))
    exercises(charts)
    charts['sealed']=bool(name)
    if name:
        release=RUN/name
        lock=load(release/'lock.json')
        if (RUN/'approved8/approval.json').is_file():charts['deployment']=published(charts['selection'])
        if (RUN/'gradient8/checks.json').is_file():gradients(charts,schedule)
        charts['identity']=digest(release/'lock.json')
        charts['engine']=lock['engine']
        labels={'shipped':'领航','off':'关闭全部网络','Phoenix':'归潮 0.11.7','shipped:no-boat':'停用运兵船任务',
                 'shipped:eyes-off':'停用主动侦察','shipped:no-ppo':'停用 PPO','shipped:ride-legacy':'停用主动挪车',
                 'shipped:buy-off':'停用采购调整','shipped:no-forecast':'停用战况预测','shipped:fence0':'停用矿道围墙',
                 'shipped:evade0':'停用分散和躲炮','shipped:evade1':'仅按落弹走位','shipped:evade2':'仅见炮分散',
                 'shipped:resist-off':'停用逆风分支','shipped:no-recovery':'关闭应急生产','shipped:sentry0':'停用矿区留防','shipped:shift-off':'停用转产预留',
                 'shipped:sale0':'还原常规出售','shipped:safety7':'还原原有落地保护','shipped:rescout0':'停用额外复侦',
                 'shipped:beacon0':'还原岚翼协议路线','shipped:invest-off':'停用投资选择','shipped:fleet0':'停用反舰预留','shipped:site0':'停用科技建筑避险','shipped:grid0':'停用电网选敌','shipped:portfolio1':'还原初期生产偏好','shipped:portfolio7':'停用提前建造产线'}
        labels.update({'shipped:safety'+str(n):'还原追击、扩矿、维修与回防策略' for n in (63,575,1599)})
        labels['shipped:safety32319']='还原抢楼和控矿前的策略'
        titles=[labels[k]for k in lock['methods']]
        charts['tables']=[comparison(release/sub,title,titles)for sub,title in
                         [('main','标准遭遇战'),('reversal','败局接手'),('search','全图搜索')]]
        for mode,table in zip(('main','reversal','search'),charts['tables']):
            assert table['methods']==lock['methods']
            verified=load(release/(mode+'-checks.json'))
            assert len(verified)==len(table['games'])*len(titles)
            table['verified']=sum(a['ticks']for a in verified.values())
            if mode=='reversal':sensitivity(release,table)
            if mode=='main' and (release/'main/batteries.json').exists():
                import fortaudit8
                for row,_ in fortaudit8.verified(release):
                    game=table['games'][row['number']-1]
                    variant=game['variants'][row['branch']]
                    assert row['seat']==game['side'] and row['checksum']==variant['hash']
                    variant['defense']={k:v for k,v in row.items()if k not in
                        ('number','branch','seat','method','ticks','checksum','sha256','reader')}
    else:
        charts['tables']=[comparison(RUN/'roundtable','开发对照',['规则','分支网络','联合策略','早期策略','保守策略','谨慎挪车'])]
    token=json.dumps(charts,separators=(',',':'),ensure_ascii=False,allow_nan=False)
    (WEB/'ledger.js').write_text('window.LEDGER='+token+';\n',encoding='utf8')
    print('training',sum(x['episodes'] for x in charts['policy']),sum(x['steps']for x in charts['policy']),
          'games',[(s['title'],len(s['games']))for s in charts['tables']],flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--test')
    p.add_argument('--relief')
    args=p.parse_args()
    generate(args.test,args.relief)
