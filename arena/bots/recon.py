"""Evidence from one seat and the public terrain book. No enemy financial feed."""
from collections import Counter
from math import dist,exp
from operations import direction

MILLS=('Base','Airfield','Factory','Barracks','Academy','Lab','Shipyard','Orbital','Pulse')
SUPPLY=('Hauler','Refinery','Station','Engineer')
FLEET=('Frigate','Carrier','Cruiser','Cutter','Sub')
AA=('Sam','Skyguard','Flak','Interceptor','Cutter')
GUNS=('Mortar','Gun','Bombard','Barrage','Turret','Bastion','Citadel','House','Wall')
INTENT=('production','economy','coast','track')

def track_age(age,life):
    return exp(-max(0,age)/life)

def bearing(a,b,d):
    return [x+d*z for x,z in zip(a,direction(a,b))]

def update(b):
    now=b.now
    b.aa_value=b.siege_value=b.enemy_armor=b.enemy_foot=0.
    b.production=Counter()
    b.evidence={}
    b.reading=Counter()
    b.foreign=[]
    b.amphibious=0.
    other=b.ops.enemies
    b.sight=min(1,len(b.s['enemy'])/6)
    for uid,(k,p,t,h,sea) in b.roster_seen.items():
        if k not in other:continue
        v=other[k]
        age=now-t
        if v['class']=='building' and v['keeps_in_play'] and uid not in b.ops.sites and age>.51:
            continue
        w=track_age(age,72 if v['class']=='building' else 31)
        if w<.035:continue
        cost=(max(420,v['cost']) if k in ('House','Wall','MCV') else v['cost'])*w*(.5+.5*h)
        if k in AA:b.aa_value+=cost
        if k=='House':
            # Seeing the building does not reveal its passenger list.
            cost=(370 if uid in b.field_posts else 650)*track_age(age,28)*(.5+.5*h)
        if k in GUNS:b.siege_value+=cost
        if k in ('Tank','Siege','MCV','Barrage','Gun','Bombard','Flak','Warden'):b.enemy_armor+=cost
        if v.get('infantry') and k not in ('Medic','Engineer'):b.enemy_foot+=cost
        if k in MILLS:b.production[k]=max(b.production[k],w)
        if k=='MCV' and sea:b.amphibious=max(b.amphibious,w)
        if k in MILLS+SUPPLY and dist(p,b.enemy)>b.span*.2:b.foreign.append([p,t])
        b.reading[k]+=w
        if k not in b.evidence or b.evidence[k][0]<t:b.evidence[k]=(t,p)
        d=0 if k in MILLS else 1 if k in SUPPLY else 2 if sea or k in FLEET else 3
        b.last_intel[d]=max(t,b.last_intel[d])
        if k=='Shipyard' or sea:b.last_intel[2]=max(t,b.last_intel[2])
        if uid not in b.reported or t-b.reported[uid]>18:
            if k in MILLS+FLEET+('Station','Bomber','Gunship','Hauler','MCV','Sam','Bastion','Citadel','Bombard','Skyguard','Tank','House'):
                b.intel_log('contact',k,uid,[round(z) for z in p], 'new' if uid not in b.reported else 'again')
                b.discoveries+=1
                if k in MILLS+SUPPLY or k in FLEET:b.valuable_intel+=1
        b.reported[uid]=t
    ages=[min(150,now-max(-25,t)) for t in b.last_intel]
    b.darkness=ages
    b.readiness=sum(track_age(max(0,now-t),60) if t>=0 else 0 for t in b.last_intel)/4
    b.stranded=b.ops.visited and not b.ops.sites
    b.enemy_static=b.siege_value>440 or b.reading['House']>.53 or b.reading['Turret']>.38
    b.fort_line=(b.enemy_static and b.siege_value>950) or b.reading['Bastion']>.36 or b.reading['Citadel']>.22
    b.need_eyes=b.estimate['stale']>23 or ages[0]>33 or b.stranded or ages[1]>55 or b.estimate['dark']>.62
    b.airdenied=b.aa_value>650 or b.reading['Sam']>.42
    b.confirmed_navy=(b.estimate['ships']>400 or
        max(b.reading[k] for k in FLEET)>.32)
    # A disappearing armoured column is worth locating even if its production is hidden.
    b.pursuing = any(3<now-t<24 and k in ('MCV','Carrier','Cruiser','Tank','Bomber','Shipyard','Engineer','Gunship')
                     for k,(t,p) in b.evidence.items())
    b.intel_due=b.need_eyes or b.pursuing
    if b.airdenied and not b.last_denied:b.intel_log('no-fly',round(b.aa_value))
    b.last_denied=b.airdenied
    trends=[]
    if b.confirmed_navy:trends.append('navy')
    if b.air_risk>.38:trends.append('air')
    if b.enemy_static:trends.append('fort')
    if b.airdenied:trends.append('aa')
    if b.enemy_armor>1350:trends.append('armor')
    if b.enemy_foot>860:trends.append('foot')
    if b.amphibious>.3:trends.append('crossing')
    if b.production['Lab']>.4:trends.append('tech')
    if b.last_trend!=trends:
        if trends:b.intel_log('hypothesis',trends, round(b.estimate['bank']))
        b.last_trend=trends

