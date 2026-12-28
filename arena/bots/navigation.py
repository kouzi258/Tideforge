"""Choose what the yard itself should accomplish. Every waypoint, contact
and threat is derived from public terrain or observations from our own seat.
"""
from math import dist,exp,hypot
from Phoenix import heading,hp,gap,nearest
from botkit import sites,data
from operations import direction
import helm_net

ARMS=('stay','support','extend','gate','coast','forward')
FEATURES=('wide','faction','enemy','east','funds','poor','medium','large','now','initial',
          'cash','savings','revenue','supply','sources','hulls','workshop','camps','technology',
          'troops','tank','position','armor','scouts','garrison','forward','defenders','debt','power',
          'enemy_spent','enemy_army','towers','reaction','danger','hot','air','navy','breach',
          'mobile','tracked','guns','foot','sapper','sight','enemy_mines','closest','town','front',
          'farm','call','gate','uncertainty','shock','tools','sea','ally','shield','home')
def features(b,yard,plan):
    q=b.estimate
    n=b.count
    cash=b.s.get('starting_cash',4000)
    at=yard['at']
    active=plan['town']
    spread=min([dist(at,q[1]) for q in b.ops.sites.values()]+[b.span])
    x=[float(b.big),float(b.gale),float(b.s['enemy_faction']=='gale'),float(b.s['side']),
       (cash-4000)/26000,float(cash<5100),float(5100<=cash<12500),float(cash>=17500),b.now/140,
       float(yard['kind']=='MCV' and not b.refs),b.cash/6800,(b.cash-q['bank'])/5300,
       b.stream/54,b.supply/2,b.income/2,b.any_yard/2,float(n['Factory']),n['Barracks']/2,
       b.s['technology']*.33,len(b.army)/12,n['Tank']/2,dist(at,b.home)/b.span,hp(yard),n['Scout'],
       b.garrisoned/5,b.forward/6,len(b.cover)/6,b.wound/300,b.spare_power/35,q['spent']/6000,
       q['ground']/3000,q['fort']/1150,b.siege_value/1200,b.local_force/1850,float(b.scare),
       b.air_risk,b.fleet_risk,b.mine_risk,q['mobile'],len(b.ops.sites)/4,b.enemy_armor/1400,
       b.enemy_foot/720,b.reading['Sapper'],b.sight,b.reading['Refinery'],spread/b.span,
       dist(active,at)/b.span,dist(active,b.enemy)/b.span,dist(at,plan['expansion'])/b.span,
       dist(at,plan['relief'])/b.span,dist(at,plan['raid'])/b.span,q['dark'],b.shock/1400,
       b.mobile_value/4300,float(yard.get('sea',False)),float(plan['held']),b.wealth['kills']/9,
       b.wealth['losses']/9]
    assert len(x)==len(FEATURES)
    return [round(helm_net.saturate(z),6) for z in x]