def verify_presence(b):
    """A turret is evidence of a construction radius at some time, not
    confirmation of a working field HQ. Keep looking independently."""
    if not b.proactive:return
    now=b.now
    anchors=[(t,k,p) for k,p,t,h,wet in b.roster_seen.values()
             if k in ('Base','Refinery','MCV','Hauler') and now-t<90]
    if anchors:
        t,k,p=max(anchors,key=lambda z:z[0])
        if t>b.last_fix:
            b.last_fix=t
            b.search_from=p
    signals=[(t,p) for k,p,t,h,wet in b.roster_seen.values() if k in
             ('Plant','Barracks','Turret','Sam','Shipyard','MCV') and now-t<55]
    yard=b.evidence.get('MCV')
    mobile=yard and 2<now-yard[0]<48 and b.production['Base']<.22 and now-b.last_fix>2
    reason=bool(mobile or (now-b.last_fix>42 and (b.ops.visited or signals or now>104)))
    if reason and not b.locating:
        b.search_started=now
        b.intel_log('locate',round(max(0,now-max(0,b.last_fix))),len(signals))
    if not reason and b.locating and now-b.last_fix<2:
        b.intel_log('located',[round(z)for z in b.search_from])
    b.locating=reason
    if not reason:return
    if signals and now-b.last_fix>60:b.search_from=max(signals,key=lambda z:z[0])[1]
    b.intel_due=True
    b.need_eyes=True
    b.needs_hunter=b.needs_hunter or bool(now-b.search_started>15 and now>74)
    if now-b.search_started>5 and b.now>32:b.pursuing=True

def search_score(b,m):
    if not b.locating:return 0.
    p=m['pad']
    if any(a.get('mine')==m['mine'] for a in b.refs):return -2.5
    last=b.surveyed.get(m['mine'],-120)
    if b.now-last<24:return -2.
    origin=b.search_from if b.search_from is not None else b.enemy
    ahead=max(0.,1.-dist(origin,p)/max(50,b.span*.8))
    # When an MCV was moving, give a bonus to plausible continuations.
    # A turn is always possible so no sector is ruled out.
    heading=0.
    for uid,(k,q,t,h,wet) in b.roster_seen.items():
        if k!='MCV' or b.now-t>48:continue
        trail=b.sightings.get(uid)
        if not trail or dist(trail[3],q)<.25:continue
        dx,dz=direction(trail[3],q)
        vx,vz=direction(q,p)
        heading=max(heading,(dx*vx+dz*vz)*track_age(b.now-t,28))
    return .84+.55*ahead+.64*heading+.24*int(m['sea'])+.39*min(1.,(b.now-last)/82)

def objectives(b):
    """Rank economical waypoints, coast access and last contact predictions."""
    origin=b.s['home']
    rival=b.enemy
    book=b.ops.book
    side=b.s['side']
    yield 0,rival,1.0 if not b.ops.visited else .66
    yield 2,book['ports'][1-side],.83
    if b.amphibious>.16 or b.estimate['mobile']>.35:
        yield 2,book['ports'][side],.88
    for m in b.mines:
        a=m['pad']
        base_dist=dist(a,origin)
        if base_dist<22:continue
        # The immediate approaches are already observed by the free opening squad.
        # Until we have a lead, inspect likely income or a forward town, not our rear coast.
        if not b.ops.visited and not b.ops.sites and b.now<80 and dist(a,rival)>b.span*.48 and not b.pursuing:continue
        price=1.-min(.61,dist(a,rival)/b.span*.5)+search_score(b,m)
        if m['sea']:yield 2,a,price+.18
        yield 1,a,price+(.3 if b.surveyed.get(m['mine'],-100)<0 else .0)
    for p in book['towns']:
        if dist(p,origin)>18 and dist(p,rival)<b.span*(.45 if b.now<50 else .85):yield 3,p,.45
    for u,(k,p,t,h,sea) in b.roster_seen.items():
        age=b.now-t
        if age>130:continue
        if k in MILLS and u in b.ops.sites:
            yield 0,p,1.32 if k in ('Airfield','Factory','Shipyard','Academy') else 1.
        elif k in SUPPLY and age<53:
            yield 1,p,1.2
            if k=='Hauler':
                pad=min(b.mines,key=lambda m:dist(m['pad'],p))['pad']
                if dist(p,pad)<20:yield 1,pad,2.6
        if age>2 and age<33 and k in ('MCV','Engineer','Scout','Bomber','Gunship','Tank')+FLEET:
            history=b.sightings.get(u)
            trail=bearing(history[3],p,min(15,age*2)) if history and dist(p,history[3])>.25 else p
            yield 3,b.ops.bounds(trail),1.82 if k=='MCV' else 1.19
        if sea and age<56 and k in ('MCV','Shipyard','Refinery')+FLEET:yield 2,p,1.5
    # Check remembered sites only when a fresh view could change a decision.
    for shadow in b.s.get('last_seen_buildings',[]):
        if b.now-shadow['seen_tick']/20>180:continue
        k=shadow['kind']
        if k in MILLS or k in ('Refinery','Citadel','Bastion','Sam'):
            yield 1 if k=='Refinery' else 0,shadow['at'],1.15