class Navigator:
    def __init__(self,roaming='auto',move_time=-1,stop_after=0,steering=0,**opts):
        super().__init__(**opts)
        self.roaming=roaming
        self.steering=steering
        self.departures=0
        self.last_outing=None
        self.move_time=move_time
        self.stop_after=stop_after
        self.yard_actions=0
        self.route_order=None
        self.ride_ready=0.
        self.wait_clear=-1000.
        self.motion_history=[]
        self.migration_delta=0.
        self.previous_rebase=-1000.
        self.last_branch=None
        self.pack_alert=-1000.
        self.return_trip=False
        self.first_trip=None

    def motion_log(self,verb,*a):
        if len(self.motion_history)<155:self.motion_history.append([self.now,verb,*a])
        if verb in ('transfer','dock','abandon','plant','decision','fallback','ram'):self.explain('mcv-'+verb,*a)

    def propose_move(self,yard,plan):
        if self.roaming not in ('auto','legacy'):
            return self.roaming
        if self.safety&128 and self.can_bridge(yard):
            self.last_branch=None
            self.motion_log('bridge','stay',yard['id'],self.cash)
            return 'stay'
        if self.safety&64:
            land=self.reopen_industry(yard)
            if land:
                plan['front']=land
                self.last_branch=None
                self.motion_log('beach','forward',yard['id'],[round(c) for c in land])
                return 'forward'
        net=None
        if self.model not in ('off',None):net=helm_net.read_model(self.model).get('navigation')
        if net:
            from options8 import scores
            x=features(self,yard,plan)
            values=scores(net,x,ARMS,FEATURES)
            values[0]+=net.get('margin',0.)
            if yard['kind']=='MCV' and not self.refs:values[0]+=net.get('early',0.)
            self.last_branch=[round(p,4)for p in values]
            if self.steering:
                self.review_route(yard,plan,values)
            if self.portfolio&4:self.price_attack(yard,plan,values)
            result=ARMS[max(range(len(ARMS)),key=values.__getitem__)]
            if self.steering in (8,9) and result in ('gate','coast'):
                alt=self.stage_raid(yard,plan)
                if alt:
                    self.motion_log('stage',result,yard['id'],alt,round(self.estimate['bank']))
                    return 'stay' if self.steering==8 else alt
            return result
        return 'stay'

    def can_bridge(self,yard):
        # A failed airport does not imply the whole coast is unusable.
        # Preserve the construction lane for a small, affordable land
        # producer, which in turn extends build reach eighteen cells.
        if (yard['kind']!='Base' or self.any_yard!=1 or not self.income or self.scare or
            self.now<35 or hp(yard)<.65 or
            max(self.no_site.get(k,-1)for k in ('Airfield','Factory','Barracks'))<=self.now or
            any(self.n(k)for k in ('Factory','Barracks','Airfield','MCV'))):
            return False
        for k in ('Barracks','Factory'):
            if self.cash<self.ops.stats[k]['cost'] or self.no_site.get(k,-1)>self.now:continue
            if k not in self.s['trainable']:continue
            points=sites(k,yard['at'],radius=50,limit=48)
            if self.industrial_sites(k,points,1):return True
        return False

    def reopen_industry(self,yard):
        # A blocked kit by a narrow beach can strand the army at naval
        # tier one. Recover a mainland build radius before risking the only
        # yard. An ordinary brief placement failure never triggers this.
        if (yard['kind']!='Base' or self.any_yard!=1 or not self.income or
            self.cash<750 or self.now<35 or not self.bases or self.scare or
            any(self.n(k) for k in ('Factory','Barracks','Airfield','MCV'))):
            return None
        if not any(self.no_site.get(k,-1)>self.now for k in ('Airfield','Factory','Barracks')):
            return None
        origin=yard['at']
        known=[p for k,p,t,h,w in self.roster_seen.values() if self.now-t<55 and
               k in ('Base','Turret','Bastion','Citadel','Tank','Siege','Rocket','Gunship','Gun','Bombard')]
        points=[]
        for m in self.mines:
            p=m['pad']
            if m['sea'] or dist(p,origin)<24:continue
            if any(dist(p,q)<23 and self.now-t<92 for k,q,t,w in self.ops.sites.values()):continue
            for direction in (origin,self.home,[p[0],0]):
                q=self.ops.bounds(heading(p,direction,12))
                if dist(q,p)<8 or dist(q,origin)<19 or not self.ops.on_land(q):continue
                field=sum(self.ops.on_land(self.ops.bounds([q[0]+x,q[1]+z]))
                    for x in (-9,0,9) for z in (-9,0,9))
                if field<4 or any(dist(q,v)<33 for v in known):continue
                danger=sum(max(0.,48-dist(q,v))for v in known)
                value=.6*dist(q,origin)+.37*dist(q,self.home)+1.8*danger-3.5*field
                points.append((value,q))
        return min(points,key=lambda v:v[0])[1] if points else None

    def stage_raid(self,yard,plan):
        # A large unexplained budget can become reinforcements before the
        # crossing is over. Keep the construction lanes within reach of our
        # army unless the attack has support or another yard can take over.
        start,goal=yard['at'],plan['raid']
        length=dist(start,goal)
        if (yard['kind']!='Base' or self.now<32 or self.now>225 or not self.income or
            self.any_yard!=1 or self.pending['MCV'] or self.guard_alarm or self.scare or
            length<max(105,.55*self.span) or hp(yard)<.58):
            return None
        # This is a public cost estimate from past sightings. No enemy
        # economy is available. Never cancel a short-range local counter.
        if self.estimate['bank']<max(4600,1.1*self.mobile_value):return None
        friendly=[u['at'] for u in self.army if u['kind'] in
                  ('Tank','Rocket','Rifle','Sapper','Hero','Siege','Gun','Mortar','Barrage')
                  and not u.get('aboard')]
        if sum(dist(p,goal)<43 for p in friendly)>=3:return None
        risk=[q for k,q,t,h,w in self.roster_seen.values() if self.now-t<23 and
              k in ('Bastion','Turret','Citadel','Sapper','Tank','Rocket','Siege','Gunship','Gun','Bombard')]
        # Use occupied cover or an escort. Otherwise prefer an unclaimed
        # mine on the way. Never deliberately stage on top of known guns.
        rank=[]
        for mode,key in [('forward','front'),('extend','expansion'),('support','relief')]:
            p=plan[key]
            if not 28<dist(p,start)<length*.78 or dist(goal,p)>length-13:continue
            if self.last_outing and dist(p,self.last_outing[1])<24:continue
            if any(dist(p,q)<34 for q in risk):continue
            held=mode=='forward' and plan['held']
            cover=sum(dist(p,q)<37 for q in friendly)
            if mode=='extend':
                if self.income>=3 or any(k=='Refinery' and dist(p,q)<24
                   for k,q,t,w in self.ops.sites.values()):continue
            elif not (held or cover):continue
            rank.append((int(held)*4+min(3,cover)+int(mode=='extend'),-dist(p,goal),mode))
        return max(rank)[-1] if rank else 'stay'

    def price_attack(self,yard,plan,values):
        # Charge a cross-map attack for the construction it postpones and
        # for the cost of losing the last yard. Defence, expansion and an
        # escorted move to a garrison remain available even at high risk.
        if self.any_yard>1 or self.pending['MCV']:return
        factory=self.count['Factory']
        available=self.cash+min(900,20*self.stream)
        cost=self.ops.stats['MCV']['cost']
        insured=factory and available>=cost
        missing=self.can_expand_industry() and (not factory or not self.n('Airfield'))
        guard=self.local_force>max(680,.65*self.mobile_value) or self.guard_alarm
        weak=self.estimate['ground']+self.estimate['planes']>max(1500,self.mobile_value*1.12)
        distant=min(1.3,dist(yard['at'],plan['raid'])/self.span)
        enemy_cover=self.enemy_armor>=1200 or self.reading['Rocket']>=3 or self.enemy_static
        cost=.38*missing+.27*guard+.32*max(0,1-hp(yard))
        cost+=distant*(.14*weak+.14*enemy_cover+.09*(not insured and self.now>102))
        values[3]-=cost
        values[4]-=cost*1.15

    def review_route(self,yard,plan,values):
        # Account for the current sortie. The matched model values the first
        # decision and cannot know that the last transfer has just finished.
        origin=yard['at']
        sole=self.any_yard<=1
        loaded=bool(self.n('Factory') or not sole)
        attacked=self.guard_alarm or self.scare or self.mine_risk>.60
        enemy_mobile=max((1 for k,p,t,h,wet in self.roster_seen.values()
                          if k=='MCV' and self.now-t<35 and
                          dist(p,self.home)<self.span*.62),default=0)
        if self.steering>=5:
            # Do not abandon a mine under confirmed pressure just because
            # the policy never saw a stationary yard during the first pass.
            if sole and (self.homing or self.guard_alarm and enemy_mobile):
                values[3]-=.75
                values[4]-=.75
            if self.steering>=6 and self.big and sole and self.now<29 and not self.ops.sites and not loaded:
                values[0]+=.27
            if self.steering==7 and not self.big and not self.gale and self.any_yard<2 and self.cash<1150 and self.now<36:
                values[0]+=.14
            if self.departures:
                for i,goal in ((2,plan['expansion']),(5,plan['front'])):
                    if dist(origin,goal)<18 or self.last_outing and self.last_outing[0]==i and dist(goal,self.last_outing[1])<23:
                        values[i]-=.58
            return
        if sole and (attacked or enemy_mobile):
            values[3]-=.70
            values[4]-=.70
            values[5]-=.45
            values[2]-=.15
        if sole and self.now<65 and self.cash>=4000 and not loaded:
            # Finishing a factory can buy insurance against the only yard dying.
            values[3]-=.10
            values[4]-=.14
        if hp(yard)<.64 and sole:
            values[3]-=.55
            values[4]-=.65
        for i,goal in enumerate([plan['relief'],plan['expansion'],plan['raid'],plan['raid'],plan['front']],1):
            if i in (2,5) and dist(origin,goal)<18:values[i]-=.65
            if self.last_outing and self.last_outing[0]==i and dist(goal,self.last_outing[1])<25:values[i]-=.26
        if self.departures:
            values[0]+=.025*min(3,self.departures)
            if self.now-self.previous_rebase<145:values[0]+=.04
        if self.steering in (3,4) and sole and self.big and not loaded and not self.ops.sites:
            if self.now<30:
                values[0]+=.20
            elif self.now>80 and not self.supply:
                values[0]+=.08
        if self.steering>=4 and sole and self.now<115 and self.big and self.income and not loaded:
            values[3]-=.09
            values[4]-=.15

    def safe_ground(self,u,trip):
        # Select a clear withdrawal point using only visible threats, old
        # contacts, terrain and friendly cover. The deploy query still checks
        # geometry after arrival. Never pick an occupied hostile base.
        from math import sin,cos,pi
        p=u['at']
        weapons={'Rocket':16,'Tank':13,'Bastion':20,'Turret':14,'House':17,'Citadel':25,
                 'Gunship':13,'Gun':19,'Sapper':11,'Siege':16,'Rifle':11,'Cruiser':31,'Hero':15}
        spots=[(at,weapons[k],1 if t==self.now else .6) for k,at,t,h,sea in self.roster_seen.values()
               if k in weapons and self.now-t<=21 and dist(p,at)<90]
        shelters=[v['at'] for v in self.live if v['kind'] in ('Factory','Turret','Bastion','Citadel','House','Base','Refinery')]
        fallback=min(shelters or [trip['start']],key=lambda v:dist(p,v))
        # A faster column will simply arrive at the same inland waypoint.
        # Use a strip of open water to break pursuit by land-only attackers.
        coast=False
        if self.safety&16 and self.any_yard==1 and self.landing_risk(u)>=45:
            from littoral import sea_tile
            guard=0
            water_threat=False
            for e in self.s['enemy']:
                v=self.ops.enemies.get(e['kind'])
                if not v or gap(e,u)>25 or not v['military']:continue
                if v['air'] or v['sea'] or v['amphibious']:
                    if e['kind'] in ('Gunship','Cruiser','Cutter','Bomber','Carrier','Sub'):water_threat=True
                elif v['speed']>0:guard+=1
            coast=guard>=2 and not water_threat
        points=[]
        for r in (27,43,62):
            for i in range(16):
                q=self.ops.bounds([p[0]+r*cos(i*pi/8),p[1]+r*sin(i*pi/8)])
                if dist(q,p)<17:continue
                risk=sum(w*max(0,reach+11-dist(q,s)) for s,reach,w in spots)
                step=heading(p,q,11)
                exit_risk=sum(w*max(0,reach+3-dist(step,s)) for s,reach,w in spots)
                cover=min([dist(q,v)for v in shelters]+[dist(q,fallback)])
                score=(risk*4+exit_risk*.85+.10*cover+.10*dist(q,trip['start'])+
                       .115*r+2*(not self.ops.on_land(q)))
                if coast and sea_tile(self.ops.ground,q):
                    # Leave enough room to move to a legal deployment spot
                    # without falling back into rocket range at the beach.
                    depth=sum(sea_tile(self.ops.ground,[q[0]+17*cos(j*pi/4),q[1]+17*sin(j*pi/4)])
                              for j in range(8))
                    if depth==8:score-=36
                    elif depth>=6:score-=10
                points.append((score,q))
        return min(points)[1] if points else fallback

    def raid_plan(self,yard):
        origin=yard['at']
        buildings=self.ops.sites
        mine=self.anchor_mine
        early=self.now<40 and not self.production['Base']
        # A sighting replaces the symmetric starting-position hypothesis.
        mills=[(p,t)for k,p,t,wet in buildings.values() if k in ('Refinery','Barracks') and not wet]
        ground=[(p,t)for k,p,t,wet in buildings.values() if not wet and k not in ('MCV','Sam','Turret','Citadel','Bastion')]
        target=min(mills or ground or [(mine['unload'],self.now)],key=lambda v:dist(origin,v[0])+.18*(self.now-v[1]))[0]
        towns=self.ops.book['towns']
        limit=data('constants')['base_reach']
        occupied=[u['at'] for u in self.live if u['kind']=='House' and not u.get('fort') and u.get('passengers')]
        # Score possible deployment tiles by the infrastructure they connect.
        # Avoid choosing a point so close to the mine that it blocks its pad.
        owner={m['mine']for m in self.refs}
        def risk(p):
            return sum(max(0,29-dist(p,q))*exp((t-self.now)/34) for k,q,t,h,w in self.roster_seen.values()
                       if k in ('Bastion','Turret','Citadel','Sapper','House','Tank','Rocket','Siege','Gunship','Gun'))
        def open_cost(m):
            p=m['pad']
            active=any(dist(p,other)<10 for k,other,t,w in buildings.values() if k=='Refinery')
            return (.6*dist(p,origin)+.22*dist(p,self.enemy)+risk(p)*2.1+30*float(active)
                +44*float(dist(p,origin)<24)+7*int(m['sea'])-16*int(any(dist(q,p)<36 for q in occupied)))
        vacant=[m for m in self.mines if m['mine'] not in owner]
        expand=min(vacant,key=open_cost)if vacant else mine
        expansion=heading(expand['pad'],target,12)
        if dist(expansion,expand['pad'])<7:expansion=heading(expand['pad'],origin,11)
        forward=[p for p in towns if dist(p,target)<.85*self.span and dist(p,origin)>16]
        def value(p):
            near=any(dist(q,p)<4 for q in occupied)
            central=abs(dist(p,origin)/self.span-.52)
            return .18*dist(p,target)+.13*dist(p,origin)+25*central+risk(p)-29*near
        point=min(forward or towns or [self.enemy],key=value)
        held=any(dist(p,point)<4 for p in occupied)
        front=heading(point,origin,11)
        near=min(vacant or self.mines,key=lambda m:dist(m['pad'],front))
        if 8<dist(front,near['pad'])<limit+13:front=heading(front,near['pad'],min(12,dist(front,near['pad'])-9))
        friends=[u for u in self.army if u['kind'] in ('Tank','Rifle','Rocket','Sapper','Gun','Mortar','Siege') and not u.get('aboard')]
        nearby=[p for k,p,t,h,w in self.roster_seen.values()if self.now-t<5 and
                k in ('Rifle','Rocket','Engineer','Mortar','Scout','Tank','Gun') and dist(p,origin)<56 and not w]
        threat=min(nearby,key=lambda p:dist(p,origin))if nearby else None
        length=min(43 if self.big else 29,dist(origin,target)*.64)
        relief=threat or heading(origin,target,length)
        if not threat and friends and self.now>20:
            u=min(friends,key=lambda a:dist(relief,a['at'])-.07*dist(a['at'],origin))
            if dist(origin,u['at'])>9:relief=u['at']
        # The first coastal waypoint is on the seaward side of the opponent.
        # Public water tiles let the MCV approach obliquely without following
        # the common land-scout path through the center.
        port=self.ops.book['ports'][1-self.s['side']]
        depth=self.ops.book['half_z']
        flank=-1 if target[1]<0 else 1
        candidates=[[target[0]*.32,flank*depth*.6],[target[0]*.27,-flank*depth*.6]]
        seam=min(candidates,key=lambda p:dist(p,origin)+.63*dist(p,port)+risk(p)*2)
        return dict(expansion=self.ops.bounds(expansion),farm=int(expand['mine']),town=point,held=held,
             raid=target,front=self.ops.bounds(front),relief=self.ops.bounds(relief),seam=self.ops.bounds(seam),port=port)

    def steer(self,rig,goal):
        if rig.get('order')!='move' or dist(goal,rig.get('dest',goal))>1.6 or not rig.get('moving'):
            self.orders.append(dict(cmd='move',units=[rig['id']],at=self.ops.bounds(goal)))

    def navigate(self):
        if self.roaming=='legacy':return
        trip=self.route_order
        ready=[u for u in self.live if u['kind'] in ('Base','MCV')]
        if trip:
            uid=trip['id']
            rig=next((u for u in self.own if u['id']==uid),None)
            if not rig:
                self.motion_log('lost',trip['mode'],uid)
                self.route_order=None
                self.ride_ready=self.now+45
                return
            if not rig['ready']:return
            if rig['kind']=='Base':
                self.motion_log('dock',trip['mode'],uid,[round(x)for x in rig['at']],int(rig['hp']),self.cash)
                if trip['mode']=='extend':
                    self.extension=(trip['mine'],self.now)
                    self.mine_hint=self.mines[trip['mine']]['pad']
                self.route_order=None
                self.ride_ready=self.now+(54 if trip['mode']=='support' else 85)
                self.last_expand=self.last_route=self.now
                if self.safety&8 and self.any_yard==1:
                    # The raid controller just handed off to construction.
                    # Use the existing cooldown shared by both defensive ram
                    # orders. This does not consume the build or escape slot.
                    self.last_scuttle=self.now
                self.journey.pop(uid,None)
                self.ram.pop(uid,None)
                return
            self.advance_trip(rig,trip)
            self.reserve_rig(rig)
            return
        if self.now<self.ride_ready or not ready or self.stop_after>0 and self.yard_actions>=self.stop_after:return
        if self.move_time>=0 and self.now<self.move_time:return
        candidates=[]
        for u in ready:
            uid=u['id']
            if u.get('emp') or u.get('rooted') or u.get('queue') or hp(u)<.41:continue
            if uid in self.journey or self.now<=self.ram.get(uid,-100.):continue
            if u['kind']=='Base':
                if self.fencing and self.rail_bid and len(self.bases)==1 and hp(u)>.72:continue
                if self.now<18 or not self.income and not self.supply or self.scare and self.local_force>3100:continue
                if self.n('Orbital') and self.any_yard<2 and self.now<210:continue
            candidates.append(u)
        if not candidates:return
        yard=max(candidates,key=lambda u:hp(u)+int(u['kind']=='MCV'))
        plan=self.raid_plan(yard)
        action=self.propose_move(yard,plan)
        self.yard_actions+=1
        self.motion_log('decision',action,yard['id'],self.cash,self.income,self.last_branch)
        if action=='stay':
            self.ride_ready=self.now+(19 if self.now<45 else 38 if self.now<150 else 65)
            return
        if action not in ARMS:raise ValueError(action)
        uid=yard['id']
        start=yard['at']
        waypoints={'coast':[plan['seam'],plan['port'],plan['raid']],
              'gate':[plan['raid']],'forward':[plan['front']],
              'extend':[plan['expansion']],'support':[plan['relief']]}[action]
        # Skip a crossing if the MCV is already in the opposing half.
        if action=='coast' and dist(start,plan['raid'])<self.span*.40:waypoints=[plan['raid']]
        d=sum(dist(a,b) for a,b in zip([start]+waypoints,waypoints))
        self.route_order=dict(id=uid,mode=action,start=start,course=waypoints,at=self.now,
                    until=self.now+min(168,d/max(2,yard.get('travel_speed',5.05 if self.big else 3.1))+
                                (27 if action in ('gate','coast') else 19)),index=0,
                    mine=plan['farm'],point=plan['expansion'],dock=False,
                    jam=self.now,checkpoint=start,begin=None,target=None,cool=-1000.,probe=-1000.,
                    chase=None,last_health=yard['hp'],last_at=start,legs=0)
        self.departures+=1
        self.last_outing=(ARMS.index(action),waypoints[-1])
        if self.first_trip is None:self.first_trip=self.now
        self.previous_rebase=self.now
        self.motion_log('transfer',action,uid,[round(v)for v in waypoints[-1]],int(d))
        if yard['kind']=='Base':self.order(yard,'use')
        else:self.advance_trip(yard,self.route_order)
        self.reserve_rig(yard)

    def reserve_rig(self,rig):
        uid=rig['id']
        self.using.add(uid)
        self.bases=[u for u in self.bases if u['id']!=uid]
        self.live=[u for u in self.live if u['id']!=uid]
        self.journey.pop(uid,None)
        self.ram.pop(uid,None)

    def intercept_prize(self,u,trip,victim=False):
        if u.get('sea') or u.get('emp') or u.get('rooted'):return None
        nearby=[]
        for e in self.s['enemy']:
            k=e['kind']
            if e.get('sea') or k not in ('Hauler','Rifle','Rocket','Engineer','Scout','Mortar','Gun','Tank','Skyguard','Flak','Marksman','Mechanic','Barrage','Bombard'):continue
            if self.ops.enemies[k]['resist']>u['crush']:continue
            close=gap(e,u)
            if close>15+(7 if k=='Hauler' and victim else 0):continue
            if k=='Hauler' and self.blocked_lane(e):continue
            benefit=9 if k in ('Hauler','Bombard') else 6 if k in ('Tank','Rocket','Gun') else 3
            benefit+=1.3*sum(gap(e,v)<3.6 for v in self.contacts)
            nearby.append((close-benefit,e['id'],e))
        return min(nearby)[2]if nearby else None

    def landing_risk(self,rig):
        # Price the stationary Base, which has different armor than the
        # moving MCV. Give mobile attackers time to close during deployment.
        armor=self.ops.stats['Base']['armor']
        fire=0.
        for e in self.s['enemy']:
            k=e['kind']
            unit=self.ops.enemies[k]
            gun=unit['weapon']
            hit=gun['vs'].get(armor,{}).get('direct',0)
            if not hit or e.get('emp'):continue
            reach=gun['range']+3.5
            closing=0 if e.get('rooted') else min(11,unit['speed']*2.5)
            distance=gap(rig,e)
            if distance>reach+closing:continue
            fire+=hit*max(1,gun['guns'])/max(.2,gun['interval'])*(1 if distance<=reach else .65)
        return fire

    def break_contact(self,rig,trip):
        if (not self.safety&16 or self.any_yard!=1 or self.s.get('blitz') or
            not (trip.get('eject') or trip['mode'] in ('gate','coast')) or
            trip.get('withdrawals',0)>=2 or self.now-trip['jam']>13):
            return False
        # A lone passing scout is not a reason to give up an expansion.
        fire=self.landing_risk(rig)
        cover=sum(v['kind'] not in ('Scout','MCV','Hauler') and gap(rig,v)<15 for v in self.army)
        if fire<48 or fire*(11 if cover>=3 else 25)<rig['hp']:return False
        goal=self.safe_ground(rig,trip)
        if dist(goal,rig['at'])<12:return False
        trip.update(eject=True,withdrawals=trip.get('withdrawals',0)+1,moor=goal,at_dock=self.now)
        self.motion_log('peel',trip['mode'],rig['id'],int(fire),[round(x) for x in goal])
        self.steer(rig,goal)
        return True

    def moor(self,rig,trip,p):
        if not trip['dock']:
            trip['dock']=True
            trip['at_dock']=self.now
            trip['moor']=self.ops.bounds(p)
            self.motion_log('plant',trip['mode'],rig['id'],[round(v) for v in p])
        goal=trip['moor']
        if self.now-trip['at_dock']>13:goal=rig['at']
        if dist(rig['at'],goal)>5.3 and self.now-trip['at_dock']<10:
            self.steer(rig,goal)
            return
        if self.break_contact(rig,trip):return
        # Only ask for legal sites for our own unit. If geometry or traffic
        # changes during approach, recompute from the current location.
        self.ops.deploy(self.s,rig,self.orders)
        if self.now-trip['at_dock']>32:
            self.motion_log('abandon',trip['mode'],rig['id'])
            self.route_order=None
            self.ride_ready=self.now+68

    def advance_trip(self,u,trip):
        uid=u['id']
        now=self.now
        action=trip['mode']
        if u.get('emp') or u.get('rooted'):return
        p=u['at']
        step=dist(trip['last_at'],p)
        self.migration_delta+=step
        trip['last_at']=p
        if dist(p,trip['checkpoint'])>4:
            trip['checkpoint']=p
            trip['jam']=now
        health=hp(u)
        loss=trip['last_health']-u['hp']
        trip['last_health']=u['hp']
        if trip['dock']:
            if self.steering>=2 and trip.get('eject') and now-trip['at_dock']<22:
                # Don't let the normal deploy timeout plant the yard under
                # the battery it has just backed away from.
                if dist(p,trip['moor'])>7:
                    self.steer(u,trip['moor'])
                    return
            self.moor(u,trip,trip['moor'])
            return
        assault=action in ('coast','gate')
        camp=action in ('extend','forward')
        if now>trip['until'] or now-trip['jam']>14:
            self.moor(u,trip,p)
            return
        contact=[e for e in self.contacts if gap(e,u)<18]
        minefield=any(e['kind']=='Sapper' and gap(e,u)<8 for e in contact)
        strong=sum(1 for v in contact if v['kind'] in ('Turret','Bastion','Citadel','House','Rocket','Tank','Siege','Gunship','Gun'))
        escort=sum(1 for v in self.army if gap(v,u)<19)
        unsupported=strong>=4 and escort<2
        if self.steering>=2 and assault:
            enemy=[e for e in self.s['enemy'] if gap(e,u)<24]
            traps=sum(1 for v in enemy if v['kind']=='Rocket' and self.s['enemy_faction']=='seawall')
            teeth=sum(1 for v in enemy if v['kind'] in ('Turret','Bastion','Citadel','House','Rocket','Tank','Gunship','Siege','Gun','Hero'))
            team=sum(1 for v in self.army if gap(v,u)<21 and v['kind'] not in ('Scout','MCV','Hauler'))
            brittle=(traps>=2 and teeth>team+1 or teeth>=4 and team<2 or
                     teeth>=3 and health<.78 and team<teeth or loss>150 and health<.8)
            if self.steering>=5:
                brittle=traps>=2 and teeth>=3 and team<max(2,teeth-1)
            if brittle:
                self.motion_log('fallback',action,uid,round(health,2))
                trip['eject']=True
                self.moor(u,trip,self.safe_ground(u,trip))
                return
            if self.guard_alarm and self.homing and self.any_yard<2 and dist(p,trip['start'])<self.span*.34 and (
                    self.steering<5 or self.steering>5 and self.big):
                self.motion_log('fallback',action,uid,round(health,2))
                trip['eject']=True
                self.moor(u,trip,trip['start'])
                return
        if health<.32 or health<.56 and (loss>35 or strong>=2) or minefield or unsupported and not self.refs and health<.8:
            covering=[v['at'] for v in self.live if v['kind'] in ('Refinery','Factory','Turret','Bastion','House')]
            fallback=min(covering,key=lambda v:dist(p,v))if covering else trip['point']
            near=nearest(contact,p)
            goal=heading(p,near['at'],-24) if near else heading(p,fallback,min(23,dist(p,fallback)))
            if dist(p,fallback)<37 and dist(p,fallback)>12 and not minefield:goal=heading(fallback,p,7)
            self.motion_log('fallback',action,uid,round(health,2))
            if 2<=self.steering<5 or self.steering>=5 and (self.big and self.now>90 or health<.35):
                trip['eject']=True
                goal=self.safe_ground(u,trip)
            self.moor(u,trip,goal)
            return
        course=trip['course']
        i=trip['index']
        if i<len(course)-1 and dist(course[i],p)<9:
            i+=1
            trip['index']=i
        goal=course[i]
        last=i==len(course)-1
        # Saving an early miner and screening a garrison may be worth more
        # than finishing the initial journey. Never issue a sea crush.
        if (last or action!='coast') and (not camp or self.refs or self.supply):
            prey=self.intercept_prize(u,trip,assault)
            if prey and (assault or gap(u,prey)<10 or action=='support') and health>.39:
                if u.get('target')!=prey['id'] or u.get('order')!='crush':
                    self.grouped['crush',prey['id']].append(uid)
                    if now-trip['cool']>2:
                        self.motion_log('ram',prey['kind'],uid,prey['id'])
                        trip['cool']=now
                if trip['begin'] is None:trip['begin']=now
                return
        if last and assault:
            entrance=[v for v in self.s['enemy'] if v['kind']=='Barracks' and gap(v,u)<22 and not v.get('sea')]
            if entrance:
                b=nearest(entrance,p)
                a=heading(b['at'],p,5.1)
                if trip['begin'] is None:trip['begin']=now
                if now-trip['begin']<15 and not unsupported:
                    self.steer(u,a)
                    return
            # The worker is in sight, but our hull cannot reach it. Convert
            # the trip into an expansion instead of parking outside the wall.
            if self.fencing and any(v['kind']=='Hauler' and gap(v,u)<21 and
                    dist(v['at'],goal)<26 and self.blocked_lane(v) for v in self.s['enemy']):
                self.motion_log('denied',action,uid)
                trip['denied']=True
        if last and (dist(goal,p)<4.8 or trip.get('denied')):
            if action=='support' and dist(trip['start'],p)>19 and self.income<2 and self.any_yard<2:
                goal=heading(trip['start'],p,8)
            if assault:
                vacancy=[m for m in self.mines if dist(p,m['pad'])<59 and
                         not any(dist(a,m['pad'])<10 for k,a,t,w in self.ops.sites.values()if k=='Refinery')]
                if vacancy:
                    m=min(vacancy,key=lambda m:dist(p,m['pad'])+sum(max(0,24-dist(v['at'],m['pad']))for v in contact))
                    goal=heading(m['pad'],p,11)
                else:goal=heading(p,trip['start'],15)
            self.moor(u,trip,goal)
            return
        if self.shore_stop(u,trip,goal):
            self.moor(u,trip,p)
            return
        self.steer(u,goal)