def objective(b,unit=None,reach=0,scan=False):
    now=b.now
    uid=unit['id'] if unit else None
    at=unit['at'] if unit else b.home
    air=unit and b.ops.stats[unit['kind']]['air']
    candidates=[]
    for intent,goal,value in objectives(b):
        p=b.ops.bounds(goal)
        gap=dist(p,at)
        if reach and (gap>reach or gap<11):continue
        if not scan and (gap<=8 or not b.ops.accessible(unit,p)):continue
        if b.now<32 and not b.ops.visited and not b.ops.sites and not b.pursuing and dist(p,b.enemy)>.48*b.span:
            continue
        key=(round(p[0]/7),round(p[1]/7))
        age=min(110,now-b.checked.get(key,-100))
        if age<9:continue
        near=min([dist(p,u['at']) for u in b.live if not u.get('aboard')]+[99])
        if near<10:continue
        claim=any(dist(p,r[0])<13 and now<r[1] for i,r in b.routes.items() if i!=uid)
        risk=0.
        for k,q,t,h,sea in b.roster_seen.values():
            if k not in (AA if air else ('Tank','Gunship','Turret','Citadel','Bastion','House','Rocket','Rifle')):continue
            if now-t>65:continue
            risk+=max(0,22-dist(q,p))*.063*track_age(now-t,38)
        bonus=.95 if intent==b.intent else 0
        if b.pursuing and intent==3:bonus+=.48
        if b.estimate['bank']>=2000 and intent in (0,1):bonus+=.4
        if b.fleet_risk>.42 and intent==2:bonus+=.64
        info_age=min(1,b.darkness[intent]/45)
        # Scans are best spent in dangerous areas. Mobile scouts pay a cost for distance and risk.
        merit=value+bonus+.49*info_age+.82*age/110-1.1*claim
        if b.locating and intent==0:merit-=.62
        if b.now<62 and not b.ops.visited and not b.ops.sites:
            merit+=1.05*(dist(p,b.enemy)<32)-.34*int(intent==2)
        if b.darkness[0]>48 and intent==0:merit+=.54
        if b.darkness[1]>44 and intent==1:merit+=.36
        if b.confirmed_navy and intent==2:merit+=.46
        if b.forecast and b.prediction:
            # Spend a scouting trip on an uncertain lead, not a hard counter.
            q=b.prediction
            expected=(max(q['air'],q['defence']),q['fort'],max(q['sea'],q['mobile']),q['incursion'])[intent]
            merit+=max(0.,expected-.25)*.85*info_age
        if b.estimate['moved']>.25 and intent in (1,2) and not b.production['Base']:
            merit+=.42*info_age
        merit+=min(.8,risk*.44) if scan else -min(2.2,risk*.8)-gap*.006
        candidates.append((merit,intent,p,key))
    if not candidates:return None
    _,intent,pt,key=max(candidates,key=lambda row:row[0])
    return intent,pt,key

# Extra investigation after a long gap. Target the edge of sight rather
# than ordering a fragile observer into the remembered building itself.
def blind(b):
    return b.proactive and b.now>=55 and b.estimate['stale']>=45 and b.estimate['bank']>=1800

def watches(b):
    # Spending may be hidden either at an old factory or around a new mine.
    # When the yard disappeared, try the continuation of its visible track.
    for k,p,t,wet in b.ops.sites.values():
        if k in ('Factory','Airfield','Refinery','Shipyard','Base','Academy','Lab'):
            yield p,4.6 if b.now-t<=110 else 3.1,k
    if b.estimate['mobile']>.09 or b.locating:
        for uid,(k,p,t,h,sea) in b.roster_seen.items():
            if k!='MCV' or b.now-t>100:continue
            pair=b.sightings.get(uid)
            if pair and dist(pair[3],p)>.2:
                yield b.ops.bounds(bearing(pair[3],p,min(41.,2.3*(b.now-t)))),3.4,k
    for mine in b.mines:
        p=mine['pad']
        if dist(p,b.home)<32 or b.now-b.surveyed.get(mine['mine'],-100)<34:continue
        score=3.3-1.7*min(1,dist(p,b.enemy)/max(1,b.span))
        if b.search_from and b.locating:score+=max(0,1-dist(p,b.search_from)/104)
        if b.fleet_risk>.6 and mine['sea']:score+=.85
        yield p,score,'Hauler'
    if not b.ops.visited:yield b.enemy,4.4,'Base'

def observation_post(b,u):
    desc=b.ops.stats[u['kind']]
    anti=AA if desc['air'] else ('Turret','House','Bastion','Citadel','Tank','Rocket','Gunship','MCV','Gun')
    recent=[(p,b.ops.enemies[k]['weapon']['range']+2,track_age(b.now-t,48))
            for k,p,t,h,sea in b.roster_seen.values()if k in anti and b.now-t<86]
    best=None
    speed=max(1.,u.get('travel_speed',3.))
    for pt,worth,k in watches(b):
        key=(round(pt[0]/7),round(pt[1]/7))
        if b.now-b.checked.get(key,-100)<25:continue
        if any(dist(v['at'],pt)<10 for v in b.live):continue
        if any(i!=u['id'] and until>b.now and dist(q,pt)<12 for i,(q,until) in b.routes.items()):continue
        # Consider both shoulders. Penalize exposed paths and avoid sending
        # the spare soldier through a turret to view a second turret.
        dx,dz=direction(pt,u['at'])
        for a,c in ((1.,0.),(.6,.8),(.6,-.8),(0.,1.),(0.,-1.)):
            r=max(5,desc['sight']-2.5)
            q=b.ops.bounds([pt[0]+r*(a*dx-c*dz),pt[1]+r*(a*dz+c*dx)])
            if not b.ops.accessible(u,q):continue
            eta=dist(q,u['at'])/speed
            if eta>56 or eta<.5:continue
            midpoint=[.5*(x+y)for x,y in zip(u['at'],q)]
            danger=sum(w*max(0,d+6-min(dist(p,q),dist(p,midpoint)+3)) for p,d,w in recent)
            value=worth-.044*eta-.32*danger
            if value<.3:continue
            if best is None or value>best[0]:best=(value,q,eta,key,k)
    return best

def investigate(b,units):
    if not b.proactive:return
    now=b.now
    order=b.verify_trip
    roster={u['id']:u for u in units}
    def free(u):
        return u['id'] not in b.used and not (u.get('emp') or u.get('engaged') or u.get('rooted')
             or u.get('queued_orders') or u.get('aboard') or u.get('passengers')) and u.get('order') in (
             'stop','hold','advance','move') and u['hp']>.64*u['max_hp']
    if order:
        uid,goal,until,key=order
        u=roster.get(uid)
        danger=u and any(dist(u['at'],v['at'])<14 for v in b.dangerous)
        done=b.estimate['stale']<3 or (u and dist(u['at'],goal)<2.7)
        if done or now>=until or not u or not free(u) or danger or (b.scare and len(b.cover)<3):
            reason='seen' if b.estimate['stale']<3 else 'clear' if done else 'lost' if not u else 'return'
            b.intel_log('inspect-end',uid,reason)
            if done:b.checked[key]=now
            b.routes.pop(uid,None)
            b.verify_trip=None
            b.verify_next=now+(12 if done else 18)
            return
        b.used.add(uid)
        b.move(u,goal,'move')
        return
    if now<b.verify_next or not blind(b):return
    b.verify_next=now+4
    if b.scare and len(b.cover)<4 or b.guard_alarm and len(units)<6:return
    if b.rescout==1 and b.n('Scout'):return
    costs={'Rifle':.23,'Gunship':.42,'Scout':0.}
    options=[]
    for u in units:
        k=u['kind']
        if k not in costs or not free(u):continue
        if k=='Rifle' and (len(units)<4 or b.n('Rifle')<2):continue
        if k=='Gunship' and (b.airdenied or b.n(k)<2 or b.attack_fleet()):continue
        if any(dist(u['at'],v['at'])<16 for v in b.dangerous):continue
        options.append((costs[k]+dist(u['at'],b.enemy)/max(b.span,1)*.65,u['id'],u))
    best=None
    for expense,uid,u in sorted(options)[:4]:
        post=observation_post(b,u)
        if not post:continue
        score,goal,eta,key,target=post
        if best is None or score-expense>best[0]:best=(score-expense,uid,u,goal,eta,key,target)
    if not best:return
    _,uid,u,goal,eta,key,target=best
    b.verify_trip=(uid,goal,now+eta+8,key)
    b.routes[uid]=(goal,now+eta+8)
    b.recon_legs+=1
    b.intel_log('inspect',u['kind'],uid,target,round(b.estimate['bank']),round(b.estimate['stale']),goal)
    b.used.add(uid)
    b.move(u,goal,'move')
